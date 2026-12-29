module;
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <glaze/json.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "GlmJson.h"

module Level;

import Logger;

namespace fs = std::filesystem;

struct LevelObjectJson {
    std::string_view                     type;
    std::string                          name;
    std::map<std::string, glz::raw_json> properties;
};

struct LevelJson {
    int32_t                      version = 0;
    std::vector<LevelObjectJson> objects;
};

/// Arrays stay on one line.
struct LevelFormat : glz::opts {
    bool new_lines_in_arrays = false;
};

namespace {

/// @return value as JSON, or nullopt for an enum value without an enumerator.
std::optional<std::string> writeValue(const PropertyInfo& info, const PropertyValue& value) {
    return std::visit([&]<class T>(const T& typed) -> std::optional<std::string> {
        if constexpr (std::is_same_v<T, EnumValue>) {
            for (const Enumerator& enumerator : info.enumInfo->enumerators)
                if (enumerator.value == typed.value) return glz::write_json(enumerator.name).value_or(std::string{});
            return std::nullopt;
        } else {
            return glz::write_json(typed).value_or(std::string{});
        }
    }, value);
}

template <class T>
std::optional<PropertyValue> readAs(const std::string& json) {
    T value{};
    if (glz::read_json(value, json)) return std::nullopt;
    return PropertyValue{std::move(value)};
}

/// @return the JSON value as the property's kind, or nullopt when it is of another kind.
std::optional<PropertyValue> readValue(const PropertyInfo& info, const std::string& json) {
    switch (info.kind) {
        case PropertyKind::Bool: return readAs<bool>(json);
        case PropertyKind::Int: return readAs<int32_t>(json);
        case PropertyKind::Float: return readAs<float>(json);
        case PropertyKind::Vec3: return readAs<glm::vec3>(json);
        case PropertyKind::Quat: return readAs<glm::quat>(json);
        case PropertyKind::String: return readAs<std::string>(json);
        case PropertyKind::Enum: {
            std::string name;
            if (glz::read_json(name, json)) return std::nullopt;
            for (const Enumerator& enumerator : info.enumInfo->enumerators)
                if (enumerator.name == name) return PropertyValue{EnumValue{enumerator.value}};
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::map<std::string, glz::raw_json> writeProperties(const ObjectTypeInfo& type, const Object& object) {
    std::map<std::string, glz::raw_json> properties;
    for (const ObjectProperty& property : type.properties) {
        if (std::optional<std::string> json = writeValue(property.info, property.get(object)))
            properties.emplace(property.info.name, std::move(*json));
        else
            logWarning("Level: " + std::string(type.name) + "::" + std::string(property.info.name) +
                       " is not saved: its value has no enumerator");
    }
    return properties;
}

/// Sets the properties the type has; logs a warning for each one that is unknown or has an invalid value.
void readProperties(const ObjectTypeInfo& type, const std::map<std::string, glz::raw_json>& properties,
                    Object& object) {
    for (const auto& [name, json] : properties) {
        const ObjectProperty* property = type.findProperty(name);
        if (!property) {
            logWarning("Level: " + std::string(type.name) + " has no property " + name);
            continue;
        }
        const std::optional<PropertyValue> value = readValue(property->info, json.str);
        if (!value || !property->set(object, *value))
            logWarning("Level: " + std::string(type.name) + "::" + name + " keeps its default: invalid value " +
                       json.str);
    }
}

/// @return the content of file, or nullopt when it cannot be read.
std::optional<std::string> readFile(const fs::path& file) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) return std::nullopt;
    std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (stream.bad()) return std::nullopt;
    return text;
}

/// Writes a temporary file next to file, then renames it to file.
bool replaceFile(const fs::path& file, std::string_view text) {
    std::error_code error;
    fs::create_directories(file.parent_path(), error);

    fs::path temporary = file;
    temporary += ".tmp";
    {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
        stream.close();
        if (!stream) {
            logError("Level: cannot write " + temporary.string());
            return false;
        }
    }
    fs::rename(temporary, file, error);
    if (error) logError("Level: cannot replace " + file.string() + ": " + error.message());
    return !error;
}

} // namespace

void Level::addObject(ObjectHandle object) {
    if (!std::ranges::contains(objects_, object)) objects_.push_back(object);
}

bool Level::save(const fs::path& file) {
    std::erase_if(objects_, [this](ObjectHandle handle) { return !scene_.getObject(handle); });

    LevelJson level{.version = FORMAT_VERSION};
    level.objects.reserve(objects_.size());
    for (const ObjectHandle handle : objects_) {
        const Object&         object = *scene_.getObject(handle);
        const ObjectTypeInfo* type   = TypeRegistry::instance().find(object);
        if (!type) {
            logWarning("Level: an Object without CLASS() is not saved");
            continue;
        }
        level.objects.push_back({type->name, std::string(scene_.getObjectName(handle)), writeProperties(*type, object)});
    }

    const auto json = glz::write_json(level);
    if (!json) {
        logError("Level: cannot write " + file.string() + " as JSON");
        return false;
    }
    if (!replaceFile(file, glz::prettify_json<LevelFormat{}>(*json))) return false;
    logMessage("Level: saved " + std::to_string(level.objects.size()) + " objects to " + file.string());
    return true;
}

bool Level::load(const fs::path& file) {
    const std::optional<std::string> text = readFile(file);
    if (!text) {
        logError("Level: cannot read " + file.string());
        return false;
    }
    LevelJson level;
    if (const auto error = glz::read_json(level, *text)) {
        logError("Level: " + file.string() + " is invalid: " + glz::format_error(error, *text));
        return false;
    }
    if (level.version != FORMAT_VERSION) {
        logError("Level: " + file.string() + " has version " + std::to_string(level.version) + ", expected " +
                 std::to_string(FORMAT_VERSION));
        return false;
    }

    struct CreatedObject {
        const ObjectTypeInfo*   type;
        std::unique_ptr<Object> object;
    };
    std::vector<CreatedObject> created;
    created.reserve(level.objects.size());
    for (const LevelObjectJson& json : level.objects) {
        const ObjectTypeInfo*   type   = TypeRegistry::instance().find(json.type);
        std::unique_ptr<Object> object = type && type->create ? type->create(loader_) : nullptr;
        if (!object) {
            logError("Level: " + file.string() + " is not loaded: cannot create an object of type " +
                     std::string(json.type));
            return false;
        }
        readProperties(*type, json.properties, *object);
        created.push_back({type, std::move(object)});
    }

    for (std::size_t i = 0; i < created.size(); ++i) {
        const ObjectHandle handle = created[i].type->addToScene(scene_, std::move(created[i].object)).getHandle();
        if (!level.objects[i].name.empty()) scene_.setObjectName(handle, level.objects[i].name);
        objects_.push_back(handle);
    }
    logMessage("Level: loaded " + std::to_string(objects_.size()) + " objects from " + file.string());
    return true;
}
