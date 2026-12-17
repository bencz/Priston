#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <vector>

// A trail's points, newest first, in one ring that grows to the trail's length: a frame that adds a point and drops
// the oldest moves no memory once it holds them.
template <class T> class TraceRing
{
  public:
    template <class Ring, class Value> class Iterator
    {
      public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = Value *;
        using reference = Value &;

        Iterator() = default;
        Iterator(Ring *ring, std::size_t index) : ring_(ring), index_(index) {}
        reference operator*() const { return (*ring_)[index_]; }
        pointer operator->() const { return &(*ring_)[index_]; }
        Iterator &operator++()
        {
            ++index_;
            return *this;
        }
        Iterator operator++(int)
        {
            Iterator previous = *this;
            ++index_;
            return previous;
        }
        bool operator==(const Iterator &other) const { return ring_ == other.ring_ && index_ == other.index_; }
        bool operator!=(const Iterator &other) const { return !(*this == other); }

      private:
        Ring *ring_ = nullptr;
        std::size_t index_ = 0;
    };
    using iterator = Iterator<TraceRing, T>;
    using const_iterator = Iterator<const TraceRing, const T>;

    std::size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    void clear()
    {
        head_ = 0;
        count_ = 0;
    }
    void push_front(const T &value)
    {
        if (count_ == items_.size())
            Grow();
        head_ = (head_ + items_.size() - 1) % items_.size();
        items_[head_] = value;
        ++count_;
    }
    void push_back(const T &value)
    {
        if (count_ == items_.size())
            Grow();
        items_[(head_ + count_) % items_.size()] = value;
        ++count_;
    }
    void pop_front()
    {
        head_ = (head_ + 1) % items_.size();
        --count_;
    }
    void pop_back() { --count_; }
    T &operator[](std::size_t index) { return items_[(head_ + index) % items_.size()]; }
    const T &operator[](std::size_t index) const { return items_[(head_ + index) % items_.size()]; }
    iterator begin() { return {this, 0}; }
    iterator end() { return {this, count_}; }
    const_iterator begin() const { return {this, 0}; }
    const_iterator end() const { return {this, count_}; }

  private:
    void Grow()
    {
        std::vector<T> grown(std::max<std::size_t>(4, items_.size() * 2));
        for (std::size_t index = 0; index < count_; ++index)
            grown[index] = (*this)[index];
        items_.swap(grown);
        head_ = 0;
    }

    std::vector<T> items_;
    std::size_t head_ = 0, count_ = 0;
};
