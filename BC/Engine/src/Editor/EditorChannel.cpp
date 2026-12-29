module;
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <variant>
#include <vector>

#include <glaze/json.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "GlmJson.h"

module Editor;

import Logger;

#define ENGINE_API extern "C" __declspec(dllexport)

/// Written as its number.
template <>
struct glz::meta<EnumValue> {
    static constexpr auto value = &EnumValue::value;
};

template <>
struct glz::meta<ObjectsRevision> {
    static constexpr auto value = &ObjectsRevision::value;
};

/// Property or struct field.
struct PropertyJson {
    std::string_view name;
    std::string_view kind;
    PropertyValue    value;
    /// Null for a non-enum property.
    const std::vector<Enumerator>* enumerators = nullptr;
};

struct FunctionJson {
    std::string_view name;
    /// Empty for a function returning void.
    std::optional<std::string_view> result;
};

struct ObjectTypeJson {
    std::string_view          name;
    std::vector<FunctionJson> functions;
};

struct ObjectJson {
    ObjectSlotIndex  slot = 0;
    uint32_t         generation = 0;
    std::string_view name;
    std::string_view type;
};

struct ObjectListJson {
    ObjectsRevision             revision;
    /// Types of objects, without duplicates.
    std::vector<ObjectTypeJson> types;
    std::vector<ObjectJson>     objects;
};

struct ObjectPropertiesJson {
    ObjectSlotIndex           slot = 0;
    uint32_t                  generation = 0;
    std::vector<PropertyJson> properties;
};

/**
 * Result of an editor function call.
 * type and fields are set for a function returning a struct.
 * error alone is set when the call was not made.
 */
struct CallResultJson {
    std::string_view                         function;
    std::optional<std::string_view>          type;
    std::optional<std::vector<PropertyJson>> fields;
    std::optional<std::string_view>          error;
};

namespace {

std::string_view kindName(PropertyKind kind) {
    switch (kind) {
        case PropertyKind::Bool: return "Bool";
        case PropertyKind::Int: return "Int";
        case PropertyKind::Float: return "Float";
        case PropertyKind::Enum: return "Enum";
        case PropertyKind::Vec3: return "Vec3";
        case PropertyKind::Quat: return "Quat";
        case PropertyKind::String: return "String";
    }
    return "InvalidKind";
}

PropertyJson toJson(const PropertyInfo& info, const PropertyValue& value) {
    return {info.name, kindName(info.kind), value, info.enumInfo ? &info.enumInfo->enumerators : nullptr};
}

ObjectTypeJson toJson(const ObjectTypeInfo& type) {
    ObjectTypeJson json{type.name, {}};
    for (const ObjectFunction& function : type.functions)
        json.functions.push_back({function.name, function.result ? std::optional{function.result->name} : std::nullopt});
    return json;
}

/// @return value as JSON text, empty if glaze fails to write it.
template <class T>
std::string writeJson(const T& value) {
    return glz::write_json(value).value_or(std::string{});
}

/// "Something::ReflectedLamp" -> "ReflectedLamp"
std::string_view unqualifiedName(std::string_view name) {
    const std::size_t scope = name.rfind("::");
    return scope == std::string_view::npos ? name : name.substr(scope + 2);
}

std::string handleText(ObjectHandle handle) {
    return std::to_string(handle.slot) + ":" + std::to_string(handle.generation);
}

/// @return the reflected live Object handle names with its type, or nullopt after logging why not.
std::optional<std::pair<Object*, const ObjectTypeInfo*>> findReflected(const Scene& scene, ObjectHandle handle,
                                                                       std::string_view request) {
    Object* object = scene.getObject(handle);
    if (!object) {
        logWarning("Editor " + std::string(request) + " dropped: object " + handleText(handle) + " was removed");
        return std::nullopt;
    }
    const ObjectTypeInfo* type = TypeRegistry::instance().find(*object);
    if (!type) {
        logWarning("Editor " + std::string(request) + " dropped: object " + handleText(handle) + " is not reflected");
        return std::nullopt;
    }
    return std::pair{object, type};
}

} // namespace

