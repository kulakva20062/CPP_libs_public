cmake_minimum_required(VERSION 3.30)

set(report_dir "${BUILD_DIR}/coverage/${CONFIGURATION}")
file(MAKE_DIRECTORY "${report_dir}")
file(LOCK "${report_dir}/coverage.lock" GUARD PROCESS TIMEOUT 0)
string(RANDOM LENGTH 16 raw_id)
set(raw_dir "${report_dir}/raw-${raw_id}")
file(MAKE_DIRECTORY "${raw_dir}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "LLVM_PROFILE_FILE=${raw_dir}/%p-%m.profraw"
        "${CTEST}" --test-dir "${BUILD_DIR}" -C "${CONFIGURATION}" --output-on-failure --no-tests=error
    COMMAND_ERROR_IS_FATAL ANY
)

file(GLOB profiles LIST_DIRECTORIES false "${raw_dir}/*.profraw")
if(NOT profiles)
    message(FATAL_ERROR "CTest produced no LLVM profile data")
endif()
list(JOIN profiles "\n" profile_list)
file(WRITE "${raw_dir}/inputs.txt" "${profile_list}\n")
execute_process(
    COMMAND "${LLVM_PROFDATA}" merge -sparse -f "${raw_dir}/inputs.txt" -o "${report_dir}/coverage.profdata"
    COMMAND_ERROR_IS_FATAL ANY
)

file(GLOB_RECURSE headers LIST_DIRECTORIES false "${SOURCE_ROOT}/libs/*.hpp")
set(coverage_args "${TEST_BINARY}" "-instr-profile=${report_dir}/coverage.profdata")
execute_process(
    COMMAND "${LLVM_COV}" report ${coverage_args} -show-instantiation-summary -show-branch-summary ${headers}
    OUTPUT_VARIABLE summary
    COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
    COMMAND "${LLVM_COV}" show ${coverage_args} -format=text -show-instantiations=true -show-branches=count ${headers}
    OUTPUT_FILE "${report_dir}/templates.txt"
    COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
    COMMAND "${LLVM_COV}" export ${coverage_args} ${headers}
    OUTPUT_FILE "${report_dir}/coverage.json"
    COMMAND_ERROR_IS_FATAL ANY
)
file(READ "${report_dir}/coverage.json" coverage_json)
string(JSON covered_instantiations GET "${coverage_json}" data 0 totals instantiations covered)
if(covered_instantiations EQUAL 0)
    message(FATAL_ERROR "LLVM reports no executed library template instantiations")
endif()
file(WRITE "${report_dir}/summary.txt" "${summary}")
file(REMOVE_RECURSE "${raw_dir}")
message("${summary}")
