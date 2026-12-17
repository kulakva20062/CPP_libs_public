#pragma once

#include <algorithm>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <list>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cpp_libs::concurrent::detail {

struct hive_limits {
    std::size_t min;
    std::size_t max;
};

template<class T, class Allocator>
class hive_storage {
    struct block;
    struct slot;
    template<class Item>
    using rebind = std::allocator_traits<Allocator>::template rebind_alloc<Item>;
    using links = std::list<slot*, rebind<slot*>>;

    struct slot {
        std::optional<T> value;
        block* owner = nullptr;
        typename links::iterator link;
    };

    struct block {
        std::vector<slot, rebind<slot>> slots;
        std::size_t active = 0;

        block(std::size_t count, const Allocator& allocator) : slots(count, rebind<slot>(allocator)) {}
        block(const block&) = default;
        block& operator=(const block&) = default;
    };

    using blocks = std::list<block, rebind<block>>;
    blocks blocks_;
    links active_;
    links available_;
    hive_limits limits_ = block_capacity_default_limits();

    void add_block(std::size_t count) {
        const auto allocator = get_allocator();
        blocks_.emplace_back(count, allocator);
        auto& current = blocks_.back();
        try {
            links pending{rebind<slot*>(allocator)};
            for (auto& entry : current.slots) {
                entry.owner = &current;
                entry.link = pending.insert(pending.end(), &entry);
            }
            available_.splice(available_.end(), pending);
        } catch (...) {
            blocks_.pop_back();
            throw;
        }
    }

    static hive_limits checked_limits(hive_limits limits) {
        if (!is_within_hard_limits(limits)) {
            throw std::length_error("hive block limits");
        }
        return limits;
    }

    static bool within(std::size_t count, hive_limits limits) {
        return limits.min <= count && count <= limits.max;
    }

    template<bool Const>
    class slot_iterator {
        friend class hive_storage;
        template<bool> friend class slot_iterator;

        using base_iterator = std::conditional_t<Const, typename links::const_iterator, typename links::iterator>;
        base_iterator position_{};

        explicit slot_iterator(base_iterator position) : position_(position) {}

    public:
        using iterator_concept = std::bidirectional_iterator_tag;
        using iterator_category = std::bidirectional_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using reference = std::conditional_t<Const, const T&, T&>;
        using pointer = std::conditional_t<Const, const T*, T*>;

        slot_iterator() = default;
        template<bool Other>
            requires (Const && !Other)
        slot_iterator(slot_iterator<Other> other) : position_(other.position_) {}

        reference operator*() const { return *(*position_)->value; }
        pointer operator->() const { return std::addressof(operator*()); }
        slot_iterator& operator++() { ++position_; return *this; }
        slot_iterator operator++(int) { auto old = *this; ++*this; return old; }
        slot_iterator& operator--() { --position_; return *this; }
        slot_iterator operator--(int) { auto old = *this; --*this; return old; }

        template<bool Other>
        bool operator==(const slot_iterator<Other>& other) const { return position_ == other.position_; }
    };

public:
    using value_type = T;
    using allocator_type = Allocator;
    using size_type = typename links::size_type;
    using difference_type = typename links::difference_type;
    using reference = T&;
    using const_reference = const T&;
    using iterator = slot_iterator<false>;
    using const_iterator = slot_iterator<true>;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    hive_storage() : hive_storage(Allocator{}) {}
    explicit hive_storage(const Allocator& allocator)
        : blocks_(rebind<block>(allocator)), active_(rebind<slot*>(allocator)), available_(rebind<slot*>(allocator)) {}

    explicit hive_storage(hive_limits limits, const Allocator& allocator = Allocator{})
        : hive_storage(allocator) { limits_ = checked_limits(limits); }

    hive_storage(std::initializer_list<T> values, const Allocator& allocator = Allocator{})
        : hive_storage(values.begin(), values.end(), allocator) {}

    template<std::input_iterator Iterator>
    hive_storage(Iterator first, Iterator last, const Allocator& allocator = Allocator{})
        : hive_storage(allocator) { insert(first, last); }

    template<std::ranges::input_range Range>
    hive_storage(std::from_range_t, Range&& range, const Allocator& allocator = Allocator{})
        : hive_storage(allocator) { insert_range(range); }

    explicit hive_storage(size_type count, const Allocator& allocator = Allocator{})
        : hive_storage(allocator) { resize(count); }

    hive_storage(size_type count, const T& value, const Allocator& allocator = Allocator{})
        : hive_storage(allocator) { insert(count, value); }

    hive_storage(const hive_storage& other) requires std::is_copy_constructible_v<T>
        : hive_storage(other, std::allocator_traits<Allocator>::select_on_container_copy_construction(
              other.get_allocator())) {}

