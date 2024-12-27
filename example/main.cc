/**
 * @file market_data_processor.cpp
 * @brief 一个使用Market SDK2处理实时行情数据的示例程序。
 *
 * 该程序从指定的配置文件中读取设置，连接到行情数据源，
 * 并记录接收到的数据。它提供了可选的时间戳记录、十六进制转储以及
 * 将输出保存到文件的功能。
 *
 * 主要功能：
 * - 通过配置文件初始化Market API。
 * - 支持多种行情数据处理模块（例如 ciccfpga, hkfpga）。
 * - 解析命令行参数以控制运行时长、输出文件、时间戳和十六进制转储。
 * - 通过信号处理实现优雅停机。
 * - 检测并报告中金所（CICC）行情数据中的数据包丢失。
 *
 * 编译示例：
 * g++ -std=c++11 -o market_processor market_data_processor.cpp
 * -I/path/to/sdk/include -L/path/to/sdk/lib -lsdk2
 *
 * 运行示例：
 * ./market_processor -c config.yaml -t 60 -ts -hex -o data.log
 */
#include <unistd.h>

#include <atomic>    // 用于原子操作
#include <chrono>    // 用于高精度计时
#include <csignal>   // 用于信号处理 (e.g., SIGINT, SIGTERM)
#include <cstdlib>   // 用于 atexit, getenv, etc.
#include <cstring>   // 用于 strcmp, etc.
#include <fstream>   // 用于文件流操作
#include <iomanip>   // 用于流操作，如 setw, setfill
#include <iostream>  // 用于标准输入输出 (cout, cerr)
#include <mutex>     // 用于互斥锁
#include <sstream>   // 用于字符串流操作
#include <thread>    // 用于多线程支持
#include <vector>    // 用于动态数组

#include "CFFEXFtdcMduserApiStruct.h"  // 中金所期货交易数据用户接口结构体定义
#include "logo.h"                      // 用于打印 Market SDK 复古 Logo
#include "sdk2.h"                      // 假设这是行情SDK的主要头文件

// 宏：将预处理器标记转换为字符串
#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)
// 宏：在编译时嵌入日期和时间作为版本信息
#define VERSION TOSTRING(__DATE__) " " TOSTRING(__TIME__)

// 全局标志位，通过命令行参数控制
static bool enable_timestamp =
    false;  ///< 如果为 true, 则为每条消息添加纳秒级时间戳
static bool enable_hexdump =
    false;  ///< 如果为 true, 则以十六进制格式打印原始数据

// 全局变量
static int loss = 0;       ///< 用于跟踪中金所（CICC）数据中丢失的数据包数量
static int last = -1;      ///< 上一个收到的中金所（CICC）数据的序列号
static std::ofstream ofs;  ///< 全局文件输出流，用于将日志写入文件
static bool g_verbose = true;

template <typename... Args>
ssize_t write_thread_message(Args&&... args) {
  static std::mutex g_write_mutex;
  if (!g_verbose) {
    return 0;
  }
  // 1) 格式化到字符串流
  std::ostringstream oss;
  // fold expression 将每个参数插入 stream
  (oss << ... << std::forward<Args>(args));
  // 加上线程 id 和换行
  // oss << " 线程 ID: " << std::this_thread::get_id() << '\n';
  oss << '\n';
  std::string s = oss.str();

  // 2) 互斥写入，确保多线程时不交叉输出
  std::lock_guard<std::mutex> lk(g_write_mutex);
  ssize_t ret = ::write(STDOUT_FILENO, s.data(), s.size());
  return ret;
}

/**
 * @brief 信号处理函数，用于实现程序的优雅退出。
 *
 * 当捕捉到 SIGINT (Ctrl+C), SIGTERM 等信号时，此函数会被调用。
 * 它会确保文件流被正确刷新和关闭，然后终止程序。
 *
 * @param signum 捕获到的信号编号。
 */
