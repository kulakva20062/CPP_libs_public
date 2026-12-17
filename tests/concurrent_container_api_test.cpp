#include <cpp_libs/concurrent/containers.hpp>

#include <gtest/gtest.h>

#include <concepts>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

namespace cc = cpp_libs::concurrent;

using Sequences = testing::Types<
    cc::array<int, 4>, cc::vector<int>, cc::deque<int>, cc::list<int>,
    cc::forward_list<int>, cc::string, cc::wstring, cc::u8string, cc::u16string,
    cc::u32string, cc::inplace_vector<int, 4>, cc::hive<int>>;

using Associatives = testing::Types<
    cc::set<int>, cc::multiset<int>, cc::map<int, int>, cc::multimap<int, int>,
    cc::unordered_set<int>, cc::unordered_multiset<int>,
    cc::unordered_map<int, int>, cc::unordered_multimap<int, int>,
    cc::flat_set<int>, cc::flat_multiset<int>, cc::flat_map<int, int>, cc::flat_multimap<int, int>>;

using Adaptors = testing::Types<cc::stack<int>, cc::queue<int>, cc::priority_queue<int>>;

template<class... A, class... B, class... C>
auto join_types(testing::Types<A...>, testing::Types<B...>, testing::Types<C...>)
    -> testing::Types<A..., B..., C...>;

using AllContainers = decltype(join_types(Sequences{}, Associatives{}, Adaptors{}));

template<class Container>
using Storage = std::remove_reference_t<decltype(*std::declval<typename Container::write_access&>())>;

template<class Container>
auto sample(int key) -> typename Container::value_type {
    if constexpr (requires { typename Storage<Container>::mapped_type; }) {
        return {key, key * 10};
    } else {
        return static_cast<typename Container::value_type>(key);
    }
}

template<class Container>
void add_sample(Storage<Container>& storage, int key) {
    auto value = sample<Container>(key);
    if constexpr (requires { storage.push_back(value); }) {
        storage.push_back(value);
    } else if constexpr (requires { storage.push_front(value); }) {
        storage.push_front(value);
    } else if constexpr (requires { storage.push(value); }) {
        storage.push(value);
    } else if constexpr (requires { storage.insert(value); }) {
        storage.insert(value);
    } else {
        storage.front() = value;
    }
}

template<class Container>
void seed(Container& container, int key) {
    auto access = container.write();
    add_sample<Container>(*access, key);
}

template<class Container>
int sample_key(const Container& container) {
    auto access = container.read();
    if constexpr (requires { typename Storage<Container>::mapped_type; }) {
        return access->begin()->first;
    } else if constexpr (requires { access->top(); }) {
        return access->top();
    } else if constexpr (requires { access->begin(); }) {
        return static_cast<int>(*access->begin());
    } else {
        return access->front();
    }
}

template<class Container>
auto contents(const Container& container) {
    auto access = container.read();
    return std::vector<typename Container::value_type>(access->begin(), access->end());
}

template<class Container>
class ContainerApi : public testing::Test {};

TYPED_TEST_SUITE(ContainerApi, AllContainers);

TYPED_TEST(ContainerApi, DefaultInPlaceAndInitializerListConstruction) {
    const TypeParam default_constructed;
    TypeParam explicit_default(std::in_place);
    EXPECT_EQ(default_constructed.empty(), explicit_default.empty());
    if constexpr (requires { default_constructed.size(); }) {
        auto access = default_constructed.read();
        EXPECT_EQ(explicit_default.size(), access->size());
    }
    if constexpr (std::constructible_from<TypeParam, std::initializer_list<typename TypeParam::value_type>>) {
        TypeParam initialized{sample<TypeParam>(3)};
        EXPECT_EQ(sample_key(initialized), 3);
    }
    seed(explicit_default, 8);
    EXPECT_EQ(sample_key(explicit_default), 8);
}

TYPED_TEST(ContainerApi, CopyConstructionAndAssignmentKeepIndependentContents) {
    TypeParam original;
    seed(original, 4);
    TypeParam copied(original);
    EXPECT_EQ(sample_key(copied), 4);

    TypeParam assigned;
    seed(assigned, 9);
    EXPECT_EQ(std::addressof(assigned = original), std::addressof(assigned));
    const auto& same = assigned;
    assigned = same;
    EXPECT_EQ(sample_key(assigned), 4);
    EXPECT_EQ(sample_key(original), 4);
}

TYPED_TEST(ContainerApi, MoveConstructionAndAssignmentTransferContents) {
    TypeParam original;
    seed(original, 7);
    TypeParam moved(std::move(original));
    EXPECT_EQ(sample_key(moved), 7);

    TypeParam assigned;
    seed(assigned, 1);
    EXPECT_EQ(std::addressof(assigned = std::move(moved)), std::addressof(assigned));
    auto& same = assigned;
    assigned = std::move(same);
    EXPECT_EQ(sample_key(assigned), 7);
}

