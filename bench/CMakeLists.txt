add_executable(lb-bench
    "main.cpp"
)
target_link_libraries(lb-bench PRIVATE libauxid LogicBlocks)
set_target_properties(lb-bench PROPERTIES CXX_SCAN_FOR_MODULES ON)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND WIN32)
    target_link_libraries(lb-bench PRIVATE stdc++exp)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(lb-bench PRIVATE "LINKER:--allow-multiple-definition")
endif()
if(EMSCRIPTEN)
    target_link_options(lb-bench PRIVATE
        -sALLOW_MEMORY_GROWTH=1
        -sMAXIMUM_MEMORY=4294967296
        -sSTACK_SIZE=2097152
    )
endif()
