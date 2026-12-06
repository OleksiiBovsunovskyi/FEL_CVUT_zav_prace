# Reflection: generates registerReflectedTypes() from CLASS()/PROPERTY()/EDITOR_FUNCTION() markers;
# see Tools/UpdateReflection.py.

# The generator reads every module interface's command line from compile_commands.json.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "" FORCE)

cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH _REFLECTION_COMPILER_DIR)
find_program(CLANG_QUERY clang-query HINTS "${_REFLECTION_COMPILER_DIR}" REQUIRED)

get_filename_component(REFLECTION_TOOLS_DIR "${CMAKE_CURRENT_LIST_DIR}/../Tools" ABSOLUTE)
set(REFLECTION_TOOLS_DIR "${REFLECTION_TOOLS_DIR}" CACHE INTERNAL "")

# Module target names of a link list: $<LINK_LIBRARY:WHOLE_ARCHIVE,Tests> -> Tests
function(_reflection_module_targets OUT)
  list(TRANSFORM ARGN REPLACE "^\\$<LINK_LIBRARY:[^,]+,(.+)>$" "\\1")
  set(${OUT} ${ARGN} PARENT_SCOPE)
endfunction()

# engine_reflection_sources(ROOTS <dir>... MODULES <target>...)
# Adds the module interfaces under ROOTS to every registration engine_generate_reflection generates.
# MODULES are the targets that build their BMIs; clang-query reads those BMIs.
function(engine_reflection_sources)
  cmake_parse_arguments(PARSE_ARGV 0 ARG "" "" "ROOTS;MODULES")
  _reflection_module_targets(TARGETS ${ARG_MODULES})
  set_property(GLOBAL APPEND PROPERTY ENGINE_REFLECTION_ROOTS ${ARG_ROOTS})
  set_property(GLOBAL APPEND PROPERTY ENGINE_REFLECTION_MODULES ${TARGETS})
endfunction()

# engine_generate_reflection(<target> [ROOTS <dir>...] [MODULES <target>...])
# Adds registerReflectedTypes(), generated from the CLASS() types of the engine and the given roots, to <target>.
function(engine_generate_reflection TARGET)
  cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "ROOTS;MODULES")
  get_property(ROOTS GLOBAL PROPERTY ENGINE_REFLECTION_ROOTS)
  get_property(MODULES GLOBAL PROPERTY ENGINE_REFLECTION_MODULES)
  _reflection_module_targets(TARGETS ${ARG_MODULES})
  list(APPEND ROOTS ${ARG_ROOTS})
  list(APPEND MODULES ${TARGETS})

  set(ROOT_ARGS "")
  set(INTERFACES "")
  foreach (ROOT IN LISTS ROOTS)
    list(APPEND ROOT_ARGS --source-root "${ROOT}")
    file(GLOB_RECURSE _ROOT_INTERFACES CONFIGURE_DEPENDS "${ROOT}/*.ixx" "${ROOT}/*.cppm")
    list(APPEND INTERFACES ${_ROOT_INTERFACES})
  endforeach ()

  file(GLOB _GENERATOR_SOURCES CONFIGURE_DEPENDS "${REFLECTION_TOOLS_DIR}/ReflectionGenerator/*.py")
  set(WORK_DIR "${CMAKE_CURRENT_BINARY_DIR}/reflection")
  set(OUTPUT "${WORK_DIR}/ReflectionRegistration.cpp")
  set(STAMP "${WORK_DIR}/generate.stamp")

  add_custom_command(
          OUTPUT "${STAMP}"
          BYPRODUCTS "${OUTPUT}"
          COMMAND "${MODULE_PYTHON}" "${REFLECTION_TOOLS_DIR}/UpdateReflection.py"
                  --compile-db "${CMAKE_BINARY_DIR}/compile_commands.json"
                  ${ROOT_ARGS}
                  --output "${OUTPUT}"
                  --stamp "${STAMP}"
                  --clang-query "${CLANG_QUERY}"
          DEPENDS ${MODULES} ${INTERFACES} ${_GENERATOR_SOURCES} "${REFLECTION_TOOLS_DIR}/UpdateReflection.py"
                  "${CMAKE_BINARY_DIR}/compile_commands.json"
          COMMENT "Generating reflection registration of ${TARGET}"
          VERBATIM
  )
  target_sources(${TARGET} PRIVATE "${OUTPUT}" "${STAMP}")
  # module_flags: the registration imports module BMIs, so it compiles with their BMI flags.
  target_link_libraries(${TARGET} PRIVATE Reflection module_flags)
endfunction()
