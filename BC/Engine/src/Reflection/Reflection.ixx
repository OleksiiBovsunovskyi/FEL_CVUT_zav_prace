module;
#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

export module Reflection;
export import VkScene;
import ModelLoader;

/// Enumerator value of an enum property.
export struct EnumValue {
    int64_t value = 0;
    friend constexpr bool operator==(EnumValue, EnumValue) = default;
};

/// Value of a property.
export using PropertyValue = std::variant<bool, int32_t, float, EnumValue, glm::vec3, glm::quat, std::string>;

/// C++ types a property can have.
export template <class T>
concept PropertyType =  std::same_as<T, bool> ||
                        std::same_as<T, int32_t> ||
                        std::same_as<T, float> ||
                        std::same_as<T, glm::vec3> ||
                        std::same_as<T, glm::quat> ||
                        std::same_as<T, std::string> ||
                        std::is_enum_v<T>;

export enum class PropertyKind : uint8_t { Bool, Int, Float, Enum, Vec3, Quat, String };

export struct Enumerator {
    std::string_view name;
    int64_t value = 0;
};

export struct EnumInfo {
    std::string_view name;
    std::vector<Enumerator> enumerators;
};

/// Name and type of a property.
export struct PropertyInfo {
    std::string_view name;
    PropertyKind kind = PropertyKind::Bool;
    /// Set for PropertyKind::Enum only.
    std::optional<EnumInfo> enumInfo;
};

/// Reflected value struct, returned by editor functions.
export struct StructInfo {
    std::string_view name;
    std::vector<PropertyInfo> fields;
};

/// Value of a reflected value struct.
export struct ReflectedStruct {
    const StructInfo* type = nullptr;
    /// Parallel to type->fields.
    std::vector<PropertyValue> values;
};

/// Property of a reflected Object child, read and written through the Object.
export struct ObjectProperty {
    PropertyInfo info;
    /// Getter for the property
    PropertyValue (*get)(const Object& object) = nullptr;
    /**
     * Sets the property, then calls its change callback.
     * @return false when fromPropertyValue() rejects value; the property is unchanged then
     */
    bool (*set)(Object& object, const PropertyValue& value) = nullptr;
};

/// Editor function of a reflected Object child.
export struct ObjectFunction {
    std::string_view name;
    /// Null for a function returning void.
    const StructInfo* result = nullptr;
    /// Calls the function; returns the field values of its result, empty for void.
    std::vector<PropertyValue> (*invoke)(Object& object) = nullptr;

    /**
     * Calls the function on object.
     * @param object object of the type this function is registered on
     * @return the returned struct, or nullopt for a function returning void
     */
    [[nodiscard]] std::optional<ReflectedStruct> call(Object& object) const {
        std::vector<PropertyValue> values = invoke(object);
        if (!result) return std::nullopt;
        return ReflectedStruct{result, std::move(values)};
    }
};

/// Properties and editor functions of a reflected Object child.
export struct ObjectTypeInfo {
    std::string_view name;
    std::vector<ObjectProperty> properties;
    std::vector<ObjectFunction> functions;
    /// Null for a type with neither a constructor taking a ModelLoader& nor a default constructor.
    std::unique_ptr<Object> (*create)(ModelLoader& loader) = nullptr;
    /// Calls Scene::addObject() with an Object of this type.
    Object& (*addToScene)(Scene& scene, std::unique_ptr<Object> object) = nullptr;

    /// @return the property, or null when the type has none of that name
    [[nodiscard]] const ObjectProperty* findProperty(std::string_view propertyName) const {
        const auto found = std::ranges::find(properties, propertyName,
                                             [](const ObjectProperty& property) { return property.info.name; });
        return found == properties.end() ? nullptr : &*found;
    }
};

/**
 * Every reflected type of the binary, keyed by C++ type.
 * Filled by registerReflectedTypes() on the first TypeRegistry::instance() call.
 */
export class TypeRegistry {
public:
    TypeRegistry(const TypeRegistry&)            = delete;
    TypeRegistry& operator=(const TypeRegistry&) = delete;

    [[nodiscard]] static const TypeRegistry& instance();

