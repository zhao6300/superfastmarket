#include "hk_fpga_device.h"

#include <sys/stat.h>
#include <sys/wait.h>

#include <cstdlib>
#include <iomanip>
#include <iostream>

#include "log.h"

namespace details {
namespace fpga {

static std::string to_hex_string(int value) {
  std::stringstream ss;
  ss << "0x" << std::setw(8) << std::setfill('0') << std::hex << value;
  return ss.str();
}

HKFPGADevice::~HKFPGADevice() {
  int err = close();
  if (err != 0) {
    Logger::Error("Failed to close HK FPGA device.");
  } else {
    Logger::Info("HK FPGA device closed successfully.");
  }
}

static register_vector_t reset_actions = {
    // 步骤1: 软复位
    {ActionType::WRITE, 0x4124, static_cast<int32_t>(0xf1ba8400), 0,
     "软复位 FPGA 处理模块"},
    {ActionType::WRITE, 0x4124, static_cast<int32_t>(0x00000000), 0,
     "解除软复位"},

    // DDR4 状态检测
    {ActionType::READ, 0x0028, 0, static_cast<int32_t>(0x00000001),
     "等待 DDR4 就绪 (返回值=0x1)"},

    // 步骤2: 配置初始化使能
    {ActionType::WRITE, 0x412c, static_cast<int32_t>(0xffffffff), 0,
     "配置初始化使能"},
    {ActionType::READ, 0x002c, 0, static_cast<int32_t>(0xffffffff),
     "等待初始化完成 (返回值=0xffffffff)"}};

int HKFPGADevice::open() {
  if (config_ == nullptr) {
    Logger::Error("Configuration is not set.");
    return -1;
  }
  if (config_->hk_fpga_devices.empty()) {
    Logger::Error("No HK FPGA device configured.");
    return -1;
  }
  const auto& device_config = config_->hk_fpga_devices[0];
  int err = 0;
  Logger::Info("Opening HK FPGA device: {}.", device_config.name);
  err = ExanicFPGA::open(device_config.device_path, device_config.port);
  if (err != 0) {
    Logger::Error("Failed to open HK FPGA device. {}.",
                  device_config.device_path);
    return -1;
  }
  err = initialize();
  if (err != 0) {
    Logger::Error("Failed to initialize HK FPGA device. {}.",
                  device_config.device_path);
    return -1;
  }
  Logger::Info("HK FPGA device opened successfully. {}.",
               device_config.device_path);
  return 0;
}

int HKFPGADevice::initialize() {
  const char* script = "./init.sh";
  const char* config = "config.txt";
  struct stat sb;

  // 检查脚本是否存在
  if (stat(script, &sb) != 0) {
    Logger::Error("Script file not found: {}", script);
    return -1;
  }

  // 检查是否为普通文件
  if (!S_ISREG(sb.st_mode)) {
    Logger::Error("Script is not a regular file: {}", script);
    return -1;
  }

  std::string cmd;
  // 检查是否可执行
  if (access(script, X_OK) == 0) {
    cmd = std::string(script) + " " + config;
  } else {
    Logger::Warn("Script not executable, running via /bin/sh: {}", script);
    cmd = std::string("/bin/sh ") + script + " " + config;
  }

  Logger::Info("Executing initialization command: {}", cmd);

  int err = system(cmd.c_str());
  if (err == -1) {
    Logger::Error("Failed to execute script: {}", cmd);
    return -1;
  }

  int exitCode = WEXITSTATUS(err);
  if (exitCode != 0) {
    Logger::Error("Script {} exited with code {}", cmd, exitCode);
    return -1;
  }

  Logger::Info("HK FPGA device initialized successfully.");
  return 0;
}

int HKFPGADevice::do_actions(const register_vector_t& actions) {
  if (!health_ok_.load(std::memory_order_relaxed)) {
    Logger::Error("FPGA device {} is not healthy.", device_id_);
    return -1;
  }

  for (const auto& action : actions) {
    Logger::Info(std::string("Action: ") + action.description);

    if (action.type == ActionType::WRITE) {
      uint32_t val = action.value;
      if (write(action.address, action.address, &val) != 0) {
        Logger::Error("Failed to write register at " +
                      to_hex_string(action.address));
        return -1;
      }
    } else if (action.type == ActionType::READ) {
      const int max_attempts = 3;
      bool success = false;
      uint32_t value = 0;

      for (int attempt = 1; attempt <= max_attempts; ++attempt) {
        if (read(action.address, action.address, &value) != 0) {
          Logger::Error("Failed to read register at " +
                        to_hex_string(action.address));
          return -2;
        }

        if (value == static_cast<uint32_t>(action.expected_value)) {
          Logger::Info("Read matched expected value " + to_hex_string(value) +
                       " at address " + to_hex_string(action.address));
          success = true;
          break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }

      if (!success) {
        Logger::Error(
            "Failed to set register at address " +
            to_hex_string(action.address) + " to expected value " +
            to_hex_string(action.expected_value) +
            " after 3 attempts. Last read value: " + to_hex_string(value));
        return -3;
      }
    }
  }
  return 0;
}

int HKFPGADevice::reset() {
  Logger::Info("Resetting HK FPGA device.");
  size_t err = do_actions(reset_actions);
  if (err != 0) {
    Logger::Error("Failed to reset HK FPGA device.");
    return -1;
  }
  Logger::Info("HK FPGA device reset successfully.");
  return 0;
}

int HKFPGADevice::receive_data(msg_t* buffer) {
  ssize_t sz = exanic_receive_frame(rx_, buffer->raw_data,
                                    buffer->raw_data_size, &timestamp_);

  if (sz < 0) {
    Logger::Error("Failed to receive data from FPGA device: {}. error={}",
                  config_->fpga_devices[0].name, sz);
  }
  buffer->payload_size = sz;
  return sz;
}

}  // namespace fpga

}  // namespace details