void signal_handler(int signum) {
  write_thread_message("\n捕获到信号 ", signum, ", 正在优雅退出...");

  // 如果输出文件流是打开的，则刷新并关闭它
  if (ofs.is_open()) {
    ofs.flush();
    ofs.close();
  }

  write_thread_message("输出文件已关闭。程序退出。");
  exit(signum);
}

/**
 * @brief 将二进制数据转换为十六进制字符串表示形式。
 *
 * 对于调试原始网络数据包或二进制消息非常有用。
 *
 * @param pv 指向要转换的数据的 void 指针。
 * @param len 要转换的数据的长度（字节）。
 * @return 表示数据的十六进制字符串。
 */
static std::string hexdump(const void* pv, int len) {
  const unsigned char* p = static_cast<const unsigned char*>(pv);
  std::ostringstream oss;

  for (int i = 0; i < len; ++i) {
    oss << std::setw(2) << std::setfill('0') << std::hex << (unsigned)p[i];
  }
  oss << "\n";
  return oss.str();
}

/**
 * @brief 香港交易所（HK）行情数据的回调处理函数。
 *
 * 当SDK接收到香港交易所的行情数据时，会调用此函数。
 * 它会记录接收到的数据，并根据全局设置添加时间戳和十六进制转储。
 *
 * @param market_data 指向原始行情数据的字符指针。
 * @param size 数据的大小（字节）。
 * @param arg 用户自定义的参数（在此未使用）。
 */
void hk_data_handler(char* market_data, int size, void* arg) {
  static long long seq = 0;  // 静态序列号，用于跟踪消息计数
  static std::string log_prefix = "香港数据处理器：";
  if (size > 0) {
    // 获取当前高精度时间戳
    auto now = std::chrono::high_resolution_clock::now();
    auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                      now.time_since_epoch())
                      .count();

    // 构造日志消息
    std::ostringstream log_message;
    log_message << "收到行情数据：" << " 大小：" << size << " 字节, 序列号："
                << seq;

    write_thread_message(log_prefix, log_message.str(), "\n");

    // 如果启用了时间戳，则打印/记录
    if (enable_timestamp) {
      write_thread_message(log_prefix, seq, " ", now_ns, " ns\n");
    }

    // 生成十六进制转储
    std::string hex_data = hexdump(market_data, size);
    if (enable_hexdump) {
      write_thread_message(log_prefix, "行情数据的十六进制转储：", hex_data,
                           "\n");
    }

    // 如果文件流已打开，则将数据写入文件
    if (ofs.is_open()) {
      if (enable_timestamp) {
        ofs << log_prefix << seq << " " << now_ns << " ns" << std::endl;
      }
      if (enable_hexdump) {
        ofs << log_prefix << hex_data;
      }
    }
    seq++;
  }
}

/**
 * @brief 中金所（CICC）行情数据的回调处理函数。
 *
 * 当SDK接收到中金所的行情数据时，会调用此函数。
 * 它将数据解析为 CFfexFtdcMdDepthMarketDataField 结构体，
 * 提取序列号，并检查是否存在数据包丢失。
 *
 * @param market_data 指向原始行情数据的字符指针。
 * @param size 数据的大小（字节）。
 * @param arg 用户自定义的参数（在此未使用）。
 */