    /**
     * @param info fields of T
     * @return the stored info; stays valid for the registry's lifetime
     */
    template <class T>
    const StructInfo& addStruct(StructInfo info) {
        return structs_.try_emplace(std::type_index(typeid(T)), std::move(info)).first->second;
    }

    /// @param info properties and editor functions of T
    template <std::derived_from<Object> T>
    void addObjectType(ObjectTypeInfo info) {
        if constexpr (std::constructible_from<T, ModelLoader&>)
            info.create = [](ModelLoader& loader) -> std::unique_ptr<Object> { return std::make_unique<T>(loader); };
        else if constexpr (std::default_initializable<T>)
            info.create = [](ModelLoader&) -> std::unique_ptr<Object> { return std::make_unique<T>(); };
        info.addToScene = [](Scene& scene, std::unique_ptr<Object> object) -> Object& {
            return scene.addObject(std::unique_ptr<T>(static_cast<T*>(object.release())));
        };
        objectTypes_.try_emplace(std::type_index(typeid(T)), std::move(info));
    }

    /// @return info of the dynamic type of object, or null when that type is not reflected.
    [[nodiscard]] const ObjectTypeInfo* find(const Object& object) const;

    /// @return info of the type with that name, or null when no reflected type has it.
    [[nodiscard]] const ObjectTypeInfo* find(std::string_view typeName) const;

private:
    TypeRegistry() = default;

    std::unordered_map<std::type_index, StructInfo>     structs_;
    std::unordered_map<std::type_index, ObjectTypeInfo> objectTypes_;
};

/**
 * Registers every reflected type of the binary; defined in the code Tools/UpdateReflection.py generates.
 * @param registry registry to fill
 */
export extern "C++" void registerReflectedTypes(TypeRegistry& registry);

template <PropertyType T>
consteval PropertyKind propertyKindOf() {
    if constexpr (std::same_as<T, bool>) return PropertyKind::Bool;
    else if constexpr (std::same_as<T, int32_t>) return PropertyKind::Int;
    else if constexpr (std::same_as<T, float>) return PropertyKind::Float;
    else if constexpr (std::same_as<T, glm::vec3>) return PropertyKind::Vec3;
    else if constexpr (std::same_as<T, glm::quat>) return PropertyKind::Quat;
    else if constexpr (std::same_as<T, std::string>) return PropertyKind::String;
    else return PropertyKind::Enum;
}

export template <PropertyType T>
PropertyValue toPropertyValue(T value) {
    if constexpr (std::is_enum_v<T>) return EnumValue{static_cast<int64_t>(value)};
    else return value;
}

/**
 * Quaternions are returned with unit length.
 * @return the value as T, or nullopt when value holds a different kind or a quaternion of zero or non-finite length
 */
export template <PropertyType T>
std::optional<T> fromPropertyValue(const PropertyValue& value) {
    if constexpr (std::is_enum_v<T>) {
        if (const auto* enumerator = std::get_if<EnumValue>(&value))
            return static_cast<T>(enumerator->value);
    } else if constexpr (std::same_as<T, glm::quat>) {
        if (const auto* rotation = std::get_if<glm::quat>(&value)) {
            const float length = glm::length(*rotation);
            if (length > 0.0f && std::isfinite(length)) return *rotation / length;
        }
    } else {
        if (const auto* typed = std::get_if<T>(&value)) return *typed;
    }
    return std::nullopt;
}

template <class>
struct DataMemberTraits;
template <class C, class M>
struct DataMemberTraits<M C::*> {
    using Class = C;
    using Type  = M;
};

template <class>
struct MemberFunctionTraits;
template <class C, class R>
struct MemberFunctionTraits<R (C::*)()> {
    using Result = R;
};
template <class C, class R>
struct MemberFunctionTraits<R (C::*)() const> : MemberFunctionTraits<R (C::*)()> {};
template <class C, class R>
struct MemberFunctionTraits<R (C::*)() noexcept> : MemberFunctionTraits<R (C::*)()> {};
template <class C, class R>
struct MemberFunctionTraits<R (C::*)() const noexcept> : MemberFunctionTraits<R (C::*)()> {};

