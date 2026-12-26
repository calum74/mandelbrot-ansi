add_executable(viewer_tests viewer_tests.cpp)
target_link_libraries(viewer_tests PRIVATE viewer)
add_test(NAME viewer COMMAND viewer_tests)
