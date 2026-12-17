cmake_minimum_required(VERSION 3.30)
project(CppLibsConsumer LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(cpp_libs SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../..")
FetchContent_MakeAvailable(cpp_libs)

foreach(unexpected_target IN ITEMS cpp_libs_demo concurrent_containers_tests gtest)
    if(TARGET "${unexpected_target}")
        message(FATAL_ERROR "Unexpected dependency target: ${unexpected_target}")
    endif()
endforeach()

add_executable(consumer main.cpp)
set_target_properties(consumer PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(consumer PRIVATE cpp_libs::concurrent_containers)

enable_testing()
add_test(NAME consumer_fetchcontent COMMAND consumer)

include(../cmake/Coverage.cmake)
cpp_libs_add_test_coverage(consumer "${CMAKE_CURRENT_LIST_DIR}/../..")
