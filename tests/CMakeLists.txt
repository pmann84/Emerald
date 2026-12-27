set(PROJECT_NAME EmeraldTests)

add_executable(${PROJECT_NAME})

target_sources(${PROJECT_NAME} PRIVATE
        tokeniserTests.cpp
)

get_target_property(EmeraldLib_INCLUDES EmeraldLib INCLUDE_DIRECTORIES)
target_include_directories(${PROJECT_NAME} PRIVATE ${EmeraldLib_INCLUDES})
target_link_libraries(${PROJECT_NAME}
        PUBLIC EmeraldLib
        PUBLIC gtest_main
        PUBLIC gmock
        PUBLIC gtest
)

include(GoogleTest)
gtest_discover_tests(${PROJECT_NAME})

# Every .emd file in these folders is compiled and checked by runProgram.cmake
function(add_program_tests PREFIX DIRECTORY)
    file(GLOB PROGRAMS CONFIGURE_DEPENDS "${DIRECTORY}/*.emd")
    foreach (PROGRAM ${PROGRAMS})
        get_filename_component(NAME "${PROGRAM}" NAME_WE)
        add_test(
                NAME "${PREFIX}/${NAME}"
                COMMAND ${CMAKE_COMMAND}
                    -DEMERALD=$<TARGET_FILE:Emerald>
                    -DSOURCE=${PROGRAM}
                    -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/${PREFIX}/${NAME}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/runProgram.cmake
        )
    endforeach ()
endfunction()

add_program_tests(errors ${CMAKE_CURRENT_SOURCE_DIR}/errors)

# The compiler can only build Linux programs until it uses LLVM
if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_program_tests(examples ${PROJECT_SOURCE_DIR}/examples)
    add_program_tests(programs ${CMAKE_CURRENT_SOURCE_DIR}/programs)
endif ()
