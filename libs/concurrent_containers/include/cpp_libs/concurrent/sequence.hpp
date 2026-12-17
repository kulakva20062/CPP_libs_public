#pragma once

#include "detail/locked_container.hpp"

#include <array>
#include <deque>
#include <forward_list>
#include <list>
#include <string>
#include <vector>

namespace cpp_libs::concurrent {

template<class T, std::size_t N>
using array = detail::locked_container<std::array<T, N>>;

template<class T, class Allocator = std::allocator<T>>
using vector = detail::locked_container<std::vector<T, Allocator>>;

template<class T, class Allocator = std::allocator<T>>
using deque = detail::locked_container<std::deque<T, Allocator>>;

template<class T, class Allocator = std::allocator<T>>
using list = detail::locked_container<std::list<T, Allocator>>;

template<class T, class Allocator = std::allocator<T>>
using forward_list = detail::locked_container<std::forward_list<T, Allocator>>;

template<class Char, class Traits = std::char_traits<Char>, class Allocator = std::allocator<Char>>
using basic_string = detail::locked_container<std::basic_string<Char, Traits, Allocator>>;

using string = basic_string<char>;
using wstring = basic_string<wchar_t>;
using u8string = basic_string<char8_t>;
using u16string = basic_string<char16_t>;
using u32string = basic_string<char32_t>;

} // namespace cpp_libs::concurrent
