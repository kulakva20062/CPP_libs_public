#pragma once

#include <concepts>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace cpp_libs::concurrent::detail {

template<class Storage, bool ReadOnly>
class locked_access {
    using container_type = std::conditional_t<ReadOnly, const Storage, Storage>;
    using lock_type = std::conditional_t<ReadOnly, std::shared_lock<std::shared_mutex>,
                                         std::unique_lock<std::shared_mutex>>;
    container_type& container_;
    lock_type lock_;

public:
    locked_access(container_type& container, std::shared_mutex& mutex)
        : container_(container), lock_(mutex) {}

    locked_access(const locked_access&) = delete;
    locked_access& operator=(const locked_access&) = delete;

    [[nodiscard]] container_type* operator->() const & noexcept {
        return std::addressof(container_);
    }

    [[nodiscard]] container_type& operator*() const & noexcept { return container_; }

    container_type* operator->() const && = delete;
    container_type& operator*() const && = delete;
};

template<class Storage>
class locked_container {
    template<class>
    friend class locked_container;

    mutable std::shared_mutex mutex_;
    Storage storage_;

    static constexpr bool has_mutable_top = requires(Storage& c) {
        { c.top() } -> std::same_as<typename Storage::value_type&>;
    };

    static Storage copy_storage(const locked_container& other) {
        auto access = other.read();
        return *access;
    }

    static Storage move_storage(locked_container& other) {
        auto access = other.write();
        return std::move(*access);
    }

public:
    using value_type = Storage::value_type;
    using size_type = Storage::size_type;
    using read_access = locked_access<Storage, true>;
    using write_access = locked_access<Storage, false>;

    locked_container() requires std::default_initializable<Storage> : storage_{} {}

    locked_container(std::initializer_list<value_type> values)
        requires std::constructible_from<Storage, std::initializer_list<value_type>>
        : storage_(values) {}

    template<class... Args>
        requires std::constructible_from<Storage, Args...>
    explicit locked_container(std::in_place_t, Args&&... args)
        : storage_(std::forward<Args>(args)...) {}

    locked_container(const locked_container& other)
        requires (std::is_copy_constructible_v<value_type> && std::is_copy_constructible_v<Storage>)
        : storage_(copy_storage(other)) {}

    locked_container(locked_container&& other)
        requires std::is_move_constructible_v<Storage>
        : storage_(move_storage(other)) {}

    locked_container& operator=(const locked_container& other)
        requires (std::is_copy_constructible_v<value_type> && std::is_copy_assignable_v<Storage>)
    {
        if (this != &other) {
            std::unique_lock mine(mutex_, std::defer_lock);
            std::shared_lock theirs(other.mutex_, std::defer_lock);
            std::lock(mine, theirs);
            storage_ = other.storage_;
        }
        return *this;
    }

    locked_container& operator=(locked_container&& other)
        requires std::is_move_assignable_v<Storage>
    {
        if (this != &other) {
            std::scoped_lock lock(mutex_, other.mutex_);
            storage_ = std::move(other.storage_);
        }
        return *this;
    }

    [[nodiscard]] read_access read() const & { return {storage_, mutex_}; }
    [[nodiscard]] write_access write() & { return {storage_, mutex_}; }
    read_access read() const && = delete;
    write_access write() && = delete;

    [[nodiscard]] bool empty() const {
        auto access = read();
        return access->empty();
    }

    [[nodiscard]] size_type size() const requires requires(const Storage& c) { c.size(); } {
        auto access = read();
        return access->size();
    }

    template<class Key>
        requires requires(const Storage& c, const Key& key) { c.contains(key); }
    [[nodiscard]] bool contains(const Key& key) const {
        auto access = read();
        return access->contains(key);
    }

    template<class Key>
        requires requires(const Storage& c, const Key& key) { c.count(key); }
    [[nodiscard]] size_type count(const Key& key) const {
        auto access = read();
        return access->count(key);
    }

    template<class Key>
        requires requires(const Storage& c, const Key& key) {
            requires std::constructible_from<std::remove_cvref_t<decltype(c.at(key))>,
                                             decltype(c.at(key))>;
        }
    [[nodiscard]] auto at(const Key& key) const {
        auto access = read();
        return access->at(key);
    }

    template<class... Args>
        requires requires(Storage& c, Args&&... args) { c.emplace_back(std::forward<Args>(args)...); }
    void emplace_back(Args&&... args) {
        auto access = write();
        access->emplace_back(std::forward<Args>(args)...);
    }

    template<class... Args>
        requires requires(Storage& c, Args&&... args) { c.emplace_front(std::forward<Args>(args)...); }
    void emplace_front(Args&&... args) {
        auto access = write();
        access->emplace_front(std::forward<Args>(args)...);
    }

    void pop_back() requires requires(Storage& c) { c.pop_back(); } {
        auto access = write();
        access->pop_back();
    }

    void pop_front() requires requires(Storage& c) { c.pop_front(); } {
        auto access = write();
        access->pop_front();
    }

    void pop() requires requires(Storage& c) { c.pop(); } {
        auto access = write();
        access->pop();
    }

    template<class Value>
        requires requires(Storage& c, Value&& value) { c.push_back(std::forward<Value>(value)); }
    void push_back(Value&& value) {
        auto access = write();
        access->push_back(std::forward<Value>(value));
    }