/**
 * Data member reached through a chain of data member pointers, outermost first.
 * MemberPath<&Lamp::offset, &Vec3::x> names lamp.offset.x.
 * Class is the type holding the first member; Type is the type of the last.
 */
export template <auto... Members>
struct MemberPath;

template <auto Member>
struct MemberPath<Member> {
    static_assert(std::is_member_object_pointer_v<decltype(Member)>, "a member path names data members");
    using Class = typename DataMemberTraits<decltype(Member)>::Class;
    using Type  = typename DataMemberTraits<decltype(Member)>::Type;

    /// @return the member of value; const for a const value
    template <class Value>
    static constexpr auto& of(Value& value) {
        return value.*Member;
    }
};

template <auto Member, auto Next, auto... Rest>
struct MemberPath<Member, Next, Rest...> {
    using Class = typename MemberPath<Member>::Class;
    using Type  = typename MemberPath<Next, Rest...>::Type;
    static_assert(std::derived_from<typename MemberPath<Member>::Type, typename MemberPath<Next, Rest...>::Class>,
                  "each member of a path is a member of the type of the member before it");

    /// @return the last member of the path from value; const for a const value
    template <class Value>
    static constexpr auto& of(Value& value) {
        return MemberPath<Next, Rest...>::of(MemberPath<Member>::of(value));
    }
};

/**
 * @param name property name
 * @param enumInfo enumerators, for an enum Path::Type only
 */
export template <class Path>
PropertyInfo propertyInfo(std::string_view name, std::optional<EnumInfo> enumInfo = std::nullopt) {
    using Type = typename Path::Type;
    static_assert(PropertyType<Type>, "property types are bool, int, float, glm::vec3, glm::quat, std::string and enums");
    return {name, propertyKindOf<Type>(), std::move(enumInfo)};
}

/**
 * Property read and written on an ObjectType through the member Path names.
 * OnChanged is the member function called after a write, or nullptr.
 * @param name property name
 * @param enumInfo enumerators, for an enum Path::Type only
 */
export template <std::derived_from<Object> ObjectType, class Path, auto OnChanged = nullptr>
ObjectProperty objectProperty(std::string_view name, std::optional<EnumInfo> enumInfo = std::nullopt) {
    using Type = typename Path::Type;
    static_assert(std::derived_from<ObjectType, typename Path::Class>, "object properties are members of the object type");
    return {
        propertyInfo<Path>(name, std::move(enumInfo)),
        [](const Object& object) { return toPropertyValue(Path::of(static_cast<const ObjectType&>(object))); },
        [](Object& object, const PropertyValue& value) {
            const std::optional<Type> typed = fromPropertyValue<Type>(value);
            if (!typed) return false;
            auto& owner     = static_cast<ObjectType&>(object);
            Path::of(owner) = *typed;
            if constexpr (!std::is_null_pointer_v<decltype(OnChanged)>) {
                static_assert(std::is_invocable_v<decltype(OnChanged), ObjectType&>,
                              "a change callback is a member function without parameters");
                (owner.*OnChanged)();
            }
            return true;
        },
    };
}

/// @return the values of the members Paths name in value, in the order given.
export template <class Struct, class... Paths>
std::vector<PropertyValue> fieldValues(const Struct& value) {
    return {toPropertyValue(Paths::of(value))...};
}

/// Editor function of ObjectType returning void.
export template <std::derived_from<Object> ObjectType, auto Function>
    requires std::is_void_v<typename MemberFunctionTraits<decltype(Function)>::Result>
ObjectFunction objectFunction(std::string_view name) {
    return {name, nullptr, [](Object& object) {
                (static_cast<ObjectType&>(object).*Function)();
                return std::vector<PropertyValue>{};
            }};
}

/**
 * Editor function of ObjectType returning a reflected value struct.
 * Fields converts the returned struct to its field values.
 * @param name function name
 * @param result info of the returned struct
 */
export template <std::derived_from<Object> ObjectType, auto Function, auto Fields>
ObjectFunction objectFunction(std::string_view name, const StructInfo& result) {
    return {name, &result,
            [](Object& object) { return Fields((static_cast<ObjectType&>(object).*Function)()); }};
}
