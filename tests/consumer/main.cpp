#include <cpp_libs/concurrent/containers.hpp>

#include <thread>

int main() {
    cpp_libs::concurrent::inplace_vector<int, 2> values{1};
    std::jthread writer([&] { values.push_back(2); });
    writer.join();
    auto access = values.read();
    return access->size() == 2 && access->back() == 2 ? 0 : 1;
}
