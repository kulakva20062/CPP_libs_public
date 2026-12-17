#pragma once

#include <algorithm>
#include <compare>
#include <concepts>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace cpp_libs::concurrent::detail {

#if CPP_LIBS_HAS_STD_FLAT_MAP || CPP_LIBS_HAS_STD_FLAT_SET
using std::sorted_equivalent_t;
using std::sorted_unique_t;
#else
struct sorted_unique_t { explicit sorted_unique_t() = default; };
struct sorted_equivalent_t { explicit sorted_equivalent_t() = default; };
#endif

template<class Key, class Compare, class Container, bool Multi>
class flat_set_storage {
    Container keys_;
    [[no_unique_address]] Compare compare_{};

public:
    using key_type = Key;
    using value_type = Key;
    using key_compare = Compare;
    using value_compare = Compare;
    using container_type = Container;
    using size_type = Container::size_type;
    using difference_type = Container::difference_type;
    using iterator = Container::const_iterator;
    using const_iterator = iterator;
    using reference = const value_type&;
    using const_reference = reference;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = reverse_iterator;

    flat_set_storage() = default;
    explicit flat_set_storage(const Compare& compare) : compare_(compare) {}
    explicit flat_set_storage(Container keys, const Compare& compare = Compare{})
        : flat_set_storage(compare) {
        insert(std::make_move_iterator(keys.begin()), std::make_move_iterator(keys.end()));
    }

    flat_set_storage(std::initializer_list<Key> values, const Compare& compare = Compare{})
        : flat_set_storage(values.begin(), values.end(), compare) {}

    template<std::input_iterator Iterator>
    flat_set_storage(Iterator first, Iterator last, const Compare& compare = Compare{})
        : flat_set_storage(compare) { insert(first, last); }

    template<std::ranges::input_range Range>
    flat_set_storage(std::from_range_t, Range&& range, const Compare& compare = Compare{})
        : flat_set_storage(compare) { insert_range(std::forward<Range>(range)); }

    using sorted_tag = std::conditional_t<Multi, sorted_equivalent_t, sorted_unique_t>;

    flat_set_storage(sorted_tag, Container keys, const Compare& compare = Compare{})
        : keys_(std::move(keys)), compare_(compare) {}

    [[nodiscard]] bool empty() const noexcept { return keys_.empty(); }
    [[nodiscard]] size_type size() const noexcept { return keys_.size(); }
    [[nodiscard]] size_type max_size() const noexcept { return keys_.max_size(); }
    key_compare key_comp() const { return compare_; }
    value_compare value_comp() const { return key_comp(); }

    iterator begin() const noexcept { return keys_.cbegin(); }
    iterator end() const noexcept { return keys_.cend(); }
    const_iterator cbegin() const noexcept { return begin(); }
    const_iterator cend() const noexcept { return end(); }
    reverse_iterator rbegin() const noexcept { return reverse_iterator(end()); }
    reverse_iterator rend() const noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    const_reverse_iterator crend() const noexcept { return rend(); }

    template<class K>
    iterator lower_bound(const K& key) const {
        return std::lower_bound(begin(), end(), key, std::cref(compare_));
    }

    template<class K>
    iterator upper_bound(const K& key) const {
        return std::upper_bound(begin(), end(), key, std::cref(compare_));
    }

    template<class K>
    std::pair<iterator, iterator> equal_range(const K& key) const {
        return std::equal_range(begin(), end(), key, std::cref(compare_));
    }

    template<class K>
    iterator find(const K& key) const {
        auto position = lower_bound(key);
        return position != end() && !std::invoke(compare_, key, *position) ? position : end();
    }

    template<class K>
    bool contains(const K& key) const { return find(key) != end(); }

    template<class K>
    size_type count(const K& key) const {
        const auto [first, last] = equal_range(key);
        return static_cast<size_type>(last - first);
    }

    template<class... Args>
    auto emplace(Args&&... args) {
        Key key(std::forward<Args>(args)...);
        if constexpr (Multi) {
            return insert_at(upper_bound(key), std::move(key));
        } else {
            auto position = lower_bound(key);
            if (position != end() && !std::invoke(compare_, key, *position)) {
                return std::pair{position, false};
            }
            return std::pair{insert_at(position, std::move(key)), true};
        }
    }

    auto insert(const Key& key) { return emplace(key); }
    auto insert(Key&& key) { return emplace(std::move(key)); }

    template<std::input_iterator Iterator>
    void insert(Iterator first, Iterator last) {
        for (; first != last; ++first) {
            emplace(*first);
        }
    }

    void insert(std::initializer_list<Key> values) { insert(values.begin(), values.end()); }

