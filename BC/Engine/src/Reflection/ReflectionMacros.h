/* Reflection markers read by ReflectionTool; included in the global module fragment. */
#pragma once

/**
 * Marks a class or struct as reflected; placed after the class key.
 * An Object child exposes its properties and editor functions on objects in a Scene.
 * For example: export class CLASS() RendererController : public Object { ... };
 */
#define CLASS(...) [[clang::annotate("reflect_class")]]

/**
 * Marks a public data member of a CLASS() type as a property.
 * Supported types are bool, int, float and enums.
 * For example: PROPERTY() bool vsync = true;
 */
#define PROPERTY(...) [[clang::annotate("reflect_property")]]

/**
 * Marks a public member function of a CLASS() Object child as callable from the editor.
 * Takes no parameters; returns void or a CLASS() value struct.
 * For example: EDITOR_FUNCTION() RendererStats getStats() const;
 */
#define EDITOR_FUNCTION(...) [[clang::annotate("reflect_function")]]
