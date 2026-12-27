set(PROJECT_NAME EmeraldLib)

add_library(${PROJECT_NAME} STATIC)

target_sources(${PROJECT_NAME} PRIVATE
        Token.hpp Token.cpp
        Tokeniser.hpp Tokeniser.cpp
        CompilerError.hpp
        ir/ir.hpp
        ir/printer.hpp ir/printer.cpp
        ir/checker.hpp ir/checker.cpp
)

target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})