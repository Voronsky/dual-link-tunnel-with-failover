add_executable(test-dltun)
target_sources(test-dltun
    PRIVATE
        tests.cpp
)

target_link_libraries(test-dltun
    PRIVATE
        DLLib
        LinkMgmt
        GTest::gtest_main
)

target_compile_options(test-dltun PRIVATE -Wall -Wextra)
include(GoogleTest)
gtest_discover_tests(test-dltun)