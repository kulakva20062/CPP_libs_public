#include <cpp_libs/concurrent/containers.hpp>
#include <cpp_libs/concurrent/detail/hive_storage.hpp>

#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <iterator>
#include <memory>
#include <memory_resource>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

namespace cc = cpp_libs::concurrent;

using Hive = cc::detail::hive_storage<int, std::allocator<int>>;
using Limits = cc::detail::hive_limits;

struct ThrowingValue {
    explicit ThrowingValue(bool fail) {
        if (fail) {
            throw std::runtime_error("construction failure");
        }
    }
};

template<class T>
auto elements(const T& storage) {
    return std::vector(storage.cbegin(), storage.cend());
}

TEST(PortableHiveStorage, ConstructsFromAllocatorLimitsCountsAndRanges) {
    const std::allocator<int> allocator;
    const std::array input{3, 5};
    const Hive with_allocator(allocator);
    const Hive limited(Limits{2, 4}, allocator);
    const Hive defaults(2u, allocator);
    const Hive filled(2u, 4, allocator);
    const Hive iterators(input.begin(), input.end(), allocator);
    const Hive range(std::from_range, input, allocator);
    const Hive initialized({3, 5}, allocator);
    const Hive copied(initialized, allocator);
    Hive donor{7, 9};
    const Hive moved(std::move(donor), allocator);

    EXPECT_TRUE(with_allocator.empty());
    EXPECT_EQ(limited.get_allocator(), allocator);
    EXPECT_EQ(limited.block_capacity_limits().max, 4u);
    EXPECT_EQ(elements(defaults), (std::vector{0, 0}));
    EXPECT_EQ(elements(filled), (std::vector{4, 4}));
    EXPECT_EQ(elements(iterators), (std::vector{3, 5}));
    EXPECT_EQ(elements(range), elements(iterators));
    EXPECT_EQ(elements(initialized), elements(iterators));
    EXPECT_EQ(elements(copied), elements(iterators));
    EXPECT_EQ(elements(moved), (std::vector{7, 9}));
}

TEST(PortableHiveStorage, AssignScanResizeAndEraseCoverEveryOverload) {
    const std::array input{1, 2};
    Hive hive;
    const int one = 1;
    EXPECT_EQ(*hive.insert(one), 1);
    EXPECT_EQ(*hive.insert(2), 2);
    EXPECT_EQ(*hive.insert(hive.cend(), one), 1);
    EXPECT_EQ(*hive.insert(hive.cend(), 3), 3);
    hive.insert(2u, 4);
    hive.insert(input.begin(), input.end());
    hive.insert({8, 9});
    hive.insert_range(input);
    EXPECT_EQ(elements(hive), (std::vector{1, 2, 1, 3, 4, 4, 1, 2, 8, 9, 1, 2}));
    EXPECT_EQ(*hive.erase(hive.cbegin()), 2);
    EXPECT_EQ(*hive.erase(hive.cbegin(), std::next(hive.cbegin(), 2)), 3);
    hive.resize(2u);
    EXPECT_EQ(elements(hive), (std::vector{3, 4}));
    hive.resize(3u);
    EXPECT_EQ(elements(hive), (std::vector{3, 4, 0}));
    hive.resize(2u, 9);
    hive.resize(3u, 9);
    EXPECT_EQ(elements(hive), (std::vector{3, 4, 9}));
    hive.assign(input.begin(), input.end());
    EXPECT_EQ(elements(hive), (std::vector{1, 2}));
    hive.assign(2u, 5);
    EXPECT_EQ(elements(hive), (std::vector{5, 5}));
    hive.assign({7, 8});
    EXPECT_EQ(elements(hive), (std::vector{7, 8}));
    hive.assign_range(input);
    EXPECT_EQ(elements(hive), (std::vector{1, 2}));
    hive = {8};
    EXPECT_EQ(elements(hive), (std::vector{8}));
    hive.clear();
    EXPECT_TRUE(hive.empty());
}

TEST(PortableHiveStorage, IteratorMovementConversionAndLookupPreserveIdentity) {
    Hive hive{1, 2, 3};
    const auto& view = std::as_const(hive);
    auto iterator = hive.begin();
    Hive::const_iterator converted = iterator;
    EXPECT_EQ(converted, view.begin());
    EXPECT_EQ(iterator++, converted);
    EXPECT_EQ(*iterator, 2);
    EXPECT_EQ(*++iterator, 3);
    EXPECT_EQ(*iterator--, 3);
    EXPECT_EQ(*--iterator, 1);
    EXPECT_EQ(view.cbegin(), view.begin());
    EXPECT_EQ(view.cend(), view.end());
    EXPECT_EQ(hive.rbegin().base(), hive.end());
    EXPECT_EQ(hive.rend().base(), hive.begin());
    EXPECT_EQ(view.rbegin().base(), view.end());
    EXPECT_EQ(view.rend().base(), view.begin());
    EXPECT_EQ(view.crbegin().base(), view.cend());
    EXPECT_EQ(view.crend().base(), view.cbegin());

    const int* address = std::addressof(*iterator);
    EXPECT_EQ(iterator.operator->(), address);
    EXPECT_EQ(converted.operator->(), address);
    EXPECT_EQ(hive.get_iterator(address), iterator);
    EXPECT_EQ(view.get_iterator(address), converted);
    int external = 1;
    EXPECT_EQ(hive.get_iterator(&external), hive.end());
    EXPECT_EQ(view.get_iterator(&external), view.end());
}