TYPED_TEST(ContainerApi, ReadAndWriteGuardsControlAccessToTheSameStorage) {
    using C = TypeParam;
    static_assert(!std::is_copy_constructible_v<typename C::read_access>);
    static_assert(!std::is_copy_assignable_v<typename C::write_access>);
    static_assert(!requires(C&& value) { std::move(value).read(); });
    static_assert(!requires(C&& value) { std::move(value).write(); });

    C value;
    {
        auto writable = value.write();
        static_assert(std::same_as<decltype(*writable), Storage<C>&>);
        EXPECT_EQ(writable.operator->(), std::addressof(*writable));
        add_sample<C>(*writable, 2);
    }
    {
        auto readable = std::as_const(value).read();
        static_assert(std::same_as<decltype(*readable), const Storage<C>&>);
        EXPECT_EQ(readable.operator->(), std::addressof(*readable));
        EXPECT_FALSE(readable->empty());
    }
    EXPECT_FALSE(value.empty());
    if constexpr (requires { value.size(); }) {
        const auto size = value.size();
        auto readable = value.read();
        EXPECT_EQ(size, readable->size());
    }
}

TYPED_TEST(ContainerApi, MemberAndAdlSwapAndWithWriteSupportSelfAndDistinctOperands) {
    using C = TypeParam;
    C left;
    C right;
    seed(left, 1);
    seed(right, 2);
    left.swap(left);
    EXPECT_EQ(sample_key(left), 1);
    left.swap(right);
    EXPECT_EQ(sample_key(left), 2);
    EXPECT_EQ(sample_key(right), 1);
    swap(left, right);
    EXPECT_EQ(sample_key(left), 1);
    EXPECT_EQ(sample_key(right), 2);

    left.with_write(right, [](auto& a, auto& b) {
        EXPECT_NE(std::addressof(a), std::addressof(b));
        a.swap(b);
    });
    left.with_write(left, [](auto& a, auto& b) {
        EXPECT_EQ(std::addressof(a), std::addressof(b));
    });
    EXPECT_EQ(sample_key(left), 2);
    EXPECT_EQ(sample_key(right), 1);
}

TYPED_TEST(ContainerApi, ClearEmptiesContainersThatExposeIt) {
    using C = TypeParam;
    C container;
    seed(container, 5);
    if constexpr (requires { container.clear(); }) {
        container.clear();
        EXPECT_TRUE(container.empty());
    } else {
        EXPECT_FALSE(container.empty());
    }
}

template<class Container>
class SequenceApi : public testing::Test {};

TYPED_TEST_SUITE(SequenceApi, Sequences);

TYPED_TEST(SequenceApi, AtReturnsAnIndependentValueAndChecksBounds) {
    using C = TypeParam;
    C container;
    seed(container, 7);
    if constexpr (requires { container.at(0); }) {
        auto value = container.at(0);
        static_assert(!std::is_reference_v<decltype(container.at(0))>);
        EXPECT_EQ(value, sample<C>(7));
        EXPECT_THROW(container.at(128), std::out_of_range);
    } else {
        EXPECT_EQ(sample_key(container), 7);
    }
}

TYPED_TEST(SequenceApi, PushEmplaceAndPopPreserveTheOrderAtEachSupportedEnd) {
    using C = TypeParam;
    C container;
    const auto one = sample<C>(1);
    const auto two = sample<C>(2);
    seed(container, 1);
    if constexpr (requires { container.contains(one); }) {
        const Storage<C> needle{one};
        EXPECT_TRUE(container.contains(one));
        EXPECT_TRUE(container.contains(needle));
        EXPECT_TRUE(container.contains(needle.c_str()));
        EXPECT_FALSE(container.contains(two));
    }

    if constexpr (requires { container.push_back(two); container.pop_back(); }) {
        container.push_back(two);
        EXPECT_EQ(contents(container).back(), two);
        container.pop_back();
        EXPECT_EQ(contents(container), (std::vector{one}));
        if constexpr (requires { container.emplace_back(two); }) {
            container.emplace_back(two);
            EXPECT_EQ(contents(container).back(), two);
            container.pop_back();
        }
    }

    if constexpr (requires { container.push_front(two); container.pop_front(); }) {
        container.push_front(two);
        EXPECT_EQ(contents(container).front(), two);
        container.pop_front();
        EXPECT_EQ(contents(container), (std::vector{one}));
        container.emplace_front(two);
        EXPECT_EQ(contents(container).front(), two);
        container.pop_front();
    }
    EXPECT_EQ(sample_key(container), 1);
}

template<class Container>
class AssociativeApi : public testing::Test {};

TYPED_TEST_SUITE(AssociativeApi, Associatives);

