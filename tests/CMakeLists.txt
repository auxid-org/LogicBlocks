set(SRC_FILES
    "cpp/main.cpp"
    "cpp/types_test.cpp"
    "cpp/type_registry_test.cpp"
    "cpp/node_library_test.cpp"
    "cpp/graph_test.cpp"
    "cpp/demo_test.cpp"
    "cpp/history_test.cpp"
    "cpp/editor_test.cpp"
    "cpp/project_test.cpp"
    "cpp/workspace_test.cpp"
    "cpp/lbp_test.cpp"
    "cpp/lbg_test.cpp"
    "cpp/stress_test.cpp"
    "cpp/group_test.cpp"
    "cpp/style_test.cpp"
    "cpp/extension_test.cpp"
    "cpp/keys_test.cpp"
    "cpp/folders_test.cpp"
    "cpp/read_only_test.cpp"
    "cpp/host_templates_test.cpp"
    "cpp/engine_api_test.cpp"
)

add_executable(TestSuite ${SRC_FILES})
target_link_libraries(TestSuite PRIVATE libauxid LogicBlocks)
set_target_properties(TestSuite PROPERTIES CXX_SCAN_FOR_MODULES ON)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND WIN32)
    target_link_libraries(TestSuite PRIVATE stdc++exp)
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(TestSuite PRIVATE "LINKER:--allow-multiple-definition")
endif()
add_test(NAME TestSuite COMMAND TestSuite)