    template<std::ranges::input_range Range>
    void insert_range(Range&& range) {
        for (auto&& key : range) {
            emplace(std::forward<decltype(key)>(key));
        }
    }

    iterator erase(const_iterator position) { return erase(position, position + 1); }

    iterator erase(const_iterator first, const_iterator last) {
        try {
            return keys_.erase(first, last);
        } catch (...) {
            clear();
            throw;
        }
    }

    size_type erase(const Key& key) {
        const auto [first, last] = equal_range(key);
        const auto removed = static_cast<size_type>(last - first);
        erase(first, last);
        return removed;
    }

    void clear() noexcept { keys_.clear(); }

    Container extract() && {
        Container result = std::move(keys_);
        clear();
        return result;
    }

    void replace(Container&& keys) {
        try {
            keys_ = std::move(keys);
        } catch (...) {
            clear();
            throw;
        }
    }

    void swap(flat_set_storage& other) {
        try {
            using std::swap;
            swap(compare_, other.compare_);
            keys_.swap(other.keys_);
        } catch (...) {
            clear();
            other.clear();
            throw;
        }
    }

private:
    iterator insert_at(const_iterator where, Key&& key) {
        try {
            return keys_.emplace(where, std::move(key));
        } catch (...) {
            clear();
            throw;
        }
    }
};

template<class Key, class Mapped, class Compare, class KeyContainer, class MappedContainer, bool Multi>
class flat_map_storage {
    using index_type = KeyContainer::difference_type;

    KeyContainer keys_;
    MappedContainer values_;
    [[no_unique_address]] Compare compare_{};

    template<bool Const>
    class position_iterator {
        friend class flat_map_storage;
        template<bool> friend class position_iterator;
        using owner_type = std::conditional_t<Const, const flat_map_storage, flat_map_storage>;

        owner_type* owner_ = nullptr;
        index_type index_ = 0;

        position_iterator(owner_type* owner, index_type index) : owner_(owner), index_(index) {}

    public:
        using iterator_category = std::random_access_iterator_tag;
        using iterator_concept = std::random_access_iterator_tag;
        using difference_type = index_type;
        using value_type = std::pair<Key, Mapped>;
        using reference = std::pair<typename KeyContainer::const_reference,
            std::conditional_t<Const, typename MappedContainer::const_reference, typename MappedContainer::reference>>;

        class arrow_proxy {
            reference reference_;
        public:
            explicit arrow_proxy(reference value) : reference_(value) {}
            const reference* operator->() const { return &reference_; }
        };
        using pointer = arrow_proxy;

        position_iterator() = default;
        template<bool Other>
            requires (Const && !Other)
        position_iterator(position_iterator<Other> other) : owner_(other.owner_), index_(other.index_) {}

        reference operator*() const { return {std::as_const(owner_->keys_)[index_], owner_->values_[index_]}; }
        pointer operator->() const { return pointer(operator*()); }
        reference operator[](difference_type count) const { return *(*this + count); }

        position_iterator& operator++() { ++index_; return *this; }
        position_iterator operator++(int) { auto old = *this; ++*this; return old; }
        position_iterator& operator--() { --index_; return *this; }
        position_iterator operator--(int) { auto old = *this; --*this; return old; }
        position_iterator& operator+=(difference_type count) { index_ += count; return *this; }
        position_iterator& operator-=(difference_type count) { index_ -= count; return *this; }

        friend position_iterator operator+(position_iterator it, difference_type n) { return it += n; }
        friend position_iterator operator+(difference_type n, position_iterator it) { return it += n; }
        friend position_iterator operator-(position_iterator it, difference_type n) { return it -= n; }

        template<bool Other>
        difference_type operator-(const position_iterator<Other>& other) const { return index_ - other.index_; }

        template<bool Other>
        bool operator==(const position_iterator<Other>& other) const {
            return owner_ == other.owner_ && index_ == other.index_;
        }

        template<bool Other>
        auto operator<=>(const position_iterator<Other>& other) const { return index_ <=> other.index_; }
    };

public:
    using key_type = Key;
    using mapped_type = Mapped;
    using value_type = std::pair<Key, Mapped>;
    using key_compare = Compare;
    using key_container_type = KeyContainer;
    using mapped_container_type = MappedContainer;
    using size_type = KeyContainer::size_type;
    using difference_type = index_type;
    using iterator = position_iterator<false>;
    using const_iterator = position_iterator<true>;
    using reference = iterator::reference;
    using const_reference = const_iterator::reference;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    struct containers { KeyContainer keys; MappedContainer values; };

    class value_compare {
        friend class flat_map_storage;
        Compare compare_;
        explicit value_compare(Compare compare) : compare_(std::move(compare)) {}
    public:
        template<class Left, class Right>
        bool operator()(const Left& left, const Right& right) const {
            return std::invoke(compare_, left.first, right.first);
        }
    };

