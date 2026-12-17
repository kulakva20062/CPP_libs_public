#include <cpp_libs/concurrent/containers.hpp>
#include <cpp_libs/concurrent/detail/flat_storage.hpp>

#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

namespace cc = cpp_libs::concurrent;

template<bool Multi>
using FlatSet = cc::detail::flat_set_storage<int, std::less<>, std::vector<int>, Multi>;

template<bool Multi>
using FlatMap = cc::detail::flat_map_storage<int, int, std::less<>, std::vector<int>, std::vector<int>, Multi>;

template<class C>
auto elements(const C& storage) {
    return std::vector<typename C::value_type>(storage.cbegin(), storage.cend());
}

template<class Mode>
class PortableFlatStorage : public testing::Test {};

using Modes = testing::Types<std::false_type, std::true_type>;
TYPED_TEST_SUITE(PortableFlatStorage, Modes);

TYPED_TEST(PortableFlatStorage, SetConstructionSortsUnorderedSourcesAndAcceptsSortedSources) {
    using Set = FlatSet<TypeParam::value>;
    using Tag = typename Set::sorted_tag;
    const std::array input{3, 1, 2};
    const std::vector ordered{1, 2, 3};
    const Set comparator(std::less<>{});
    const Set container(std::vector{3, 1, 2});
    const Set sorted(Tag{}, std::vector{1, 2, 3});
    const Set iterators(input.begin(), input.end());
    const Set range(std::from_range, input);
    const Set initialized{3, 1, 2};
    EXPECT_TRUE(comparator.empty());
    EXPECT_EQ(elements(container), ordered);
    EXPECT_EQ(elements(sorted), ordered);
    EXPECT_EQ(elements(iterators), ordered);
    EXPECT_EQ(elements(range), ordered);
    EXPECT_EQ(elements(initialized), ordered);
}

TYPED_TEST(PortableFlatStorage, SetLookupAndIteratorsRespectOrderDuplicatesAndBoundaries) {
    FlatSet<TypeParam::value> set{3, 1, 2, 2};
    const auto& view = std::as_const(set);
    EXPECT_EQ(view.size(), TypeParam::value ? 4u : 3u);
    EXPECT_GE(view.max_size(), view.size());
    EXPECT_TRUE(view.key_comp()(1, 2));
    EXPECT_TRUE(view.value_comp()(1, 2));
    EXPECT_EQ(*view.begin(), 1);
    EXPECT_EQ(view.cbegin(), view.begin());
    EXPECT_EQ(view.cend(), view.end());
    EXPECT_EQ(*view.rbegin(), 3);
    EXPECT_EQ(view.rbegin(), view.crbegin());
    EXPECT_EQ(view.rend(), view.crend());
    EXPECT_EQ(view.rend().base(), view.begin());

    EXPECT_EQ(view.find(0L), view.end());
    EXPECT_EQ(*view.find(2L), 2);
    EXPECT_EQ(view.find(4L), view.end());
    EXPECT_TRUE(view.contains(2L));
    EXPECT_FALSE(view.contains(4L));
    EXPECT_EQ(view.count(2L), TypeParam::value ? 2u : 1u);
    EXPECT_EQ(*view.lower_bound(2L), 2);
    EXPECT_EQ(*view.upper_bound(2L), 3);
    EXPECT_EQ(view.equal_range(2L), std::pair(view.lower_bound(2L), view.upper_bound(2L)));
}

TYPED_TEST(PortableFlatStorage, SetModifiersPreserveTheSortedSequence) {
    FlatSet<TypeParam::value> set;
    const int first = 1;
    const std::array input{5, 4};
    set.insert(first);
    set.insert(2);
    set.emplace(3);
    set.insert(input.begin(), input.end());
    set.insert({7, 6});
    set.insert_range(std::array{9, 8});
    EXPECT_EQ(elements(set), (std::vector{1, 2, 3, 4, 5, 6, 7, 8, 9}));
    EXPECT_EQ(*set.erase(set.cbegin()), 2);
    EXPECT_EQ(*set.erase(set.lower_bound(3), set.lower_bound(5)), 5);
    EXPECT_EQ(set.erase(5), 1u);
    auto keys = std::move(set).extract();
    EXPECT_TRUE(set.empty());
    EXPECT_EQ(keys, (std::vector{2, 6, 7, 8, 9}));
    set.replace(std::move(keys));
    FlatSet<TypeParam::value> other{11};
    set.swap(other);
    EXPECT_EQ(elements(set), (std::vector{11}));
    EXPECT_EQ(elements(other), (std::vector{2, 6, 7, 8, 9}));
    set.clear();
    EXPECT_TRUE(set.empty());
}

