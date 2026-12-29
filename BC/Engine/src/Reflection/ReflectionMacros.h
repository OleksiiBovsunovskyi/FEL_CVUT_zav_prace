/* Reflection markers read by ReflectionTool; included in the global module fragment. */
#pragma once

/**
 * Gives generated reflection code access to private properties and callbacks.
 * For example: friend ReflectionAccess;
 */
struct ReflectionAccess;

/**
 * Marks a class or struct as reflected; placed after the class key.
 * An Object child exposes its properties and editor functions on objects in a Scene.
 * For example: export class CLASS() RendererController : public Object { ... };
 */
#define CLASS(...) [[clang::annotate("reflect_class")]]

/**
 * Marks a data member of a CLASS() type as a property, named after the member without its trailing underscore.
 * Supported types are bool, int, float, glm::vec3, glm::quat, std::string, enums and CLASS() value structs.
 * The optional argument names a member function without parameters, called after the editor changes the property.
 * For example: PROPERTY() bool vsync = true;
 * For example: PROPERTY(onRadiusChanged) float radius = 5.0f;
 */
#define PROPERTY(...) [[clang::annotate("reflect_property" __VA_OPT__(":" #__VA_ARGS__))]]

/**
 * Marks a public member function of a CLASS() Object child as callable from the editor.
 * Takes no parameters; returns void or a CLASS() value struct.
 * For example: EDITOR_FUNCTION() RendererStats getStats() const;
 */
#define EDITOR_FUNCTION(...) [[clang::annotate("reflect_function")]]
