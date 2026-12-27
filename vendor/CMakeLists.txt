add_subdirectory(cppargparse)

set(CPPARGPARSE_INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/cppargparse/argparse PARENT_SCOPE)

if (PROJECTEMERALD_ENABLE_TESTS)
    # Use the same C runtime as the rest of the project on Windows
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    add_subdirectory(googletest)
endif ()
