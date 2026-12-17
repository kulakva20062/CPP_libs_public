#include <cpp_libs/concurrent/containers.hpp>
#include <cpp_libs/concurrent/detail/inplace_storage.hpp>

#include <gtest/gtest.h>

#include <array>
#include <initializer_list>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

namespace cc = cpp_libs::concurrent;

template<class C>
class InplaceStorageApi : public testing::Test {};

using InplaceTypes = testing::Types<
    cc::inplace_vector<int, 12>,
    cc::detail::locked_container<cc::detail::inplace_storage<int, 13>>>;
TYPED_TEST_SUITE(InplaceStorageApi, InplaceTypes);

template<class C>
auto elements(const C& storage) {
    return std::vector(storage.cbegin(), storage.cend());
}

TYPED_TEST(InplaceStorageApi, InPlaceConstructorsSupportCountValueIteratorsAndRange) {
    const std::array input{3, 5};
    TypeParam count(std::in_place, 2u);
    TypeParam filled(std::in_place, 2u, 3);
    TypeParam iterators(std::in_place, input.begin(), input.end());
    TypeParam range(std::in_place, std::from_range, input);
    auto defaults = count.read();
    auto values = filled.read();
    auto from_iterators = iterators.read();
    auto from_range = range.read();
    EXPECT_EQ(elements(*defaults), (std::vector{0, 0}));
    EXPECT_EQ(elements(*values), (std::vector{3, 3}));
    EXPECT_EQ(elements(*from_iterators), (std::vector{3, 5}));
    EXPECT_EQ(elements(*from_range), (std::vector{3, 5}));
}

TYPED_TEST(InplaceStorageApi, CapacityAndMutableAndConstAccessAgree) {
    TypeParam container{1, 2, 3};
    auto access = container.write();
    auto& storage = *access;
    const auto& view = std::as_const(storage);

    EXPECT_EQ(storage.size(), 3u);
    EXPECT_GE(storage.capacity(), 12u);
    EXPECT_EQ(storage.max_size(), storage.capacity());
    storage.reserve(storage.capacity());
    EXPECT_THROW(storage.reserve(storage.capacity() + 1), std::bad_alloc);
    storage.shrink_to_fit();
    EXPECT_EQ(storage.data(), std::addressof(storage.front()));
    EXPECT_EQ(view.data(), std::addressof(view.front()));
    EXPECT_EQ(std::to_address(storage.begin()), storage.data());
    EXPECT_EQ(view.begin(), view.cbegin());
    EXPECT_EQ(view.end(), view.cend());
    EXPECT_EQ(storage.end() - storage.begin(), 3);
    EXPECT_EQ(*storage.rbegin(), 3);
    EXPECT_EQ(*view.rbegin(), 3);
    EXPECT_EQ(*view.crbegin(), 3);
    EXPECT_EQ(storage.rend().base(), storage.begin());
    EXPECT_EQ(view.rend().base(), view.begin());
    EXPECT_EQ(view.crend().base(), view.cbegin());

    storage[0] = 4;
    storage.at(1) = 5;
    storage.back() = 6;
    EXPECT_EQ(view[0], 4);
    EXPECT_EQ(view.at(1), 5);
    EXPECT_EQ(view.back(), 6);
    EXPECT_THROW(storage.at(3), std::out_of_range);
    EXPECT_THROW(view.at(3), std::out_of_range);
}

TYPED_TEST(InplaceStorageApi, CheckedUncheckedAndTryInsertionRespectFixedCapacity) {
    TypeParam container;
    auto access = container.write();
    auto& storage = *access;
    const int first = 1;
    EXPECT_EQ(storage.unchecked_push_back(first), 1);
    EXPECT_EQ(storage.unchecked_push_back(2), 2);
    EXPECT_EQ(storage.unchecked_emplace_back(3), 3);
    EXPECT_EQ(storage.push_back(first), 1);
    EXPECT_EQ(storage.push_back(4), 4);
    EXPECT_EQ(storage.emplace_back(5), 5);

    ASSERT_TRUE(storage.try_push_back(first));
    ASSERT_TRUE(storage.try_push_back(6));
    auto inserted = storage.try_emplace_back(7);
    ASSERT_TRUE(inserted);
    EXPECT_EQ(*inserted, 7);
    storage.resize(storage.capacity(), 8);
    EXPECT_FALSE(storage.try_push_back(first));
    EXPECT_FALSE(storage.try_push_back(9));
    EXPECT_FALSE(storage.try_emplace_back(9));
    EXPECT_THROW(storage.push_back(9), std::bad_alloc);
    storage.pop_back();
    EXPECT_EQ(storage.size() + 1, storage.capacity());
}