TYPED_TEST(PortableFlatStorage, MapConstructorsKeepValuesAlignedWithSortedKeys) {
    using Map = FlatMap<TypeParam::value>;
    using Pair = typename Map::value_type;
    using Tag = typename Map::sorted_tag;
    const std::array input{Pair{3, 30}, Pair{1, 10}, Pair{2, 20}};
    const std::vector ordered{Pair{1, 10}, Pair{2, 20}, Pair{3, 30}};
    const Map comparator(std::less<>{});
    const Map reordered(std::vector{3, 1, 2}, std::vector{30, 10, 20});
    const Map sorted(Tag{}, std::vector{1, 2, 3}, std::vector{10, 20, 30});
    const Map iterators(input.begin(), input.end());
    const Map range(std::from_range, input);
    const Map initialized{{3, 30}, {1, 10}, {2, 20}};
    EXPECT_TRUE(comparator.empty());
    EXPECT_EQ(elements(reordered), ordered);
    EXPECT_EQ(elements(sorted), ordered);
    EXPECT_EQ(elements(iterators), ordered);
    EXPECT_EQ(elements(range), ordered);
    EXPECT_EQ(elements(initialized), ordered);
    EXPECT_THROW((Map(std::vector{1, 2}, std::vector{10})), std::invalid_argument);
    EXPECT_THROW((Map(Tag{}, std::vector{1, 2}, std::vector{10})), std::invalid_argument);
}

TYPED_TEST(PortableFlatStorage, MapIteratorsSupportConstConversionAndRandomAccess) {
    using Map = FlatMap<TypeParam::value>;
    Map map{{3, 30}, {1, 10}, {2, 20}};
    const auto& view = std::as_const(map);
    auto iterator = map.begin();
    typename Map::const_iterator converted = iterator;
    EXPECT_EQ(converted, view.begin());
    EXPECT_EQ(converted, view.cbegin());
    EXPECT_EQ(view.end(), view.cend());
    EXPECT_EQ(map.end() - iterator, 3);
    EXPECT_EQ((iterator + 1)->second, 20);
    EXPECT_EQ((1 + iterator)->first, 2);
    EXPECT_EQ((map.end() - 1)->first, 3);
    EXPECT_EQ(iterator[2].first, 3);
    EXPECT_LT(iterator, map.end());
    EXPECT_EQ(iterator++, converted);
    EXPECT_EQ((++iterator)->first, 3);
    EXPECT_EQ((iterator--)->first, 3);
    EXPECT_EQ((--iterator)->first, 1);
    EXPECT_EQ((iterator += 2)->first, 3);
    EXPECT_EQ((iterator -= 2)->first, 1);
    iterator->second = 11;
    EXPECT_EQ((*converted).second, 11);
    EXPECT_EQ(converted[1].second, 20);
    EXPECT_EQ((converted + 2)->second, 30);
    EXPECT_LT(converted, view.end());
    EXPECT_EQ(map.rbegin().base(), map.end());
    EXPECT_EQ(map.rend().base(), map.begin());
    EXPECT_EQ(view.rbegin().base(), view.end());
    EXPECT_EQ(view.rend().base(), view.begin());
    EXPECT_EQ(view.crbegin().base(), view.end());
    EXPECT_EQ(view.crend().base(), view.begin());
}

