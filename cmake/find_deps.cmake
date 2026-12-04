include(FetchContent)

FetchContent_Declare(
    IAGHI
    GIT_REPOSITORY https://github.com/IASoft-PVT-LTD/IAGHI.git
    GIT_TAG        961708e8a9efdec5d653f0418dac5055e11a8d52
    OVERRIDE_FIND_PACKAGE
)
# Canvas2D compiles its GLSL shaders with IAGHI's utils on desktop. WebGPU uses WGSL and needs neither.
if(EMSCRIPTEN)
    set(IAGHI_BUILD_UTILS OFF CACHE BOOL "" FORCE)
    set(IAGHI_BUILD_UTILS_GLSL OFF CACHE BOOL "" FORCE)
else()
    set(IAGHI_BUILD_UTILS ON CACHE BOOL "" FORCE)
    set(IAGHI_BUILD_UTILS_GLSL ON CACHE BOOL "" FORCE)
endif()
set(IAGHI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(IAGHI)

set(IAVis_BUILD_CORE ON CACHE BOOL "" FORCE)
set(IAVis_BUILD_3D OFF CACHE BOOL "" FORCE)
set(IAVis_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(IAVis_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(IAVis_BUILD_CANVAS2D ON CACHE BOOL "" FORCE)

if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../../IAVis/CMakeLists.txt")
    message(STATUS "logicblocks: Using local IAVis checkout at ${CMAKE_CURRENT_LIST_DIR}/../../IAVis")
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../IAVis" "${CMAKE_BINARY_DIR}/_deps/iavis-build")
else()
    FetchContent_Declare(
        IAVis
        GIT_REPOSITORY https://github.com/auxid-org/IAVis.git
        GIT_TAG        0c0e3acb5604bf1eb0dd60a740717a5b4cd9e915
        OVERRIDE_FIND_PACKAGE
    )
    FetchContent_MakeAvailable(IAVis)
endif()