TYPED_TEST(InplaceStorageApi, PositionRangeAndCountModifiersKeepElementOrder) {
    TypeParam container{1, 4};
    const int two = 2;
    const std::array iterators{7, 8};
    const std::array range{10};
    const std::array suffix{11};
    auto access = container.write();
    auto& storage = *access;

    EXPECT_EQ(*storage.insert(storage.cbegin() + 1, two), 2);
    EXPECT_EQ(*storage.insert(storage.cbegin() + 2, 3), 3);
    EXPECT_EQ(*storage.emplace(storage.cend(), 5), 5);
    EXPECT_EQ(*storage.insert(storage.cend(), 2u, 6), 6);
    EXPECT_EQ(*storage.insert(storage.cend(), iterators.begin(), iterators.end()), 7);
    EXPECT_EQ(*storage.insert(storage.cend(), {9}), 9);
    EXPECT_EQ(*storage.insert_range(storage.cend(), range), 10);
    storage.append_range(suffix);
    EXPECT_EQ(elements(storage), (std::vector{1, 2, 3, 4, 5, 6, 6, 7, 8, 9, 10, 11}));

    EXPECT_EQ(*storage.erase(storage.cbegin()), 2);
    EXPECT_EQ(*storage.erase(storage.cbegin() + 1, storage.cbegin() + 4), 6);
    EXPECT_EQ(storage.erase(storage.cbegin(), storage.cbegin()), storage.begin());
    EXPECT_EQ(elements(storage), (std::vector{2, 6, 6, 7, 8, 9, 10, 11}));
    EXPECT_THROW(storage.insert(storage.cbegin(), storage.capacity(), 0), std::bad_alloc);
}

TYPED_TEST(InplaceStorageApi, AssignAndResizeSupportEverySource) {
    const std::array input{4, 5, 6};
    TypeParam container;
    auto access = container.write();
    auto& storage = *access;
    storage.assign(2u, 3);
    EXPECT_EQ(elements(storage), (std::vector{3, 3}));
    storage.resize(3u);
    EXPECT_EQ(elements(storage), (std::vector{3, 3, 0}));
    storage.resize(2u, 9);
    EXPECT_EQ(elements(storage), (std::vector{3, 3}));
    storage.resize(3u, 9);
    EXPECT_EQ(elements(storage), (std::vector{3, 3, 9}));
    storage.resize(1u);
    EXPECT_EQ(elements(storage), (std::vector{3}));
    storage.assign(input.begin(), input.end());
    EXPECT_EQ(elements(storage), (std::vector{4, 5, 6}));
    storage.assign({8, 9});
    EXPECT_EQ(elements(storage), (std::vector{8, 9}));
    storage.assign_range(input);
    EXPECT_EQ(elements(storage), (std::vector{4, 5, 6}));
    storage = {7};
    EXPECT_EQ(elements(storage), (std::vector{7}));
    storage.clear();
    EXPECT_TRUE(storage.empty());
}

TEST(PortableInplaceStorage, OverflowRollsBackRangeModifiersAndUnequalSwapPreservesValues) {
    cc::detail::inplace_storage<int, 4> left{1, 2};
    const std::array too_large{3, 4, 5};
    EXPECT_THROW(left.append_range(too_large), std::bad_alloc);
    EXPECT_EQ(elements(left), (std::vector{1, 2}));
    EXPECT_THROW(left.insert(left.cbegin(), too_large.begin(), too_large.end()), std::bad_alloc);
    EXPECT_EQ(elements(left), (std::vector{1, 2}));
    EXPECT_THROW(left.resize(5), std::bad_alloc);
    EXPECT_THROW(left.resize(5, 7), std::bad_alloc);
    EXPECT_THROW(left.assign(5, 7), std::bad_alloc);
    EXPECT_EQ(elements(left), (std::vector{1, 2}));

    auto& same = left;
    left = same;
    left = std::move(same);
    left.swap(same);
    cc::detail::inplace_storage<int, 4> right{3};
    left.swap(right);
    EXPECT_EQ(elements(left), (std::vector{3}));
    EXPECT_EQ(elements(right), (std::vector{1, 2}));
    left.swap(right);
    EXPECT_EQ(elements(left), (std::vector{1, 2}));
    EXPECT_EQ(elements(right), (std::vector{3}));
    right.resize(2);
    EXPECT_EQ(elements(right), (std::vector{3, 0}));
    left = std::as_const(right);
    EXPECT_EQ(elements(left), (std::vector{3, 0}));
    right = std::move(left);
    EXPECT_EQ(elements(right), (std::vector{3, 0}));
}

} // namespace
