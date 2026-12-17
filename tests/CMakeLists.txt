include(FetchContent)
set(gtest_force_shared_crt ON)
set(BUILD_GMOCK OFF)
set(INSTALL_GTEST OFF)
FetchContent_Declare(googletest
    URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
)
FetchContent_MakeAvailable(googletest)

add_executable(concurrent_containers_tests
    concurrent_container_api_test.cpp
    concurrent_containers_test.cpp
    flat_storage_test.cpp
    hive_storage_test.cpp
    inplace_storage_test.cpp
)
set_target_properties(concurrent_containers_tests PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(concurrent_containers_tests PRIVATE cpp_libs::concurrent_containers GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(concurrent_containers_tests DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 20)

include(cmake/Coverage.cmake)
cpp_libs_add_test_coverage(concurrent_containers_tests "${PROJECT_SOURCE_DIR}")