    template<class Value>
        requires requires(Storage& c, Value&& value) { c.push_front(std::forward<Value>(value)); }
    void push_front(Value&& value) {
        auto access = write();
        access->push_front(std::forward<Value>(value));
    }

    template<class Value>
        requires requires(Storage& c, Value&& value) { c.push(std::forward<Value>(value)); }
    void push(Value&& value) {
        auto access = write();
        access->push(std::forward<Value>(value));
    }

    template<class... Args>
        requires requires(Storage& c, Args&&... args) { c.emplace(std::forward<Args>(args)...); }
    auto emplace(Args&&... args) {
        auto access = write();
        if constexpr (requires { { access->emplace(std::forward<Args>(args)...).second } -> std::same_as<bool&&>; }) {
            return access->emplace(std::forward<Args>(args)...).second;
        } else {
            access->emplace(std::forward<Args>(args)...);
        }
    }

    auto insert(const value_type& value) requires requires(Storage& c) { c.insert(value); } {
        auto access = write();
        if constexpr (requires { { access->insert(value).second } -> std::same_as<bool&&>; }) {
            return access->insert(value).second;
        } else {
            access->insert(value);
        }
    }

    auto insert(value_type&& value) requires requires(Storage& c) { c.insert(std::move(value)); } {
        auto access = write();
        if constexpr (requires { { access->insert(std::move(value)).second } -> std::same_as<bool&&>; }) {
            return access->insert(std::move(value)).second;
        } else {
            access->insert(std::move(value));
        }
    }

    template<class Key>
        requires requires(Storage& c, const Key& key) { { c.erase(key) } -> std::same_as<size_type>; }
    size_type erase(const Key& key) {
        auto access = write();
        return access->erase(key);
    }

    void clear() requires requires(Storage& c) { c.clear(); } {
        auto access = write();
        access->clear();
    }

    [[nodiscard]] std::optional<value_type> try_pop()
        requires (
            (requires(Storage& c) { c.pop(); c.top(); } && std::is_copy_constructible_v<value_type>) ||
            ((has_mutable_top || requires(Storage& c) { c.pop(); c.front(); }) &&
             (std::is_move_constructible_v<value_type> || std::is_copy_constructible_v<value_type>))
        )
    {
        auto access = write();
        if (access->empty()) {
            return std::nullopt;
        }
        std::optional<value_type> result;
        if constexpr (has_mutable_top) {
            result.emplace(std::move_if_noexcept(access->top()));
        } else if constexpr (requires { access->top(); }) {
            result.emplace(access->top());
        } else {
            result.emplace(std::move_if_noexcept(access->front()));
        }
        access->pop();
        return result;
    }

    template<class Other, class Operation>
        requires std::same_as<std::invoke_result_t<Operation, Storage&, Other&>, void>
    void with_write(locked_container<Other>& other, Operation&& operation) {
        if constexpr (std::same_as<Storage, Other>) {
            if (this == &other) {
                auto access = write();
                std::invoke(std::forward<Operation>(operation), *access, *access);
                return;
            }
        }
        std::scoped_lock lock(mutex_, other.mutex_);
        std::invoke(std::forward<Operation>(operation), storage_, other.storage_);
    }

    void swap(locked_container& other) requires requires(Storage& a, Storage& b) { a.swap(b); } {
        if (this != &other) {
            with_write(other, [](Storage& a, Storage& b) { a.swap(b); });
        }
    }

    friend void swap(locked_container& a, locked_container& b) requires requires { a.swap(b); } {
        a.swap(b);
    }

    template<class Other>
        requires requires(Storage& a, Other& b) { a.merge(b); }
    void merge(locked_container<Other>& other) {
        with_write(other, [](Storage& a, Other& b) {
            if constexpr (std::same_as<Storage, Other>) {
                if (&a == &b) {
                    return;
                }
            }
            a.merge(b);
        });
    }

    void splice(locked_container& other) requires requires(Storage& a, Storage& b) { a.splice(b); } {
        if (this != &other) {
            with_write(other, [](Storage& a, Storage& b) { a.splice(b); });
        }
    }

    void splice(size_type position, locked_container& other)
        requires requires(Storage& a, Storage& b) { a.splice(a.cbegin(), b); a.size(); }
    {
        if (this != &other) {
            with_write(other, [position](Storage& a, Storage& b) {
                if (position > a.size()) {
                    throw std::out_of_range("splice position");
                }
                const auto where = std::next(a.cbegin(), static_cast<typename Storage::difference_type>(position));
                a.splice(where, b);
            });
        }
    }

    void splice_after(std::optional<size_type> position, locked_container& other)
        requires requires(Storage& a, Storage& b) { a.splice_after(a.cbefore_begin(), b); }
    {
        if (this != &other) {
            with_write(other, [position](Storage& a, Storage& b) {
                auto where = a.cbefore_begin();
                if (position) {
                    for (size_type index = 0;; ++index) {
                        ++where;
                        if (where == a.cend()) {
                            throw std::out_of_range("splice_after position");
                        }
                        if (index == *position) {
                            break;
                        }
                    }
                }
                a.splice_after(where, b);
            });
        }
    }
};

} // namespace cpp_libs::concurrent::detail
