#pragma once

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <new>
#include <type_traits>
#include <utility>

namespace polymarket {

// SmallVector<T, N> — inline vector that stores up to N elements on the stack.
// Falls back to heap when size exceeds N.
//
// Based on LLVM SmallVector (pointer-comparison inline detection)
// and Abseil InlinedVector patterns.
//
// T* begin_ always points to current storage (inline or heap).
// No branch needed for data access — only grow() and destructor check inline vs heap.
template<typename T, std::size_t N>
class SmallVector {
    static_assert(N > 0, "SmallVector requires N > 0");
    static_assert(std::is_nothrow_move_constructible_v<T> || std::is_trivially_copyable_v<T>,
        "SmallVector<T> requires T to be nothrow-movable or trivially copyable. "
        "grow() cannot guarantee exception safety for throwing-move types.");

public:
    using value_type      = T;
    using size_type       = uint32_t;
    using difference_type = std::ptrdiff_t;
    using reference       = T&;
    using const_reference = const T&;
    using pointer         = T*;
    using const_pointer   = const T*;
    using iterator        = T*;
    using const_iterator  = const T*;

    // --- Construction ---

    SmallVector() noexcept : begin_(inline_ptr()), size_(0), capacity_(N) {}

    explicit SmallVector(size_type count, const T& value = T{})
        : begin_(inline_ptr()), size_(0), capacity_(N) {
        reserve(count);
        if constexpr (std::is_trivially_copyable_v<T>) {
            for (size_type i = 0; i < count; ++i)
                construct_at(begin_ + i, value);
            size_ = count;
        } else {
            try {
                for (size_type i = 0; i < count; ++i) {
                    construct_at(begin_ + i, value);
                    ++size_;
                }
            } catch (...) { destroy_all(); free_heap(); throw; }
        }
    }

    template<typename InputIt,
             typename = std::enable_if_t<!std::is_integral_v<InputIt>>>
    SmallVector(InputIt first, InputIt last)
        : begin_(inline_ptr()), size_(0), capacity_(N) {
        if constexpr (std::is_base_of_v<std::random_access_iterator_tag,
                          typename std::iterator_traits<InputIt>::iterator_category>) {
            auto count = static_cast<size_type>(std::distance(first, last));
            reserve(count);
            try {
                for (; first != last; ++first) {
                    construct_at(begin_ + size_, *first);
                    ++size_;
                }
            } catch (...) { destroy_all(); free_heap(); throw; }
        } else {
            try {
                for (; first != last; ++first)
                    push_back(*first);
            } catch (...) { destroy_all(); free_heap(); throw; }
        }
    }

    SmallVector(std::initializer_list<T> init)
        : begin_(inline_ptr()), size_(0), capacity_(N) {
        auto count = static_cast<size_type>(init.size());
        reserve(count);
        if constexpr (std::is_trivially_copyable_v<T>) {
            std::memcpy(begin_, init.begin(), count * sizeof(T));
            size_ = count;
        } else {
            try {
                for (auto& v : init) {
                    construct_at(begin_ + size_, v);
                    ++size_;
                }
            } catch (...) { destroy_all(); free_heap(); throw; }
        }
    }

    // Copy
    SmallVector(const SmallVector& other)
        : begin_(inline_ptr()), size_(0), capacity_(N) {
        reserve(other.size_);
        if constexpr (std::is_trivially_copyable_v<T>) {
            std::memcpy(begin_, other.begin_, other.size_ * sizeof(T));
            size_ = other.size_;
        } else {
            try {
                for (size_type i = 0; i < other.size_; ++i) {
                    construct_at(begin_ + i, other.begin_[i]);
                    ++size_;
                }
            } catch (...) { destroy_all(); free_heap(); throw; }
        }
    }

    SmallVector& operator=(const SmallVector& other) {
        if (this == &other) return *this;
        // Copy-and-swap for strong exception safety:
        // if the copy constructor throws, *this is unmodified.
        SmallVector tmp(other);
        swap(tmp);
        return *this;
    }

    // Move
    SmallVector(SmallVector&& other) noexcept(std::is_nothrow_move_constructible_v<T>)
        : begin_(inline_ptr()), size_(0), capacity_(N) {
        move_from(std::move(other));
    }