void EditorChannel::addRequest(Request request) {
    std::lock_guard lock(mutex_);
    pending_.requests.push_back(std::move(request));
}

void EditorChannel::requestObjects(ObjectsRevision known) {
    std::lock_guard lock(mutex_);
    pending_.knownObjects = known;
}

void EditorChannel::requestProperties(ObjectHandle object) {
    std::lock_guard lock(mutex_);
    if (!std::ranges::contains(pending_.properties, object)) pending_.properties.push_back(object);
}

void EditorChannel::requestSetProperty(ObjectHandle object, std::string property, PropertyValue value) {
    addRequest(SetPropertyRequest{object, std::move(property), std::move(value)});
}

void EditorChannel::requestCall(ObjectHandle object, std::string function, EditorRequestId requestId) {
    addRequest(CallRequest{object, std::move(function), requestId});
}

void EditorChannel::requestRename(ObjectHandle object, std::string name) {
    addRequest(RenameRequest{object, std::move(name)});
}

void EditorChannel::requestSaveLevel(std::filesystem::path file) {
    addRequest(SaveLevelRequest{std::move(file)});
}

void EditorChannel::applyPending(Scene& scene, Level& level) {
    PendingRequests pending;
    {
        std::lock_guard lock(mutex_);
        std::swap(pending, pending_);
    }
    for (const Request& request : pending.requests) {
        if (const ObjectRequest* objectRequest = std::get_if<ObjectRequest>(&request))
            std::visit([&](const auto& typed) { apply(scene, typed); }, *objectRequest);
        else
            apply(level, std::get<SaveLevelRequest>(request));
    }
    if (pending.knownObjects && *pending.knownObjects != scene.getObjectsRevision()) sendObjects(scene);
    for (const ObjectHandle object : pending.properties) sendProperties(scene, object);
}

void EditorChannel::sendObjects(Scene& scene) {
    const TypeRegistry& registry = TypeRegistry::instance();
    std::vector<std::pair<const Object*, const ObjectTypeInfo*>> reflected;
    scene.forEachObject([&](const Object& object) {
        if (const ObjectTypeInfo* type = registry.find(object)) reflected.emplace_back(&object, type);
        else reportUnreflected(object);
    });

    for (const auto [object, type] : reflected)
        if (scene.getObjectName(object->getHandle()).empty())
            scene.setObjectName(object->getHandle(), unqualifiedName(type->name));

    ObjectListJson                     list{.revision = scene.getObjectsRevision()};
    std::vector<const ObjectTypeInfo*> listedTypes;
    list.objects.reserve(reflected.size());
    for (const auto [object, type] : reflected) {
        const ObjectHandle handle = object->getHandle();
        list.objects.push_back({handle.slot, handle.generation, scene.getObjectName(handle), type->name});
        if (std::ranges::contains(listedTypes, type)) continue;
        listedTypes.push_back(type);
        list.types.push_back(toJson(*type));
    }

    if (handlers_.onObjects) handlers_.onObjects(writeJson(list));
}

void EditorChannel::sendProperties(const Scene& scene, ObjectHandle handle) const {
    const auto found = findReflected(scene, handle, "property request");
    if (!found) return;
    const auto [object, type] = *found;

    ObjectPropertiesJson json{.slot = handle.slot, .generation = handle.generation};
    for (const ObjectProperty& property : type->properties)
        json.properties.push_back(toJson(property.info, property.get(*object)));
    if (handlers_.onProperties) handlers_.onProperties(writeJson(json));
}

void EditorChannel::reportUnreflected(const Object& object) {
    const std::type_info& type = typeid(object);
    if (reportedTypes_.insert(std::type_index(type)).second)
        logWarning(std::string("Editor does not list objects of type ") + type.name() + ": it has no CLASS()");
}

void EditorChannel::apply(Scene& scene, const SetPropertyRequest& request) const {
    const auto found = findReflected(scene, request.object, "set " + request.property);
    if (!found) return;
    const auto [object, type] = *found;
    const ObjectProperty* property = type->findProperty(request.property);
    if (!property)
        logWarning("Editor set dropped: " + std::string(type->name) + " has no property " + request.property);
    else if (!property->set(*object, request.value))
        logWarning("Editor set dropped: " + std::string(type->name) + "::" + request.property + " takes a valid " +
                   std::string(kindName(property->info.kind)));
}

