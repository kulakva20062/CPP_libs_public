#include <cpp_libs/concurrent/containers.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <barrier>
#include <chrono>
#include <future>
#include <latch>
#include <memory>
#include <thread>

namespace cc = cpp_libs::concurrent;

TEST(Vector, SupportsPackedBoolsAndMoveOnlyValues) {
    cc::vector<bool> bits{false, true};
    {
        auto access = bits.write();
        (*access)[0] = true;
    }
    EXPECT_EQ(bits.at(0), true);
    EXPECT_EQ(bits.size(), 2);

    cc::vector<std::unique_ptr<int>> values;
    values.push_back(std::make_unique<int>(42));
    auto access = values.read();
    EXPECT_EQ(*access->front(), 42);
}

TEST(Vector, ConcurrentWritersPreserveAllUpdates) {
    cc::vector<int> values;
    std::barrier start(3);
    auto append = [&](int value) {
        start.arrive_and_wait();
        for (int i = 0; i < 500; ++i) {
            values.push_back(value);
        }
    };
    std::jthread first(append, 1);
    std::jthread second(append, 2);
    start.arrive_and_wait();
    first.join();
    second.join();

    auto access = values.read();
    EXPECT_EQ(std::ranges::count(*access, 1), 500);
    EXPECT_EQ(std::ranges::count(*access, 2), 500);
}

TEST(Sequence, PreservesOrderAndSplicesWhileHoldingBothLocks) {
    cc::array<int, 2> fixed(std::in_place, std::array{1, 2});
    EXPECT_EQ(fixed.at(1), 2);
    cc::deque<int> deque{2};
    deque.push_front(1);
    deque.push_back(3);
    EXPECT_EQ(deque.at(2), 3);

    cc::list<int> list{1, 4};
    cc::list<int> middle{2, 3};
    list.splice(1, middle);
    EXPECT_TRUE(middle.empty());
    {
        auto access = list.read();
        EXPECT_TRUE(std::ranges::equal(*access, std::array{1, 2, 3, 4}));
    }

    cc::forward_list<int> forward{3, 4};
    cc::forward_list<int> prefix{1, 2};
    forward.splice_after(std::nullopt, prefix);
    EXPECT_TRUE(prefix.empty());
    {
        auto access = forward.read();
        EXPECT_TRUE(std::ranges::equal(*access, std::array{1, 2, 3, 4}));
    }

    cc::string name{'a', 'b'};
    {
        auto access = name.write();
        access->append("c");
    }
    EXPECT_EQ(name.at(2), 'c');
}

template<class Unique, class Multi>
void check_sets() {
    Unique unique;
    Multi multi;
    EXPECT_TRUE(unique.insert(3));
    EXPECT_FALSE(unique.insert(3));
    multi.insert(3);
    multi.insert(3);
    unique.merge(multi);
    EXPECT_EQ(unique.count(3), 1);
    EXPECT_EQ(multi.count(3), 2);
    EXPECT_EQ(multi.erase(3), 2);
}

template<class Unique, class Multi>
void check_maps() {
    Unique unique;
    Multi multi;
    EXPECT_TRUE(unique.emplace(3, 7));
    EXPECT_FALSE(unique.emplace(3, 8));
    EXPECT_EQ(unique.at(3), 7);
    multi.emplace(3, 8);
    multi.emplace(3, 9);
    EXPECT_EQ(multi.count(3), 2);
    EXPECT_EQ(multi.erase(3), 2);
}

TEST(Associative, PreservesUniqueAndMultipleKeys) {
    check_sets<cc::set<int>, cc::multiset<int>>();
    check_sets<cc::unordered_set<int>, cc::unordered_multiset<int>>();
    check_maps<cc::map<int, int>, cc::multimap<int, int>>();
    check_maps<cc::unordered_map<int, int>, cc::unordered_multimap<int, int>>();
}

TEST(Adaptors, ExtractInTheirOwnOrder) {
    cc::stack<std::unique_ptr<int>> stack;
    stack.push(std::make_unique<int>(1));
    stack.push(std::make_unique<int>(2));
    EXPECT_EQ(**stack.try_pop(), 2);

    cc::queue<std::unique_ptr<int>> queue;
    queue.emplace(std::make_unique<int>(1));
    queue.push(std::make_unique<int>(2));
    EXPECT_EQ(**queue.try_pop(), 1);
    EXPECT_EQ(**queue.try_pop(), 2);
    EXPECT_FALSE(queue.try_pop());

    cc::priority_queue<int> priority;
    priority.push(1);
    priority.push(4);
    priority.push(2);
    EXPECT_EQ(priority.try_pop(), 4);
    EXPECT_EQ(priority.try_pop(), 2);
}

