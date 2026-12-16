add_executable(ictcore_tests test_core.cpp)
target_link_libraries(ictcore_tests PRIVATE ictcore)
add_test(NAME ictcore_tests COMMAND ictcore_tests)
