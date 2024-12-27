/*
 * Author: zw
 * Date: 2025-01-05
 * Description:
 */

#pragma once

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>

#include "log.h"
#include "memory.h"
#include "utils.h"

using namespace sdk;

typedef std::size_t index_t;

template <class Queue, typename T>
class AtomicQueueGenericIterator {
 public:
  using value_type = T;
  using difference_type = std::ptrdiff_t;
  using pointer = value_type*;
  using reference = value_type&;
  using iterator_category = std::random_access_iterator_tag;

  AtomicQueueGenericIterator(Queue* queue, index_t position)
      : queue_(queue), idx(position) {}

  reference operator*() const { return queue_->at(idx); }

  pointer operator->() const { return &(queue_->at(idx)); }

  AtomicQueueGenericIterator& operator++() {
    ++idx;
    return *this;
  }

  AtomicQueueGenericIterator operator++(int) {
    AtomicQueueGenericIterator temp = *this;
    ++idx;
    return temp;
  }

  // prefix
  AtomicQueueGenericIterator& operator--() noexcept {
    --idx;
    return *this;
  }
  // postfix
  AtomicQueueGenericIterator operator--(int) noexcept {
    auto v = *this;
    --idx;
    return v;
  }
  AtomicQueueGenericIterator operator+(difference_type n) const noexcept {
    return AtomicQueueGenericIterator(queue_, idx + n);
  }
  AtomicQueueGenericIterator operator-(difference_type n) const noexcept {
    return AtomicQueueGenericIterator(queue_, idx - n);
  }
  AtomicQueueGenericIterator& operator+=(difference_type n) noexcept {
    idx += n;
    return *this;
  }
  AtomicQueueGenericIterator& operator-=(difference_type n) noexcept {
    idx -= n;
    return *this;
  }

  bool operator==(const AtomicQueueGenericIterator& other) const {
    return idx == other.idx;
  }

  bool operator!=(const AtomicQueueGenericIterator& other) const {
    return !(*this == other);
  }

 private:
  Queue* queue_;
  index_t idx;
};

template <class T, index_t SIZE, T Nil, bool SPSC = false,
          bool TOTAL_ORDER = false, bool OVERWRITE = false>
class AtomicQueue {
  static constexpr index_t size_ = align_to_power_of_2(SIZE);
  static constexpr index_t mask_ = size_ - 1;
  static constexpr bool spsc_ = SPSC;
  static constexpr bool total_order_ = TOTAL_ORDER;
  static constexpr bool overwrite_ = OVERWRITE;
  alignas(sdk::cache_line_size) T elements_[size_] = {};
  alignas(sdk::cache_line_size) std::atomic<index_t> head_ = {};
  alignas(sdk::cache_line_size) std::atomic<index_t> tail_ = {};

  index_t resolve_index(const index_t& index) const {
    index_t idx = tail_.load(X) + index;
    if (idx >= head_.load(X) || idx < tail_.load(X)) {
      throw std::out_of_range("Index out of range");
    }
    return idx & mask_;
  }

 public:
  AtomicQueue() noexcept = default;
  AtomicQueue(AtomicQueue const&) = delete;

  using value_type = T;
  typedef AtomicQueueGenericIterator<AtomicQueue, value_type> iterator;
  typedef AtomicQueueGenericIterator<const AtomicQueue, const value_type>
      const_iterator;

  AtomicQueue& operator=(AtomicQueue const&) = delete;
  iterator begin() noexcept { return iterator(this, tail_.load(A)); }
  const_iterator begin() const noexcept {
    return const_iterator(this, tail_.load(A));
  }
  iterator end() noexcept { return iterator(this, head_.load(A)); }
  const_iterator end() const noexcept {
    return const_iterator(this, head_.load(A));
  }
  const_iterator cbegin() const noexcept {
    return const_iterator(this, tail_.load(A));
  }
  const_iterator cend() const noexcept {
    return const_iterator(this, head_.load(A));
  }

  value_type& operator[](index_t i) noexcept { return at(i); }
  const value_type& operator[](index_t i) const noexcept { return at(i); }

  T& at(const index_t& index) { return elements_[resolve_index(index)]; }

  const T& at(const index_t& index) const {
    return elements_[resolve_index(index)];
  }

  T& pop() {
    static T nil = Nil;
    auto tail = tail_.load(X);
    if (spsc_) {
      if (empty()) return nil;
      tail_.store(tail + 1, X);
    } else {
      do {
        if (empty()) return nil;
      } while (
          ATOMIC_UNLIKELY(!tail_.compare_exchange_weak(tail, tail + 1, X, X)));
    }
    index_t index = tail & mask_;
    return elements_[index];
  }

  // int pop_bulk(T* values, int n) {
  //   auto tail = tail_.load(X);
  //   n = std::min(n, size());
  //   if (n == 0) {
  //     *values = nullptr;
  //   }

  //   if (spsc_) {
  //     tail.store(tail + n, X);
  //   } else {
  //     do {
  //       n = std::min(n, size());
  //       if (n == 0) {
  //         *values = nullptr;
  //         break;
  //       }
  //     } while (
  //         ATOMIC_UNLIKELY(!tail_.compare_exchange_weak(tail, tail + n, X,
  //         X)));
  //   }
  //   for (int i = 0; i < n; i++) {
  //     index_t index = (tail + i) & mask_;
  //     values[i] = elements_[index];
  //   }
  //   return n;
  // }