    SmallVector& operator=(SmallVector&& other) noexcept(std::is_nothrow_move_constructible_v<T>) {
        if (this == &other) return *this;
        clear();
        free_heap();
        begin_ = inline_ptr();
        capacity_ = N;
        move_from(std::move(other));
        return *this;
    }

    ~SmallVector() {
        destroy_all();
        free_heap();
    }

    // --- Element access ---

    T& operator[](size_type i) noexcept {
        assert(i < size_);
        return begin_[i];
    }
    const T& operator[](size_type i) const noexcept {
        assert(i < size_);
        return begin_[i];
    }

    T& front() noexcept { assert(size_ > 0); return begin_[0]; }
    const T& front() const noexcept { assert(size_ > 0); return begin_[0]; }
    T& back() noexcept { assert(size_ > 0); return begin_[size_ - 1]; }
    const T& back() const noexcept { assert(size_ > 0); return begin_[size_ - 1]; }

    T* data() noexcept { return begin_; }
    const T* data() const noexcept { return begin_; }

    // --- Iterators ---

    iterator begin() noexcept { return begin_; }
    iterator end() noexcept { return begin_ + size_; }
    const_iterator begin() const noexcept { return begin_; }
    const_iterator end() const noexcept { return begin_ + size_; }
    const_iterator cbegin() const noexcept { return begin_; }
    const_iterator cend() const noexcept { return begin_ + size_; }

    // --- Capacity ---

    bool empty() const noexcept { return size_ == 0; }
    size_type size() const noexcept { return size_; }
    size_type capacity() const noexcept { return capacity_; }
    static constexpr size_type inline_capacity() noexcept { return N; }

    bool is_inline() const noexcept { return begin_ == inline_ptr(); }

    void reserve(size_type new_cap) {
        if (new_cap <= capacity_) return;
        grow(new_cap);
    }

    // --- Modifiers ---

    void push_back(const T& value) {
        if (size_ == capacity_) [[unlikely]] {
            T tmp(value);  // copy before grow — value may reference our storage
            grow(size_ + 1);
            construct_at(begin_ + size_, std::move(tmp));
        } else {
            construct_at(begin_ + size_, value);
        }
        ++size_;
    }

    void push_back(T&& value) {
        if (size_ == capacity_) [[unlikely]] {
            T tmp(std::move(value));
            grow(size_ + 1);
            construct_at(begin_ + size_, std::move(tmp));
        } else {
            construct_at(begin_ + size_, std::move(value));
        }
        ++size_;
    }

    template<typename... Args>
    T& emplace_back(Args&&... args) {
        if (size_ == capacity_) [[unlikely]] {
            T tmp(std::forward<Args>(args)...);
            grow(size_ + 1);
            construct_at(begin_ + size_, std::move(tmp));
        } else {
            construct_at(begin_ + size_, std::forward<Args>(args)...);
        }
        ++size_;
        return begin_[size_ - 1];
    }

    void pop_back() noexcept {
        assert(size_ > 0);
        --size_;
        destroy_at(begin_ + size_);
    }

    void clear() noexcept {
        destroy_all();
        size_ = 0;
    }

    void resize(size_type new_size, const T& value = T{}) {
        if (new_size > size_) {
            reserve(new_size);
            if constexpr (std::is_trivially_copyable_v<T>) {
                for (size_type i = size_; i < new_size; ++i)
                    construct_at(begin_ + i, value);
                size_ = new_size;
            } else {
                while (size_ < new_size) {
                    construct_at(begin_ + size_, value);
                    ++size_;
                }
            }
        } else {
            if constexpr (!std::is_trivially_destructible_v<T>) {
                for (size_type i = new_size; i < size_; ++i)
                    destroy_at(begin_ + i);
            }
            size_ = new_size;
        }
    }

    iterator erase(const_iterator pos) {
        assert(pos >= begin_ && pos < end());
        auto it = const_cast<iterator>(pos);
        if constexpr (std::is_trivially_copyable_v<T>) {
            auto next = it + 1;
            std::memmove(it, next, static_cast<std::size_t>(end() - next) * sizeof(T));
        } else {
            // Move-assign chain left, then destroy the last element
            auto next = it + 1;
            for (; next != end(); ++it, ++next)
                *it = std::move(*next);
            destroy_at(it);  // destroy only the last (now-moved-from) element
        }
        --size_;
        return const_cast<iterator>(pos);
    }

    // --- Swap ---

