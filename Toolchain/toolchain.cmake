# CMake toolchain file: compilers, Ninja, slang, Vulkan and Python from <repo>/.tools, as fetched by install_build_tools.cmd.
cmake_path(SET _PGR_TOOLS_DIR NORMALIZE "${CMAKE_CURRENT_LIST_DIR}/../.tools")
set(_PGR_CLANG64 "${_PGR_TOOLS_DIR}/msys2/clang64")
set(_PGR_PYTHON "${_PGR_TOOLS_DIR}/venv/Scripts/python.exe")

if (NOT EXISTS "${_PGR_CLANG64}/bin/clang++.exe" OR NOT EXISTS "${_PGR_PYTHON}")
  message(FATAL_ERROR "No build tools under ${_PGR_TOOLS_DIR}; run Toolchain/install_build_tools.cmd.")
endif ()

set(CMAKE_C_COMPILER "${_PGR_CLANG64}/bin/clang.exe")
set(CMAKE_CXX_COMPILER "${_PGR_CLANG64}/bin/clang++.exe")
set(CMAKE_MAKE_PROGRAM "${_PGR_CLANG64}/bin/ninja.exe" CACHE FILEPATH "" FORCE)
set(Python3_EXECUTABLE "${_PGR_PYTHON}" CACHE FILEPATH "")

# Searched before HINTS and PATH, so an installed Vulkan SDK or MSYS2 is not picked up.
list(PREPEND CMAKE_PREFIX_PATH "${_PGR_TOOLS_DIR}/slang" "${_PGR_CLANG64}")
