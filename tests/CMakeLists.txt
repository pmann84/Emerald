set(PROJECT_NAME EmeraldTests)

add_executable(${PROJECT_NAME})

target_sources(${PROJECT_NAME} PRIVATE
        tokeniserTests.cpp
        irCheckerTests.cpp
        nasmBackendTests.cpp
        ${PROJECT_SOURCE_DIR}/src/nasm_backend.cpp
)

get_target_property(EmeraldLib_INCLUDES EmeraldLib INCLUDE_DIRECTORIES)
target_include_directories(${PROJECT_NAME} PRIVATE ${EmeraldLib_INCLUDES} ${PROJECT_SOURCE_DIR}/src)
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
add_program_tests(examples ${PROJECT_SOURCE_DIR}/examples)
add_program_tests(programs ${CMAKE_CURRENT_SOURCE_DIR}/programs)

# Every .emd file in the ir folder is compared with its .ir file by checkIr.cmake
file(GLOB IR_PROGRAMS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ir/*.emd")
foreach (PROGRAM ${IR_PROGRAMS})
    get_filename_component(NAME "${PROGRAM}" NAME_WE)
    add_test(
            NAME "ir/${NAME}"
            COMMAND ${CMAKE_COMMAND}
                -DEMERALD=$<TARGET_FILE:Emerald>
                -DSOURCE=${PROGRAM}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/checkIr.cmake
    )
endforeach ()

add_test(
        NAME "emit/rejects_bad_choices"
        COMMAND ${CMAKE_COMMAND}
            -DEMERALD=$<TARGET_FILE:Emerald>
            -DSOURCE=${PROJECT_SOURCE_DIR}/examples/variables.emd
            -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/emit
            -P ${CMAKE_CURRENT_SOURCE_DIR}/checkEmitRejected.cmake
)

# Every .emd file in the lines folder has its debug information checked by checkLines.cmake
if (WIN32)
    find_program(DEBUG_INFORMATION_READER llvm-pdbutil HINTS "$ENV{ProgramFiles}/LLVM/bin")
else ()
    find_program(DEBUG_INFORMATION_READER objdump)
endif ()
file(GLOB LINE_PROGRAMS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lines/*.emd")
foreach (PROGRAM ${LINE_PROGRAMS})
    get_filename_component(NAME "${PROGRAM}" NAME_WE)
    add_test(
            NAME "lines/${NAME}"
            COMMAND ${CMAKE_COMMAND}
                -DEMERALD=$<TARGET_FILE:Emerald>
                -DSOURCE=${PROGRAM}
                -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/lines/${NAME}
                -DREADER=${DEBUG_INFORMATION_READER}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/checkLines.cmake
    )
endforeach ()
