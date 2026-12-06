module;
#include <typeindex>
#include <typeinfo>

module Reflection;

const TypeRegistry& TypeRegistry::instance() {
    static TypeRegistry registry;
    static const bool   filled = (registerReflectedTypes(registry), true);
    (void)filled;
    return registry;
}

const ObjectTypeInfo* TypeRegistry::find(const Object& object) const {
    const auto found = objectTypes_.find(std::type_index(typeid(object)));
    return found == objectTypes_.end() ? nullptr : &found->second;
}