  bool push(const T& value) {
    auto head = head_.load(X);
    if (spsc_) {
      if (static_cast<int>(head - tail_.load(X)) >= static_cast<int>(size_))
        return false;
      head_.store(head + 1, X);
    } else {
      do {
        if (static_cast<int>(head - tail_.load(X)) >= static_cast<int>(size_))
          return false;
      } while (
          ATOMIC_UNLIKELY(!head_.compare_exchange_weak(head, head + 1, X, X)));
    }
    index_t index = head & mask_;
    elements_[index] = value;
    return true;
  }

  bool empty() const noexcept { return !size(); }

  bool full() const noexcept { return size() >= size_; }

  index_t size() const noexcept {
    return std::max(static_cast<int>(head_.load(X) - tail_.load(X)), 0);
  }

  index_t capacity() const noexcept { return size_; }
};

template <class T, bool SPSC = false, bool TOTAL_ORDER = false,
          bool OVERWRITE = false>
class AtomicQueue2 {
  std::string name_;
  index_t size_;
  index_t mask_;
  static constexpr bool spsc_ = SPSC;
  static constexpr bool total_order_ = TOTAL_ORDER;
  static constexpr bool overwrite_ = OVERWRITE;
  alignas(sdk::cache_line_size) std::atomic<index_t> head_ = {};
  alignas(sdk::cache_line_size) std::atomic<index_t> tail_ = {};

  index_t resolve_index(const index_t& index) const {
    index_t idx = tail_.load(X) + index;
    if (idx >= head_.load(X) || idx < tail_.load(X)) {
      throw std::out_of_range("Index out of range");
    }
    return idx & mask_;
  }
  alignas(sdk::cache_line_size) T* elements_;

 public:
  AtomicQueue2(index_t size, const std::string& name = "")
      : size_(size), mask_(size - 1), name_(name) {
    if (size == 0) {
      Logger::Error("Size must be greater than 0 for AtomicQueue2 for queue {}",
                    name_);
      throw std::invalid_argument("Size must be greater than 0");
    }
    if ((size & (size - 1)) != 0) {
      size_ = align_to_power_of_2(size);
      mask_ = size_ - 1;
    }
    elements_ = new T[size_];
  }
  AtomicQueue2(AtomicQueue2 const&) = delete;
  ~AtomicQueue2() { delete[] elements_; }
  using value_type = T;
  typedef AtomicQueueGenericIterator<AtomicQueue2, value_type> iterator;
  typedef AtomicQueueGenericIterator<const AtomicQueue2, const value_type>
      const_iterator;

  AtomicQueue2& operator=(AtomicQueue2 const&) = delete;
  iterator begin() noexcept { return iterator(this, tail_.load(A)); }
  const_iterator begin() const noexcept {
    return const_iterator(this, tail_.load(A));
  }
  iterator end() noexcept { return iterator(this, head_.load(A)); }
  const_iterator end() const noexcept {
    return const_iterator(this, head_.load(A));
  }
  const_iterator cbegin() const noexcept {
    return const_iterator(this, tail_.load(A));
  }
  const_iterator cend() const noexcept {
    return const_iterator(this, head_.load(A));
  }

  value_type& operator[](index_t i) noexcept { return at(i); }
  const value_type& operator[](index_t i) const noexcept { return at(i); }

  T& at(const index_t& index) { return elements_[resolve_index(index)]; }

  const T& at(const index_t& index) const {
    return elements_[resolve_index(index)];
  }

  T& pop() {
    auto tail = tail_.load(X);
    if (spsc_) {
      if (empty()) {
        Logger::Error("pop() on empty RingBuffer for queue {}", name_);
        throw std::underflow_error("pop() on empty RingBuffer");
      }

      tail_.store(tail + 1, X);
    } else {
      do {
        if (empty()) {
          Logger::Error("pop() on empty RingBuffer for queue {}", name_);
          throw std::underflow_error("pop() on empty RingBuffer");
        }

      } while (
          ATOMIC_UNLIKELY(!tail_.compare_exchange_weak(tail, tail + 1, X, X)));
    }
    index_t index = tail & mask_;
    return elements_[index];
  }

  bool push(const T& value) {
    auto head = head_.load(X);
    if (spsc_) {
      if (static_cast<int>(head - tail_.load(X)) >= static_cast<int>(size_))
        return false;
      head_.store(head + 1, X);
    } else {
      do {
        if (static_cast<int>(head - tail_.load(X)) >= static_cast<int>(size_))
          return false;
      } while (
          ATOMIC_UNLIKELY(!head_.compare_exchange_weak(head, head + 1, X, X)));
    }
    index_t index = head & mask_;
    elements_[index] = value;
    return true;
  }

  bool empty() const noexcept { return !size(); }

  bool full() const noexcept { return size() >= size_; }

  index_t size() const noexcept {
    return std::max(static_cast<int>(head_.load(X) - tail_.load(X)), 0);
  }

  index_t capacity() const noexcept { return size_; }
};