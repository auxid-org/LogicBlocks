include(FetchContent)

FetchContent_Declare(
    IAGHI
    GIT_REPOSITORY https://github.com/IASoft-PVT-LTD/IAGHI.git
    GIT_TAG        ad04f6b56c0ea87e95b9e102ff8bc04bc3c56f95
    OVERRIDE_FIND_PACKAGE
)
set(IAGHI_BUILD_UTILS OFF CACHE BOOL "" FORCE)
set(IAGHI_BUILD_UTILS_GLSL OFF CACHE BOOL "" FORCE)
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
        GIT_TAG        04d1af974b92b3c7545e24597101b9f49c8fd74a
        OVERRIDE_FIND_PACKAGE
    )
    FetchContent_MakeAvailable(IAVis)
endif()