    hive_storage(const hive_storage& other, const Allocator& allocator)
        : hive_storage(other.limits_, allocator) { insert(other.begin(), other.end()); }

    hive_storage(hive_storage&&) = default;

    hive_storage(hive_storage&& other, const Allocator& allocator)
        : hive_storage(other.limits_, allocator) {
        if (get_allocator() == other.get_allocator()) {
            swap(other);
        } else {
            reserve(other.size());
            insert(std::make_move_iterator(other.begin()), std::make_move_iterator(other.end()));
            other.clear();
        }
    }

    hive_storage& operator=(const hive_storage& other) {
        if (this != &other) {
            if constexpr (std::allocator_traits<Allocator>::propagate_on_container_copy_assignment::value) {
                if (get_allocator() != other.get_allocator()) {
                    reset();
                    // Copy assignment propagates even when move assignment does not.
                    const blocks empty_blocks{rebind<block>(other.get_allocator())};
                    const links empty_links{rebind<slot*>(other.get_allocator())};
                    blocks_ = empty_blocks;
                    active_ = empty_links;
                    available_ = empty_links;
                }
            }
            hive_storage replacement(other, get_allocator());
            swap(replacement);
        }
        return *this;
    }

    hive_storage& operator=(hive_storage&& other) {
        if (this != &other) {
            if constexpr (std::allocator_traits<Allocator>::propagate_on_container_move_assignment::value) {
                reset();
                blocks_ = std::move(other.blocks_);
                active_ = std::move(other.active_);
                available_ = std::move(other.available_);
                limits_ = other.limits_;
            } else {
                hive_storage replacement(std::move(other), get_allocator());
                swap(replacement);
            }
        }
        return *this;
    }

    hive_storage& operator=(std::initializer_list<T> values) {
        assign(values.begin(), values.end());
        return *this;
    }

    allocator_type get_allocator() const { return Allocator(blocks_.get_allocator()); }

    [[nodiscard]] bool empty() const noexcept { return active_.empty(); }
    [[nodiscard]] size_type size() const noexcept { return active_.size(); }
    [[nodiscard]] size_type max_size() const noexcept { return active_.max_size(); }
    [[nodiscard]] size_type capacity() const noexcept { return active_.size() + available_.size(); }

    static constexpr hive_limits block_capacity_hard_limits() noexcept { return {1, 65535}; }
    static constexpr hive_limits block_capacity_default_limits() noexcept { return {8, 1024}; }
    static constexpr bool is_within_hard_limits(hive_limits limits) noexcept {
        const auto hard = block_capacity_hard_limits();
        return hard.min <= limits.min && limits.min <= limits.max && limits.max <= hard.max;
    }
    hive_limits block_capacity_limits() const noexcept { return limits_; }

    void reshape(hive_limits limits) {
        checked_limits(limits);
        if (std::ranges::all_of(blocks_, [limits](const block& entry) {
                return within(entry.slots.size(), limits);
            })) {
            limits_ = limits;
            return;
        }
        hive_storage replacement(limits, get_allocator());
        replacement.reserve(size());
        for (auto& value : *this) {
            replacement.emplace(std::move_if_noexcept(value));
        }
        swap(replacement);
    }

    void reserve(size_type count) {
        if (count > max_size()) {
            throw std::length_error("hive capacity");
        }
        while (capacity() < count) {
            const auto extra = std::clamp(count - capacity(), limits_.min, limits_.max);
            add_block(extra);
        }
    }

    void trim_capacity(size_type count = 0) noexcept {
        for (auto current = blocks_.begin(); current != blocks_.end();) {
            if (current->active == 0 && capacity() - current->slots.size() >= count) {
                for (auto& entry : current->slots) {
                    available_.erase(entry.link);
                }
                current = blocks_.erase(current);
            } else {
                ++current;
            }
        }
    }

    void shrink_to_fit() {
        trim_capacity();
        if constexpr (std::is_move_constructible_v<T> || std::is_copy_constructible_v<T>) {
            if (capacity() == size()) {
                return;
            }
            hive_storage replacement(limits_, get_allocator());
            replacement.reserve(size());
            if (replacement.capacity() < capacity()) {
                for (auto& value : *this) {
                    replacement.emplace(std::move_if_noexcept(value));
                }
                swap(replacement);
            }
        }
    }