    flat_map_storage() = default;
    explicit flat_map_storage(const Compare& compare) : compare_(compare) {}

    flat_map_storage(KeyContainer keys, MappedContainer values, const Compare& compare = Compare{})
        : flat_map_storage(compare) {
        check_sizes(keys, values);
        for (size_type index = 0; index < keys.size(); ++index) {
            emplace(std::move(keys[index]), std::move(values[index]));
        }
    }

    using sorted_tag = std::conditional_t<Multi, sorted_equivalent_t, sorted_unique_t>;
    flat_map_storage(sorted_tag, KeyContainer keys, MappedContainer values, const Compare& comp = Compare{})
        : keys_(std::move(keys)), values_(std::move(values)), compare_(comp) { check_sizes(keys_, values_); }

    flat_map_storage(std::initializer_list<value_type> values, const Compare& compare = Compare{})
        : flat_map_storage(values.begin(), values.end(), compare) {}

    template<std::input_iterator Iterator>
    flat_map_storage(Iterator first, Iterator last, const Compare& compare = Compare{})
        : flat_map_storage(compare) { insert(first, last); }

    template<std::ranges::input_range Range>
    flat_map_storage(std::from_range_t, Range&& range, const Compare& compare = Compare{})
        : flat_map_storage(compare) { insert_range(std::forward<Range>(range)); }

    flat_map_storage(const flat_map_storage&) = default;

    flat_map_storage(flat_map_storage&& other) try
        : keys_(std::move(other.keys_)), values_(std::move(other.values_)), compare_(std::move(other.compare_)) {
        other.clear();
    } catch (...) {
        other.clear();
        throw;
    }

    flat_map_storage& operator=(const flat_map_storage& other) {
        if (this != &other) {
            try {
                compare_ = other.compare_;
                keys_ = other.keys_;
                values_ = other.values_;
            } catch (...) {
                clear();
                throw;
            }
        }
        return *this;
    }

    flat_map_storage& operator=(flat_map_storage&& other) {
        if (this != &other) {
            try {
                compare_ = std::move(other.compare_);
                keys_ = std::move(other.keys_);
                values_ = std::move(other.values_);
            } catch (...) {
                clear();
                other.clear();
                throw;
            }
            other.clear();
        }
        return *this;
    }

    [[nodiscard]] bool empty() const noexcept { return keys_.empty(); }
    [[nodiscard]] size_type size() const noexcept { return keys_.size(); }
    [[nodiscard]] size_type max_size() const noexcept {
        return std::min(keys_.max_size(), static_cast<size_type>(values_.max_size()));
    }

    key_compare key_comp() const { return compare_; }
    value_compare value_comp() const { return value_compare(compare_); }
    const KeyContainer& keys() const noexcept { return keys_; }
    const MappedContainer& values() const noexcept { return values_; }

