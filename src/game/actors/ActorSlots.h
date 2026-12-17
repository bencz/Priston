#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>

#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace Priston::Actors
{
// The occupied slots of one actor array (the client's chrOtherPlayer), a bit a slot, kept by the slots' Flag
// (ActorFlag) whatever assigns it. Loops over the array visit the occupied slots (Next) instead of every slot.
class ActorSlots
{
  public:
    static constexpr int kCapacity = 1024;

    // The array whose Flags are followed: its first slot's Flag, the distance between slots and their count.
    static void Track(const void *firstFlag, std::size_t stride, int count)
    {
        first_ = static_cast<const char *>(firstFlag);
        stride_ = stride;
        count_ = std::min(count, kCapacity);
        std::fill(std::begin(bits_), std::end(bits_), 0);
    }

    static void Update(const void *flag, bool occupied)
    {
        const char *at = static_cast<const char *>(flag);
        if (!first_ || at < first_)
            return;
        const auto offset = static_cast<std::size_t>(at - first_);
        if (offset % stride_ || offset / stride_ >= static_cast<std::size_t>(count_))
            return;
        const auto slot = offset / stride_;
        const auto bit = std::uint64_t{1} << (slot & 63);
        if (occupied)
            bits_[slot >> 6] |= bit;
        else
            bits_[slot >> 6] &= ~bit;
    }

    // The first occupied slot at or after slot, or the array's count when none is; every slot while no array is
    // followed.
    static int Next(int slot)
    {
        if (!first_)
            return slot;
        if (slot < 0)
            slot = 0;
        for (int word = slot >> 6; word < (count_ + 63) >> 6; ++word)
        {
            std::uint64_t bits = bits_[word];
            if (word == slot >> 6)
                bits &= ~std::uint64_t{0} << (slot & 63);
            if (bits)
                return std::min(word * 64 + LowestBit(bits), count_);
        }
        return count_;
    }

    // The first free slot at or after slot, or the array's count when none is; slot itself while no array is
    // followed.
    static int NextFree(int slot)
    {
        if (!first_)
            return slot;
        if (slot < 0)
            slot = 0;
        for (int word = slot >> 6; word < (count_ + 63) >> 6; ++word)
        {
            std::uint64_t bits = ~bits_[word];
            if (word == slot >> 6)
                bits &= ~std::uint64_t{0} << (slot & 63);
            if (bits)
                return std::min(word * 64 + LowestBit(bits), count_);
        }
        return count_;
    }

  private:
    static int LowestBit(std::uint64_t bits)
    {
#ifdef _MSC_VER
        unsigned long index = 0;
        _BitScanForward64(&index, bits);
        return static_cast<int>(index);
#else
        return __builtin_ctzll(bits);
#endif
    }

    inline static const char *first_ = nullptr;
    inline static std::size_t stride_ = 0;
    inline static int count_ = 0;
    inline static std::uint64_t bits_[kCapacity / 64] = {};
};

// An actor's Flag: an int whose every assignment keeps ActorSlots.
class ActorFlag
{
  public:
    ActorFlag() = default;
    ActorFlag(const ActorFlag &other) : value_(other.value_) { ActorSlots::Update(this, value_ != 0); }
    ActorFlag &operator=(const ActorFlag &other)
    {
        Set(other.value_);
        return *this;
    }
    ActorFlag &operator=(int value)
    {
        Set(value);
        return *this;
    }
    operator int() const { return value_; }

  private:
    void Set(int value)
    {
        value_ = value;
        ActorSlots::Update(this, value != 0);
    }
    int value_ = 0;
};

// N elements in their own allocation rather than inline (an actor's play and transmit buffers), value-initialized,
// copied with their owner; they convert to a pointer to the first as the inline array did.
template <class T, std::size_t N> class ActorBuffer
{
  public:
    ActorBuffer() : items_(std::make_unique<T[]>(N)) {}
    ActorBuffer(const ActorBuffer &other) : ActorBuffer()
    {
        std::copy(other.items_.get(), other.items_.get() + N, items_.get());
    }
    ActorBuffer &operator=(const ActorBuffer &other)
    {
        std::copy(other.items_.get(), other.items_.get() + N, items_.get());
        return *this;
    }
    operator T *() { return items_.get(); }
    operator const T *() const { return items_.get(); }
    // The casts that read the inline array as records ((smTRANS_PLAYDATA *)srTransBuff).
    template <class U> explicit operator U *() { return reinterpret_cast<U *>(items_.get()); }
    static constexpr std::size_t size() { return N; }

  private:
    std::unique_ptr<T[]> items_;
};
} // namespace Priston::Actors
