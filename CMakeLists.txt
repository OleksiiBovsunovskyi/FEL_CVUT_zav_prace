cmake_minimum_required(VERSION 3.28)

# Container for both VK and GL renderers
project(pgr)

# libc++, libunwind and winpthreads are linked into every executable; no toolchain DLLs at run time.
if (MINGW)
  add_link_options(-static)
endif ()

#Thirdparty
include(FetchContent)

# ImGui 
FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        v1.91.5
        GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(imgui)

#VK
find_package(Vulkan QUIET)
if (Vulkan_FOUND)
  add_subdirectory(BC/Engine)
  add_subdirectory(BC/App)
else ()
  message(STATUS "Vulkan headers not found - skipping the engine and app targets. "
                 "Run Toolchain/install_build_tools.cmd and configure with -DCMAKE_TOOLCHAIN_FILE=Toolchain/toolchain.cmake to enable them.")
endif ()
