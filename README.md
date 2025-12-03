Market SDK2 文档
===================================================
联系方式： zhao6305@gmail.com
公众号：今天搬了什么砖
===================================================
# 1. 概述

本系统是一套高性能市场数据处理系统，设计目标是提供低延迟、高吞吐量的数据采集、处理和传输能力，满足金融交易领域的实时性和可靠性需求。系统的核心能力包括高可用性机制、多设备支持和灵活配置。

## 高可用性

为了确保系统在高负载或异常情况下的持续稳定运行，系统引入了灵活且可定制的高可用性策略，为用户提供稳定的数据处理能力与服务连续性保障。

- **主备策略（Active-Standby Strategy）**：默认支持主备切换机制。当主流流量压力超过阈值或发生异常时，系统会自动切换至备用流，避免主流阻塞。滞后数据处理采用环形缓存机制，通过丢弃非关键数据，避免内存频繁分配和释放，进一步提升性能。

- **个性化策略支持**：系统可以根据具体业务需求快速扩展和定制高可用性策略

## 多设备类型

- **FPGA**：适合高性能网络数据处理场景，能够支持高速流量的实时处理。
- **Ethernet**：通用网络接口设备，支持标准 TCP/IP 协议，适合灵活部署和扩展。
- **EF**：特殊设备类型，如 Solarflare，支持高级功能如时间戳和过滤规则，增强了数据处理的精度和灵活性。
- **shengli_fpga**：盛立（Shengli）FPGA设备，一种专用的FPGA卡，通过独立的配置文件进行硬件行情解析。

## 灵活配置

系统支持高度可配置的设备和操作选项：

- 配置设备的基本属性（如名称、类型、描述）。
- 提供高级选项（如缓冲区大小、混杂模式、过滤规则），满足不同场景的需求。

通过灵活的配置和高可用性机制，系统能够实现稳定的数据流处理与传输，保障市场数据处理的高效性和可靠性。



# 2. API 解释

## market_api_create

```cpp
market_sdk2* market_api_create(Config* config);
```

使用提供的配置初始化 Market API 实例。如果 config 为 NULL，则使用默认设置。

**参数：**
- config：指向包含 Market API 初始化设置的 Config 结构体的指针。

**返回：**
- 指向初始化后的 market_sdk2 实例的指针，如果初始化失败则返回 NULL。

## market_api_run_loop

```cpp
int market_api_run_loop(market_sdk2* api, void (*handler)(char*, int, void*),
                        void* arg);
```

进入 Market API 的主行情数据处理循环。它持续处理传入的行情数据并调用用户定义的 handler 函数。

**参数：**
- api：指向 market_sdk2 实例的指针。
- handler：用户定义的行情数据处理函数。
- arg：传递给处理函数的用户自定义参数。

**返回：**
- 0 表示成功，非零值表示失败并返回错误码。

## market_api_exit

```cpp
int market_api_exit(market_sdk2* api);
```

停止 Market API 的运行并执行清理操作。

**参数：**
- api：指向要清理的 market_sdk2 实例的指针。

**返回：**
- 0 表示成功，非零值表示失败并返回错误码。

## market_api_destroy

```cpp
int market_api_destroy(market_sdk2* api);
```

销毁 Market API 实例并释放内存。

**参数：**
- api：指向要销毁的 market_sdk2 实例的指针。

**返回：**
- 0 表示成功，非零值表示失败并返回错误码。

## market_api_strerror

```cpp
const char* market_api_strerror(int code);
```

提供给定错误码的可读错误信息。

**参数：**
- code：错误码，通常是 errno 值。

**返回：**
- 一个常量字符串，包含与错误码相关联的错误信息。


## config_create

```cpp
struct Config* config_create(const char* path);
```

创建一个新的 Config 实例。

此函数用于创建并初始化一个新的 Config 实例。创建的实例将用于存储配置信息，返回指向该实例的指针。

**参数：**
- path：配置文件的路径。

**返回：**
- 如果成功，返回指向新的 Config 实例的指针；否则，返回 NULL。

