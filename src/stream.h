/*
 * Author: zw
 * Date: 2025-01-05
 * Description:
 */

#pragma once

#include <atomic>
#include <cstddef>
#include <cstring>
#include <list>
#include <memory>

#include "efrink.h"
#include "fpga_device.h"
#include "memory.h"
#include "types.h"

struct Config;

namespace sdk {

class StreamMarker {
  std::atomic<size_t> first_;
  std::atomic<size_t> last_;
  std::atomic<size_t> commit_;

 public:
  StreamMarker() : first_(0), last_(0), commit_(0) {}
  void reset() {
    first_.store(0, X);
    last_.store(0, X);
    commit_.store(0, X);
  }
  void commit(size_t num = 1) {
    size_t delay = delay_size();
    num = num > delay ? delay : num;
    commit_.fetch_add(num, X);
  }
  size_t inc_first(size_t num = 1) {
    num = num > size() ? size() : num;
    return first_.fetch_add(num, X);
  }
  size_t inc_last(size_t num = 1) { return last_.fetch_add(num, X); }
  size_t first() const { return first_.load(X); }
  size_t last() const { return last_.load(X); }
  size_t size() const { return last_.load(X) - first_.load(X); }
  size_t commit_size() const { return commit_.load(X) - first_.load(X); }
  size_t delay_size() const { return last_.load(X) - commit_.load(X); }
  bool ready_size() const { return commit_.load(X) > first_.load(X); }
};

enum StreamStatus {
  STREAM_CLOSED = 0,
  STREAM_OPENED = 1,
  STREAM_ERROR = 2,
};
class StreamBase {
 protected:
  StreamMarker marker_;
  Config* config_;
  std::string name_;
  std::atomic<StreamStatus> status_;

 public:
  StreamBase(Config* config, const std::string& name)
      : config_(config), name_(name), status_(STREAM_CLOSED) {};
  const std::string& name() const { return name_; }
  virtual ~StreamBase() = default;
  virtual int open() { return 0; }
  virtual int close() { return 0; }
  virtual msg_t* next() { return nullptr; }
  virtual int next_batch(std::list<msg_t*>& msg_list, size_t batch_size = 32) {
    return 0;
  }
  virtual void put_msg(msg_t* msg) {}
  virtual void put_msg_list(std::list<msg_t*>& msg_list) {
    for (auto& msg : msg_list) {
      put_msg(msg);
    }
    msg_list.clear();
  }
  virtual size_t size() const { return marker_.size(); }
  virtual size_t last() const { return marker_.last(); }
  virtual void drop(size_t n = 1) { marker_.inc_first(n); }
  StreamStatus status() const { return status_.load(X); }
  virtual void trancate(size_t n = 0) {
    int need_to_drop = size() > n ? size() - n : 0;
    marker_.inc_first(need_to_drop);
  }
};

using Stream = StreamBase;

class FPGAStream : public StreamBase {
  std::atomic<size_t> loss_;
  details::fpga::FPGADevice fpga_device_;
  msg_t buffer_;

 public:
  FPGAStream(Config* config, const std::string& name = "FPGAStream")
      : StreamBase(config, name), loss_(0), fpga_device_(config) {
    auto& device = config->fpga_devices[0];
    size_t size = align_up(device.buffer_size, (int)cache_line_size);
    buffer_.raw_data = (char*)malloc(size);
    buffer_.raw_data_size = size;
    buffer_.payload = buffer_.raw_data;
    buffer_.payload_size = 0;
  }
  ~FPGAStream() {
    if (buffer_.raw_data) free(static_cast<void*>(buffer_.raw_data));
  }
  int open() override;
  int close() override;
  msg_t* next() override;
  void put_msg(msg_t* msg) override { msg->payload_size = 0; }
};

class NICStream : public StreamBase {
  size_t msg_size_;
  size_t capacity_;
  sdk::MemoryBuffer buffer_;
  size_t buffer_item_size_;
  StreamMarker marker_;

 public:
  NICStream(Config* config, const std::string& name = "NICStream")
      : StreamBase(config, name), buffer_(4 * MiB, sdk::default_align, true) {
    auto& device = config->ethernet_devices[0];
    msg_size_ = device.msg_size;
    buffer_item_size_ = align_up(msg_size_ + sizeof(msg_t), size_t(4));
    buffer_.initialize(buffer_item_size_);
    capacity_ = buffer_.size() / buffer_item_size_;
  }
  ~NICStream() = default;
  int open() override;
  int close() override;
  msg_t* next() override;
  size_t msg_size() const { return msg_size_; }
  void commit(size_t n = 1) { marker_.commit(n); }
  msg_t* reserve(size_t n = 1);
  size_t size() const override { return marker_.size(); }
  size_t first() const { return marker_.first(); }
  size_t last() const override { return marker_.last(); }

  void drop(size_t n = 1) override {
    if (n > 0) {
      buffer_.deallocate(n * buffer_item_size_);
      marker_.inc_first(n);
    }
  }

  void trancate(size_t n = 0) override {
    int need_to_drop = size() - n > 0 ? size() - n : 0;
    drop(need_to_drop);
  }

  void put_msg(msg_t* msg) override { buffer_.deallocate(1); }
};

class EFStream : public StreamBase {
  static constexpr size_t queue_size = QUEUE_SIZE * 2;
  EfDevice ef_device_;
  Config* config_;

 public:
  EFStream(Config* config, const std::string& name = "EFStream");
  ~EFStream() override;

  int open() override;
  int close() override;
  msg_t* next() override;
  void poll();
  size_t size() const override { return marker_.size(); }
  size_t last() const override { return marker_.last(); }
  void drop(size_t n = 1) override;
  void trancate(size_t n = 0) override;
  void put_msg(msg_t* msg);
};
}  // namespace sdk