    iterator begin() noexcept { return iterator(this, 0); }
    iterator end() noexcept { return iterator(this, static_cast<difference_type>(size())); }
    const_iterator begin() const noexcept { return const_iterator(this, 0); }
    const_iterator end() const noexcept { return const_iterator(this, static_cast<difference_type>(size())); }
    const_iterator cbegin() const noexcept { return begin(); }
    const_iterator cend() const noexcept { return end(); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    const_reverse_iterator crend() const noexcept { return rend(); }

    template<class K>
    iterator lower_bound(const K& key) { return iterator(this, lower_index(key)); }
    template<class K>
    const_iterator lower_bound(const K& key) const { return const_iterator(this, lower_index(key)); }
    template<class K>
    iterator upper_bound(const K& key) { return iterator(this, upper_index(key)); }
    template<class K>
    const_iterator upper_bound(const K& key) const { return const_iterator(this, upper_index(key)); }

    template<class K>
    std::pair<iterator, iterator> equal_range(const K& key) { return {lower_bound(key), upper_bound(key)}; }
    template<class K>
    std::pair<const_iterator, const_iterator> equal_range(const K& key) const {
        return {lower_bound(key), upper_bound(key)};
    }

    template<class K>
    iterator find(const K& key) {
        const auto index = lower_index(key);
        return matches(index, key) ? iterator(this, index) : end();
    }

    template<class K>
    const_iterator find(const K& key) const {
        const auto index = lower_index(key);
        return matches(index, key) ? const_iterator(this, index) : end();
    }

    template<class K>
    bool contains(const K& key) const { return find(key) != end(); }

    template<class K>
    size_type count(const K& key) const { return static_cast<size_type>(upper_index(key) - lower_index(key)); }

    decltype(auto) at(const Key& key) requires (!Multi) { return values_[checked_index(key)]; }
    decltype(auto) at(const Key& key) const requires (!Multi) { return values_[checked_index(key)]; }

    decltype(auto) operator[](const Key& key) requires (!Multi) { return try_emplace(key).first->second; }
    decltype(auto) operator[](Key&& key) requires (!Multi) { return try_emplace(std::move(key)).first->second; }

    template<class K, class... Args>
        requires (!Multi && std::constructible_from<Key, K> && std::constructible_from<Mapped, Args...>)
    std::pair<iterator, bool> try_emplace(K&& key, Args&&... args) {
        const auto index = lower_index(key);
        if (matches(index, key)) {
            return {iterator(this, index), false};
        }
        return {insert_at(index, std::forward<K>(key), std::forward<Args>(args)...), true};
    }

    template<class K, class Value>
        requires (!Multi)
    std::pair<iterator, bool> insert_or_assign(K&& key, Value&& value) {
        const auto index = lower_index(key);
        if (matches(index, key)) {
            values_[index] = std::forward<Value>(value);
            return {iterator(this, index), false};
        }
        return {insert_at(index, std::forward<K>(key), std::forward<Value>(value)), true};
    }

    template<class... Args>
    auto emplace(Args&&... args) {
        value_type value(std::forward<Args>(args)...);
        if constexpr (Multi) {
            return insert_at(upper_index(value.first), std::move(value.first), std::move(value.second));
        } else {
            return try_emplace(std::move(value.first), std::move(value.second));
        }
    }

    auto insert(const value_type& value) { return emplace(value); }
    auto insert(value_type&& value) { return emplace(std::move(value)); }

    template<std::input_iterator Iterator>
    void insert(Iterator first, Iterator last) {
        for (; first != last; ++first) {
            emplace(*first);
        }
    }

    void insert(std::initializer_list<value_type> values) { insert(values.begin(), values.end()); }

    template<std::ranges::input_range Range>
    void insert_range(Range&& range) {
        for (auto&& value : range) {
            emplace(std::forward<decltype(value)>(value));
        }
    }

    iterator erase(const_iterator position) { return erase(position, position + 1); }

    iterator erase(const_iterator first, const_iterator last) {
        try {
            keys_.erase(keys_.cbegin() + first.index_, keys_.cbegin() + last.index_);
            values_.erase(values_.cbegin() + first.index_, values_.cbegin() + last.index_);
        } catch (...) {
            clear();
            throw;
        }
        return iterator(this, first.index_);
    }

    size_type erase(const Key& key) {
        const auto [first, last] = equal_range(key);
        const auto removed = static_cast<size_type>(last - first);
        erase(first, last);
        return removed;
    }

    void clear() noexcept {
        keys_.clear();
        values_.clear();
    }

    containers extract() && {
        try {
            containers result{std::move(keys_), std::move(values_)};
            clear();
            return result;
        } catch (...) {
            clear();
            throw;
        }
    }

    void replace(KeyContainer&& keys, MappedContainer&& values) {
        check_sizes(keys, values);
        try {
            keys_ = std::move(keys);
            values_ = std::move(values);
        } catch (...) {
            clear();
            throw;
        }
    }

    void swap(flat_map_storage& other) {
        try {
            using std::swap;
            swap(compare_, other.compare_);
            keys_.swap(other.keys_);
            values_.swap(other.values_);
        } catch (...) {
            clear();
            other.clear();
            throw;
        }
    }

private:
    static void check_sizes(const KeyContainer& keys, const MappedContainer& values) {
        if (keys.size() != values.size()) {
            throw std::invalid_argument("flat_map key and value counts");
        }
    }

    template<class K>
    index_type lower_index(const K& key) const {
        return std::lower_bound(keys_.cbegin(), keys_.cend(), key, std::cref(compare_)) - keys_.cbegin();
    }

    template<class K>
    index_type upper_index(const K& key) const {
        return std::upper_bound(keys_.cbegin(), keys_.cend(), key, std::cref(compare_)) - keys_.cbegin();
    }

    template<class K>
    bool matches(index_type index, const K& key) const {
        return index != static_cast<index_type>(size()) && !std::invoke(compare_, key, keys_[index]);
    }

    index_type checked_index(const Key& key) const {
        const auto index = lower_index(key);
        if (!matches(index, key)) {
            throw std::out_of_range("flat_map key");
        }
        return index;
    }

    template<class K, class... Args>
    iterator insert_at(index_type index, K&& key, Args&&... args) {
        try {
            keys_.emplace(keys_.cbegin() + index, std::forward<K>(key));
            values_.emplace(values_.cbegin() + index, std::forward<Args>(args)...);
        } catch (...) {
            clear();
            throw;
        }
        return iterator(this, index);
    }
};

} // namespace cpp_libs::concurrent::detail
