# Compiles one Emerald program and checks what happens. The program says what to expect in a comment:
#   # expect-exit: 42          it compiles, runs and exits with 42
#   # expect-error: some text  the compiler reports an error containing the text
#
# Usage: cmake -DEMERALD=<compiler> -DSOURCE=<file.emd> -DWORK_DIR=<dir> -P runProgram.cmake

get_filename_component(NAME "${SOURCE}" NAME_WE)
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")

file(STRINGS "${SOURCE}" EXPECT_LINE REGEX "^# expect-(exit|error): " LIMIT_COUNT 1)
if (NOT EXPECT_LINE)
    message(FATAL_ERROR "${SOURCE} needs an '# expect-exit:' or '# expect-error:' comment")
endif ()
# file(STRINGS) writes ; as \; because it returns a list
string(REPLACE "\\;" ";" EXPECT_LINE "${EXPECT_LINE}")
string(REGEX REPLACE "^# expect-(exit|error): (.*)$" "\\1" EXPECT_KIND "${EXPECT_LINE}")
string(REGEX REPLACE "^# expect-(exit|error): (.*)$" "\\2" EXPECTED "${EXPECT_LINE}")

execute_process(
        COMMAND "${EMERALD}" "${SOURCE}" -out "${NAME}"
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE COMPILE_RESULT
        OUTPUT_VARIABLE COMPILE_OUTPUT
        ERROR_VARIABLE COMPILE_OUTPUT
        TIMEOUT 30
)

if (EXPECT_KIND STREQUAL "error")
    if (NOT COMPILE_RESULT STREQUAL "1")
        message(FATAL_ERROR "Expected the compiler to exit with 1, but got ${COMPILE_RESULT}\n${COMPILE_OUTPUT}")
    endif ()
    string(FIND "${COMPILE_OUTPUT}" "${EXPECTED}" POSITION)
    if (POSITION EQUAL -1)
        message(FATAL_ERROR "Expected this error: ${EXPECTED}\nThe compiler printed:\n${COMPILE_OUTPUT}")
    endif ()
    string(REGEX MATCHALL "Error: " ERRORS "${COMPILE_OUTPUT}")
    list(LENGTH ERRORS ERROR_COUNT)
    if (NOT ERROR_COUNT EQUAL 1)
        message(FATAL_ERROR "Expected only one error, but the compiler printed:\n${COMPILE_OUTPUT}")
    endif ()
    return()
endif ()

if (NOT COMPILE_RESULT STREQUAL "0")
    message(FATAL_ERROR "The compiler failed with ${COMPILE_RESULT}\n${COMPILE_OUTPUT}")
endif ()

if (CMAKE_HOST_WIN32)
    set(NAME "${NAME}.exe")
endif ()
execute_process(
        COMMAND "${WORK_DIR}/${NAME}"
        WORKING_DIRECTORY "${WORK_DIR}"
        RESULT_VARIABLE RUN_RESULT
        TIMEOUT 30
)
if (NOT RUN_RESULT STREQUAL "${EXPECTED}")
    message(FATAL_ERROR "Expected exit code ${EXPECTED}, but got ${RUN_RESULT}")
endif ()
