set(PROJECT_NAME EmeraldLib)

add_library(${PROJECT_NAME} STATIC)

target_sources(${PROJECT_NAME} PRIVATE
        Token.hpp Token.cpp
        Tokeniser.hpp Tokeniser.cpp
        CompilerError.hpp
        ir/ir.hpp ir/ir.cpp
        ir/printer.hpp ir/printer.cpp
        ir/checker.hpp ir/checker.cpp
)

target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# These have to handle every part of the middle layer, so a switch that misses a case is an error
set_source_files_properties(ir/ir.cpp ir/printer.cpp ir/checker.cpp PROPERTIES
        COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/we4062,-Werror=switch>")
