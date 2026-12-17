#pragma once

#include "detail/locked_container.hpp"

#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace cpp_libs::concurrent {

template<class K, class Compare = std::less<K>, class Allocator = std::allocator<K>>
using set = detail::locked_container<std::set<K, Compare, Allocator>>;

template<class K, class Compare = std::less<K>, class Allocator = std::allocator<K>>
using multiset = detail::locked_container<std::multiset<K, Compare, Allocator>>;

template<class K, class V, class Compare = std::less<K>, class Allocator = std::allocator<std::pair<const K, V>>>
using map = detail::locked_container<std::map<K, V, Compare, Allocator>>;

template<class K, class V, class Compare = std::less<K>, class Allocator = std::allocator<std::pair<const K, V>>>
using multimap = detail::locked_container<std::multimap<K, V, Compare, Allocator>>;

template<class K, class Hash = std::hash<K>, class Equal = std::equal_to<K>, class Allocator = std::allocator<K>>
using unordered_set = detail::locked_container<std::unordered_set<K, Hash, Equal, Allocator>>;

template<class K, class Hash = std::hash<K>, class Equal = std::equal_to<K>, class Allocator = std::allocator<K>>
using unordered_multiset = detail::locked_container<std::unordered_multiset<K, Hash, Equal, Allocator>>;

template<class K, class V, class Hash = std::hash<K>, class Equal = std::equal_to<K>,
         class Allocator = std::allocator<std::pair<const K, V>>>
using unordered_map = detail::locked_container<std::unordered_map<K, V, Hash, Equal, Allocator>>;

template<class K, class V, class Hash = std::hash<K>, class Equal = std::equal_to<K>,
         class Allocator = std::allocator<std::pair<const K, V>>>
using unordered_multimap = detail::locked_container<std::unordered_multimap<K, V, Hash, Equal, Allocator>>;

} // namespace cpp_libs::concurrent
