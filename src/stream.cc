#include "stream.h"

#include <iostream>

#include "log.h"

namespace sdk {

msg_t *FPGAStream::next() {
  int err = fpga_device_.receive_data(&buffer_);
  if (err > 0) {
    marker_.inc_first();
    return &buffer_;
  }
  return nullptr;
}

int FPGAStream::open() {
  int err = fpga_device_.initialize(config_);
  if (err != 0) {
    Logger::Error("FPGAStream initialization failed with error code " +
                  std::to_string(err));
    throw std::runtime_error(
        "FPGAStream initialization failed with error code " +
        std::to_string(err));
  }
  status_.store(STREAM_OPENED, R);
  Logger::Info("FPGAStream initialized");
  return 0;
}

int FPGAStream::close() {
  // fpga_device_.reset();
  Logger::Info("FPGAStream closed");
  return 0;
}

int NICStream::open() {
  status_.store(STREAM_OPENED, R);
  Logger::Info("NICStream opened");
  return 0;
}
int NICStream::close() {
  buffer_.reset();
  marker_.reset();
  Logger::Info("NICStream closed");
  return 0;
}

msg_t *NICStream::next() {
  if (marker_.commit_size() == 0) {
    return nullptr;
  }
  msg_t *ptr = static_cast<msg_t *>(buffer_.front());
  ptr->payload_size = 0;
  ptr->payload = ptr->raw_data + sizeof(msg_t);
  return ptr;
}

msg_t *NICStream::reserve(size_t n) {
  if (ATOMIC_UNLIKELY((marker_.last() + n) > capacity_)) {
    return nullptr;
  }
  msg_t *ptr = static_cast<msg_t *>(buffer_.allocate(n * buffer_item_size_));
  if (ptr) {
    for (size_t i = 0; i < n; i++) {
      ptr[i].raw_data = reinterpret_cast<char *>(ptr) + sizeof(msg_t);
      ptr[i].raw_data_size = buffer_item_size_ - sizeof(msg_t);
      ptr[i].payload_size = 0;
      ptr[i].payload = ptr[i].raw_data;
    }
    marker_.inc_last(n);
  }
  return ptr;
}

EFStream::EFStream(Config *config, const std::string &name)
    : StreamBase(config, name), ef_device_(config), config_(config) {}

EFStream::~EFStream() = default;

int EFStream::open() {
  ef_device_.init();
  status_.store(STREAM_OPENED, R);
  Logger::Info("EFStream opened");
  return 0;
}

int EFStream::close() {
  ef_device_.close();
  Logger::Info("EFStream closed");
  return 0;
}

msg_t *EFStream::next() { return ef_device_.read(); }

void EFStream::poll() {
  ef_device_.refill_rx();
  int n = ef_device_.poll_evq();
  marker_.inc_last(n);
  // Logger::Debug("stream size = {} , ef device size = {}, n = {}", size(),
  //               ef_device_.finish_queue_size(), n);
}

void EFStream::drop(size_t n) {
  n = n > size() ? size() : n;
  while (n > 0) {
    msg_t *msg = next();
    put_msg(msg);
    n--;
  }
}

void EFStream::trancate(size_t n) {
  int left = size() - n;
  int need_to_drop = left > 0 ? left : 0;
  drop(need_to_drop);
}

void EFStream::put_msg(msg_t *msg) {
  ef_device_.put_msg(msg);
  marker_.inc_first(1);
}

}  // namespace sdk