#include "hk_fpga_device.h"
#include "memory.h"
#include "stream.h"

namespace details {
namespace sdk {

#define HK_FPGA_MSG_SIZE 401

class HKFPGAStream : public StreamBase {
  details::fpga::HKFPGADevice fpga_device_;
  MemoryBuffer mem_buffer_;
  msg_t* msg_buffer_;
  std::list<msg_t*> msg_list_;
  AtomicQueue2<msg_t*> free_queue_;
  AtomicQueue2<msg_t*> finish_queue_;
  msg_t shot_cut_buffer_;
  bool shot_cut_mode_;

 public:
  HKFPGAStream(Config* config, const std::string& name = "HKFPGAStream");
  ~HKFPGAStream() { close(); }
  int open() override;
  int close() override;
  msg_t* next() override;
  int next_batch(std::list<msg_t*>& msg_list, size_t batch_size = 32) override;
  msg_t* next_with_buffer();
  msg_t* next_shot_cut();
  void put_msg(msg_t* msg) override;
};
}  // namespace sdk
}  // namespace details