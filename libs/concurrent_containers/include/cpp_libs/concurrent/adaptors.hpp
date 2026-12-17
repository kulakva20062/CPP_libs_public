#pragma once

#include "detail/locked_container.hpp"

#include <queue>
#include <stack>

namespace cpp_libs::concurrent {

template<class T, class Container = std::deque<T>>
using stack = detail::locked_container<std::stack<T, Container>>;

template<class T, class Container = std::deque<T>>
using queue = detail::locked_container<std::queue<T, Container>>;

template<class T, class Container = std::vector<T>, class Compare = std::less<T>>
using priority_queue = detail::locked_container<std::priority_queue<T, Container, Compare>>;

} // namespace cpp_libs::concurrent
