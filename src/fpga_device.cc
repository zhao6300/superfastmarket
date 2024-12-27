#include "fpga_device.h"

#include <net/if.h>
#include <sys/ioctl.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>

#include "config.h"
#include "log.h"
#include "utils.h"

namespace details {
namespace fpga {

static std::string to_hex_string(int value) {
  std::stringstream ss;
  ss << "0x" << std::setw(8) << std::setfill('0') << std::hex << value;
  return ss.str();
}

std::vector<RegisterAction> generate_hash_actions(
    const std::string& construct_id, int32_t index) {
  std::vector<RegisterAction> actions;
  const std::string& part3 = construct_id.substr(0, 8);
  const std::string& part2 = construct_id.substr(8, 8);
  const std::string& part1 = construct_id.substr(16, 8);
  const std::string& part0 = construct_id.substr(24, 8);

  actions.push_back({ActionType::WRITE, 0x1010, hexstr_to_int32(part0), 0,
                     "Write ConstructId[31:0]"});
  actions.push_back({ActionType::WRITE, 0x1011, hexstr_to_int32(part1), 0,
                     "Write ConstructId[63:32]"});
  actions.push_back({ActionType::WRITE, 0x1012, hexstr_to_int32(part2), 0,
                     "Write ConstructId[95:64]"});
  actions.push_back({ActionType::WRITE, 0x1013, hexstr_to_int32(part3), 0,
                     "Write ConstructId[127:96]"});
  actions.push_back({ActionType::WRITE, 0x1014, index, 0, "Write Index"});

  actions.push_back({ActionType::WRITE, 0x100f, 0x11, 0, "Write 0x100f 0x11"});
  actions.push_back(
      {ActionType::READ, 0x000f, 0, 0x0003, "Read 0x000f, expected 0x0003"});
  actions.push_back(
      {ActionType::WRITE, 0x100f, 0x101, 0, "Write 0x100f 0x101"});
  actions.push_back({ActionType::READ, 0x0010, 0, hexstr_to_int32(part0),
                     "Read ConstructId[31:0]"});
  actions.push_back({ActionType::READ, 0x0011, 0, hexstr_to_int32(part1),
                     "Read ConstructId[63:32]"});
  actions.push_back({ActionType::READ, 0x0012, 0, hexstr_to_int32(part2),
                     "Read ConstructId[95:64]"});
  actions.push_back({ActionType::READ, 0x0013, 0, hexstr_to_int32(part3),
                     "Read ConstructId[127:96]"});

  actions.push_back({ActionType::READ, 0x0014, 0, 0x1 << 12 | index,
                     "Read State and Index, expected state=0x1, Index=0"});
  actions.push_back({ActionType::WRITE, 0x100f, 0x0, 0,
                     "Write 0x100f 0x0 (have config done)"});

  return std::move(actions);
}

static register_vector_t reset_actions = {
    {ActionType::WRITE, 0x100c, static_cast<int32_t>(0xf1ba8400), 0,
     "FPGA soft reset: write 0xf1ba8400 (soft reset)"},
    {ActionType::WRITE, 0x100c, static_cast<int32_t>(0x0), 0,
     "FPGA soft reset: write 0x0 (release reset)"},
    {ActionType::WRITE, 0x100d, static_cast<int32_t>(0x1), 0,
     "Hash initial: write 0x1 (initialize hash content)"},
    {ActionType::WRITE, 0x100d, static_cast<int32_t>(0x0), 0,
     "Hash initial: write 0x0 (reset hash content)"},
    {ActionType::WRITE, 0x2000, static_cast<int32_t>(0x0000), 0,
     "Clear net packets in sof counter (write 0x0000)"},
    {ActionType::WRITE, 0x2001, static_cast<int32_t>(0x0000), 0,
     "Clear net packets in eof counter (write 0x0000)"},
    {ActionType::WRITE, 0x2002, static_cast<int32_t>(0x0000), 0,
     "Clear net packets payload sof counter (write 0x0000)"},
    {ActionType::WRITE, 0x2003, static_cast<int32_t>(0x0000), 0,
     "Clear net packets payload eof counter (write 0x0000)"},
    {ActionType::WRITE, 0x2004, static_cast<int32_t>(0x0000), 0,
     "Clear net packets payload sof (matching 0x054c) (write 0x0000)"},
    {ActionType::WRITE, 0x2005, static_cast<int32_t>(0x0000), 0,
     "Clear net packets payload eof (matching 0x054c) (write 0x0000)"},
    {ActionType::WRITE, 0x2006, static_cast<int32_t>(0x0000), 0,
     "Clear PCIe packets send to host sof counter (write 0x0000)"},
    {ActionType::WRITE, 0x2007, static_cast<int32_t>(0x0000), 0,
     "Clear PCIe packets send to host eof counter (write 0x0000)"},
    {ActionType::WRITE, 0x2008, static_cast<int32_t>(0x0000), 0,
     "Clear net packets send to MAC sof counter (write 0x0000)"},
    {ActionType::WRITE, 0x2009, static_cast<int32_t>(0x0000), 0,
     "Clear net packets send to MAC eof counter (write 0x0000)"},
    {ActionType::WRITE, 0x200a, static_cast<int32_t>(0x0000), 0,
     "Clear additional counters (0x200a) (write 0x0000)"},
    {ActionType::WRITE, 0x200b, static_cast<int32_t>(0x0000), 0,
     "Clear additional counters (0x200b) (write 0x0000)"},
    {ActionType::WRITE, 0x200c, static_cast<int32_t>(0x0000), 0,
     "Clear additional counters (0x200c) (write 0x0000)"},
    {ActionType::WRITE, 0x200d, static_cast<int32_t>(0x0000), 0,
     "Clear additional counters (0x200d) (write 0x0000)"},
    {ActionType::WRITE, 0x200e, static_cast<int32_t>(0x0000), 0,
     "Clear additional counters (0x200e) (write 0x0000)"},
    {ActionType::WRITE, 0x200f, static_cast<int32_t>(0x0000), 0,
     "Clear additional counters (0x200f) (write 0x0000)"},
    {ActionType::READ, 0xd, static_cast<int32_t>(0x0),
     static_cast<int32_t>(0x1),
     "Wait for hash initialization: read until value 0x1 (expected value "
     "0x1)"}};

register_vector_t generate_filters_actions(const Config* const config) {
  int count = 0;
  int32_t shift = 0;
  register_vector_t actions;
  actions.push_back(
      {ActionType::WRITE, 0x1000, static_cast<int32_t>(0x00), 0,
       "tuple disable:配置时关闭四元组使能,避免导致配置时产生错误报文"});
  const auto& multipaths = config->fpga_devices[0].multipaths;
  int32_t tuple_enable = 0xffff;
  for (auto& multipath : multipaths) {
    actions.push_back({ActionType::WRITE, 0x1001 + count,
                       ipv4_to_int32(multipath.src), 0, "Write src ip"});
    actions.push_back({ActionType::WRITE, 0x1002 + count,
                       ipv4_to_int32(multipath.dst), 0, "Write dst ip"});
    actions.push_back({ActionType::WRITE, 0x1003 + count, multipath.sport, 0,
                       "Write src port"});
    actions.push_back({ActionType::WRITE, 0x1004 + count, multipath.dport, 0,
                       "Write dst port"});
    if (multipath.src == "0.0.0.0") {
      tuple_enable &= ~(0x1 << (1 + shift));
    }

    if (multipath.dst == "0.0.0.0") {
      tuple_enable &= ~(0x1 << (2 + shift));
    }

    if (multipath.sport == 0) {
      tuple_enable &= ~(0x1 << (3 + shift));
    }

    if (multipath.dport == 0) {
      tuple_enable &= ~(0x1 << (4 + shift));
    }
    count += 4;
    shift += 8;
  }
  const auto& multicasts = config->fpga_devices[0].multicasts;
  count = 0;
  const auto& multicast = multicasts[0];
  int64_t smac = mac_to_int64(multicast.smac);
  int64_t dmac = mac_to_int64(multicast.dmac);
  actions.push_back({ActionType::WRITE, 0x1015 + count,
                     static_cast<int32_t>(dmac & 0xffffffff), 0,
                     "group three for Multicast, dst mac"});
  actions.push_back({ActionType::WRITE, 0x1016 + count,
                     static_cast<int32_t>((dmac >> 32) & 0xffffffff), 0,
                     "group three for Multicast, dst mac [47:32]"});
  actions.push_back({ActionType::WRITE, 0x1017 + count,
                     static_cast<int32_t>(smac & 0xffffffff), 0,
                     "group three for Multicast, src mac"});
  actions.push_back({ActionType::WRITE, 0x1018 + count,
                     static_cast<int32_t>((smac >> 32) & 0xffffffff), 0,
                     "group three for Multicast, src mac [47:32]"});

  actions.push_back({ActionType::WRITE, 0x1019 + count,
                     ipv4_to_int32(multicast.src), 0,
                     "group three for Multicast, src ip"});
  actions.push_back({ActionType::WRITE, 0x101a + count,
                     ipv4_to_int32(multicast.dst), 0,
                     "group three for Multicast, dst ip"});
  actions.push_back(
      {ActionType::WRITE, 0x101b + count, multicast.sport, 0, "src port"});
  actions.push_back(
      {ActionType::WRITE, 0x101c + count, multicast.dport, 0, "dst port"});

  actions.push_back({ActionType::WRITE, 0x1009, static_cast<int32_t>(0x2), 0,
                     "packet type is tcp(0x1) or udp(0x2) or "
                     "both(0x3),选择输入的报文类型,目前是UDP报文0x2"});

  actions.push_back(
      {ActionType::WRITE, 0x1000, tuple_enable, 0, "tuple enable"});

  return std::move(actions);
}

static RegisterAction wr[] = {
    {ActionType::WRITE, 0x1000, static_cast<int32_t>(0x00), 0,
     "tuple disable:配置时关闭四元组使能,避免导致配置时产生错误报文"},
    {ActionType::WRITE, 0x1001, static_cast<int32_t>(0xac181221), 0,
     "group one src ip config"},
    {ActionType::WRITE, 0x1002, static_cast<int32_t>(0xe8080012), 0,
     "group one dst ip config"},
    {ActionType::WRITE, 0x1003, static_cast<int32_t>(0x00004e8f), 0,
     "group one src port config"},
    {ActionType::WRITE, 0x1004, static_cast<int32_t>(0x00004e8e), 0,
     "group one dst ip config"},
    {ActionType::WRITE, 0x1005, static_cast<int32_t>(0xac181625), 0,
     "group two src ip config"},
    {ActionType::WRITE, 0x1006, static_cast<int32_t>(0xe8080012), 0,
     "group two dst ip config"},
    {ActionType::WRITE, 0x1007, static_cast<int32_t>(0x0000565f), 0,
     "group two src port config"},
    {ActionType::WRITE, 0x1008, static_cast<int32_t>(0x0000565e), 0,
     "group two dst ip config"},

    {ActionType::WRITE, 0x1015, static_cast<int32_t>(0x5e080001), 0,
     "group three for Multicast, dst mac 0x01005e080001 config"},
    {ActionType::WRITE, 0x1016, static_cast<int32_t>(0x00000100), 0,
     "group three for Multicast, dst mac[47:32] config"},
    {ActionType::WRITE, 0x1017, static_cast<int32_t>(0xeb7cd0cb), 0,
     "group three for Multicast, src mac 0xbcd0eb7cd0cb config"},
    {ActionType::WRITE, 0x1018, static_cast<int32_t>(0x0000bcd0), 0,
     "group three for Multicast, src mac[47:32] config"},
    {ActionType::WRITE, 0x1019, static_cast<int32_t>(0xac181201), 0,
     "group three for Multicast, src ip 0xac181201 config"},
    {ActionType::WRITE, 0x101a, static_cast<int32_t>(0xe8080001), 0,
     "group three for Multicast, dst ip 0xe8080001 config"},
    {ActionType::WRITE, 0x101b, static_cast<int32_t>(0x00008157), 0,
     "group three for Multicast, src port config"},
    {ActionType::WRITE, 0x101c, static_cast<int32_t>(0x00008156), 0,
     "group three for Multicast, dst port config"},
    {ActionType::WRITE, 0x1009, static_cast<int32_t>(0x2), 0,
     "packet type is tcp(0x1) or udp(0x2) or "
     "both(0x3),选择输入的报文类型,目前是UDP报文0x2"},
    //{0x100a, static_cast<int32_t>(0x0000), 0, "pcie port enable:ch0~ch7,no
    // used ,only for debug,pcie port 1 dump debug data"}, {0x100e,
    // static_cast<int32_t>(0x1), 0, "hash unable:when set 0x1,all
    // instrumentids send to pcie,不进行滤波,所有合约都进行处理"},
    {ActionType::WRITE, 0x1000, static_cast<int32_t>(0xffff), 0,
     "tuple enable"}};

FPGADevice::FPGADevice(Config* config)
    : config_(config), exanic_(nullptr), application_registers_(nullptr) {}

int FPGADevice::reset() { return do_actions(reset_actions); }
int FPGADevice::set_hash(const std::set<std::string>& symbols) {
  size_t index = 0;
  Logger::Info("Setting hash for symbols ");
  for (const auto& symbol : config_->symbols) {
    Logger::Info("Processing symbol: " + symbol);
    auto construct_id = stringToHex(symbol);
    Logger::Info("Construct ID: " + construct_id);
    auto actions = generate_hash_actions(construct_id, index);
    if (actions.empty()) {
      Logger::Error("Failed to generate hash actions for symbol: " + symbol);
      return -1;
    }
    size_t err = do_actions(actions);
    if (err != 0) {
      Logger::Error("Failed to set hash.");
      return -1;
    }
    index++;
  }
  return 0;
}

int FPGADevice::set_filters() {
  Logger::Info("Setting filters.");
  auto actions = generate_filters_actions(config_);
  size_t err = do_actions(actions);
  if (err != 0) {
    Logger::Error("Failed to set filters.");
    return -1;
  }
  return 0;
}

int FPGADevice::initialize(Config* config) {
  // Initialize FPGA hardware

  if (config == nullptr) {
    config = config_;
  }

  int err = 0;

  exanic_ = exanic_acquire_handle(config->fpga_devices[0].name.c_str());
  if (!exanic_) {
    Logger::Error("FPGA device acquisition failed for device: {}.",
                  config->fpga_devices[0].name);
    exanic_ = nullptr;
    return -1;
  }

  if (!exanic_get_promiscuous_mode(exanic_, config_->fpga_devices[0].port)) {
    if (set_promiscuous_mode() == -1) {
      Logger::Error("Failed to set promiscuous mode.");
      return -1;
    }
  }

  application_registers_ = exanic_get_extended_devkit_registers(exanic_);
  if (!application_registers_) {
    Logger::Error("Failed to get device registers.");
    return -1;
  }

  Logger::Info("FPGA device initialized successfully.");

  rx_ = exanic_acquire_rx_buffer(exanic_, config_->fpga_devices[0].port, 0);
  if (!rx_) {
    Logger::Error("Failed to acquire RX buffer for FPGA device: {}.",
                  config_->fpga_devices[0].name);
    rx_ = nullptr;
    return -1;
  }
  err = reset();
  if (err != 0) {
    Logger::Error("Failed to reset FPGA device.");
    return -1;
  }
  Logger::Info("FPGA device reset complete.");
  err = set_hash(config->symbols);
  if (err != 0) {
    Logger::Error("Failed to set hash for FPGA device.");
    return -1;
  }
  Logger::Info("FPGA device hash configuration complete.");
  err = set_filters();
  if (err != 0) {
    Logger::Error("Failed to set filters for FPGA device.");
    return -1;
  }
  Logger::Info("FPGA device filter configuration complete.");
  return 0;
}

int FPGADevice::set_promiscuous_mode() {
  Logger::Info("Setting promiscuous mode for FPGA device {}.",
               config_->fpga_devices[0].name);
  struct ifreq ifr;
  int fd, ret;
  memset(&ifr, 0, sizeof(ifr));
  if (exanic_get_interface_name(exanic_, config_->fpga_devices[0].port,
                                ifr.ifr_name, sizeof(ifr.ifr_name)) == -1) {
    Logger::Error("Failed to get interface name for FPGA device: {}.",
                  config_->fpga_devices[0].name);
    return -1;
  }

  fd = socket(AF_INET, SOCK_DGRAM, 0);
  ret = ioctl(fd, SIOCGIFFLAGS, &ifr);
  if (ret != -1) {
    if (config_->fpga_devices[0].enable_promiscuous)
      ifr.ifr_flags |= IFF_PROMISC;
    else
      ifr.ifr_flags &= ~IFF_PROMISC;

    ret = ioctl(fd, SIOCSIFFLAGS, &ifr);
  }
  close(fd);

  if (ret == -1) {
    Logger::Error("Failed to {} promiscuous mode ({}).{}",
                  config_->fpga_devices[0].enable_promiscuous
                      ? "enable"
                      : "disable",  // Promiscuous mode action
                  strerror(errno),  // Error string
                  config_->fpga_devices[0].enable_promiscuous
                      ? ", continuing anyway"
                      : "");  // Additional info
    return -1;
  }
  return 0;
}

int FPGADevice::receive_data(msg_t* buffer) {
  ssize_t sz = exanic_receive_frame(rx_, buffer->raw_data,
                                    buffer->raw_data_size, &timestamp_);

  if (sz < 0) {
    Logger::Error("Failed to receive data from FPGA device: {}.",
                  config_->fpga_devices[0].name);
  }
  buffer->payload_size = sz;
  return sz;
}

bool FPGADevice::health_check() { return true; }

int FPGADevice::write_register(int reg1, int reg2, uint32_t* value) {
  int count = 0;
  for (int i = reg1; i <= reg2; i++) {
    application_registers_[i] = value[count];
    count++;
  }
  return 0;
}

int FPGADevice::read_register(int reg1, int reg2, uint32_t* value) {
  int count = 0;
  for (int i = reg1; i <= reg2; i++) {
    value[count] = application_registers_[i];
    count++;
  }
  return 0;
}

int FPGADevice::do_actions(const register_vector_t& actions) {
  if (!health_ok_) {
    Logger::Error("FPGA device is not healthy.");
    return -1;
  }

  Logger::Info("Starting to process actions:");

  for (const auto& action : actions) {
    uint32_t value = 0;

    auto action_value = action.value;
    if (action.expected_value == 0) {
      Logger::Debug("Writing register at address " +
                    to_hex_string(action.address) + " with value " +
                    to_hex_string(action.value) +
                    (action.description
                         ? (", Description: " + std::string(action.description))
                         : ""));
      if (write_register(action.address, action.address,
                         reinterpret_cast<uint32_t*>(&action_value)) != 0) {
        Logger::Error("Failed to write register.");
        return -1;
      }

    } else {
      bool success = false;

      for (int i = 0; i < 3; ++i) {
        if (read_register(action.address, action.address, &value) != 0) {
          Logger::Error("Failed to read register.");
          return -1;
        }

        Logger::Debug("Read register at address " +
                      to_hex_string(action.address) +
                      ", Value read: " + to_hex_string(value));

        if (value == static_cast<uint32_t>(action.expected_value)) {
          success = true;
          break;
        }
        std::this_thread::sleep_for(
            std::chrono::milliseconds(100));  // Wait 100ms
      }
      if (!success) {
        Logger::Error("Failed to set register at address 0x" +
                      to_hex_string(action.address) + " to expected value 0x" +
                      to_hex_string(action.expected_value) +
                      " after 3 attempts. Last read value: 0x" +
                      to_hex_string(value));
        return -1;
      }
    }
  }
  return 0;
}

ExanicFPGA::~ExanicFPGA() { close(); }

int ExanicFPGA::set_promiscuous_mode(const std::string& device_name, int port,
                                     bool enable) {
  Logger::Info("Setting promiscuous mode for FPGA device {}.", device_name);
  struct ifreq ifr;
  int fd, ret;
  memset(&ifr, 0, sizeof(ifr));
  if (exanic_get_interface_name(exanic_, port, ifr.ifr_name,
                                sizeof(ifr.ifr_name)) == -1) {
    Logger::Error("Failed to get interface name for FPGA device: {}.",
                  device_name);
    return -1;
  }

  fd = socket(AF_INET, SOCK_DGRAM, 0);
  ret = ioctl(fd, SIOCGIFFLAGS, &ifr);
  if (ret != -1) {
    if (enable)
      ifr.ifr_flags |= IFF_PROMISC;
    else
      ifr.ifr_flags &= ~IFF_PROMISC;

    ret = ioctl(fd, SIOCSIFFLAGS, &ifr);
  }
  ::close(fd);

  if (ret == -1) {
    Logger::Error("Failed to {} promiscuous mode ({}).{}",
                  enable ? "enable" : "disable",  // Promiscuous mode action
                  strerror(errno),                // Error string
                  enable ? ", continuing anyway" : "");  // Additional info
    return -1;
  }
  return 0;
}

int ExanicFPGA::reset() { return 0; }

int ExanicFPGA::open(const std::string& device_name, int port) {
  Logger::Info("Opening FPGA device: {}.", device_name);
  if (device_name.empty()) {
    Logger::Error("Device name is empty.");
    return -1;
  }
  int err = 0;

  exanic_ = exanic_acquire_handle(device_name.c_str());
  if (!exanic_) {
    Logger::Error("FPGA device acquisition failed for device: {}.",
                  device_name);
    return -1;
  }

  if (!exanic_get_promiscuous_mode(exanic_, port)) {
    if (set_promiscuous_mode(device_name, port, true) == -1) {
      Logger::Error("Failed to set promiscuous mode.");
      return -1;
    }
  }

  application_registers_ = exanic_get_extended_devkit_registers(exanic_);
  if (!application_registers_) {
    Logger::Error("Failed to get device registers.");
    return -1;
  }

  Logger::Info("FPGA device initialized successfully.");

  rx_ = exanic_acquire_rx_buffer(exanic_, port, 0);
  if (!rx_) {
    Logger::Error("Failed to acquire RX buffer for FPGA device: {}.",
                  device_name);
    return -1;
  }
  Logger::Info("FPGA device opened successfully.");
  return 0;
}

int ExanicFPGA::close() {
  if (exanic_) {
    if (rx_) exanic_release_rx_buffer(rx_);
    if (exanic_) exanic_release_handle(exanic_);
    exanic_ = nullptr;
    rx_ = nullptr;
    Logger::Info("FPGA device closed.");
  }
  return 0;
}

int ExanicFPGA::write(int reg1, int reg2, uint32_t* value) {
  int count = 0;
  for (int i = reg1; i <= reg2; i++) {
    application_registers_[i] = value[count];
    count++;
  }
  return 0;
}
int ExanicFPGA::read(int reg1, int reg2, uint32_t* value) {
  int count = 0;
  for (int i = reg1; i <= reg2; i++) {
    value[count] = application_registers_[i];
    count++;
  }
  return 0;
}

}  // namespace fpga
}  // namespace details