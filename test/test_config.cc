#include <gtest/gtest.h>
#include <yaml-cpp/yaml.h>

#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>

#include "config.h"

const std::string yaml_content = R"(
---
# 设备配置，包括 FPGA、以太网接口和特殊类型设备的详细信息
device:
  - name: "exanic0"                          # 设备名称，用于唯一标识设备
    type: "fpga"                             # 设备类型，支持 "fpga"、"ethernet"、"ef" 等
    description: "network interface"         # 描述设备的用途或功能
    port: 0                                  # 端口号，适用于 FPGA 类型设备
    enable_promiscuous: true                 # 是否启用混杂模式，允许接收所有流量
    buffer_size: 4096                        # 数据缓冲区大小（以字节为单位）
    enable: true                             # 是否启用该设备
  
    multipath:
      - group: 1                                 # 路由组 ID
        src: 10.0.0.1                            # 源地址
        sport: 10                                # 源端口
        dst: 10.0.0.2                            # 目标地址
        dport: 12                                # 目标端口
        description: "test"                      # 描述

      - group: 2
        src: 10.0.0.1
        sport: 10
        dst: 10.0.0.2
        dport: 12
        description: "test"

    multicast:
      - group: 1                                 # 组播组 ID
        src: 10.0.0.1                            # 源地址
        sport: 10                                # 源端口
        smac: 00:00:00:00:00:00                  # 源 MAC 地址
        dst: 224.0.0.1                           # 目标组播地址
        dport: 12                                # 目标端口
        dmac: 00:00:00:00:00:00                  # 目标 MAC 地址
        description: "test"                      # 描述

  - name: "eth0"                             # 以太网设备名称
    type: "ethernet"                         # 设备类型为以太网
    listen_addr: "0.0.0.0"                   # 监听地址，通常为 0.0.0.0 表示监听所有地址
    netmask: 24                              # 子网掩码，用于网络地址计算
    listen_port: 10                          # 监听端口号
    multicast_addr: "224.0.0.1"              # 组播地址
    interface_addr: "10.0.0.1"               # 接口地址，通常是设备 IP
    msg_size: 1024                           # 单条消息的最大大小（以字节为单位）
    description: "network interface"         # 描述
    buffer_size: 4096                        # 数据缓冲区大小
    enable: false                            # 是否启用该设备

  - name: "solarflare0"                      # 特殊类型设备名称
    type: "ef"                               # 设备类型，例如 Solarflare
    interface: abc                           # 接口标识
    ethertype: vlan                          # 数据帧的以太网类型
    enable: true                             # 是否启用该设备
    buffer_size: 2048                        # 单个缓冲区大小
    buffer_count: 4096                       # 缓冲区数量
    poll_batch_size: 16                      # 批量轮询的大小
    refill_batch_size: 16                    # 批量补充的大小
    timestamp: true                          # 是否启用时间戳功能
    filter_spec: "tcp"                       # 数据过滤规则，例如 "tcp" 表示过滤 TCP 流量
    description: "network interface"         # 描述设备

# 流配置，指定每个流所属设备及描述
streams:
  - name: "stream1"                          # 流名称
    device: "exanic0"                        # 绑定的设备名称
    description: "stream1"                   # 流的描述

  - name: "stream2"
    device: "eth0"
    description: "stream2"

  - name: "stream3"
    device: "solarflare0"
    description: "stream3"

# 高可用策略配置
high_availability:
  - name: "ha1"                              # 高可用配置名称
    strategy: "active-standby"               # 策略类型（active-standby 或 active-active）
    primary: "fpga"                          # 主设备名称
    secondary: "solarflare0"                 # 备设备名称
    laggy: 100                               # 容许的消息最大数量
    pressure: 100                            # 设备的负载压力阈值
    description: "active-standby"            # 描述

  - name: "ha2"
    strategy: "active-active"
    primary: "fpga"
    secondary: "solarflare0"
    description: "active-active"