TEST(PortableHiveStorage, CapacityOperationsAndSpliceRespectBlockLimits) {
    // Call the constexpr query at runtime so the report counts its emitted body.
    const auto volatile hard_limits = &Hive::block_capacity_hard_limits;
    const auto hard = hard_limits();
    EXPECT_TRUE(Hive::is_within_hard_limits(Hive::block_capacity_default_limits()));
    EXPECT_TRUE(Hive::is_within_hard_limits(hard));
    EXPECT_FALSE(Hive::is_within_hard_limits({0, 0}));
    EXPECT_FALSE(Hive::is_within_hard_limits({4, 2}));
    EXPECT_FALSE(Hive::is_within_hard_limits({1, hard.max + 1}));
    EXPECT_THROW(Hive(Limits{4, 2}), std::length_error);

    Hive hive(Limits{2, 4});
    EXPECT_GE(hive.max_size(), 12u);
    EXPECT_THROW(hive.reserve(hive.max_size() + 1), std::length_error);
    hive.reserve(12);
    hive.emplace(1);
    hive.emplace(2);
    EXPECT_GE(hive.capacity(), 12u);
    hive.trim_capacity(5);
    EXPECT_GE(hive.capacity(), 5u);
    hive.shrink_to_fit();
    EXPECT_EQ(hive.capacity(), 2u);
    hive.shrink_to_fit();
    hive.reshape({2, 4});
    hive.reshape({3, 3});
    EXPECT_EQ(hive.block_capacity_limits().min, 3u);
    EXPECT_EQ(elements(hive), (std::vector{1, 2}));

    Hive incompatible(Limits{4, 4});
    incompatible.emplace(3);
    EXPECT_THROW(hive.splice(incompatible), std::length_error);
    EXPECT_EQ(incompatible.size(), 1u);
    Hive donor(Limits{3, 3});
    donor.emplace(3);
    hive.splice(hive);
    hive.splice(std::move(donor));
    EXPECT_TRUE(donor.empty());
    EXPECT_EQ(elements(hive), (std::vector{1, 2, 3}));
}

TEST(PortableHiveStorage, EmplaceFailureReleasesANewBlockAndKeepsExistingSlots) {
    cc::detail::hive_storage<ThrowingValue, std::allocator<ThrowingValue>> hive(Limits{2, 4});
    EXPECT_THROW(hive.emplace(true), std::runtime_error);
    EXPECT_EQ(hive.capacity(), 0u);
    EXPECT_TRUE(hive.empty());

    const auto first = hive.emplace(false);
    const auto* address = std::addressof(*first);
    const auto capacity = hive.capacity();
    EXPECT_THROW(hive.emplace(true), std::runtime_error);
    EXPECT_EQ(hive.size(), 1u);
    EXPECT_EQ(hive.capacity(), capacity);
    EXPECT_EQ(std::addressof(*first), address);
    hive.emplace(false);
    EXPECT_EQ(hive.size(), 2u);
}

TEST(PortableHiveStorage, SortUniqueAndAssignmentsPreserveValues) {
    Hive empty;
    EXPECT_EQ(empty.unique(), 0u);
    Hive values{2, 1, 2, 1, 3};
    values.sort(std::greater<int>{});
    EXPECT_EQ(values.unique(), 2u);
    EXPECT_EQ(elements(values), (std::vector{3, 2, 1}));
    auto& same = values;
    values = same;
    values = std::move(same);
    Hive copied(values);
    Hive moved(std::move(copied));
    empty = moved;
    EXPECT_EQ(elements(empty), (std::vector{3, 2, 1}));
    empty = std::move(moved);
    EXPECT_EQ(elements(empty), (std::vector{3, 2, 1}));
}

TEST(PortableHiveStorage, MoveWithUnequalAllocatorsRehomesElements) {
    using Allocator = std::pmr::polymorphic_allocator<int>;
    using AllocatedHive = cc::detail::hive_storage<int, Allocator>;
    const auto volatile hard_limits = &AllocatedHive::block_capacity_hard_limits;
    EXPECT_TRUE(AllocatedHive::is_within_hard_limits(hard_limits()));
    std::pmr::unsynchronized_pool_resource first;
    std::pmr::unsynchronized_pool_resource second;
    AllocatedHive original({2, 4}, Allocator{&first});
    AllocatedHive moved(std::move(original), Allocator{&second});
    EXPECT_EQ(moved.get_allocator().resource(), &second);
    EXPECT_EQ(elements(moved), (std::vector{2, 4}));
    EXPECT_TRUE(original.empty());
    original = std::move(moved);
    EXPECT_EQ(original.get_allocator().resource(), &first);
    EXPECT_EQ(elements(original), (std::vector{2, 4}));
}

} // namespace