## add_or_update_symbol

```cpp
int add_or_update_symbol(Config* config, const char* symbol);
```

向 Config 实例添加合约号。

此函数将指定的合约号添加到 Config 实例中。如果合约号已存在，则会更新该合约号的信息。Config 实例用于存储配置信息。

**参数：**
- config：指向要添加合约号的 Config 实例的指针。
- symbol：要添加到 Config 实例中的合约号。

**可能的返回状态：**
- 0 成功添加新合约号
- -6 (SYMBOL_UPDATED): 合约号已存在并已更新
- -7 (SYMBOL_INVALID): 无效的合约号（如空值）
- -8 (SYMBOL_UNKNOWN): 未知的合约号相关错误

## config_destroy

```cpp
void config_destroy(Config* config);
```

销毁一个 Config 实例。

此函数用于销毁并释放一个 Config 实例所占用的内存。调用此函数后，传入的 Config 指针将不再有效。

**参数：**
- config：指向要销毁的 Config 实例的指针。


<div style="page-break-after: always;"></div>

## 错误表

| Code | Error Code                     | Description                    |
| ---- | ------------------------------ | ------------------------------ |
| 0    | OK                             | OK                             |
| 1    | ERROR_INVALID_CONFIGURATION    | Invalid configuration          |
| 2    | ERROR_NETWORK_ERROR            | Network error                  |
| 3    | ERROR_TIMEOUT_ERROR            | Timeout error                  |
| 4    | ERROR_UNINITIALIZED            | Uninitialized error            |
| 5    | ERROR_UNKNOWN_ERROR            | Unknown error                  |
| 6    | SYMBOL_UPDATED                 | Symbol already exists, updated |
| 7    | SYMBOL_INVALID                 | Invalid symbol                 |
| 8    | SYMBOL_UNKNOWN                 | Unknown symbol-related error   |
| 9    | ERROR_BUFFER_ALLOCATION_FAILED | Buffer allocation failed       |
| 10   | ERROR_BUFFER_FULL              | Buffer full                    |
| 11   | ERROR_STREAM_READ              | Stream read error              |
| 12   | ERROR_STREAM_WRITE             | Stream write error             |
| 13   | ERROR_GATE_ALREADY_OPEN        | Gate already open              |
| 14   | ERROR_GATE_ALREADY_CLOSED      | Gate already closed            |
| 15   | ERROR_GATE_WAIT_TIMEOUT        | Gate wait timeout              |
| 16   | ERROR_GATE_OPERATION_FAILED    | Gate operation failed          |

**说明:**

错误码会在返回时转换为负值，以便与系统错误码区分。  
例如，ERROR_INVALID_CONFIGURATION（1）会变成 -1。



