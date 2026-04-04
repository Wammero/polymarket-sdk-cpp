#pragma once

#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string_view>
#include <utility>
#include <vector>

namespace polymarket {

// Monotonic bump allocator with block chain.
// Allocates from a contiguous block; when exhausted, old blocks are kept alive
// (for string_views pointing into them) via absorb().
class Arena {
public:
    explicit Arena(std::size_t capacity = 4096)
        : buf_(capacity > 0 ? static_cast<char*>(std::malloc(capacity)) : nullptr)
        , capacity_(buf_ ? capacity : 0)
        , offset_(0) {
        if (capacity > 0 && !buf_)
            throw std::bad_alloc();
    }

    ~Arena() {
        std::free(buf_);
        for (auto* p : old_blocks_) std::free(p);
    }

    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    Arena(Arena&& other) noexcept
        : buf_(other.buf_), capacity_(other.capacity_), offset_(other.offset_)
        , old_blocks_(std::move(other.old_blocks_)) {
        other.buf_ = nullptr;
        other.capacity_ = 0;
        other.offset_ = 0;
    }

    Arena& operator=(Arena&& other) noexcept {
        if (this != &other) {
            std::free(buf_);
            for (auto* p : old_blocks_) std::free(p);
            buf_ = other.buf_;
            capacity_ = other.capacity_;
            offset_ = other.offset_;
            old_blocks_ = std::move(other.old_blocks_);
            other.buf_ = nullptr;
            other.capacity_ = 0;
            other.offset_ = 0;
        }
        return *this;
    }

    [[nodiscard]] void* allocate(std::size_t size, std::size_t align = alignof(std::max_align_t)) noexcept {
        std::size_t aligned = (offset_ + align - 1) & ~(align - 1);
        // Guard against aligned+size overflow and bounds check
        if (aligned > capacity_ || size > capacity_ - aligned) return nullptr;
        void* ptr = buf_ + aligned;
        offset_ = aligned + size;
        return ptr;
    }

    template<typename T, typename... Args>
    [[nodiscard]] T* create(Args&&... args) {
        void* mem = allocate(sizeof(T), alignof(T));
        if (!mem) return nullptr;
        return ::new (mem) T(std::forward<Args>(args)...);
    }

    [[nodiscard]] std::string_view copy_string(std::string_view sv) {
        if (sv.empty()) return {"", 0};
        char* p = static_cast<char*>(allocate(sv.size(), 1));
        if (!p) throw std::bad_alloc();
        std::memcpy(p, sv.data(), sv.size());
        return {p, sv.size()};
    }

    void absorb(Arena&& other) {
        std::size_t extra = other.old_blocks_.size() + (other.buf_ ? 1 : 0);
        // Reserve first — if this throws, neither arena is modified
        old_blocks_.reserve(old_blocks_.size() + extra);
        // After reserve, push_back won't throw (capacity guaranteed)
        for (auto* p : other.old_blocks_)
            old_blocks_.push_back(p);
        other.old_blocks_.clear();
        if (other.buf_) {
            old_blocks_.push_back(other.buf_);
            other.buf_ = nullptr;
        }
        other.capacity_ = 0;
        other.offset_ = 0;
    }

    void reset() noexcept {
        offset_ = 0;
        for (auto* p : old_blocks_) std::free(p);
        old_blocks_.clear();
    }

    std::size_t used() const noexcept { return offset_; }
    std::size_t remaining() const noexcept { return capacity_ > offset_ ? capacity_ - offset_ : 0; }
    std::size_t capacity() const noexcept { return capacity_; }

private:
    char*              buf_;
    std::size_t        capacity_;
    std::size_t        offset_;
    std::vector<char*> old_blocks_;
};

// Bundles parsed data with the arena that backs its string_views.
// Move-only. string_views in T are valid for the lifetime of ArenaResult.
template<typename T>
struct ArenaResult {
    T     data;
    Arena arena;

    ArenaResult(T d, Arena a)
        : data(std::move(d)), arena(std::move(a)) {}

    ArenaResult(ArenaResult&&) = default;
    ArenaResult& operator=(ArenaResult&&) = default;
    ArenaResult(const ArenaResult&) = delete;
    ArenaResult& operator=(const ArenaResult&) = delete;

    T& operator*() noexcept { return data; }
    const T& operator*() const noexcept { return data; }
    T* operator->() noexcept { return &data; }
    const T* operator->() const noexcept { return &data; }
};

} // namespace polymarket
