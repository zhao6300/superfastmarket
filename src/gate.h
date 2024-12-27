/*
 * Author: zw
 * Date: 2025-01-05
 * Description:
 */

#pragma once

#ifndef GATE_H
#define GATE_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>

#include "log.h"
#include "memory.h"
#include "stream.h"
#include "types.h"

namespace sdk {

enum class GateStatus : uint8_t {
  kClosed = 0,
  kOpen,
  kClosing,
  kSwitching,
};

class Gate {
  std::atomic<bool> fast_path_ = {true};
  std::atomic<int> commit_num_ = {-1};
  std::atomic<Stream*> stream_ = {nullptr};
  std::atomic<GateStatus> status_ = {GateStatus::kClosed};
  std::list<msg_t*> msgs_;
  std::mutex mtx_;
  std::condition_variable cv_;
  std::atomic<size_t> waiting_ = {0};

 public:
  Gate() : status_(GateStatus::kClosed) {}
  ~Gate() = default;

  int commit_num() { return commit_num_.load(X); }

  void set_fast_path(bool fast_path) { fast_path_.store(fast_path, X); }
  bool fast_path() { return fast_path_.load(X); }

  int pressure(int num) { return num - commit_num_.load(X); }

  bool set_stream(Stream* s) {
    stream_.store(s, X);
    return true;
  }

  std::string stream_name() {
    if (stream_ == nullptr) {
      return "";
    }
    return stream_.load(X)->name();
  }

  void switch_stream(Stream* s, bool notify = false) {
    if (s == nullptr) {
      Logger::Error("Attempted to switch to a null stream");
      return;
    }

    status_.store(GateStatus::kSwitching, R);
    stream_.store(s, X);
    fast_path_.store(false, X);
    status_.store(GateStatus::kOpen, R);

    if (notify) {
      std::unique_lock<std::mutex> l(mtx_);
      cv_.notify_all();
    }

    Logger::Info("Gate switched to a new stream: {}", s->name());
  }

  GateStatus status() { return status_.load(X); }

  void open() {
    if (stream_.load(X) && stream_.load(X)->status() != STREAM_OPENED) {
      Logger::Error("Stream is not opened, just wait for it to open");
      stream_.store(nullptr, X);
      return;
    }

    if (status_.load(A) == GateStatus::kClosed) {
      status_.store(GateStatus::kOpen, R);
      std::unique_lock<std::mutex> l(mtx_);
      cv_.notify_all();
    }
    Logger::Info("Gate is open");
  }

  void busy_wait_for_open() {
    do {
      spin_loop_pause();
    } while (!(status_.load(A) == GateStatus::kOpen));
  }

  void close() {
    if (status_.load(A) == GateStatus::kOpen) {
      status_.store(GateStatus::kClosing, R);
    }
  }

  void wait_for_open() {
    waiting_.fetch_add(1, X);
    while (status_.load(A) != GateStatus::kOpen) {
      std::unique_lock<std::mutex> l(mtx_);
      if (status_.load(X) == GateStatus::kClosing) {
        break;
      }
      cv_.wait_for(l, std::chrono::milliseconds(100));
    }
  }

  msg_t* next() {
    if (ATOMIC_UNLIKELY(status_.load(A) == GateStatus::kSwitching)) {
      busy_wait_for_open();
    } else if (ATOMIC_UNLIKELY(status_.load(A) == GateStatus::kClosing)) {
      return nullptr;
    }

    Stream* stream = stream_.load(X);
    if (ATOMIC_UNLIKELY(!stream)) {
      return nullptr;
    }
    return stream->next();
  }

  std::list<msg_t*>* next_batch(int batch_size = 32) {
    if (ATOMIC_UNLIKELY(status_.load(A) == GateStatus::kSwitching)) {
      busy_wait_for_open();
    } else if (ATOMIC_UNLIKELY(status_.load(A) == GateStatus::kClosing)) {
      return &msgs_;
    }

    Stream* stream = stream_.load(X);
    if (ATOMIC_UNLIKELY(!stream)) {
      return &msgs_;
    }

    stream->next_batch(msgs_, batch_size);

    return &msgs_;
  }

  void put_msg_list(std::list<msg_t*>& msg_list) {
    for (;;) {
      Stream* stream = stream_.load(X);
      if (msg_list.empty() || ATOMIC_UNLIKELY(!stream)) {
        return;
      }
      msg_t* msg = msg_list.front();
      stream->put_msg(msg);
      msg_list.pop_front();
      commit_num_.fetch_add(1, X);
    }
  }

  void put_msg(msg_t* msg) {
    Stream* stream = stream_.load(X);
    if (msg == nullptr || ATOMIC_UNLIKELY(!stream)) {
      return;
    }
    stream->put_msg(msg);
    commit_num_.fetch_add(1, X);
  }
};

}  // namespace sdk

#endif  // GATE_H