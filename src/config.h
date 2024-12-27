/*
 * Author: zw
 * Date: 2025-01-05
 * Description:
 */

#ifndef CONFIG_H
#define CONFIG_H

#include <yaml-cpp/yaml.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

struct ShengliConfig {
  std::string name;
  std::string type;
  std::string description;
  bool enable;
  int buffer_size;
  std::string config_path;
  std::string symbol_fut_file;
  std::string symbol_opt_file;
};

struct EthernetDevice {
  std::string name;
  std::string type;
  std::string description;
  std::string listen_addr;
  int listen_port;
  std::string interface_addr;
  std::string multicast_addr;
  int netmask;
  bool enable;
  int msg_size;
  int buffer_size;
};

struct EfDeviceConfig {
  std::string name;
  std::string type;
  std::string interface;
  std::string ethertype;
  std::string filter_spec;
  bool enable;
  int buffer_size;
  int buffer_count;
  int poll_batch_size;
  int refill_batch_size;
  bool timestamp;
  std::string description;
};

struct LogConfig {
  int level;           // Log level
  std::string file;    // Log file path
  int size;            // Max log file size
  int count;           // Number of log file backups
  int interval;        // Log sync interval
  bool sync;           // Enable log synchronization
  bool console;        // Enable console logging
  std::string format;  // Log format string
};
struct SystemConfig {
  int cpu_id;
  int numa_node;
  bool affinity;
  int alignment;
  int buffer_size;
  bool debug;
  std::string ha_strategy;
  LogConfig log_config;
  bool batch_mode;
  int batch_size;
};

struct Multipath {
  int group;
  std::string src;
  int sport;
  std::string dst;
  int dport;
  std::string description;
};

struct Multicast {
  int group;
  std::string src;
  int sport;
  std::string smac;
  std::string dst;
  int dport;
  std::string dmac;
  std::string description;
};

struct FpgaDevice {
  std::string name;
  std::string type;
  std::string description;
  int port;
  bool enable;
  bool enable_promiscuous;
  int buffer_size;
  std::vector<Multipath> multipaths;
  std::vector<Multicast> multicasts;
};

struct StreamConfig {
  std::string name;
  std::string device;
  std::string description;
};

struct BaseConfig {
  std::string strategy;
  virtual ~BaseConfig() = default;
};

struct ActiveStandbyConfig : public BaseConfig {
  std::string primary;
  std::string secondary;
  int laggy;
  int pressure;
  std::string description;

  ActiveStandbyConfig() { strategy = "active_standby"; }
};

struct ActiveActiveConfig : public BaseConfig {
  std::string primary;
  std::string secondary;
  std::string description;

  ActiveActiveConfig() { strategy = "active_active"; }
};
struct HighAvailabilityConfig {
  using base_config_ptr = std::shared_ptr<BaseConfig>;
  std::unordered_map<std::string, base_config_ptr> ha;

  bool parseHighAvailability(const YAML::Node& node);

  base_config_ptr getConfig(const std::string& name) const {
    auto it = ha.find(name);
    if (it != ha.end()) {
      return it->second;
    }
    return nullptr;
  }
};

struct HKFPGADevice {
  std::string name;
  std::string type;
  std::string device_path;
  std::string description;
  int port;
  int buffer_size;
  bool enable;
  bool enable_promiscuous;
  bool shot_cut_mode;
};

struct Config {
  SystemConfig system;
  std::vector<FpgaDevice> fpga_devices;
  std::vector<EthernetDevice> ethernet_devices;
  std::vector<HKFPGADevice> hk_fpga_devices;
  std::vector<EfDeviceConfig> ef_devices;
  std::unordered_map<std::string, StreamConfig> streams;
  HighAvailabilityConfig high_availability;
  std::set<std::string> symbols;
  ShengliConfig shengli_device;
  bool enable_debug;

  std::condition_variable cv;
  std::mutex mtx;
  std::atomic<bool> ready{false};
  bool wait_for_ready(std::chrono::milliseconds timeout_duration =
                          std::chrono::milliseconds(10));
  void notify_ready();

  std::unordered_map<std::string, std::string> custom_settings;
  const StreamConfig* find_stream_by_name(const std::string& name) const {
    auto it = streams.find(name);
    return it != streams.end() ? &it->second : nullptr;
  }
  int add_or_update_symbol(const std::string& symbol);
};

extern "C" Config* config_create(const char* path);
extern "C" void config_destroy(Config* config);
extern "C" void config_print(Config* config);
extern "C" int config_add_symbol(Config* config, const char* symbol);

struct ErrorEntry {
  const char* message;  // 错误描述
};

#define ERROR_CODES(ERROR)                                          \
  ERROR(OK, "OK")                                                   \
  ERROR(ERROR_INVALID_CONFIGURATION, "Invalid configuration")       \
  ERROR(ERROR_NETWORK_ERROR, "Network error")                       \
  ERROR(ERROR_TIMEOUT_ERROR, "Timeout error")                       \
  ERROR(ERROR_UNINITIALIZED, "Uninitialized error")                 \
  ERROR(ERROR_UNKNOWN_ERROR, "Unknown error")                       \
  ERROR(SYMBOL_UPDATED, "Symbol already exists, updated")           \
  ERROR(SYMBOL_INVALID, "Invalid symbol")                           \
  ERROR(SYMBOL_UNKNOWN, "Unknown symbol-related error")             \
  ERROR(ERROR_BUFFER_ALLOCATION_FAILED, "Buffer allocation failed") \
  ERROR(ERROR_BUFFER_FULL, "Buffer full")                           \
  ERROR(ERROR_STREAM_READ, "Stream read error")                     \
  ERROR(ERROR_STREAM_WRITE, "Stream write error")                   \
  ERROR(ERROR_GATE_ALREADY_OPEN, "Gate already open")               \
  ERROR(ERROR_GATE_ALREADY_CLOSED, "Gate already closed")           \
  ERROR(ERROR_GATE_WAIT_TIMEOUT, "Gate wait timeout")               \
  ERROR(ERROR_GATE_OPERATION_FAILED, "Gate operation failed")

// Define the ErrorCode enum and ErrorEntry table
#define DEFINE_ENUM_AND_MESSAGE(ERROR_CODE, MESSAGE) ERROR_CODE,

// Define the ErrorEntry struct initialization
#define DEFINE_ERROR_ENTRY(ERROR_CODE, MESSAGE) {MESSAGE},

// Enum definition
enum ErrorCode { ERROR_CODES(DEFINE_ENUM_AND_MESSAGE) };

// ErrorEntry table
static const ErrorEntry error_table[] = {ERROR_CODES(DEFINE_ERROR_ENTRY)};

#endif  // CONFIG_H
