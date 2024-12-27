/*
 * Author: zw
 * Date: 2025-06-01
 * Description:
 */

#pragma once

#include "memory.h"
#include "queue.h"
#include "shengli/i_efh_cmd.h"
#include "stream.h"
#include "types.h"

#define DEFAULT_QUEUE_SIZE 4096

class ShengliDevice;

namespace sdk {

enum ShelngliCmdType {
  EFH_CMD_OPTION = 100,
  EFH_CMD_FUTURE,
};

class ShengliStream : public StreamBase {
  ShengliDevice* handler_;
  ShengliConfig* shengli_config_;
  i_efh_cmd* cmd_;
  MemoryBuffer opt_buffer_;
  MemoryBuffer fut_buffer_;
  AtomicQueue2<msg_t*> opt_free_queue_;
  AtomicQueue2<msg_t*> opt_finish_queue_;
  AtomicQueue2<msg_t*> fut_free_queue_;
  AtomicQueue2<msg_t*> fut_finish_queue_;
  msg_t* msg_buffer_;
  std::list<msg_t*> msg_list_;
  int round_;

 public:
  ShengliStream(Config* config, const std::string& name = "ShengliStream");
  ~ShengliStream() = default;
  int open() override;
  int close() override;
  msg_t* next() override;
  std::list<msg_t*> next_batch(size_t batch_size = 32) override;
  void drop(size_t n = 1) override;
  void trancate(size_t n = 0) override;
  void put_msg(msg_t* msg) override;
  size_t size() const override;
  size_t last() const override;

  msg_t* reserve(ShelngliCmdType type);
  void commit(msg_t* msg);
};
}  // namespace sdk