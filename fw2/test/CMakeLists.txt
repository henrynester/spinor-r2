# Create test executable
add_executable(spinor-test
    test_maths.cpp

    test_foc_sitl.cpp
    pmsm_sim.cpp
# todo: this is ugly. link to a library built over there.
    ../src/foc/pmsm_controller.cpp
)

# Output executable to project root
set_target_properties(spinor-test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

# include headers
target_include_directories(spinor-test
    PRIVATE
        "${PROJECT_SOURCE_DIR}/src"
)

# Link GoogleTest
target_link_libraries(spinor-test
    PRIVATE
        GTest::gtest_main
)

# Discover GoogleTest tests
include(GoogleTest)
gtest_discover_tests(spinor-test)
