#pragma once

#include <cpp_libs/concurrent/detail/config.hpp>
#include "detail/locked_container.hpp"

#if CPP_LIBS_HAS_STD_INPLACE_VECTOR
#include <inplace_vector>
#else
#include "detail/inplace_storage.hpp"
#endif

#if CPP_LIBS_HAS_STD_HIVE
#include <hive>
#else
#include "detail/hive_storage.hpp"
#endif

namespace cpp_libs::concurrent {

template<class T, std::size_t N>
#if CPP_LIBS_HAS_STD_INPLACE_VECTOR
using inplace_vector = detail::locked_container<std::inplace_vector<T, N>>;
#else
using inplace_vector = detail::locked_container<detail::inplace_storage<T, N>>;
#endif

template<class T, class Allocator = std::allocator<T>>
#if CPP_LIBS_HAS_STD_HIVE
using hive = detail::locked_container<std::hive<T, Allocator>>;
using hive_limits = std::hive_limits;
#else
using hive = detail::locked_container<detail::hive_storage<T, Allocator>>;
using hive_limits = detail::hive_limits;
#endif

} // namespace cpp_libs::concurrent