void EditorChannel::apply(Scene& scene, const CallRequest& request) const {
    CallResultJson json{.function = request.function};

    const ObjectFunction* function = nullptr;
    Object*               object   = nullptr;
    if (const auto found = findReflected(scene, request.object, "call " + request.function)) {
        object = found->first;
        for (const ObjectFunction& candidate : found->second->functions)
            if (candidate.name == request.function) function = &candidate;
    }

    if (!function) {
        json.error = object ? "no such editor function" : "object was removed or is not reflected";
    } else if (const std::optional<ReflectedStruct> result = function->call(*object)) {
        json.type = result->type->name;
        json.fields.emplace();
        for (std::size_t i = 0; i < result->values.size(); ++i)
            json.fields->push_back(toJson(result->type->fields[i], result->values[i]));
    }

    if (handlers_.onCallResult) handlers_.onCallResult(request.requestId, writeJson(json));
}

void EditorChannel::apply(Scene& scene, const RenameRequest& request) const {
    if (!scene.getObject(request.object)) {
        logWarning("Editor rename dropped: object " + handleText(request.object) + " was removed");
        return;
    }
    scene.setObjectName(request.object, request.name);
}

void EditorChannel::apply(Level& level, const SaveLevelRequest& request) const {
    const bool saved = level.save(request.file);
    if (handlers_.onLevelSaved) handlers_.onLevelSaved(request.file, saved);
}

//Editor API for the presentation layer
ENGINE_API void editor_request_objects(EditorChannel* editor, ObjectsRevision known) {
    if (editor) editor->requestObjects(known);
}

ENGINE_API void editor_request_properties(EditorChannel* editor, ObjectHandle object) {
    if (editor) editor->requestProperties(object);
}

ENGINE_API void editor_set_bool(EditorChannel* editor, ObjectHandle object, const char* property, int value) {
    if (editor && property) editor->requestSetProperty(object, property, PropertyValue{value != 0});
}

ENGINE_API void editor_set_int(EditorChannel* editor, ObjectHandle object, const char* property, int32_t value) {
    if (editor && property) editor->requestSetProperty(object, property, PropertyValue{value});
}

ENGINE_API void editor_set_float(EditorChannel* editor, ObjectHandle object, const char* property, float value) {
    if (editor && property) editor->requestSetProperty(object, property, PropertyValue{value});
}

ENGINE_API void editor_set_enum(EditorChannel* editor, ObjectHandle object, const char* property, int64_t value) {
    if (editor && property) editor->requestSetProperty(object, property, PropertyValue{EnumValue{value}});
}

ENGINE_API void editor_set_vec3(EditorChannel* editor, ObjectHandle object, const char* property, float x, float y,
                                float z) {
    if (editor && property) editor->requestSetProperty(object, property, PropertyValue{glm::vec3{x, y, z}});
}

/// @note The quaternion is normalized before it is stored.
ENGINE_API void editor_set_quat(EditorChannel* editor, ObjectHandle object, const char* property, float x, float y,
                                float z, float w) {
    if (editor && property) editor->requestSetProperty(object, property, PropertyValue{glm::quat{w, x, y, z}});
}

ENGINE_API void editor_set_string(EditorChannel* editor, ObjectHandle object, const char* property,
                                  const char* value) {
    if (editor && property && value) editor->requestSetProperty(object, property, PropertyValue{std::string(value)});
}

ENGINE_API void editor_call(EditorChannel* editor, ObjectHandle object, const char* function,
                            EditorRequestId requestId) {
    if (editor && function) editor->requestCall(object, function, requestId);
}

ENGINE_API void editor_rename(EditorChannel* editor, ObjectHandle object, const char* name) {
    if (editor && name) editor->requestRename(object, name);
}

/// @param file full path of the level file, UTF-8
ENGINE_API void editor_save_level(EditorChannel* editor, const char* file) {
    if (editor && file) editor->requestSaveLevel(reinterpret_cast<const char8_t*>(file));
}
