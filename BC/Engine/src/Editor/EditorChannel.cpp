module;
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <glaze/json.hpp>

module Editor;

import Logger;

#define ENGINE_API extern "C" __declspec(dllexport)

/// Written as its number.
template <>
struct glz::meta<EnumValue> {
    static constexpr auto value = &EnumValue::value;
};

// JSON documents sent to EditorChannel::Handlers; glaze writes each field under its own name and skips empty optionals.
// glaze reflects only types with linkage.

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

struct ObjectJson {
    ObjectSlotIndex           slot = 0;
    uint32_t                  generation = 0;
    std::string_view          name;
    std::string_view          type;
    std::vector<PropertyJson> properties;
    std::vector<FunctionJson> functions;
};

struct SnapshotJson {
    std::vector<ObjectJson> objects;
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
    }
    return "InvalidKind";
}

PropertyJson toJson(const PropertyInfo& info, const PropertyValue& value) {
    return {info.name, kindName(info.kind), value, info.enumInfo ? &info.enumInfo->enumerators : nullptr};
}

ObjectJson toJson(const Scene& scene, const Object& object, const ObjectTypeInfo& type) {
    const ObjectHandle handle = object.getHandle();
    ObjectJson         json{handle.slot, handle.generation, scene.getObjectName(handle), type.name, {}, {}};
    for (const ObjectProperty& property : type.properties)
        json.properties.push_back(toJson(property.info, property.get(object)));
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
    pending_.push_back(std::move(request));
}

void EditorChannel::requestSnapshot() {
    addRequest(SnapshotRequest{});
}

void EditorChannel::requestSetProperty(ObjectHandle object, std::string property, PropertyValue value) {
    addRequest(SetPropertyRequest{object, std::move(property), value});
}

void EditorChannel::requestCall(ObjectHandle object, std::string function, EditorRequestId requestId) {
    addRequest(CallRequest{object, std::move(function), requestId});
}

void EditorChannel::requestRename(ObjectHandle object, std::string name) {
    addRequest(RenameRequest{object, std::move(name)});
}

void EditorChannel::applyPending(Scene& scene) {
    std::vector<Request> requests;
    {
        std::lock_guard lock(mutex_);
        requests.swap(pending_);
    }
    for (const Request& request : requests)
        std::visit([&](const auto& typed) { apply(scene, typed); }, request);
}

void EditorChannel::apply(Scene& scene, const SnapshotRequest&) const {
    const TypeRegistry& registry = TypeRegistry::instance();
    std::vector<std::pair<const Object*, const ObjectTypeInfo*>> reflected;
    scene.forEachObject([&](const Object& object) {
        if (const ObjectTypeInfo* type = registry.find(object)) reflected.emplace_back(&object, type);
    });

    for (const auto [object, type] : reflected)
        if (scene.getObjectName(object->getHandle()).empty())
            scene.setObjectName(object->getHandle(), unqualifiedName(type->name));

    SnapshotJson snapshot;
    for (const auto [object, type] : reflected) snapshot.objects.push_back(toJson(scene, *object, *type));

    if (handlers_.onSnapshot) handlers_.onSnapshot(writeJson(snapshot));
}

void EditorChannel::apply(Scene& scene, const SetPropertyRequest& request) const {
    const auto found = findReflected(scene, request.object, "set " + request.property);
    if (!found) return;
    const auto [object, type] = *found;
    for (const ObjectProperty& property : type->properties) {
        if (property.info.name != request.property) continue;
        if (!property.set(*object, request.value))
            logWarning("Editor set dropped: " + std::string(type->name) + "::" + request.property + " is " +
                       std::string(kindName(property.info.kind)));
        return;
    }
    logWarning("Editor set dropped: " + std::string(type->name) + " has no property " + request.property);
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

//Editor API for the presentation layer
ENGINE_API void editor_request_snapshot(EditorChannel* editor) {
    if (editor) editor->requestSnapshot();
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

ENGINE_API void editor_call(EditorChannel* editor, ObjectHandle object, const char* function,
                            EditorRequestId requestId) {
    if (editor && function) editor->requestCall(object, function, requestId);
}

ENGINE_API void editor_rename(EditorChannel* editor, ObjectHandle object, const char* name) {
    if (editor && name) editor->requestRename(object, name);
}
