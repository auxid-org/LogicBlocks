cmake_minimum_required(VERSION 3.28)

project(LogicBlocks)
enable_testing()

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(LogicBlocks_IS_TOP_LEVEL ON)
else()
    set(LogicBlocks_IS_TOP_LEVEL OFF)
endif()

set(LogicBlocks_ROOT "${CMAKE_CURRENT_LIST_DIR}" CACHE INTERNAL "")

if(TARGET libauxid)
    message(STATUS "LogicBlocks: Using external LibAuxid provided by parent project")
else()
    message(STATUS "LogicBlocks: Building standalone, using local LibAuxid submodule")
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libauxid/CMakeLists.txt")
        message(FATAL_ERROR "LibAuxid submodule missing! Run: git submodule update --init --recursive")
    endif()
    set(AUXID_WASM_THREADS OFF CACHE BOOL "" FORCE)
    add_subdirectory(libauxid)
endif()

auxid_setup_project()

option(LogicBlocks_BUILD_TESTS "Build unit tests" ${LogicBlocks_IS_TOP_LEVEL})

include(cmake/find_deps.cmake)

add_subdirectory(src)

if(NOT EMSCRIPTEN)
    add_subdirectory(tools/lbp-dump)
endif()

if(LogicBlocks_BUILD_TESTS)
    add_subdirectory(tests)
endif()

add_subdirectory(bench)
