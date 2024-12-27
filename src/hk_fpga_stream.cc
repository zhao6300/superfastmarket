#include "hk_fpga_stream.h"

#include "log.h"

namespace details {
namespace sdk {

HKFPGAStream::HKFPGAStream(Config* config, const std::string& name)
    : StreamBase(config, name),
      fpga_device_(config),
      mem_buffer_(config->hk_fpga_devices[0].buffer_size * HK_FPGA_MSG_SIZE,
                  ::sdk::default_align),
      free_queue_(config->hk_fpga_devices[0].buffer_size, "hk_fpga_free_queue"),
      finish_queue_(config->hk_fpga_devices[0].buffer_size,
                    "hk_fpga_finish_queue") {
  auto& device = config->hk_fpga_devices[0];
  shot_cut_mode_ = device.shot_cut_mode;
  mem_buffer_.initialize(HK_FPGA_MSG_SIZE);
  msg_buffer_ = new msg_t[device.buffer_size];
  for (int i = 0; i < device.buffer_size; i++) {
    msg_buffer_[i].raw_data =
        reinterpret_cast<char*>(mem_buffer_.allocate(HK_FPGA_MSG_SIZE));
    msg_buffer_[i].raw_data_size = HK_FPGA_MSG_SIZE;
    msg_buffer_[i].payload = msg_buffer_[i].raw_data;
    msg_buffer_[i].payload_size = 0;
    free_queue_.push(&msg_buffer_[i]);
  }

  Logger::Debug(
      "HK FPGA Stream initialized with buffer size: {}, shot cut mode: {}, "
      "free_queue size: {}.",
      device.buffer_size, shot_cut_mode_ ? "enabled" : "disabled",
      free_queue_.size());

  int shot_cut_size =
      ::sdk::align_up(size_t(HK_FPGA_MSG_SIZE), ::sdk::cache_line_size);
  shot_cut_buffer_.raw_data = (char*)malloc(shot_cut_size);
  shot_cut_buffer_.raw_data_size = shot_cut_size;
  shot_cut_buffer_.payload = shot_cut_buffer_.raw_data;
  shot_cut_buffer_.payload_size = 0;
}

int HKFPGAStream::open() {
  int err = fpga_device_.open();
  if (err != 0) {
    Logger::Error("Failed to open HK FPGA device in stream.");
    status_.store(STREAM_ERROR, R);
    return -1;
  }
  status_.store(STREAM_OPENED, R);
  Logger::Info("HK FPGA Stream opened successfully.");
  return 0;
}

msg_t* HKFPGAStream::next_with_buffer() {
  int size = 0;
  msg_t* msg = nullptr;
  static int batch_size = 32;
  while (finish_queue_.size() < batch_size) {
    msg = free_queue_.pop();
    size = fpga_device_.receive_data(msg);
    if (size < 0) {
      free_queue_.push(msg);
      Logger::Error("Failed to receive data from HK FPGA device. error={}",
                    size);
      break;
    } else if (size == 0) {
      free_queue_.push(msg);
      break;
    } else {
      msg->payload_size = size;
      finish_queue_.push(msg);
      marker_.inc_last();
    }
  }

  if (finish_queue_.empty()) {
    return nullptr;
  }
  marker_.inc_first();
  return finish_queue_.pop();
}

msg_t* HKFPGAStream::next_shot_cut() {
  int size = fpga_device_.receive_data(&shot_cut_buffer_);
  if (size > 0) {
    shot_cut_buffer_.payload_size = size;
    return &shot_cut_buffer_;
  } else if (size < 0) {
    Logger::Error("Failed to receive data from HK FPGA device.");
  }
  return nullptr;
}

msg_t* HKFPGAStream::next() {
  return shot_cut_mode_ ? next_shot_cut() : next_with_buffer();
}

int HKFPGAStream::next_batch(std::list<msg_t*>& msg_list, size_t batch_size) {
  size_t count = 0;
  while (count < batch_size) {
    msg_t* msg = shot_cut_mode_ ? next_shot_cut() : next_with_buffer();
    if (msg == nullptr) {
      break;
    }
    msg_list.push_back(msg);
    count++;
  }
  return 0;
}

void HKFPGAStream::put_msg(msg_t* msg) {
  msg->payload_size = 0;
  if (!shot_cut_mode_) {
    free_queue_.push(msg);
  }
}

int HKFPGAStream::close() {
  int err = fpga_device_.close();
  if (err != 0) {
    Logger::Error("Failed to close HK FPGA device in stream.");
    return -1;
  }
  marker_.reset();
  delete[] msg_buffer_;
  free(shot_cut_buffer_.raw_data);
  Logger::Info("HK FPGA Stream closed successfully.");
  return 0;
}
}  // namespace sdk
}  // namespace details