TYPED_TEST(PortableFlatStorage, MapLookupAndComparatorsPreserveOrdering) {
    FlatMap<TypeParam::value> map{{3, 30}, {1, 10}, {2, 20}, {2, 21}};
    const auto& view = std::as_const(map);
    EXPECT_GE(map.max_size(), map.size());
    EXPECT_EQ(view.count(2L), TypeParam::value ? 2u : 1u);
    EXPECT_EQ(map.find(0L), map.end());
    EXPECT_EQ(view.find(0L), view.end());
    EXPECT_EQ(map.find(2L)->second, 20);
    EXPECT_EQ(view.find(2L)->second, 20);
    EXPECT_EQ(view.find(4L), view.end());
    EXPECT_TRUE(view.contains(2L));
    EXPECT_FALSE(view.contains(0L));
    EXPECT_EQ(map.lower_bound(2L)->first, 2);
    EXPECT_EQ(map.upper_bound(2L)->first, 3);
    EXPECT_EQ(view.lower_bound(2L)->first, 2);
    EXPECT_EQ(view.upper_bound(2L)->first, 3);
    EXPECT_EQ(map.equal_range(2L), std::pair(map.lower_bound(2L), map.upper_bound(2L)));
    EXPECT_EQ(view.equal_range(2L), std::pair(view.lower_bound(2L), view.upper_bound(2L)));
    EXPECT_TRUE(view.key_comp()(1, 2));
    EXPECT_TRUE(view.value_comp()(*view.begin(), *view.lower_bound(2)));
    EXPECT_EQ(view.keys().front(), 1);
    EXPECT_EQ(view.values().front(), 10);
}

TYPED_TEST(PortableFlatStorage, MapModifiersPreserveKeyValueAlignment) {
    using Map = FlatMap<TypeParam::value>;
    using Pair = typename Map::value_type;
    Map map;
    const Pair first{1, 10};
    const std::array input{Pair{5, 50}, Pair{4, 40}};
    map.insert(first);
    map.insert(Pair{2, 20});
    map.emplace(3, 30);
    map.insert(input.begin(), input.end());
    map.insert({{7, 70}, {6, 60}});
    map.insert_range(std::array{Pair{9, 90}, Pair{8, 80}});
    EXPECT_EQ(map.keys(), (std::vector{1, 2, 3, 4, 5, 6, 7, 8, 9}));
    EXPECT_EQ(map.values(), (std::vector{10, 20, 30, 40, 50, 60, 70, 80, 90}));
    EXPECT_EQ(map.erase(map.cbegin())->second, 20);
    EXPECT_EQ(map.erase(map.lower_bound(3), map.lower_bound(5))->second, 50);
    EXPECT_EQ(map.erase(5), 1u);
    auto extracted = std::move(map).extract();
    EXPECT_TRUE(map.empty());
    EXPECT_EQ(extracted.keys, (std::vector{2, 6, 7, 8, 9}));
    EXPECT_EQ(extracted.values, (std::vector{20, 60, 70, 80, 90}));
    map.replace(std::move(extracted.keys), std::move(extracted.values));
    EXPECT_THROW(map.replace(std::vector{100}, std::vector<int>{}), std::invalid_argument);
    Map other{{11, 110}};
    map.swap(other);
    EXPECT_EQ(elements(map), (std::vector{Pair{11, 110}}));
    EXPECT_EQ(other.find(8)->second, 80);

    const Map copy(other);
    Map assigned;
    assigned = copy;
    const auto& same = assigned;
    assigned = same;
    auto& moved_same = assigned;
    assigned = std::move(moved_same);
    Map moved(std::move(assigned));
    map = std::move(moved);
    EXPECT_EQ(elements(map), elements(other));
    map.clear();
    EXPECT_TRUE(map.empty());
}

TEST(PortableFlatStorage, UniqueMapAccessAndAssignmentRespectExistingValues) {
    FlatMap<false> map{{1, 10}};
    const auto& view = std::as_const(map);
    const int first = 1;
    EXPECT_EQ(map[first], 10);
    EXPECT_EQ(map[2], 0);
    map.at(2) = 20;
    EXPECT_EQ(view.at(2), 20);
    EXPECT_THROW(map.at(3), std::out_of_range);
    EXPECT_THROW(view.at(3), std::out_of_range);
    auto [existing, already_present] = map.try_emplace(first, 99);
    EXPECT_FALSE(already_present);
    EXPECT_EQ(existing->second, 10);
    EXPECT_TRUE(map.try_emplace(3, 30).second);
    EXPECT_FALSE(map.insert_or_assign(first, 11).second);
    EXPECT_TRUE(map.insert_or_assign(4, 40).second);
    const int fifth = 5;
    const int sixth = 6;
    EXPECT_TRUE(map.try_emplace(fifth, 50).second);
    EXPECT_TRUE(map.insert_or_assign(sixth, 60).second);
    EXPECT_FALSE(map.insert_or_assign(6, 61).second);
    EXPECT_EQ(view.at(1), 11);
    EXPECT_EQ(view.at(4), 40);
    EXPECT_EQ(view.at(6), 61);
}

} // namespace