TEST(InplaceVector, RespectsFixedCapacityAndPreservesContentsOnOverflow) {
    cc::inplace_vector<int, 3> values{1, 3};
    {
        auto access = values.write();
        access->insert(access->cbegin() + 1, 2);
        EXPECT_TRUE(std::ranges::equal(*access, std::array{1, 2, 3}));
        EXPECT_EQ(access->capacity(), 3);
    }
    EXPECT_THROW(values.push_back(4), std::bad_alloc);
    EXPECT_EQ(values.size(), 3);
    cc::inplace_vector<int, 0> empty;
    EXPECT_TRUE(empty.empty());
    EXPECT_THROW(empty.emplace_back(1), std::bad_alloc);
}

TEST(Hive, ReusesVacantStorageAndPreservesOtherAddresses) {
    cc::hive<int> values;
    auto access = values.write();
    access->reserve(32);
    auto first = access->insert(7);
    auto second = access->insert(9);
    auto address = std::addressof(*second);
    const auto capacity = access->capacity();
    access->erase(first);
    access->insert(11);
    EXPECT_EQ(access->capacity(), capacity);
    EXPECT_EQ(std::addressof(*second), address);
    EXPECT_EQ(*second, 9);
}

TEST(Flat, MaintainsSortedKeysAndAlignedValues) {
    cc::flat_set<int> unique{3, 1, 3, 2};
    cc::flat_multiset<int> duplicated{3, 1, 3, 2};
    EXPECT_EQ(unique.count(3), 1);
    EXPECT_EQ(duplicated.count(3), 2);
    {
        auto access = unique.read();
        EXPECT_TRUE(std::ranges::equal(*access, std::array{1, 2, 3}));
    }
    check_maps<cc::flat_map<int, int>, cc::flat_multimap<int, int>>();

    cc::flat_map<int, std::unique_ptr<int>> map;
    {
        auto access = map.write();
        access->try_emplace(3, std::make_unique<int>(30));
        access->try_emplace(1, std::make_unique<int>(10));
        access->try_emplace(2, std::make_unique<int>(20));
        (*access)[2] = std::make_unique<int>(21);
        EXPECT_EQ(access->begin()->first, 1);
        EXPECT_EQ(*std::next(access->begin())->second, 21);
        EXPECT_EQ(access->rbegin()->first, 3);
    }
    EXPECT_EQ(map.erase(2), 1);
    auto access = map.read();
    EXPECT_EQ(access->keys().size(), access->values().size());
    EXPECT_EQ(*access->at(3), 30);
}

TEST(Locking, AllowsConcurrentReadersAndBlocksWritersDuringTraversal) {
    using namespace std::chrono_literals;
    cc::vector<int> values{1, 2, 3};
    std::future<int> reader;
    std::future<void> writer;
    std::latch writer_started(1);
    {
        auto access = values.read();
        reader = std::async(std::launch::async, [&] { return values.at(0); });
        EXPECT_EQ(reader.wait_for(2s), std::future_status::ready);
        writer = std::async(std::launch::async, [&] {
            writer_started.count_down();
            values.push_back(4);
        });
        writer_started.wait();
        EXPECT_EQ(writer.wait_for(30ms), std::future_status::timeout);
        EXPECT_TRUE(std::ranges::equal(*access, std::array{1, 2, 3}));
    }
    EXPECT_EQ(reader.get(), 1);
    writer.get();
    EXPECT_EQ(values.size(), 4);
}

TEST(Locking, PublishesCompoundChangesTogether) {
    using namespace std::chrono_literals;
    cc::map<int, int> values{{1, 0}, {2, 0}};
    std::future<std::pair<int, int>> result;
    std::latch reader_started(1);
    {
        auto access = values.write();
        access->at(1) = 10;
        result = std::async(std::launch::async, [&] {
            reader_started.count_down();
            auto read = values.read();
            return std::pair{read->at(1), read->at(2)};
        });
        reader_started.wait();
        EXPECT_EQ(result.wait_for(30ms), std::future_status::timeout);
        access->at(2) = 20;
    }
    EXPECT_EQ(result.get(), (std::pair{10, 20}));
}

