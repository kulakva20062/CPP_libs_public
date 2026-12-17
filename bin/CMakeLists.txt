add_executable(cpp_libs_demo main.cpp)
set_target_properties(cpp_libs_demo PROPERTIES
    CXX_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/$<0:>"
)
target_link_libraries(cpp_libs_demo PRIVATE cpp_libs::concurrent_containers)
