set(PROJECT_NAME Emerald)

add_executable(${PROJECT_NAME})

target_sources(${PROJECT_NAME} PRIVATE
    main.cpp
    target.hpp
    overloaded.hpp
    ArenaAllocator.hpp
    Nodes.hpp
    Parser.hpp Parser.cpp
    ir_generator.hpp ir_generator.cpp
    nasm_backend.hpp nasm_backend.cpp
    Assembler.hpp Assembler.cpp
    linker.hpp linker.cpp
    linux_linker.hpp linux_linker.cpp
    windows_linker.hpp windows_linker.cpp
    assembly_builder.hpp
    Process.hpp Process.cpp
)

target_link_libraries(${PROJECT_NAME}
        PUBLIC EmeraldLib
        PUBLIC sage
)

get_target_property(EmeraldLib_INCLUDES EmeraldLib INCLUDE_DIRECTORIES)
target_include_directories(${PROJECT_NAME}
        PRIVATE ${EmeraldLib_INCLUDES})

# These have to handle every part of the middle layer, so a switch that misses a case is an error
set_source_files_properties(ir_generator.cpp nasm_backend.cpp PROPERTIES
        COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/we4062,-Werror=switch>")
