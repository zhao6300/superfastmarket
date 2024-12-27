#pragma once
#include "fpga_device.h"

namespace details {
namespace fpga {

class HKFPGADevice : public ExanicFPGA {
 public:
  HKFPGADevice(Config* config = nullptr) : ExanicFPGA(config) {}
  ~HKFPGADevice();
  int reset() override;
  int open() override;
  int receive_data(msg_t* buffer);
  int initialize();
  int do_actions(const register_vector_t& actions);
};
}  // namespace fpga
}  // namespace details