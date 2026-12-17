#pragma once

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <new>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <version>

namespace cpp_libs::concurrent::detail {

template<class T, std::size_t N>
class inplace_storage {
    // The byte array provides storage for an implicit-lifetime T array.
    // Individual elements are constructed and destroyed explicitly.
    alignas(T) std::byte bytes_[N == 0 ? 1 : N * sizeof(T)];
    std::size_t size_ = 0;

    static void check_capacity(std::size_t count) {
        if (count > N) {
            throw std::bad_alloc();
        }
    }

    template<class Iterator, class Sentinel>
    void append(Iterator first, Sentinel last) {
        for (; first != last; ++first) {
            emplace_back(*first);
        }
    }

public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using iterator = T*;
    using const_iterator = const T*;
    using reference = T&;
    using const_reference = const T&;
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    inplace_storage() noexcept = default;
    inplace_storage(std::initializer_list<T> values) : inplace_storage() { append(values.begin(), values.end()); }

    explicit inplace_storage(size_type count) : inplace_storage() { resize(count); }
    inplace_storage(size_type count, const T& value) : inplace_storage() { resize(count, value); }

    template<std::input_iterator Iterator>
    inplace_storage(Iterator first, Iterator last) : inplace_storage() { append(first, last); }

    template<std::ranges::input_range Range>
    inplace_storage(std::from_range_t, Range&& range) : inplace_storage() { append_range(range); }

    inplace_storage(const inplace_storage& other) requires std::is_copy_constructible_v<T>
        : inplace_storage() { append(other.begin(), other.end()); }

    inplace_storage(inplace_storage&& other) requires std::is_move_constructible_v<T>
        : inplace_storage() {
        append(std::make_move_iterator(other.begin()), std::make_move_iterator(other.end()));
        other.clear();
    }

    inplace_storage& operator=(const inplace_storage& other) requires std::is_copy_constructible_v<T> {
        if (this != &other) {
            assign(other.begin(), other.end());
        }
        return *this;
    }

    inplace_storage& operator=(inplace_storage&& other) requires std::is_move_constructible_v<T> {
        if (this != &other) {
            assign(std::make_move_iterator(other.begin()), std::make_move_iterator(other.end()));
            other.clear();
        }
        return *this;
    }

    inplace_storage& operator=(std::initializer_list<T> values) {
        assign(values.begin(), values.end());
        return *this;
    }

    ~inplace_storage() { clear(); }

    T* data() noexcept { return reinterpret_cast<T*>(bytes_); }
    const T* data() const noexcept { return reinterpret_cast<const T*>(bytes_); }
    iterator begin() noexcept { return data(); }
    const_iterator begin() const noexcept { return data(); }
    const_iterator cbegin() const noexcept { return begin(); }
    iterator end() noexcept { return begin() + size_; }
    const_iterator end() const noexcept { return begin() + size_; }
    const_iterator cend() const noexcept { return end(); }
    reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    const_reverse_iterator crend() const noexcept { return rend(); }

    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    [[nodiscard]] size_type size() const noexcept { return size_; }
    static constexpr size_type capacity() noexcept { return N; }
    static constexpr size_type max_size() noexcept { return N; }
    static void reserve(size_type count) { check_capacity(count); }
    static constexpr void shrink_to_fit() noexcept {}

    T& operator[](size_type index) noexcept { return data()[index]; }
    const T& operator[](size_type index) const noexcept { return data()[index]; }
    T& at(size_type index) {
        return const_cast<T&>(std::as_const(*this).at(index));
    }
    const T& at(size_type index) const {
        if (index >= size_) {
            throw std::out_of_range("inplace_vector index");
        }
        return (*this)[index];
    }
    T& front() noexcept { return (*this)[0]; }
    const T& front() const noexcept { return (*this)[0]; }
    T& back() noexcept { return (*this)[size_ - 1]; }
    const T& back() const noexcept { return (*this)[size_ - 1]; }

    template<class... Args>
    T& unchecked_emplace_back(Args&&... args) {
        auto* inserted = std::construct_at(end(), std::forward<Args>(args)...);
        ++size_;
        return *inserted;
    }

    T& unchecked_push_back(const T& value) { return unchecked_emplace_back(value); }
    T& unchecked_push_back(T&& value) { return unchecked_emplace_back(std::move(value)); }

    template<class... Args>
    T& emplace_back(Args&&... args) {
        check_capacity(size_ + 1);
        return unchecked_emplace_back(std::forward<Args>(args)...);
    }

