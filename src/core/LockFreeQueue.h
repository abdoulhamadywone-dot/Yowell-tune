#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace yowell::core
{

/**
 * Wait-free Single-Producer Single-Consumer (SPSC) ring buffer.
 * Safe for audio-thread -> UI-thread telemetry without locks or allocations.
 */
template <typename T, std::size_t Capacity>
class LockFreeQueue
{
    static_assert((Capacity >= 2) && ((Capacity & (Capacity - 1)) == 0),
                  "LockFreeQueue Capacity must be a power of 2");
    static_assert(std::is_trivially_copyable_v<T>,
                  "LockFreeQueue elements must be trivially copyable");

public:
    bool push(const T& item) noexcept
    {
        const auto head = head_.load(std::memory_order_relaxed);
        const auto next = (head + 1) & kMask;
        if (next == tail_.load(std::memory_order_acquire))
            return false; // full

        buffer_[head] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool pop(T& out) noexcept
    {
        const auto tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire))
            return false; // empty

        out = buffer_[tail];
        tail_.store((tail + 1) & kMask, std::memory_order_release);
        return true;
    }

    void clear() noexcept
    {
        tail_.store(head_.load(std::memory_order_acquire), std::memory_order_release);
    }

private:
    static constexpr std::size_t kMask = Capacity - 1;
    std::array<T, Capacity> buffer_{};
    alignas(64) std::atomic<std::size_t> head_{ 0 };
    alignas(64) std::atomic<std::size_t> tail_{ 0 };
};

} // namespace yowell::core