void cicc_data_handler(char* market_data, int size, void* arg) {
  static std::string log_prefix = "中金所数据处理器：";
  if (size > 0) {
    // 获取当前高精度时间戳
    auto now = std::chrono::high_resolution_clock::now();
    auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                      now.time_since_epoch())
                      .count();

    // 将原始数据指针转换为特定的中金所数据结构指针
    CFfexFtdcMdDepthMarketDataField* market_data_ptr =
        (CFfexFtdcMdDepthMarketDataField*)market_data;
    int seq = market_data_ptr->SettlementID;  // 从数据中提取序列号

    // 构造日志消息
    std::ostringstream log_message;
    log_message << "收到行情数据：" << market_data << ", 大小：" << size
                << " 字节, 序列号：" << seq;

    write_thread_message(log_prefix, log_message.str(), "\n");

    // 如果启用了时间戳，则打印/记录
    if (enable_timestamp) {
      write_thread_message(log_prefix, seq, " ", now_ns, " ns\n");
    }

    // 生成十六进制转储
    std::string hex_data = hexdump(market_data, size);

    if (enable_hexdump) {
      write_thread_message(log_prefix, "行情数据的十六进制转储：", hex_data,
                           "\n");
    }

    // 检查数据包是否丢失
    loss = seq - last;
    if (loss > 1 && last != -1) {  // 第一次接收时不检查
      write_thread_message(log_prefix, "从 ", last, " 到 ", seq, " 丢失 ",
                           loss - 1, " 个包\n");
      write_thread_message(log_prefix, "行情数据的十六进制转储：", hex_data,
                           "\n");
    }
    last = seq;  // 更新最后一个收到的序列号

    // 如果文件流已打开，则将数据写入文件
    if (ofs.is_open()) {
      if (enable_timestamp) {
        ofs << log_prefix << seq << " " << now_ns << " ns" << std::endl;
      }
      if (enable_hexdump) {
        ofs << log_prefix << hex_data;
      }
    }
  }
}

/**
 * @brief 一个专门用于仅记录时间戳的中金所数据处理函数。
 *
 * 此函数为性能测试设计，它只解析序列号并记录接收时间戳，
 * 最小化处理开销。
 *
 * @param market_data 指向原始行情数据的字符指针。
 * @param size 数据的大小（字节）。
 * @param arg 用户自定义的参数（在此未使用）。
 */
void cicc_data_handler_just_dump_ts(char* market_data, int size, void* arg) {
  static std::string log_prefix = "中金所数据处理器（仅时间戳）：";
  if (size > 0) {
    // 获取当前高精度时间戳
    auto now = std::chrono::high_resolution_clock::now();
    auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                      now.time_since_epoch())
                      .count();

    // 解析序列号并立即打印
    CFfexFtdcMdDepthMarketDataField* market_data_ptr =
        (CFfexFtdcMdDepthMarketDataField*)market_data;
    int seq = market_data_ptr->SettlementID;
    std::cout << log_prefix << seq << " " << now_ns << " ns" << std::endl;
    write_thread_message(log_prefix, seq, " ", now_ns, " ns\n");
  }
}

/**
 * @brief 打印程序的用法说明和命令行选项。
 * @param program_name 程序的可执行文件名 (argv[0])。
 */