    iterator begin() noexcept { return iterator(active_.begin()); }
    const_iterator begin() const noexcept { return const_iterator(active_.begin()); }
    const_iterator cbegin() const noexcept { return begin(); }
    iterator end() noexcept { return iterator(active_.end()); }
    const_iterator end() const noexcept { return const_iterator(active_.end()); }
    const_iterator cend() const noexcept { return end(); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crend() const noexcept { return rend(); }

    template<class... Args>
    iterator emplace(Args&&... args) {
        const bool needs_block = available_.empty();
        if (needs_block) {
            const auto next = blocks_.empty() ? limits_.min
                : std::clamp(blocks_.back().slots.size() * 2, limits_.min, limits_.max);
            add_block(next);
        }
        const auto position = available_.begin();
        auto& entry = **position;
        try {
            entry.value.emplace(std::forward<Args>(args)...);
        } catch (...) {
            if (needs_block) {
                for (auto& item : blocks_.back().slots) {
                    available_.erase(item.link);
                }
                blocks_.pop_back();
            }
            throw;
        }
        ++entry.owner->active;
        active_.splice(active_.end(), available_, position);
        return iterator(position);
    }

    iterator insert(const T& value) { return emplace(value); }
    iterator insert(T&& value) { return emplace(std::move(value)); }
    iterator insert(const_iterator, const T& value) { return insert(value); }
    iterator insert(const_iterator, T&& value) { return insert(std::move(value)); }

    void insert(size_type count, const T& value) {
        while (count != 0) {
            emplace(value);
            --count;
        }
    }

    template<std::input_iterator Iterator>
    void insert(Iterator first, Iterator last) {
        for (; first != last; ++first) {
            emplace(*first);
        }
    }

    void insert(std::initializer_list<T> values) { insert(values.begin(), values.end()); }

    template<std::ranges::input_range Range>
    void insert_range(Range&& range) {
        for (auto&& value : range) {
            emplace(std::forward<decltype(value)>(value));
        }
    }

    iterator erase(const_iterator position) {
        auto next = active_.erase(position.position_, position.position_);
        auto current = next++;
        auto& entry = **current;
        entry.value.reset();
        --entry.owner->active;
        available_.splice(available_.begin(), active_, current);
        return iterator(next);
    }

    iterator erase(const_iterator first, const_iterator last) {
        while (first != last) {
            first = erase(first);
        }
        return iterator(active_.erase(last.position_, last.position_));
    }

    void clear() noexcept { erase(cbegin(), cend()); }

    void resize(size_type count) {
        while (size() > count) {
            erase(std::prev(cend()));
        }
        while (size() < count) {
            emplace();
        }
    }

    void resize(size_type count, const T& value) {
        while (size() > count) {
            erase(std::prev(cend()));
        }
        if (size() < count) {
            insert(count - size(), value);
        }
    }

    template<std::input_iterator Iterator>
    void assign(Iterator first, Iterator last) {
        clear();
        insert(first, last);
    }

    void assign(size_type count, const T& value) {
        clear();
        insert(count, value);
    }

    void assign(std::initializer_list<T> values) { assign(values.begin(), values.end()); }

    template<std::ranges::input_range Range>
    void assign_range(Range&& range) {
        clear();
        insert_range(std::forward<Range>(range));
    }

    template<class Predicate = std::equal_to<T>>
    size_type unique(Predicate equivalent = Predicate{}) {
        if (empty()) {
            return 0;
        }
        auto previous = begin();
        auto current = std::next(previous);
        size_type removed = 0;
        while (current != end()) {
            if (std::invoke(equivalent, *previous, *current)) {
                current = erase(current);
                ++removed;
            } else {
                previous = current++;
            }
        }
        return removed;
    }

    template<class Compare = std::less<T>>
    void sort(Compare compare = Compare{}) {
        active_.sort([&](const slot* a, const slot* b) { return std::invoke(compare, *a->value, *b->value); });
    }

    iterator get_iterator(const T* value) {
        return std::ranges::find_if(*this, [value](const T& element) { return std::addressof(element) == value; });
    }

    const_iterator get_iterator(const T* value) const {
        return std::ranges::find_if(*this, [value](const T& element) { return std::addressof(element) == value; });
    }

    void splice(hive_storage& other) {
        if (this == &other) {
            return;
        }
        for (const auto& entry : other.blocks_) {
            if (entry.active != 0 && !within(entry.slots.size(), limits_)) {
                throw std::length_error("hive splice block limits");
            }
        }
        active_.splice(active_.end(), other.active_);
        for (auto current = other.blocks_.begin(); current != other.blocks_.end();) {
            const auto entry = current++;
            if (entry->active != 0) {
                for (auto& item : entry->slots) {
                    if (!item.value) {
                        available_.splice(available_.end(), other.available_, item.link);
                    }
                }
                blocks_.splice(blocks_.end(), other.blocks_, entry);
            }
        }
    }

    void splice(hive_storage&& other) { splice(other); }

    void swap(hive_storage& other) {
        blocks_.swap(other.blocks_);
        active_.swap(other.active_);
        available_.swap(other.available_);
        std::swap(limits_, other.limits_);
    }

private:
    void reset() noexcept {
        active_.clear();
        available_.clear();
        blocks_.clear();
    }
};

} // namespace cpp_libs::concurrent::detail
