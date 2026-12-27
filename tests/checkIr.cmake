# Prints the middle layer for one Emerald program, and compares it with the .ir file next to it.
#
# Usage: cmake -DEMERALD=<compiler> -DSOURCE=<file.emd> -P checkIr.cmake

execute_process(
        COMMAND "${EMERALD}" "${SOURCE}" --emit ir
        RESULT_VARIABLE RESULT
        OUTPUT_VARIABLE ACTUAL
        ERROR_VARIABLE ERRORS
        TIMEOUT 30
)
if (NOT RESULT STREQUAL "0")
    message(FATAL_ERROR "The compiler failed with ${RESULT}\n${ERRORS}")
endif ()

string(REGEX REPLACE "\\.emd$" ".ir" EXPECTED_FILE "${SOURCE}")
file(READ "${EXPECTED_FILE}" EXPECTED)

# Windows can end lines differently
string(REPLACE "\r\n" "\n" ACTUAL "${ACTUAL}")
string(REPLACE "\r\n" "\n" EXPECTED "${EXPECTED}")
if (NOT "x${ACTUAL}" STREQUAL "x${EXPECTED}")
    message(FATAL_ERROR "Expected ${EXPECTED_FILE}:\n${EXPECTED}\nThe compiler printed:\n${ACTUAL}")
endif ()
