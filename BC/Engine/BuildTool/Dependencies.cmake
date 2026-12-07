#Load all the dependencies
# libc++'s std.cppm, installed under <toolchain>/share/libc++/v1 next to the compiler's bin/.
cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH _CXX_BIN_DIR)
cmake_path(GET _CXX_BIN_DIR PARENT_PATH _CXX_TOOLCHAIN_DIR)
set(LIBCXX_MODULES_DIR "${_CXX_TOOLCHAIN_DIR}/share/libc++/v1")
if (NOT EXISTS "${LIBCXX_MODULES_DIR}/std.cppm")
  message(FATAL_ERROR "No libc++ std.cppm under ${LIBCXX_MODULES_DIR}; configure with -DCMAKE_TOOLCHAIN_FILE=Toolchain/toolchain.cmake.")
endif ()

#vulkan
find_package(Vulkan REQUIRED)

include(FetchContent)

#vk-bootstrap, tag must match vk version
FetchContent_Declare(vk-bootstrap
        GIT_REPOSITORY https://github.com/charles-lunarg/vk-bootstrap.git
        GIT_TAG        v1.4.350
        GIT_SHALLOW    TRUE
)

#VMA
FetchContent_Declare(vma
        GIT_REPOSITORY https://github.com/YaaZ/VulkanMemoryAllocator-Hpp.git
        GIT_TAG        v3.4.0+2
        GIT_SHALLOW    TRUE
        GIT_SUBMODULES_RECURSE TRUE
)

# fastgltf: glTF 2.0 / GLB scene importer, included by assets through fastgltf::fastgltf.
# fastgltf.ixx includes the STL inside its module purview, which clang rejects against the MSVC STL.
set(FASTGLTF_COMPILE_AS_CPP20 ON CACHE BOOL "" FORCE)
set(FASTGLTF_ENABLE_CPP_MODULES OFF CACHE BOOL "" FORCE)
set(FASTGLTF_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(FASTGLTF_ENABLE_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FASTGLTF_ENABLE_DOCS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(fastgltf
        GIT_REPOSITORY https://github.com/spnda/fastgltf.git
        GIT_TAG        v0.9.0
        GIT_SHALLOW    TRUE
)

# GLM. (for GL target)
FetchContent_Declare(glm
        GIT_REPOSITORY https://github.com/g-truc/glm.git
        GIT_TAG        1.0.3
        GIT_SHALLOW    TRUE
)

# stb
FetchContent_Declare(stb
        GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG        2c980bb59875b0d32144a71867fbdebb2f77cd20
)

# bc7enc (BC7 encoder)
FetchContent_Declare(bc7enc
        GIT_REPOSITORY https://github.com/richgel999/bc7enc.git
        GIT_TAG        f66c2e489b07138f2673a2fb3d27c1aa1d565c48
        SOURCE_SUBDIR  encoder-only
)

#Meshoptimizer
set(MESHOPT_BUILD_DEMO OFF CACHE BOOL "" FORCE)
set(MESHOPT_BUILD_GLTFPACK OFF CACHE BOOL "" FORCE)
set(MESHOPT_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(meshoptimizer
        GIT_REPOSITORY https://github.com/zeux/meshoptimizer.git
        GIT_TAG        v1.1
        GIT_SHALLOW    TRUE
)

# glaze: JSON writer for the editor's replies, header-only.
FetchContent_Declare(glaze
        GIT_REPOSITORY https://github.com/stephenberry/glaze.git
        GIT_TAG        v9.1.0
        GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(vk-bootstrap vma fastgltf meshoptimizer stb bc7enc glaze)

# glm 1.0.1 asks for CMake 3.6; CMake 4 deprecates anything below 3.10.
set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
FetchContent_MakeAvailable(glm)
unset(CMAKE_POLICY_VERSION_MINIMUM)