void print_usage(const char* program_name) {
  std::cout
      << "用法: " << program_name << " -c <配置文件路径> "
      << "[-t <运行秒数>] [-o <输出文件>] [-ts] [-hex] [-v] "
         "[-h] [--quiet] \n\n"
      << "描述:\n"
      << "  本程序使用 Market SDK2 处理实时行情数据。\n"
      << "  它从一个文件中读取配置，连接到行情数据源，\n"
      << "  并记录接收到的数据，同时提供可选的时间戳和十六进制转储功能。\n\n"
      << "选项:\n"
      << "  -c <配置文件路径>     (必需) 指定配置文件的路径。\n"
      << "                          此文件包含连接设置、合约代码和其他参数。\n"
      << "  --handler_module <模块> (可选) 设置数据处理模块。默认为 "
         "'ciccfpga'。\n"
      << "                          可用模块: 'ciccfpga' (带丢包检测), "
         "'hkfpga' (港交所数据格式), 'cicc_ts' (仅打印时间戳)。\n"
      << "  -t <运行秒数>         (可选) 设置程序的运行时长（秒）。默认为 60 "
         "秒。\n"
      << "                          使用 -1 表示无限期运行，直到手动终止 "
         "(Ctrl+C)。\n"
      << "  -o <输出文件>         (可选) "
         "指定一个文件来存储处理后的行情数据日志。\n"
      << "                          如果未提供，输出将只显示在控制台上。\n"
      << "  -ts                   (可选) "
         "为每个接收到的行情数据条目启用时间戳输出。\n"
      << "                          "
         "时间戳以纳秒为单位记录，用于精确的延迟分析。\n"
      << "  -hex                  (可选) 启用接收到的行情数据的十六进制转储。\n"
      << "                          这有助于调试原始数据格式。\n"
      << "  -v                    (可选) 打印程序版本信息并退出。\n"
      << "  -h                    (可选) 显示此帮助信息及详细说明。\n\n"
      << " --quiet (可选) 禁止接收数据后的输出（静默模式）。\n"
      << "示例:\n"
      << "  1. 使用配置文件运行，并设置运行时长为 120 秒:\n"
      << "     " << program_name << " -c ../etc/market_api.yaml -t 120\n"
      << "  2. 无限期运行，并启用时间戳和十六进制转储:\n"
      << "     " << program_name
      << " -c ../etc/market_api.yaml -ts -hex -t -1\n"
      << "  3. 运行并将输出保存到文件:\n"
      << "     " << program_name
      << " -c ../etc/market_api.yaml -o market_data.log\n"
      << "  4. 显示版本信息:\n"
      << "     " << program_name << " -v\n"
      << "  5. 显示帮助信息:\n"
      << "     " << program_name << " -h\n";
}

/**
 * @brief 程序主入口点。
 *
 * @param argc 命令行参数数量。
 * @param argv 命令行参数数组。
 * @return 成功时返回 0，错误时返回非零值。
 */
