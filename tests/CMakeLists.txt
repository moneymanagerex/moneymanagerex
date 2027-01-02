# Automated tests, enabled by -DMMEX_BUILD_TESTS=ON.
# Run "ctest --output-on-failure" in the build directory.

add_executable(test_tooltip test_tooltip.cpp)
if(WIN32)
    # manifest, required for the same common controls version as in MMEX
    target_sources(test_tooltip PRIVATE tests.rc)
endif()
target_include_directories(test_tooltip PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(test_tooltip PRIVATE wxWidgets)

add_test(NAME tooltip COMMAND test_tooltip)
set_tests_properties(tooltip PROPERTIES TIMEOUT 60)