# 3 例子
```cpp
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>

#include "CFFEXFtdcMduserApiStruct.h"
#include "sdk2.h"

// 全局变量，用于记录丢包数量和上一条数据的序列号
static int loss = 0;
static int last = 0;

// 将数据转化为十六进制字符串，用于调试
static std::string hexdump(const void* pv, int len) {
  const unsigned char* p = static_cast<const unsigned char*>(pv);
  std::ostringstream oss;

  for (int i = 0; i < len; ++i) {
    const char* eos = " ";
    oss << std::setw(2) << std::setfill('0') << std::hex << (unsigned)p[i]
        << eos;
  }
  oss << "\n";
  return oss.str();
}

// 数据处理函数，简单输出接收到的行情数据
void data_handler(char* market_data, int size, void* arg) {
  if (size > 0) {
    // 输出接收到的数据和大小
    std::cout << "接收到的市场数据: " << market_data << ", 大小: " << size
              << " 字节" << std::endl;

    // 解析市场数据结构
    CFfexFtdcMdDepthMarketDataField* market_data_ptr =
        (CFfexFtdcMdDepthMarketDataField*)market_data;

    // 输出 SettlementID 的偏移量和值
    std::cout << "Offset of SettlementID: "
              << offsetof(CFfexFtdcMdDepthMarketDataField, SettlementID)
              << " bytes"
              << " offset of SettlementID: "
              << (char*)&market_data_ptr->SettlementID - (char*)market_data_ptr
              << " value: " << market_data_ptr->SettlementID << std::endl;

    int seq = market_data_ptr->SettlementID;  // 提取序列号
    loss = seq - last;  // 计算丢包数量
    if (loss > 0) {
      std::cout << "loss " << loss << " from " << last << " to " << seq
                << std::endl;
      std::cout << "hexdump of market_data: " << hexdump(market_data, size)
                << std::endl;  // 打印数据的十六进制表示
    }
    last = seq + 1;  // 更新上一条数据的序列号
  }
}

int main(int argc, char** argv) {
  const char* config_path = nullptr;  // 配置文件路径
  int runtime_seconds = 0;  // 默认运行时间为 0，表示无限运行

  // 解析命令行参数，查找 -f 和 -t 选项
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
      config_path = argv[i + 1];
    } else if (std::strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
      runtime_seconds = std::atoi(argv[i + 1]);
    }
  }

  // 如果没有找到 -f 选项或路径为空，输出错误信息并退出
  if (config_path == nullptr) {
    std::cerr << "使用方法: " << argv[0]
              << " -f <config_file_path> [-t <runtime_seconds>]" << std::endl;
    return -100;
  }

  // 如果没有设置 -t 参数，默认运行时间为 60 秒
  if (runtime_seconds <= 0) {
    runtime_seconds = 60;
  }

  // 创建并加载配置文件
  Config* config = config_create(config_path);
  if (config == nullptr) {
    std::cerr << "从配置文件加载配置失败: " << config_path << std::endl;
    return -101;
  }

  // 示例：添加或更新合约号
  const char* symbol = "AAPL";  // 假设合约号为 "AAPL"
  int result = add_or_update_symbol(config, symbol);
  if (result == 0) {
    std::cout << "成功添加合约号: " << symbol << std::endl;
  } else if (result == -7) {
    std::cout << "合约号已存在，已更新: " << symbol << std::endl;
  } else if (result == -8) {
    std::cerr << "无效的合约号: " << symbol << std::endl;
    config_destroy(config);
    return -102;
  } else if (result == -9) {
    std::cerr << "未知的合约号错误: " << symbol << std::endl;
    config_destroy(config);
    return -103;
  } else {
    std::cerr << "添加/更新合约号失败: " << symbol << std::endl;
    config_destroy(config);
    return -104;
  }

  // 创建 Market API 实例
  market_sdk2* api = market_api_create(config);
  if (api == nullptr) {
    std::cerr << "创建 Market API 实例失败。" << std::endl;
    config_destroy(config);
    return -105;
  }

  // 启动行情数据处理循环
  result = market_api_run_loop(api, data_handler, nullptr);
  if (result != 0) {
    std::cerr << "启动数据处理循环失败。" << std::endl;
    market_api_exit(api);
    market_api_destroy(api);
    config_destroy(config);
    return -106;
  }

  std::cout << "市场数据处理循环正在运行..." << std::endl;

  // 运行指定时间
  std::this_thread::sleep_for(std::chrono::seconds(runtime_seconds));

  // 在运行时间结束后停止数据处理
  std::cout << "运行时间到，停止数据处理..." << std::endl;

  // 清理资源并退出
  market_api_exit(api);
  market_api_destroy(api);
  config_destroy(config);

  return 0;
}

```

编译并运行：
```bash
g++ -o market_sdk2 market_sdk2.cpp -I . -L . -lmarketapi 
./market_sdk2 -f config.yaml -t 60
```

# 4. 配置示例