    T& push_back(const T& value) { return emplace_back(value); }
    T& push_back(T&& value) { return emplace_back(std::move(value)); }

    template<class... Args>
    auto try_emplace_back(Args&&... args) {
#if defined(__cpp_lib_optional) && __cpp_lib_optional >= 202506L
        using result_type = std::optional<T&>;
#else
        using result_type = T*;
#endif
        if (size_ == N) {
            return result_type{};
        }
#if defined(__cpp_lib_optional) && __cpp_lib_optional >= 202506L
        return result_type{unchecked_emplace_back(std::forward<Args>(args)...)};
#else
        return std::addressof(unchecked_emplace_back(std::forward<Args>(args)...));
#endif
    }

    auto try_push_back(const T& value) { return try_emplace_back(value); }
    auto try_push_back(T&& value) { return try_emplace_back(std::move(value)); }

    void pop_back() noexcept {
        --size_;
        std::destroy_at(end());
    }

    void clear() noexcept {
        while (!empty()) {
            pop_back();
        }
    }

    void resize(size_type count) {
        check_capacity(count);
        while (size_ > count) {
            pop_back();
        }
        while (size_ < count) {
            emplace_back();
        }
    }

    void resize(size_type count, const T& value) {
        check_capacity(count);
        while (size_ > count) {
            pop_back();
        }
        while (size_ < count) {
            emplace_back(value);
        }
    }

    template<class... Args>
    iterator emplace(const_iterator position, Args&&... args) {
        const auto offset = position - cbegin();
        emplace_back(std::forward<Args>(args)...);
        std::rotate(begin() + offset, end() - 1, end());
        return begin() + offset;
    }

    iterator insert(const_iterator position, const T& value) { return emplace(position, value); }
    iterator insert(const_iterator position, T&& value) { return emplace(position, std::move(value)); }

    iterator insert(const_iterator position, size_type count, const T& value) {
        if (count > N - size_) {
            throw std::bad_alloc();
        }
        const auto offset = position - cbegin();
        const auto old_size = size_;
        resize(size_ + count, value);
        std::rotate(begin() + offset, begin() + old_size, end());
        return begin() + offset;
    }

    template<std::input_iterator Iterator>
    iterator insert(const_iterator position, Iterator first, Iterator last) {
        const auto offset = position - cbegin();
        const auto old_size = size_;
        try {
            append(first, last);
        } catch (...) {
            while (size_ > old_size) {
                pop_back();
            }
            throw;
        }
        std::rotate(begin() + offset, begin() + old_size, end());
        return begin() + offset;
    }

    iterator insert(const_iterator position, std::initializer_list<T> values) {
        return insert(position, values.begin(), values.end());
    }

    template<std::ranges::input_range Range>
    iterator insert_range(const_iterator position, Range&& range) {
        auto common = std::views::common(range);
        return insert(position, common.begin(), common.end());
    }

    template<std::ranges::input_range Range>
    void append_range(Range&& range) {
        const auto old_size = size_;
        try {
            append(std::ranges::begin(range), std::ranges::end(range));
        } catch (...) {
            while (size_ > old_size) {
                pop_back();
            }
            throw;
        }
    }

    template<std::input_iterator Iterator>
    void assign(Iterator first, Iterator last) {
        clear();
        append(first, last);
    }

    void assign(size_type count, const T& value) {
        check_capacity(count);
        clear();
        resize(count, value);
    }

    void assign(std::initializer_list<T> values) { assign(values.begin(), values.end()); }

    template<std::ranges::input_range Range>
    void assign_range(Range&& range) {
        clear();
        append_range(range);
    }

    iterator erase(const_iterator position) { return erase(position, position + 1); }

    iterator erase(const_iterator first, const_iterator last) {
        auto destination = begin() + (first - cbegin());
        if (first != last) {
            auto tail = std::move(begin() + (last - cbegin()), end(), destination);
            while (end() != tail) {
                pop_back();
            }
        }
        return destination;
    }

    void swap(inplace_storage& other) {
        if (this == &other) {
            return;
        }
        auto& smaller = size_ < other.size_ ? *this : other;
        auto& larger = size_ < other.size_ ? other : *this;
        const auto common_size = smaller.size_;
        std::swap_ranges(smaller.begin(), smaller.end(), larger.begin());
        for (auto index = common_size; index < larger.size_; ++index) {
            smaller.emplace_back(std::move(larger[index]));
        }
        while (larger.size_ > common_size) {
            larger.pop_back();
        }
    }
};

} // namespace cpp_libs::concurrent::detail
