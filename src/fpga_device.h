/*
 * Author: zw
 * Date: 2025-01-05
 * Description:
 */

#pragma once

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "config.h"
#include "exanic/config.h"
#include "exanic/exanic.h"
#include "exanic/fifo_rx.h"
#include "exanic/port.h"
#include "exanic/register.h"
#include "exanic/util.h"
#include "types.h"

namespace details {
namespace fpga {

enum class ActionType { WRITE = 0, READ = 1 };

struct RegisterAction {
  ActionType type;          // Type of action: WRITE or READ
  int address;              // Register address as an integer
  int32_t value;            // Value to write or read
  int32_t expected_value;   // Expected value for read operation
  const char* description;  // Description of the action (for readability)
};

using register_vector_t = std::vector<RegisterAction>;

register_vector_t generate_hash_actions(const std::string& ConstructID,
                                        int32_t index);

class BaseFPGADevice {
 public:
  BaseFPGADevice(Config* config = nullptr) : config_(config) {};
  virtual ~BaseFPGADevice() = default;
  virtual int reset() = 0;
  virtual int open() = 0;
  virtual int close() = 0;
  virtual int write(int reg1, int reg2, uint32_t* value) = 0;
  virtual int read(int reg1, int reg2, uint32_t* value) = 0;
  Config* config() { return config_; }

 protected:
  Config* config_;
};

class ExanicFPGA : public BaseFPGADevice {
 public:
  ExanicFPGA(Config* config = nullptr) : BaseFPGADevice(config) {
    exanic_ = nullptr;
    application_registers_ = nullptr;
    rx_ = nullptr;
  };
  ~ExanicFPGA();
  virtual int reset() override;
  virtual int open() override { throw std::runtime_error("Not implemented"); }
  int open(const std::string& device_name, int port);
  virtual int close() override;
  virtual int write(int reg1, int reg2, uint32_t* value) override;
  virtual int read(int reg1, int reg2, uint32_t* value) override;
  virtual int set_promiscuous_mode(const std::string& device_name, int port,
                                   bool enable);

 protected:
  std::string device_id_;
  exanic_t* exanic_ = nullptr;
  volatile uint32_t* application_registers_;
  exanic_cycles32_t timestamp_;
  std::atomic_bool health_ok_;
  exanic_rx_t* rx_;
};

class FPGADevice {
 public:
  FPGADevice(Config* config = nullptr);
  int initialize(Config* config);
  int reset();
  int set_hash(const std::set<std::string>& symbols);
  int set_filters();
  int set_promiscuous_mode();
  int receive_data(msg_t* buffer);
  int write_register(int reg1, int reg2, uint32_t* value);

  int do_actions(const register_vector_t& action);

  int read_register(int reg1, int reg2, uint32_t* value);
  bool is_health_ok() { return health_ok_; }
  bool health_check();

 private:
  std::string device_id_;
  exanic_t* exanic_ = nullptr;
  volatile uint32_t* application_registers_;
  exanic_cycles32_t timestamp_;
  bool health_ok_ = true;
  Config* config_;
  exanic_rx_t* rx_;
};

}  // namespace fpga
}  // namespace details