# 系统配置，包括 CPU、内存对齐及日志配置
system:
  cpu_id: 1                                  # 绑定到的 CPU 核心 ID
  numa_node: 0                               # 绑定到的 NUMA 节点
  affinity: true                             # 是否启用 CPU 亲和性
  alignment: 4096                            # 内存对齐大小（以字节为单位）
  buffer_size: 4096                          # 系统级缓冲区大小
  debug: false                               # 是否启用调试模式
  ha_strategy: "ha1"                         # 默认使用的高可用策略
  log:                                       # 日志配置
    level: 0                                 # 日志级别（0 表示最低级别）
    file: "./market.log"                     # 日志文件路径
    size: 10485760                           # 日志文件最大大小（以字节为单位）
    count: 3                                 # 日志文件滚动的数量
    interval: 60                             # 日志刷新间隔（秒）
    sync: true                               # 是否启用同步日志写入
    console: true                            # 是否输出日志到控制台
    format: "[%Y-%m-%d %T.%e][%t][%l][%n] %v" # 日志格式

# 合约配置
symbols:
  - T[0,9]                                   # 合约范围，表示 T0 到 T9
  - HO                                       # 单个合约符号
)";

class ConfigTest : public ::testing::Test {
 protected:
  Config* config;

  void WriteYamlToFile(const std::string& file_path) {
    std::ofstream ofs(file_path);
    if (!ofs) {
      throw std::runtime_error("Failed to open file for writing");
    }
    ofs << yaml_content;
  }

  void SetUp() override {
    std::string yaml_path = "./market_api.yaml";
    WriteYamlToFile(yaml_path);
    config = config_create(yaml_path.c_str());
  }

  void TearDown() override { config_destroy(config); }
};

TEST_F(ConfigTest, ParseDevices) {
  EXPECT_EQ(config->fpga_devices.size(), 1);
  EXPECT_EQ(config->ethernet_devices.size(), 1);

  const auto& fpga_device = config->fpga_devices[0];
  EXPECT_EQ(fpga_device.name, "exanic0");
  EXPECT_EQ(fpga_device.type, "fpga");
  EXPECT_EQ(fpga_device.description, "network interface");
  EXPECT_EQ(fpga_device.port, 0);
  EXPECT_EQ(fpga_device.buffer_size, 4096);
  EXPECT_TRUE(fpga_device.enable);

  const auto& ethernet_device = config->ethernet_devices[0];
  EXPECT_EQ(ethernet_device.name, "eth0");
  EXPECT_EQ(ethernet_device.type, "ethernet");
  EXPECT_EQ(ethernet_device.listen_addr, "0.0.0.0");
  EXPECT_EQ(ethernet_device.listen_port, 10);
  EXPECT_EQ(ethernet_device.interface_addr, "10.0.0.1");
  EXPECT_EQ(ethernet_device.multicast_addr, "224.0.0.1");
  EXPECT_EQ(ethernet_device.netmask, 24);
  EXPECT_EQ(ethernet_device.buffer_size, 4096);
  EXPECT_FALSE(ethernet_device.enable);
}

TEST_F(ConfigTest, ParseSystem) {
  EXPECT_EQ(config->system.cpu_id, 1);
  EXPECT_TRUE(config->system.affinity);
  EXPECT_EQ(config->system.alignment, 4096);
  EXPECT_EQ(config->system.buffer_size, 4096);
  EXPECT_FALSE(config->system.debug);

  const auto& log_config = config->system.log_config;
  EXPECT_EQ(log_config.level, 0);
  EXPECT_EQ(log_config.file, "./market.log");
  EXPECT_EQ(log_config.size, 10485760);
  EXPECT_EQ(log_config.count, 3);
  EXPECT_EQ(log_config.interval, 60);
  EXPECT_TRUE(log_config.sync);
  EXPECT_TRUE(log_config.console);
  EXPECT_EQ(log_config.format, "[%Y-%m-%d %T.%e][%t][%l][%n] %v");
}

TEST_F(ConfigTest, ParseSymbols) {
  EXPECT_TRUE(config->symbols.count("T0"));
  EXPECT_TRUE(config->symbols.count("T1"));
  EXPECT_TRUE(config->symbols.count("T2"));
  EXPECT_TRUE(config->symbols.count("T3"));
  EXPECT_TRUE(config->symbols.count("T4"));
  EXPECT_TRUE(config->symbols.count("T5"));
  EXPECT_TRUE(config->symbols.count("T6"));
  EXPECT_TRUE(config->symbols.count("T7"));
  EXPECT_TRUE(config->symbols.count("T8"));
  EXPECT_TRUE(config->symbols.count("T9"));
  EXPECT_TRUE(config->symbols.count("HO"));
}
