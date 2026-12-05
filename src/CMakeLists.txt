add_library(LogicBlocks STATIC
    cpp/types.cpp
    cpp/type_registry.cpp
    cpp/node_library.cpp
    cpp/graph.cpp
    cpp/demo.cpp
    cpp/history.cpp
    cpp/editor.cpp
    cpp/project.cpp
    cpp/workspace.cpp
    cpp/lbp.cpp
    cpp/lbg.cpp
    cpp/stress.cpp
    cpp/engine.cpp
    cpp/logicblocks.cpp
)

target_sources(LogicBlocks
    PUBLIC FILE_SET project_modules TYPE CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_LIST_DIR}/modules"
        FILES
            modules/types.cppm
            modules/type_registry.cppm
            modules/node_library.cppm
            modules/graph.cppm
            modules/demo.cppm
            modules/history.cppm
            modules/editor.cppm
            modules/lbp_format.cppm
            modules/project.cppm
            modules/workspace.cppm
            modules/stress.cppm
            modules/engine.cppm
            modules/logicblocks.cppm
)

target_link_libraries(LogicBlocks PUBLIC libauxid IAVisCore IAVisCanvas2D IAGHI)
set_target_properties(LogicBlocks PROPERTIES CXX_SCAN_FOR_MODULES ON)

if(EMSCRIPTEN)
    target_compile_options(LogicBlocks PUBLIC -msimd128)

    # Reusable WebAssembly entry: built as an OBJECT library so every EMSCRIPTEN_KEEPALIVE export
    # in wasm_entry.cpp is kept by the linker in downstream executables.
    #
    # How another app's WASM executable reuses it:
    #   add_executable(my_app main.cpp)
    #   set_target_properties(my_app PROPERTIES CXX_SCAN_FOR_MODULES ON SUFFIX ".mjs")
    #   target_link_libraries(my_app PRIVATE LogicBlocks_wasm_entry)
    #   # Copy the Emscripten link options from LogicBlocks_wasm below (MODULARIZE, NO_EXIT_RUNTIME, etc.).
    #
    # In main.cpp:
    #   import logicblocks;
    #   #include <wasm_entry.hpp>
    #   int main() {
    #     au::auxid::initialize_main_thread();
    #     lb::wasm::set_host_templates(my_templates); // runs before JS calls lb_load_project
    #     return 0;
    #   }
    add_library(LogicBlocks_wasm_entry OBJECT
        "${LogicBlocks_ROOT}/wasm/wasm_entry.cpp"
    )
    target_link_libraries(LogicBlocks_wasm_entry PUBLIC LogicBlocks)
    target_include_directories(LogicBlocks_wasm_entry PUBLIC "${LogicBlocks_ROOT}/wasm")
    set_target_properties(LogicBlocks_wasm_entry PROPERTIES CXX_SCAN_FOR_MODULES ON)

    add_executable(LogicBlocks_wasm
        "${LogicBlocks_ROOT}/wasm/wasm_main.cpp"
    )
    target_link_libraries(LogicBlocks_wasm PRIVATE LogicBlocks_wasm_entry)
    set_target_properties(LogicBlocks_wasm PROPERTIES
        CXX_SCAN_FOR_MODULES ON
        SUFFIX ".mjs"
    )
    target_link_options(LogicBlocks_wasm PRIVATE
        -sMODULARIZE=1
        -sEXPORT_ES6=1
        -sEXPORT_NAME=createLogicBlocksModule
        -sALLOW_MEMORY_GROWTH=1
        -sINITIAL_MEMORY=134217728
        -sMAXIMUM_MEMORY=2147483648
        -sSTACK_SIZE=2097152
        -sNO_EXIT_RUNTIME=1
        -sENVIRONMENT=web,worker
        "-sEXPORTED_RUNTIME_METHODS=['HEAPU8','HEAPU32','HEAPF32','UTF8ToString','stringToUTF8','lengthBytesUTF8']"
    )

    set(LOGICBLOCKS_SANDBOX_PUBLIC_DIR "${LogicBlocks_ROOT}/examples/sandbox/public")
    add_custom_command(TARGET LogicBlocks_wasm POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${LOGICBLOCKS_SANDBOX_PUBLIC_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:LogicBlocks_wasm>"
            "$<TARGET_FILE_DIR:LogicBlocks_wasm>/$<TARGET_FILE_BASE_NAME:LogicBlocks_wasm>.wasm"
            "${LOGICBLOCKS_SANDBOX_PUBLIC_DIR}/"
        COMMENT "Copying LogicBlocks_wasm.mjs/.wasm to examples/sandbox/public"
        VERBATIM
    )
endif()
