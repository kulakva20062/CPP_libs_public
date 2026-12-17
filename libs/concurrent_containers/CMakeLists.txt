find_package(Threads REQUIRED)
include(CheckCXXSourceCompiles)

option(CPP_LIBS_FORCE_PORTABLE_CONTAINERS "Test the portable container implementations" OFF)

function(cpp_libs_check_container result header expression)
    set(CMAKE_CXX_STANDARD 26)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    check_cxx_source_compiles(
        "#include <${header}>
        int main() { ${expression} }"
        ${result}
    )
endfunction()

if(CPP_LIBS_FORCE_PORTABLE_CONTAINERS)
    set(CPP_LIBS_HAS_STD_INPLACE_VECTOR 0)
    set(CPP_LIBS_HAS_STD_HIVE 0)
    set(CPP_LIBS_HAS_STD_FLAT_MAP 0)
    set(CPP_LIBS_HAS_STD_FLAT_SET 0)
else()
    cpp_libs_check_container(CPP_LIBS_HAS_STD_INPLACE_VECTOR inplace_vector
        "std::inplace_vector<int, 2> c; c.push_back(1);")
    cpp_libs_check_container(CPP_LIBS_HAS_STD_HIVE hive
        "std::hive<int> c; c.insert(1);")
    cpp_libs_check_container(CPP_LIBS_HAS_STD_FLAT_MAP flat_map
        "std::flat_map<int, int> c; c.try_emplace(1, 2); std::flat_multimap<int, int> m; m.emplace(1, 2);")
    cpp_libs_check_container(CPP_LIBS_HAS_STD_FLAT_SET flat_set
        "std::flat_set<int> s; s.insert(1); std::flat_multiset<int> m; m.insert(1);")
endif()

configure_file(config.hpp.in generated/cpp_libs/concurrent/detail/config.hpp @ONLY)

add_library(cpp_libs_concurrent_containers INTERFACE)
add_library(cpp_libs::concurrent_containers ALIAS cpp_libs_concurrent_containers)
target_compile_features(cpp_libs_concurrent_containers INTERFACE cxx_std_26)
target_include_directories(cpp_libs_concurrent_containers INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_link_libraries(cpp_libs_concurrent_containers INTERFACE Threads::Threads)
