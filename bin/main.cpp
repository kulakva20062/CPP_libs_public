#include <cpp_libs/concurrent/containers.hpp>

#include <iostream>
#include <thread>

int main() {
    cpp_libs::concurrent::vector<int> values;
    std::jthread first([&] { values.push_back(1); });
    std::jthread second([&] { values.push_back(2); });
    first.join();
    second.join();

    int total = 0;
    auto access = values.read();
    for (int value : *access) {
        total += value;
    }
    std::cout << total << '\n';
}