TEST(Locking, OppositeSwapsAndAssignmentsComplete) {
    cc::vector<int> first{1, 2};
    cc::vector<int> second{3, 4};
    std::barrier start(3);
    auto exchange = [&](cc::vector<int>& a, cc::vector<int>& b) {
        start.arrive_and_wait();
        for (int attempt = 0; attempt < 200; ++attempt) {
            swap(a, b);
        }
    };
    {
        std::jthread forward(exchange, std::ref(first), std::ref(second));
        std::jthread reverse(exchange, std::ref(second), std::ref(first));
        start.arrive_and_wait();
    }
    EXPECT_EQ(first.at(0), 1);
    EXPECT_EQ(second.at(0), 3);

    std::barrier assignment_start(3);
    auto copy = [&](cc::vector<int>& target, const cc::vector<int>& source) {
        assignment_start.arrive_and_wait();
        target = source;
    };
    {
        std::jthread forward(copy, std::ref(first), std::cref(second));
        std::jthread reverse(copy, std::ref(second), std::cref(first));
        assignment_start.arrive_and_wait();
    }
    EXPECT_EQ(first.at(0), second.at(0));
    EXPECT_EQ(first.size(), 2);
}

TEST(Locking, ReleasesExclusiveAccessOnExceptions) {
    cc::vector<int> values{1};
    EXPECT_THROW(
        {
            auto access = values.write();
            access->at(8) = 5;
        },
        std::out_of_range
    );
    values.push_back(2);
    EXPECT_EQ(values.at(1), 2);
}

TEST(Adaptors, ConcurrentTryPopDeliversEachElementOnce) {
    cc::queue<int> queue;
    for (int value = 0; value < 500; ++value) {
        queue.push(value);
    }
    std::barrier start(3);
    auto drain = [&](std::vector<int>& results) {
        start.arrive_and_wait();
        while (auto value = queue.try_pop()) {
            results.push_back(*value);
        }
    };
    std::vector<int> left;
    std::vector<int> right;
    {
        std::jthread one(drain, std::ref(left));
        std::jthread two(drain, std::ref(right));
        start.arrive_and_wait();
    }
    left.insert(left.end(), right.begin(), right.end());
    std::ranges::sort(left);
    EXPECT_TRUE(std::ranges::equal(left, std::views::iota(0, 500)));
}

namespace {
struct FailingValue {
    int value;

    explicit FailingValue(int next) : value(next) {
        if (next < 0) {
            throw std::invalid_argument("negative value");
        }
    }
};
}

TEST(Flat, InsertionExceptionLeavesKeysAndValuesConsistent) {
    cc::flat_map<int, FailingValue> values;
    {
        auto access = values.write();
        access->try_emplace(2, 20);
        EXPECT_THROW(access->try_emplace(1, -1), std::invalid_argument);
        EXPECT_EQ(access->keys().size(), access->values().size());
        EXPECT_FALSE(access->contains(1));
    }
    {
        auto access = values.write();
        EXPECT_TRUE(access->try_emplace(1, 10).second);
        EXPECT_EQ(access->at(1).value, 10);
    }
}

TEST(InplaceVector, DestroysConstructedElementsWhenOverflowing) {
    const auto value = std::make_shared<int>(7);
    cc::inplace_vector<std::shared_ptr<int>, 1> values;
    values.push_back(value);
    EXPECT_EQ(value.use_count(), 2);
    EXPECT_THROW(values.push_back(value), std::bad_alloc);
    EXPECT_EQ(value.use_count(), 2);
    values.clear();
    EXPECT_EQ(value.use_count(), 1);
}

TEST(Hive, SplicesWholeBlocksAndReshapesWithinNewLimits) {
    cc::hive<int> source(std::in_place, cc::hive_limits{8, 8});
    cc::hive<int> destination(std::in_place, cc::hive_limits{8, 8});
    source.insert(2);
    source.insert(3);
    destination.insert(1);
    destination.splice(source);
    EXPECT_TRUE(source.empty());
    EXPECT_EQ(destination.size(), 3);

    auto access = destination.write();
    access->reshape({16, 16});
    EXPECT_EQ(access->block_capacity_limits().min, 16);
    EXPECT_EQ(access->size(), 3);
    EXPECT_EQ(std::ranges::count(*access, 3), 1);
}