int main(int argc, char** argv) {
  // 打印版本信息

  std::cout << "****************************************" << std::endl;
  std::cout << "*   行情 API 库版本:                   *" << std::endl;
  std::cout << "*   " << std::setw(34) << std::left << market_api_version()
            << " *" << std::endl;
  std::cout << "*   本程序版本:                        *" << std::endl;
  std::cout << "*   " << std::setw(34) << std::left << VERSION << " *"
            << std::endl;
  std::cout << "****************************************" << std::endl;
  printMarketSDKRetroLogo();
  // 注册信号处理程序，以实现优雅关闭
  std::signal(SIGINT, signal_handler);   // 中断信号 (Ctrl+C)
  std::signal(SIGTERM, signal_handler);  // 终止信号
  std::signal(SIGABRT, signal_handler);  // 异常终止

  // 初始化变量用于解析命令行参数
  const char* config_path = nullptr;
  int runtime_seconds = 0;  // 默认为0，后面会处理
  const char* output_file = nullptr;
  std::string handler_module = "ciccfpga";  // 默认处理器模块

  // 解析命令行参数
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "-c") == 0 && i + 1 < argc) {
      config_path = argv[++i];
    } else if (std::strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
      runtime_seconds = std::atoi(argv[++i]);
    } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
      output_file = argv[++i];
    } else if (std::strcmp(argv[i], "--handler_module") == 0 && i + 1 < argc) {
      handler_module = argv[++i];
    } else if (std::strcmp(argv[i], "-ts") == 0) {
      enable_timestamp = true;
    } else if (std::strcmp(argv[i], "-hex") == 0) {
      enable_hexdump = true;
    } else if (std::strcmp(argv[i], "-v") == 0) {
      return 0;  // 打印版本信息后直接退出
    } else if (std::strcmp(argv[i], "--quiet") == 0) {
      g_verbose = false;  // 禁止 write_thread_message 输出
    } else if (std::strcmp(argv[i], "-h") == 0) {
      print_usage(argv[0]);
      return 0;  // 显示帮助后退出
    }
  }

  // 检查必需的 -c 参数是否存在
  if (config_path == nullptr) {
    std::cerr << "错误: 必须提供配置文件路径。\n";
    print_usage(argv[0]);
    return -100;
  }

  // 验证 -t 参数的有效性
  if (runtime_seconds < -1) {
    std::cerr << "错误: -t 参数无效。它必须是 >= -1。\n";
    return -108;
  }

  // 如果运行时长未设置或为0（但不是-1），则默认为60秒
  if (runtime_seconds <= 0 && runtime_seconds != -1) {
    runtime_seconds = 60;
  }

  // 加载配置文件
  Config* config = config_create(config_path);
  if (!config) {
    std::cerr << "从以下路径加载配置失败：" << config_path << std::endl;
    return -101;
  }

  // 如果指定了输出文件，则打开它
  if (output_file) {
    ofs.open(output_file, std::ios::app);  // 以追加模式打开
    if (!ofs.is_open()) {
      std::cerr << "打开文件 " << output_file << " 写入失败。" << std::endl;
      config_destroy(config);
      return -107;
    }
  }

  // 示例：添加或更新一个合约订阅
  const char* symbol = "AAPL";
  int result = add_or_update_symbol(config, symbol);
  if (result < 0) {
    std::cerr << "添加/更新合约失败：" << symbol << std::endl;
    config_destroy(config);
    return -104;
  }

  // 创建 Market API 实例
  market_sdk2* api = market_api_create(config);
  if (!api) {
    std::cerr << "创建 Market API 实例失败。" << std::endl;
    config_destroy(config);
    return -105;
  }

  // 根据命令行参数选择数据处理器
  using MarketDataHandler = void (*)(char*, int, void*);  // 定义函数指针类型
  MarketDataHandler selected_handler = nullptr;

  if (handler_module == "ciccfpga") {
    selected_handler = cicc_data_handler;
    std::cout << "使用处理器模块：'ciccfpga'（带丢包检测）。" << std::endl;
  } else if (handler_module == "hkfpga") {
    selected_handler = hk_data_handler;
    std::cout << "使用处理器模块：'hkfpga'。" << std::endl;
  } else if (handler_module == "cicc_ts") {
    selected_handler = cicc_data_handler_just_dump_ts;
    std::cout << "使用处理器模块：'cicc_ts'（仅记录时间戳）。" << std::endl;
  } else {
    std::cerr << "无效的处理器模块：" << handler_module
              << "。请使用 'ciccfpga', 'hkfpga', 或 'cicc_ts'。" << std::endl;
    market_api_destroy(api);
    config_destroy(config);
    return -109;
  }

  // 启动行情数据处理循环（这通常会在一个新线程中运行）
  result = market_api_run_loop(api, selected_handler, nullptr);
  if (result != 0) {
    std::cerr << "启动数据处理循环失败。" << std::endl;
    market_api_exit(api);
    market_api_destroy(api);
    config_destroy(config);
    return -106;
  }

  write_thread_message("行情数据处理循环正在运行...");

  // 根据设定的运行时长，让主线程等待
  if (runtime_seconds == -1) {
    write_thread_message("将无限期运行，直到手动终止 (Ctrl+C)...");
    while (true) {
      // 在无限循环中休眠，以减少CPU使用率
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }
  } else {
    write_thread_message("将运行 ", runtime_seconds, " 秒...");
    std::this_thread::sleep_for(std::chrono::seconds(runtime_seconds));
  }

  // 停止数据处理并清理资源
  write_thread_message("时间到，正在停止数据处理...");
  market_api_exit(api);     // 通知API停止
  market_api_destroy(api);  // 销毁API实例
  config_destroy(config);   // 销毁配置对象

  write_thread_message("数据处理已停止。");
  write_thread_message("最后一个序列号：", last);
  // 关闭文件流
  if (ofs.is_open()) {
    ofs.flush();
    ofs.close();
  }

  return 0;  // 程序成功结束
}