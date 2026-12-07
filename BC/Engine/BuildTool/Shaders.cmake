# slang::slang (library and headers) and slang::slangc, from the slang release under .tools/slang.
find_package(slang CONFIG QUIET GLOBAL)
if(NOT slang_FOUND)
  message(FATAL_ERROR
          "No slang package found. Configure with -DCMAKE_TOOLCHAIN_FILE=Toolchain/toolchain.cmake "
          "after running Toolchain/install_build_tools.cmd.")
endif()
message(STATUS "Slang: ${slang_DIR}")

get_filename_component(SHADER_TOOLS_DIR "${CMAKE_CURRENT_LIST_DIR}/../Tools" ABSOLUTE)
set(SHADER_TOOLS_DIR "${SHADER_TOOLS_DIR}" CACHE INTERNAL "")

function(engine_shader_root ROOT MODULES)
  add_modules(PRIVATE_MODULES "${ROOT}/Private")
  add_modules(SHARED_MODULES "${ROOT}/Shared")
  set_property(GLOBAL APPEND PROPERTY ENGINE_SHADER_ROOTS "${ROOT}")
  set(${MODULES} ${PRIVATE_MODULES} ${SHARED_MODULES} PARENT_SCOPE)
endfunction()

function(engine_build_shaders TARGET)
  get_property(ROOTS GLOBAL PROPERTY ENGINE_SHADER_ROOTS)
  set(ROOT_ARGS "")
  foreach(ROOT IN LISTS ROOTS)
    list(APPEND ROOT_ARGS --root "${ROOT}")
  endforeach()
  add_custom_target(${TARGET}-shaders
          COMMAND "${MODULE_PYTHON}" "${SHADER_TOOLS_DIR}/UpdateShaders.py"
                  ${ROOT_ARGS}
                  --runtime-dir "$<TARGET_FILE_DIR:${TARGET}>"
                  --slangc "$<TARGET_FILE:slang::slangc>"
          COMMENT "Building shaders of ${TARGET}"
          VERBATIM
  )
  add_dependencies(${TARGET} ${TARGET}-shaders)
endfunction()

engine_shader_root("${VK_SHADER_ROOT}" ENGINE_SHADER_TYPE_MODULES)