```yaml
# 设备配置，包括 FPGA、以太网接口和特殊类型设备的详细信息
device:
  # FPGA 设备配置
  - name: "exanic0"                   # 设备名称
    type: "fpga"                      # 设备类型，指定为 FPGA
    description: "network interface"  # 设备描述
    port: 0                           # 端口号
    enable_promiscuous: true          # 启用混杂模式，允许设备接收所有经过的网络流量
    buffer_size: 4096                 # 缓冲区大小，单位字节
    enable: true                      # 启用该设备

    # 多路径配置，用于指定数据流的多条路径
    multipath:
      - group: 1                      # 多路径组编号
        src: 10.0.0.1                 # 源地址
        sport: 10                     # 源端口
        dst: 10.0.0.2                 # 目标地址
        dport: 12                     # 目标端口
        description: "test"           # 描述

      - group: 2
        src: 10.0.0.1
        sport: 10
        dst: 10.0.0.2
        dport: 12
        description: "test"           # 描述

    # 多播配置，用于指定组播的数据流
    multicast:
      - group: 1                       # 多播组编号
        src: 10.0.0.1                  # 源地址
        sport: 10                      # 源端口
        smac: 00:00:00:00:00:00        # 源 MAC 地址
        dst: 224.0.0.1                 # 目标组播地址
        dport: 12                      # 目标端口
        dmac: 00:00:00:00:00:00        # 目标 MAC 地址
        description: "test"            # 描述

  # 以太网设备配置
  - name: "eth0"                       # 设备名称
    type: "ethernet"                   # 设备类型，指定为以太网
    listen_addr: "0.0.0.0"             # 监听地址
    netmask: 24                        # 子网掩码长度
    listen_port: 10                    # 监听端口
    multicast_addr: "224.0.0.1"        # 组播地址
    interface_addr: "10.0.0.1"         # 接口地址
    msg_size: 1024                     # 消息大小
    description: "network interface"   # 设备描述
    buffer_size: 4096                  # 缓冲区大小，单位字节
    enable: false                      # 启用该设备

  # 特殊类型设备配置
  - name: "solarflare0"                # 设备名称
    type: "ef"                         # 设备类型，指定为特殊设备（如 Solarflare）
    interface: abc                     # 接口名称
    ethertype: vlan                    # 以太网类型，指定为 VLAN
    enable: true                       # 启用该设备
    buffer_size: 2048                  # 缓冲区大小，单位字节
    buffer_count: 16384                # 缓冲区数量
    poll_batch_size: 16                # 每次轮询的数据包批量大小
    refill_batch_size: 16              # 每次填充的数据包批量大小
    timestamp: true                    # 是否启用时间戳
    filter_spec: "tcp"                 # 数据包过滤规格
    description: "network interface"   # 设备描述

  # 盛立 FPGA 设备配置
  - name: "shengli_fpga"
    type: "shengli_fpga"
    description: "shengli network interface"
    enable: true
    buffer_size: 4096
    config_file: "cfg_cmd.cfg"
    symbol_fut_file: "symbols_fut.csv"
    symbol_opt_file: "symbols_opt.csv"

# 流配置，指定每个流所属设备及描述
streams:
  - name: "stream1"                    # 流名称
    device: "exanic0"                  # 所属设备
    description: "stream1"             # 流描述

  - name: "stream2"                    # 流名称
    device: "eth0"                     # 所属设备
    description: "stream2"             # 流描述

  - name: "stream3"                    # 流名称
    device: "solarflare0"              # 所属设备
    description: "stream3"             # 流描述

# 高可用策略配置
high_availability:
  - name: "ha1"                        # 高可用策略名称
    strategy: "active-standby"         # 策略类型，指定为主备模式
    primary: "fpga"                    # 主设备（FPGA）
    secondary: "solarflare0"           # 备设备（Solarflare）
    laggy: 200                         # 队列中保留的消息数量
    pressure: 100                      # 高负载压力阈值
    description: "active-standby"      # 策略描述

  - name: "ha2"                        # 高可用策略名称
    strategy: "active-active"          # 策略类型，指定为主动主动模式
    primary: "fpga"                    # 主设备（FPGA）
    secondary: "solarflare0"           # 备设备（Solarflare）
    description: "active-active"       # 策略描述

# 系统配置，包括 CPU、内存对齐及日志配置
system:
  cpu_id: 1                            # 指定使用的 CPU 核心
  numa_node: 0                         # 指定 NUMA 节点
  affinity: true                       # 是否启用 CPU 亲和性
  alignment: 4096                      # 内存对齐大小
  buffer_size: 4096                    # 缓冲区大小，单位字节
  debug: false                         # 启用调试模式
  ha_strategy: "ha1"                   # 高可用策略，选择 ha1 策略
  log:
    level: 0                                    # 日志级别
    file: "./market.log"                        # 日志文件路径
    size: 10485760                              # 单个日志文件大小，单位字节
    count: 3                                    # 日志文件备份数量
    interval: 60                                # 日志滚动时间间隔，单位秒
    sync: true                                  # 是否同步日志
    console: true                               # 是否输出日志到控制台
    format: "[%Y-%m-%d %T.%e][%t][%l][%n] %v"   # 日志格式

# 合约配置
symbols:
  - IF                                  # 合约名称
  - IC
  - IH
  - IM
  - TS
  - TF
  - T[0,9]                              # 指定合约名称范围，从 T0 到 T9
  - TL
  - IO
  - MO
  - HO

```
<div style="page-break-after: always;"></div>