TYPED_TEST(AssociativeApi, InsertEmplaceContainsCountAndEraseAgreeOnDuplicates) {
    using C = TypeParam;
    C container;
    const auto first = sample<C>(1);
    const auto third = sample<C>(3);
    constexpr bool unique = std::same_as<decltype(container.insert(first)), bool>;

    EXPECT_FALSE(container.contains(1));
    if constexpr (unique) {
        EXPECT_TRUE(container.insert(first));
        EXPECT_FALSE(container.insert(sample<C>(1)));
        EXPECT_TRUE(container.insert(sample<C>(2)));
        EXPECT_TRUE(container.emplace(third));
        EXPECT_FALSE(container.emplace(third));
    } else {
        container.insert(first);
        container.insert(sample<C>(1));
        container.insert(sample<C>(2));
        container.emplace(third);
        container.emplace(third);
    }
    EXPECT_TRUE(container.contains(1));
    EXPECT_EQ(container.count(1), unique ? 1u : 2u);
    EXPECT_EQ(container.count(2), 1u);
    EXPECT_EQ(container.count(3), unique ? 1u : 2u);
    EXPECT_EQ(container.erase(7), 0u);
    EXPECT_EQ(container.erase(1), unique ? 1u : 2u);
    EXPECT_FALSE(container.contains(1));

    if constexpr (requires { container.at(2); }) {
        EXPECT_EQ(container.at(2), 20);
        EXPECT_THROW(container.at(1), std::out_of_range);
    }
    if constexpr (requires(C& donor) { container.merge(donor); }) {
        C donor;
        donor.insert(sample<C>(4));
        container.merge(donor);
        EXPECT_TRUE(container.contains(4));
        EXPECT_TRUE(donor.empty());
        container.merge(container);
        EXPECT_EQ(container.count(4), 1u);
    }
}

template<class Container>
class AdaptorApi : public testing::Test {};

TYPED_TEST_SUITE(AdaptorApi, Adaptors);

TYPED_TEST(AdaptorApi, EmplacePushPopAndTryPopFollowTheExtractionOrder) {
    TypeParam container;
    EXPECT_EQ(container.try_pop(), std::nullopt);
    const int first = 2;
    container.push(first);
    container.emplace(1);
    container.push(3);

    if constexpr (std::same_as<TypeParam, cc::queue<int>>) {
        container.pop();
        EXPECT_EQ(container.try_pop(), 1);
        EXPECT_EQ(container.try_pop(), 3);
    } else if constexpr (std::same_as<TypeParam, cc::stack<int>>) {
        container.pop();
        EXPECT_EQ(container.try_pop(), 1);
        EXPECT_EQ(container.try_pop(), 2);
    } else {
        container.pop();
        EXPECT_EQ(container.try_pop(), 2);
        EXPECT_EQ(container.try_pop(), 1);
    }
    EXPECT_TRUE(container.empty());
    EXPECT_EQ(container.try_pop(), std::nullopt);
}

TEST(CompoundApi, MergesDistinctTypesAndSortedSequences) {
    cc::set<int> unique{1};
    cc::multiset<int> duplicates{1, 2, 2};
    unique.merge(duplicates);
    EXPECT_EQ(contents(unique), (std::vector{1, 2}));
    EXPECT_EQ(contents(duplicates), (std::vector{1, 2}));

    cc::list<int> list{1, 3};
    cc::list<int> list_donor{2, 4};
    list.merge(list_donor);
    EXPECT_EQ(contents(list), (std::vector{1, 2, 3, 4}));
    EXPECT_TRUE(list_donor.empty());

    cc::forward_list<int> forward{1, 3};
    cc::forward_list<int> forward_donor{2, 4};
    forward.merge(forward_donor);
    EXPECT_EQ(contents(forward), (std::vector{1, 2, 3, 4}));
    EXPECT_TRUE(forward_donor.empty());
}

TEST(CompoundApi, SpliceHandlesPositionsSelfAndOutOfRange) {
    cc::list<int> list{1, 3};
    cc::list<int> list_donor{2};
    EXPECT_THROW(list.splice(3, list_donor), std::out_of_range);
    EXPECT_EQ(contents(list_donor), (std::vector{2}));
    list.splice(1, list);
    list.splice(1, list_donor);
    EXPECT_EQ(contents(list), (std::vector{1, 2, 3}));
    EXPECT_TRUE(list_donor.empty());

    cc::forward_list<int> forward{2, 4};
    cc::forward_list<int> first{1};
    cc::forward_list<int> middle{3};
    EXPECT_THROW(forward.splice_after(2, middle), std::out_of_range);
    EXPECT_EQ(contents(middle), (std::vector{3}));
    forward.splice_after(std::nullopt, forward);
    forward.splice_after(std::nullopt, first);
    forward.splice_after(1, middle);
    EXPECT_EQ(contents(forward), (std::vector{1, 2, 3, 4}));
    EXPECT_TRUE(first.empty());
    EXPECT_TRUE(middle.empty());

    cc::hive<int> hive{1};
    cc::hive<int> hive_donor;
    const int two = 2;
    hive_donor.insert(two);
    hive_donor.insert(3);
    hive.emplace(4);
    hive.splice(hive);
    hive.splice(hive_donor);
    EXPECT_EQ(hive.size(), 4u);
    EXPECT_TRUE(hive_donor.empty());
}

} // namespace
