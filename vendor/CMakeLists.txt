add_subdirectory(sage)

if (PROJECTEMERALD_ENABLE_TESTS)
    # Use the same C runtime as the rest of the project on Windows
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    add_subdirectory(googletest)
endif ()
