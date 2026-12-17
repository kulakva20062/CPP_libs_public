#pragma once

#include <cpp_libs/concurrent/detail/config.hpp>
#include "detail/locked_container.hpp"

#include <vector>

#if CPP_LIBS_HAS_STD_FLAT_MAP
#include <flat_map>
#endif
#if CPP_LIBS_HAS_STD_FLAT_SET
#include <flat_set>
#endif
#if !CPP_LIBS_HAS_STD_FLAT_MAP || !CPP_LIBS_HAS_STD_FLAT_SET
#include "detail/flat_storage.hpp"
#endif

namespace cpp_libs::concurrent {

#if CPP_LIBS_HAS_STD_FLAT_MAP
using std::sorted_equivalent;
using std::sorted_equivalent_t;
using std::sorted_unique;
using std::sorted_unique_t;
#elif CPP_LIBS_HAS_STD_FLAT_SET
using std::sorted_equivalent;
using std::sorted_equivalent_t;
using std::sorted_unique;
using std::sorted_unique_t;
#else
using detail::sorted_equivalent_t;
using detail::sorted_unique_t;
inline constexpr sorted_unique_t sorted_unique{};
inline constexpr sorted_equivalent_t sorted_equivalent{};
#endif

template<class K, class V, class Compare = std::less<K>,
         class Keys = std::vector<K>, class Values = std::vector<V>>
#if CPP_LIBS_HAS_STD_FLAT_MAP
using flat_map = detail::locked_container<std::flat_map<K, V, Compare, Keys, Values>>;
#else
using flat_map = detail::locked_container<detail::flat_map_storage<K, V, Compare, Keys, Values, false>>;
#endif

template<class K, class V, class Compare = std::less<K>,
         class Keys = std::vector<K>, class Values = std::vector<V>>
#if CPP_LIBS_HAS_STD_FLAT_MAP
using flat_multimap = detail::locked_container<std::flat_multimap<K, V, Compare, Keys, Values>>;
#else
using flat_multimap = detail::locked_container<detail::flat_map_storage<K, V, Compare, Keys, Values, true>>;
#endif

template<class K, class Compare = std::less<K>, class Keys = std::vector<K>>
#if CPP_LIBS_HAS_STD_FLAT_SET
using flat_set = detail::locked_container<std::flat_set<K, Compare, Keys>>;
#else
using flat_set = detail::locked_container<detail::flat_set_storage<K, Compare, Keys, false>>;
#endif

template<class K, class Compare = std::less<K>, class Keys = std::vector<K>>
#if CPP_LIBS_HAS_STD_FLAT_SET
using flat_multiset = detail::locked_container<std::flat_multiset<K, Compare, Keys>>;
#else
using flat_multiset = detail::locked_container<detail::flat_set_storage<K, Compare, Keys, true>>;
#endif

} // namespace cpp_libs::concurrent