# 5 过滤器配置规则

## UDP 或 TCP 过滤器

```php
{udp|tcp}:[mcastloop-rx,][vid=<vlan>,]<local-host>:<local-port>[,<remote-host>:<remote-port>]
```

- `udp` 或 `tcp`：指定协议类型，UDP 或 TCP。
- `mcastloop-rx`（可选）：启用多播环回接收。
- `vid=<vlan>`（可选）：指定 VLAN ID。
- `<local-host>`：指定本地主机地址。
- `<local-port>`：指定本地端口。
- `<remote-host>:<remote-port>`（可选）：指定远程主机和端口。

**示例：**
- `udp:vid=100,192.168.1.2:5000`：过滤本地主机 192.168.1.2 上 VLAN ID 为 100 的 UDP 流量，端口为 5000。
- `tcp:mcastloop-rx,10.0.0.1:6000,192.168.0.1:8000`：过滤启用多播环回的 TCP 流量，本地主机 10.0.0.1 端口为 6000，远程主机 192.168.0.1 端口为 8000。

## 以太网过滤器

```php
eth:[vid=<vlan>,][{ipproto|ethertype}=<val>,]<local-mac>
```

- `eth`：指定以太网过滤器。
- `vid=<vlan>`（可选）：指定 VLAN ID。
- `{ipproto|ethertype}=<val>`（可选）：指定 IP 协议或以太网类型。
- `<local-mac>`：指定本地 MAC 地址。

**示例：**
- `eth:vid=200,00:11:22:33:44:55`：过滤 VLAN ID 为 200 的以太网流量，本地 MAC 地址为 00:11:22:33:44:55。
- `eth:ipproto=17,AA:BB:CC:DD:EE:FF`：过滤 IP 协议为 UDP（17），MAC 地址为 AA:BB:CC:DD:EE:FF 的流量。

## 以太网类型过滤器

```php
ethertype:[vid=<vlan>,]<ethertype>
```

- `ethertype`：指定以太网类型过滤器。
- `vid=<vlan>`（可选）：指定 VLAN ID。
- `<ethertype>`：指定以太网类型。

**示例：**
- `ethertype:vid=300,0x0800`：过滤以太网类型为 0x0800（IPv4），VLAN ID 为 300 的流量。

## IP 协议过滤器

```php
ipproto:[vid=<vlan>,]<protocol>
```

- `ipproto`：指定 IP 协议过滤器。
- `vid=<vlan>`（可选）：指定 VLAN ID。
- `<protocol>`：指定 IP 协议。

**示例：**
- `ipproto:vid=400,6`：过滤 IP 协议为 TCP（6），VLAN ID 为 400 的流量。

## 单播或多播过滤器

```css
{unicast-all|multicast-all}
```

- `unicast-all`：过滤所有单播流量。
- `multicast-all`：过滤所有多播流量。

