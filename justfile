build_dir := env("CPP_LIBS_BUILD_DIR", "build/local")
compiler := env("CXX", "clang++")
configuration := env("CPP_LIBS_BUILD_TYPE", "Release")

@build:
    cmake -S . -B "{{build_dir}}" -DCMAKE_CXX_COMPILER="{{compiler}}" -DCMAKE_BUILD_TYPE="{{configuration}}" -DCPP_LIBS_ENABLE_COVERAGE=ON
    cmake --build "{{build_dir}}" --config "{{configuration}}" --parallel

@test: build
    cmake --build "{{build_dir}}" --config "{{configuration}}" --target coverage

@start: test
    ./bin/cpp_libs_demo