    void swap(SmallVector& other) noexcept(std::is_nothrow_move_constructible_v<T>) {
        // Move both into temporaries, then move-assign back
        SmallVector tmp(std::move(other));
        other = std::move(*this);
        *this = std::move(tmp);
    }

    // --- Comparison ---

    friend bool operator==(const SmallVector& a, const SmallVector& b) noexcept {
        if (a.size_ != b.size_) return false;
        if constexpr (std::has_unique_object_representations_v<T>) {
            // Safe to memcmp: no padding, no float ±0 ambiguity
            return std::memcmp(a.begin_, b.begin_, a.size_ * sizeof(T)) == 0;
        } else {
            for (size_type i = 0; i < a.size_; ++i)
                if (!(a.begin_[i] == b.begin_[i])) return false;
            return true;
        }
    }

    // operator!= auto-generated by C++20 from operator==

private:
    T* inline_ptr() noexcept {
        return reinterpret_cast<T*>(inline_buf_);
    }
    const T* inline_ptr() const noexcept {
        return reinterpret_cast<const T*>(inline_buf_);
    }

    void free_heap() noexcept {
        if (!is_inline())
            std::free(begin_);
    }

    void destroy_all() noexcept {
        if constexpr (!std::is_trivially_destructible_v<T>) {
            for (size_type i = 0; i < size_; ++i)
                destroy_at(begin_ + i);
        }
    }

    static void destroy_at(T* p) noexcept {
        if constexpr (!std::is_trivially_destructible_v<T>)
            p->~T();
    }

    template<typename... Args>
    static void construct_at(T* p, Args&&... args) {
        ::new (static_cast<void*>(p)) T(std::forward<Args>(args)...);
    }

    // Cold path — keep out of push_back's instruction cache footprint
    [[gnu::noinline]] void grow(size_type min_cap) {
        // Guard against uint32_t overflow on capacity doubling
        size_type doubled = (capacity_ <= UINT32_MAX / 2) ? capacity_ * 2 : UINT32_MAX;
        size_type new_cap = std::max({min_cap, doubled, static_cast<size_type>(N)});

        if constexpr (std::is_trivially_copyable_v<T>) {
            // Trivial types: realloc or malloc+memcpy
            if (!is_inline()) {
                T* new_buf = static_cast<T*>(std::realloc(begin_, new_cap * sizeof(T)));
                if (!new_buf) throw std::bad_alloc();
                begin_ = new_buf;
            } else {
                T* new_buf = static_cast<T*>(std::malloc(new_cap * sizeof(T)));
                if (!new_buf) throw std::bad_alloc();
                std::memcpy(new_buf, begin_, size_ * sizeof(T));
                begin_ = new_buf;
            }
        } else {
            // Non-trivial types: malloc + move-construct + destroy old
            T* new_buf = static_cast<T*>(std::malloc(new_cap * sizeof(T)));
            if (!new_buf) throw std::bad_alloc();
            for (size_type i = 0; i < size_; ++i) {
                construct_at(new_buf + i, std::move(begin_[i]));
                destroy_at(begin_ + i);
            }
            free_heap();
            begin_ = new_buf;
        }
        capacity_ = new_cap;
    }

    void move_from(SmallVector&& other) noexcept(std::is_nothrow_move_constructible_v<T>) {
        if (!other.is_inline()) {
            // Steal heap allocation — O(1)
            begin_ = other.begin_;
            size_ = other.size_;
            capacity_ = other.capacity_;
            other.begin_ = other.inline_ptr();
            other.size_ = 0;
            other.capacity_ = N;
        } else if constexpr (std::is_trivially_copyable_v<T>) {
            // Trivial inline: memcpy
            std::memcpy(inline_buf_, other.inline_buf_, other.size_ * sizeof(T));
            size_ = other.size_;
            other.size_ = 0;
        } else {
            // Non-trivial inline: move each element
            for (size_type i = 0; i < other.size_; ++i)
                construct_at(begin_ + i, std::move(other.begin_[i]));
            size_ = other.size_;
            other.clear();
        }
    }

    // --- Data layout (LLVM-style: pointer + size + capacity + inline buffer) ---
    T* begin_;
    size_type size_;
    size_type capacity_;
    alignas(T) unsigned char inline_buf_[sizeof(T) * N];
};

} // namespace polymarket