**示例：**
- `unicast-all`：过滤所有单播流量。
- `multicast-all`：过滤所有多播流量。

## 单播或多播丢失过滤器

```less
{unicast-mis|multicast-mis}:[vid=<vlan>]
```

- `unicast-mis` 或 `multicast-mis`：指定单播或多播丢失过滤器。
- `vid=<vlan>`（可选）：指定 VLAN ID。

**示例：**
- `multicast-mis:vid=500`：过滤 VLAN ID 为 500 的多播丢失流量。

## 嗅探过滤器

```makefile
sniff:[promisc|no-promisc]
```

- `sniff`：指定嗅探过滤器。
- `promisc`：启用混杂模式。
- `no-promisc`：禁用混杂模式。

**示例：**
- `sniff:promisc`：启用混杂模式嗅探。

## 传输嗅探过滤器

```makefile
tx-sniff
```

- `tx-sniff`：启用传输嗅探。

**示例：**
- `tx-sniff`：启用传输嗅探。

## 内核流量拦截器

```scss
{block-kernel|block-kernel-unicast|block-kernel-multicast}
```

- `block-kernel`：拦截所有内核流量。
- `block-kernel-unicast`：拦截内核单播流量。
- `block-kernel-multicast`：拦截内核多播流量。

**示例：**
- `block-kernel-multicast`：拦截所有内核多播流量。


# 6 高可用

# 6.1 主备策略（Active-Standby Strategy）

主备策略是一种高可用性机制，旨在确保系统在高负载或异常情况下，能够快速切换到备用流以保持服务的连续性。该策略通过基于流压力（pressure）和滞后（laggy）指标的动态切换，以及环形缓存的优化数据管理，平衡了性能与资源的需求。

## 6.1.1 核心功能

### 主备切换
- 当检测到备用流的流量压力达到或超过配置的压力阈值时，系统自动切换到备用流。
- 切换逻辑基于流序号和压力值，确保切换的准确性和实时性，避免过早或不必要的切换。

### 数据滞后管理
- 备用流的队列长度若超出配置的滞后阈值（laggy），系统会丢弃部分数据，以保持队列大小在合理范围内。
- 丢弃策略按照“超出滞后阈值部分”的数量，优先清理超出滞后阈值至压力阈值的部分数据。
- 环形缓存的使用避免了内存的频繁分配与释放，从而提升了数据管理的效率和系统整体性能。

### 日志记录
- 系统在流切换或数据丢弃操作中，记录详细日志，包括流名称、队列长度、压力值、配置的滞后与压力阈值，以及当前流序号。
- 这些日志信息为运维提供了精确的操作记录和问题排查依据。


### 6.1.2 配置项

| 配置项名称                | 描述                                                                   | 触发条件                                       |
| ------------------------- | ---------------------------------------------------------------------- | ---------------------------------------------- |
| **压力阈值** (`pressure`) | 定义触发流切换的压力阈值。当流的压力大于该值时，触发切换操作。         | 流的压力值超过配置的 `pressure` 阈值时触发切换 |
| **滞后阈值** (`laggy`)    | 用于限制备用流的最大队列长度。当队列长度超出该值时，触发数据丢弃操作。 | 队列长度超过配置的 `laggy` 阈值时触发数据丢弃  |


## 6.2 主主策略（Active-Active Strategy）

### 暂不支持



# 7 合约配置

| 分类         | 品种             | 缩写 |
| ------------ | ---------------- | ---- |
| **股指期货** | 沪深300股指期货  | IF   |
|              | 中证500股指期货  | IC   |
|              | 上证50股指期货   | IH   |
|              | 中证1000股指期货 | IM   |
| **国债期货** | 2年期国债期货    | TS   |
|              | 5年期国债期货    | TF   |
|              | 10年期国债期货   | T    |
|              | 30年期国债期货   | TL   |
| **股指期权** | 沪深300股指期权  | IO   |
|              | 中证1000股指期权 | MO   |
|              | 上证50股指期权   | HO   |
