build_dir := env("CPP_LIBS_BUILD_DIR", "build/local")
compiler := env("CXX", "clang++")
configuration := env("CPP_LIBS_BUILD_TYPE", "Release")

@build:
    cmake -S . -B "{{build_dir}}" -DCMAKE_CXX_COMPILER="{{compiler}}" -DCMAKE_BUILD_TYPE="{{configuration}}"
    cmake --build "{{build_dir}}" --config "{{configuration}}" --parallel

@test: build
    ctest --test-dir "{{build_dir}}" -C "{{configuration}}" --output-on-failure --no-tests=error

@start: test
    ./bin/cpp_libs_demo
