include_guard(DIRECTORY)

option(CPP_LIBS_ENABLE_COVERAGE "Measure C++ function and template coverage in test binaries" ON)

function(cpp_libs_add_test_coverage target source_root)
    if(NOT CPP_LIBS_ENABLE_COVERAGE)
        return()
    endif()
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "C++ test coverage requires Clang and its LLVM coverage tools")
    endif()

    get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    string(REGEX MATCH "^[0-9]+" llvm_major "${CMAKE_CXX_COMPILER_VERSION}")
    if(APPLE)
        find_program(CPP_LIBS_LLVM_COV NAMES llvm-cov HINTS "${compiler_dir}" REQUIRED)
        find_program(CPP_LIBS_LLVM_PROFDATA NAMES llvm-profdata HINTS "${compiler_dir}" REQUIRED)
    else()
        find_program(CPP_LIBS_LLVM_COV NAMES "llvm-cov-${llvm_major}" llvm-cov HINTS "${compiler_dir}" REQUIRED)
        find_program(CPP_LIBS_LLVM_PROFDATA NAMES "llvm-profdata-${llvm_major}" llvm-profdata HINTS "${compiler_dir}" REQUIRED)
    endif()

    set(profile_flags -fprofile-instr-generate -fcoverage-mapping -fprofile-update=atomic)
    if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        list(TRANSFORM profile_flags PREPEND "/clang:")
        execute_process(
            COMMAND "${CMAKE_CXX_COMPILER}" /clang:-print-resource-dir
            OUTPUT_VARIABLE clang_resource_dir OUTPUT_STRIP_TRAILING_WHITESPACE
            COMMAND_ERROR_IS_FATAL ANY
        )
        file(TO_CMAKE_PATH "${clang_resource_dir}" clang_resource_dir)
        target_link_directories(${target} PRIVATE "${clang_resource_dir}/lib/windows")
    else()
        target_link_options(${target} PRIVATE -fprofile-instr-generate)
    endif()
    target_compile_options(${target} PRIVATE ${profile_flags})

    add_custom_target(coverage
        COMMAND "${CMAKE_COMMAND}"
            "-DCTEST=${CMAKE_CTEST_COMMAND}"
            "-DTEST_BINARY=$<TARGET_FILE:${target}>"
            "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
            "-DCONFIGURATION=$<CONFIG>"
            "-DSOURCE_ROOT=${source_root}"
            "-DLLVM_COV=${CPP_LIBS_LLVM_COV}"
            "-DLLVM_PROFDATA=${CPP_LIBS_LLVM_PROFDATA}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/RunCoverage.cmake"
        DEPENDS ${target}
        USES_TERMINAL
        VERBATIM
    )
endfunction()
