# Gives --emit something it can't do, and checks that the compiler says so and doesn't make a program.
#
# Usage: cmake -DEMERALD=<compiler> -DSOURCE=<file.emd> -DWORK_DIR=<folder> -P checkEmitRejected.cmake

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")

function(expect_rejected MESSAGE KIND)
    execute_process(
            COMMAND "${EMERALD}" "${SOURCE}" --emit "${KIND}" ${ARGN}
            WORKING_DIRECTORY "${WORK_DIR}"
            RESULT_VARIABLE RESULT
            OUTPUT_VARIABLE OUTPUT
            ERROR_VARIABLE OUTPUT
            TIMEOUT 30
    )
    if (NOT RESULT STREQUAL "1")
        message(FATAL_ERROR "Expected --emit \"${KIND}\" ${ARGN} to exit with 1, not ${RESULT}\n${OUTPUT}")
    endif ()
    string(FIND "${OUTPUT}" "${MESSAGE}" POSITION)
    if (POSITION EQUAL -1)
        message(FATAL_ERROR "Expected --emit \"${KIND}\" ${ARGN} to print: ${MESSAGE}\nThe compiler printed:\n${OUTPUT}")
    endif ()
    file(GLOB MADE "${WORK_DIR}/*")
    if (MADE)
        message(FATAL_ERROR "Expected --emit \"${KIND}\" ${ARGN} to make nothing, but it made ${MADE}")
    endif ()
endfunction()

expect_rejected("The only choice is ir" "asm")
expect_rejected("The only choice is ir" "")
expect_rejected("more than 1 values" "ir" --emit ir)
