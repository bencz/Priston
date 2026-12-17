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
// The occupied slots of one array (the client's chrOtherPlayer, the server's monsters and players), a bit a slot, kept
// by the member of each slot that marks it occupied (an ActorFlag or a SlotPointer) whatever assigns it. Loops over the
// array visit the occupied slots (Next) instead of every slot. An array's bitmap follows it while the ActorSlots that
// names it lives; a raw write over a slot (ZeroMemory) bypasses it and can leave a slot marked that is free, so loops
// keep their own test of the slot.
class ActorSlots
{
  public:
    static constexpr int kCapacity = 2048;

    // Follows an array: its first slot's marking member, the distance between slots and their count. Every slot
    // starts free.
    ActorSlots(const void *firstMember, std::size_t stride, int count)
        : first_(static_cast<const char *>(firstMember)), stride_(stride), count_(std::min(count, kCapacity))
    {
        for (auto *&followed : followed_)
            if (!followed)
            {
                followed = this;
                return;
            }
    }
    ~ActorSlots()
    {
        for (auto *&followed : followed_)
            if (followed == this)
                followed = nullptr;
    }
    ActorSlots(const ActorSlots &) = delete;
    ActorSlots &operator=(const ActorSlots &) = delete;

    // A marking member's assignment: marks its slot in the followed array that holds it, if any.
    static void Update(const void *member, bool occupied)
    {
        const char *at = static_cast<const char *>(member);
        for (auto *followed : followed_)
            if (followed && followed->Mark(at, occupied))
                return;
    }

    // The first occupied slot at or after slot, or the array's count when none is.
    int Next(int slot) const
    {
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

    // The first free slot at or after slot, or the array's count when none is.
    int NextFree(int slot) const
    {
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

    int Count() const { return count_; }

  private:
    bool Mark(const char *at, bool occupied)
    {
        if (at < first_)
            return false;
        const auto offset = static_cast<std::size_t>(at - first_);
        if (offset / stride_ >= static_cast<std::size_t>(count_))
            return false;
        if (offset % stride_)
            return true;
        const auto slot = offset / stride_;
        const auto bit = std::uint64_t{1} << (slot & 63);
        if (occupied)
            bits_[slot >> 6] |= bit;
        else
            bits_[slot >> 6] &= ~bit;
        return true;
    }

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

    const char *first_;
    std::size_t stride_;
    int count_;
    std::uint64_t bits_[kCapacity / 64] = {};
    inline static ActorSlots *followed_[4] = {};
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

// A pointer that marks its slot occupied while it is set (a player's socket): every assignment of a pointer keeps
// ActorSlots. Copying the whole owner copies it without marking (the copy is trivial, so the owner may still be zeroed
// and copied as raw memory).
template <class T> class SlotPointer
{
  public:
    SlotPointer() = default;
    SlotPointer &operator=(T *value)
    {
        value_ = value;
        ActorSlots::Update(this, value != nullptr);
        return *this;
    }
    operator T *() const { return value_; }
    T *operator->() const { return value_; }

  private:
    T *value_ = nullptr;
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
