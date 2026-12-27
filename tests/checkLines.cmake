# Compiles one Emerald program, and checks which lines of it the debug information mentions. The program lists
# them in the order that they appear in the finished program:
#   # expect-lines: 1 2 5
# or says "none" instead
#
# Usage: cmake -DEMERALD=<compiler> -DSOURCE=<file.emd> -DWORK_DIR=<folder> -DREADER=<objdump or llvm-pdbutil> -P checkLines.cmake

if (NOT EXISTS "${READER}")
    message(FATAL_ERROR "This test needs objdump on Linux, which comes with ld, or llvm-pdbutil on Windows, which comes with LLVM")
endif ()

file(STRINGS "${SOURCE}" EXPECTED REGEX "^# expect-lines: " LIMIT_COUNT 1)
if (NOT EXPECTED)
    message(FATAL_ERROR "${SOURCE} needs an '# expect-lines:' comment")
endif ()
string(REPLACE "# expect-lines: " "" EXPECTED "${EXPECTED}")
if (EXPECTED STREQUAL "none")
    set(EXPECTED "")
endif ()

# Awkward folder names have to work too
set(FOLDER "${WORK_DIR}/someone's folder")
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${FOLDER}")
file(COPY "${SOURCE}" DESTINATION "${FOLDER}")
get_filename_component(FILE_NAME "${SOURCE}" NAME)

execute_process(
        COMMAND "${EMERALD}" "${FILE_NAME}" -out program
        WORKING_DIRECTORY "${FOLDER}"
        RESULT_VARIABLE RESULT
        OUTPUT_VARIABLE OUTPUT
        ERROR_VARIABLE OUTPUT
        TIMEOUT 30
)
if (NOT RESULT STREQUAL "0")
    message(FATAL_ERROR "The compiler failed with ${RESULT}\n${OUTPUT}")
endif ()
if (OUTPUT MATCHES "warning")
    message(FATAL_ERROR "The compiler printed a warning\n${OUTPUT}")
endif ()

if (CMAKE_HOST_WIN32)
    set(COMMAND "${READER}" dump -l "${FOLDER}/program.pdb")
else ()
    set(COMMAND "${READER}" --dwarf=decodedline --wide "${FOLDER}/program")
endif ()
execute_process(COMMAND ${COMMAND} RESULT_VARIABLE RESULT OUTPUT_VARIABLE INFORMATION ERROR_VARIABLE ERRORS TIMEOUT 30)
if (NOT RESULT STREQUAL "0")
    message(FATAL_ERROR "Could not read the debug information\n${INFORMATION}${ERRORS}")
endif ()

# Debuggers can only show the source if its full path is there
string(REPLACE "\\" "/" READABLE "${INFORMATION}")
string(FIND "${READABLE}" "${FOLDER}/${FILE_NAME}" POSITION)
if (POSITION EQUAL -1)
    message(FATAL_ERROR "Expected the debug information to mention ${FOLDER}/${FILE_NAME}:\n${INFORMATION}")
endif ()

# Each line number comes just before its address
if (CMAKE_HOST_WIN32)
    # Only the first module is ours, and the rest are from kernel32.lib and the linker
    string(REGEX REPLACE "Mod 0001 .*" "" INFORMATION "${INFORMATION}")
    set(HEX "[0-9A-F]")
    string(REGEX MATCHALL "[0-9]+ ${HEX}${HEX}${HEX}${HEX}${HEX}${HEX}${HEX}${HEX}" ROWS "${INFORMATION}")
else ()
    string(REGEX MATCHALL "[0-9]+ +0x[0-9a-f]+" ROWS "${INFORMATION}")
endif ()
set(ACTUAL "")
foreach (ROW ${ROWS})
    string(REGEX REPLACE " .*" "" LINE "${ROW}")
    # These mean that something isn't from the source, on Linux and on Windows
    if (NOT LINE EQUAL 0 AND NOT LINE EQUAL 16707566)
        list(APPEND ACTUAL ${LINE})
    endif ()
endforeach ()
string(REPLACE ";" " " ACTUAL "${ACTUAL}")

if (NOT ACTUAL STREQUAL EXPECTED)
    message(FATAL_ERROR "Expected lines ${EXPECTED}\n     but got ${ACTUAL}\n${INFORMATION}")
endif ()
