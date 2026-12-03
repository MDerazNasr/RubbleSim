# One test executable for all unit tests. It links only rubblesim_core, so tests
# run without a window or GPU.
add_executable(rubblesim_tests
    test_main.cpp
    rendering/test_camera.cpp
    rendering/test_primitive_factory.cpp
    sim/test_transform.cpp
)

target_link_libraries(rubblesim_tests
    PRIVATE
        rubblesim_core
        doctest::doctest
)

if(NOT MSVC)
    target_compile_options(rubblesim_tests PRIVATE -Wall -Wextra)
endif()

# Register the executable with CTest. ctest runs it and passes if it exits with 0.
add_test(NAME rubblesim_tests COMMAND rubblesim_tests)
