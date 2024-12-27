/*
 * Author: zw
 * Date: 2025-01-05
 * Description:
 */

#ifdef __cplusplus
extern "C" {
#endif

#include "sdk2.h"

#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __cplusplus
}
#endif

#include <atomic>
#include <memory>

#include "CFFEXFtdcMduserApiStruct.h"
#include "config.h"
#include "gate.h"
#include "hk_fpga_stream.h"
#include "log.h"
#include "memory.h"
#include "multicast.h"
#include "shengli_stream.h"
#include "stream.h"
#include "thread.h"
#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)
#define MARKET_API_VERSION TOSTRING(__DATE__) " " TOSTRING(__TIME__)
struct placeholder {};

using data_t = placeholder;

class MarketAPI;

class FPGAThread : public Thread {
  MarketAPI* api_;

 public:
  FPGAThread(Config* config, unsigned cpu_id, MarketAPI* api,
             const std::string& name = "FPGAThread")
      : Thread(config, name, cpu_id), api_(api) {}
  void do_run() override;
};

class HKFPGAThread : public Thread {
  MarketAPI* api_;

 public:
  HKFPGAThread(Config* config, unsigned cpu_id, MarketAPI* api,
               const std::string& name = "HKFPGAThread")
      : Thread(config, name, cpu_id), api_(api) {}
  void do_run() override;
};

class NICThread : public Thread {
  MarketAPI* api_;

 public:
  NICThread(Config* config, unsigned cpu_id, MarketAPI* api,
            const std::string& name = "NICThread")
      : Thread(config, name, cpu_id), api_(api) {}
  void do_run() override;
};

class EFThread : public Thread {
  MarketAPI* api_;

 public:
  EFThread(Config* config, unsigned cpu_id, MarketAPI* api,
           const std::string& name = "EFThread")
      : Thread(config, name, cpu_id), api_(api) {}
  void do_run() override;
};

class MainThread : public Thread {
  MarketAPI* api_;

 public:
  MainThread(Config* config, unsigned cpu_id, MarketAPI* api)
      : Thread(config, "MainThread", cpu_id), api_(api) {}
  void do_run() override;
};

class ShengliThread : public Thread {
  MarketAPI* api_;

 public:
  ShengliThread(Config* config, unsigned cpu_id, MarketAPI* api,
                const std::string& name = "ShengliThread")
      : Thread(config, name, cpu_id), api_(api) {}
  void do_run() override;
};

typedef void (*func)(char*, int, void*);

struct handler_t {
  func handler;
  void* arg;
};

class HASTrategy {
 public:
  virtual ~HASTrategy() {}
  virtual void execute() {}
  static std::unique_ptr<HASTrategy> create(const std::string& type,
                                            BaseConfig* config, Stream* primary,
                                            Stream* secondary, Gate* gate);
};

class ActiveStandbyStrategy : public HASTrategy {
  std::string name_;
  Stream* primary_;
  Stream* standby_;
  Gate* gate_;
  ActiveStandbyConfig* config_;
  bool enabled_ = true;

 public:
  explicit ActiveStandbyStrategy(ActiveStandbyConfig* config, Stream* primary,
                                 Stream* standby, Gate* gate)
      : name_("active_standby"),
        config_(config),
        primary_(primary),
        standby_(standby),
        gate_(gate) {
    if (standby_ == nullptr || gate_ == nullptr) {
      enabled_ = false;
      Logger::Warn("ActiveStandbyStrategy is disabled");
    }
    gate_->set_stream(primary_);
  }
  void execute() override;
};

void ActiveStandbyStrategy::execute() {
  if (!enabled_ || !standby_ || !gate_ ||
      gate_->status() != GateStatus::kOpen) {
    return;
  }

  if (gate_->fast_path()) {  // 检查是否处于快速路径模式

    size_t sandby_size = standby_->size();

    // 如果备用流的队列长度超过配置的滞后阈值，丢弃多余的数据
    if (sandby_size > size_t(config_->laggy)) {
      standby_->trancate(size_t(config_->pressure));
    }

    size_t seq = standby_->last();        // 获取备用流的最新序号
    int pressure = gate_->pressure(seq);  // 计算当前序号的流量压力

    // 如果流量压力达到或超过配置的压力阈值，切换到备用流
    if (pressure >= config_->pressure) {
      gate_->switch_stream(standby_);
      Logger::Warn(
          "{} stream size: {}, pressure: {}, config laggy: {}, config "
          "pressure: {} seq = {}",
          name_, standby_->size(), pressure, config_->laggy, config_->pressure,
          seq);
    }
  }
}

class ActiveActiveStrategy : public HASTrategy {
  std::string name_;
  Stream* primary_;
  Stream* secondary_;
  Gate* gate_;
  ActiveActiveConfig* config_;

 public:
  explicit ActiveActiveStrategy(ActiveActiveConfig* config, Stream* primary,
                                Stream* secondary, Gate* gate)
      : name_("active_active"),
        config_(config),
        primary_(primary),
        secondary_(secondary),
        gate_(gate) {}
  void execute() override;
};
void ActiveActiveStrategy::execute() {
  // 如果快速路径模式开启，则执行以下操作
}

std::unique_ptr<HASTrategy> HASTrategy::create(const std::string& type,
                                               BaseConfig* config,
                                               Stream* primary,
                                               Stream* secondary, Gate* gate) {
  Logger::Info("create HASTrategy:{} primary:{} secondary:{}", type,
               primary ? primary->name() : "None",
               secondary ? secondary->name() : "None");
  if (type == "active_standby") {
    return std::unique_ptr<HASTrategy>(new ActiveStandbyStrategy(
        (ActiveStandbyConfig*)config, primary, secondary, gate));
  } else if (type == "active_active") {
    return std::unique_ptr<HASTrategy>(new ActiveActiveStrategy(
        (ActiveActiveConfig*)config, primary, secondary, gate));
  } else {
    throw std::invalid_argument("Unknown strategy type: " + type);
  }
}

#define MARKET_API_STATUSES(STATUS) \
  STATUS(UNINIT)                    \
  STATUS(RUNNING)                   \
  STATUS(SWITCHED)                  \
  STATUS(STOPPING)                  \
  STATUS(STOPPED)

// Enum definition
enum MarketAPIStatus : uint8_t {
#define DEFINE_ENUM(STATUS) STATUS,
  MARKET_API_STATUSES(DEFINE_ENUM)
#undef DEFINE_ENUM
      MAX_STATUS
};

// Function to convert MarketAPIStatus to string
inline std::string marketapi_status_to_string(uint8_t status) {
  // Generate the array of strings using the macro
  static const std::string statusStrings[] = {
#define DEFINE_STRING(STATUS) #STATUS,
      MARKET_API_STATUSES(DEFINE_STRING)
#undef DEFINE_STRING
  };

  std::ostringstream result;
  bool first = true;

  for (size_t i = 0; i < MAX_STATUS; ++i) {
    if (status & (1 << i)) {
      if (!first) {
        result << " | ";
      }
      result << statusStrings[i];
      first = false;
    }
  }

  return first ? "UNKNOWN" : result.str();
}

class MarketAPI {
  Config* config_;
  MulticastReceiver multicast_receiver_;
  handler_t handler_;
  Gate gate_;
  std::atomic<bool> running_;
  std::unordered_map<std::string, std::shared_ptr<Stream>> streams_;
  std::unordered_map<std::string, std::shared_ptr<Thread>> threads_;
  ActiveStandbyConfig* active_standby_config_;
  std::atomic<MarketAPIStatus> status_;
  HASTrategy* ha_strategy_;

 public:
  MarketAPI(Config* config) : config_(config) {}

  MarketAPIStatus status() { return status_; }
  void initialize() {
    handler_.handler = NULL;
    handler_.arg = NULL;

    active_standby_config_ = dynamic_cast<ActiveStandbyConfig*>(
        config_->high_availability.getConfig(config_->system.ha_strategy)
            .get());

    status_.store(UNINIT, X);
    int cpu_id = config_->system.cpu_id;
    Thread* main_thread = nullptr;
    Stream* primary = nullptr;
    Stream* secondary = nullptr;

    if (!config_->hk_fpga_devices.empty() &&
        config_->hk_fpga_devices[0].enable) {
      auto* stream = new details::sdk::HKFPGAStream(
          config_, config_->hk_fpga_devices[0].name);
      add_stream(stream);
      main_thread = new HKFPGAThread(config_, cpu_id++, this, stream->name());
      primary = stream;
    }

    if (config_->shengli_device.enable) {
      auto* stream = new ShengliStream(config_, config_->shengli_device.name);
      add_stream(stream);
      main_thread = new ShengliThread(config_, cpu_id++, this, stream->name());
      primary = stream;
    }

    if (config_->fpga_devices[0].enable) {
      add_stream(new FPGAStream(config_, config_->fpga_devices[0].name));
      primary = streams_[config_->fpga_devices[0].name].get();
      // add_thread("fpga", new FPGAThread(config_,cpuid++,
      // this));
    }

    if (config_->ethernet_devices[0].enable) {
      auto* stream = new NICStream(config_, config_->ethernet_devices[0].name);
      add_stream(stream);
      secondary = stream;
      add_thread(new NICThread(config_, cpu_id++, this, stream->name()));
    }

    if (config_->ef_devices[0].enable) {
      auto* stream = new EFStream(config_, config_->ef_devices[0].name);
      add_stream(stream);
      secondary = stream;
      add_thread(new EFThread(config_, cpu_id++, this, stream->name()));
    }

    auto ha_strategy_config =
        config_->high_availability.getConfig(config_->system.ha_strategy);

    ha_strategy_ =
        HASTrategy::create(ha_strategy_config->strategy, active_standby_config_,
                           primary, secondary, &gate_)
            .release();
    if (main_thread == nullptr) {
      main_thread = new MainThread(config_, cpu_id++, this);
      Logger::Info("MainThread instance created via fallback, cpu_id: {}",
                   main_thread->cpu_id());
    }
    add_thread(main_thread);
  }
  void fpga_loop();
  void nic_loop();
  void main_loop();
  void ef_loop();
  void shengli_loop();
  void hk_thread_loop();
  void hk_thread_loop_batch_mode();
  void start(func handler, void* arg, bool detach = true);
  void stop();
  void wait();
  void add_stream(Stream* stream, const std::string& name = "") {
    std::string stream_name = name.empty() ? stream->name() : name;
    streams_.insert(
        std::make_pair(stream_name, std::shared_ptr<Stream>(stream)));
    Logger::Info("add stream: {}", stream_name);
  }
  void add_thread(Thread* thread, const std::string& name = "") {
    std::string thread_name = name.empty() ? thread->name() : name;
    threads_.insert(
        std::make_pair(thread_name, std::shared_ptr<Thread>(thread)));
    Logger::Info("add thread: {}", thread_name);
  }
};

void MarketAPI::fpga_loop() {}
void MarketAPI::nic_loop() {
  NICStream& nic_stream = *static_cast<NICStream*>(streams_["nic"].get());
  msg_t* buffer = nic_stream.reserve();
  ssize_t data_len =
      multicast_receiver_.receive(buffer->payload, buffer->payload_size);
  if (data_len == nic_stream.msg_size()) {
    nic_stream.commit();
  }

  ha_strategy_->execute();
}

void MarketAPI::ef_loop() {
  EFStream& ef_stream = *static_cast<EFStream*>(streams_["ef"].get());
  ef_stream.poll();

  ha_strategy_->execute();
}

void ConvertFutureToMarketData(const efh_cmd_future* src,
                               CFfexFtdcMdDepthMarketDataField& dst) {
  memset(&dst, 0, sizeof(dst));
  memcpy(dst.InstrumentID, src->m_symbol, sizeof(dst.InstrumentID));
  dst.LastPrice = src->m_last_px;
  dst.OpenPrice = src->m_open_px;
  dst.HighestPrice = src->m_high_px;
  dst.LowestPrice = src->m_low_px;
  dst.UpperLimitPrice = src->m_high_limit_px;
  dst.LowerLimitPrice = src->m_low_limit_px;
  dst.Volume = src->m_last_share;
  dst.Turnover = src->m_turnover;
  dst.OpenInterest = src->m_open_interest;
  snprintf(dst.UpdateTime, sizeof(dst.UpdateTime), "%06d", src->m_update_time);
  dst.UpdateMillisec = src->m_milliseconds;

  // 买五档
  if (EFH_CMD_MAX_LEVEL >= 1) {
    dst.BidPrice1 = src->m_bids[0].m_price;
    dst.BidVolume1 = src->m_bids[0].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 2) {
    dst.BidPrice2 = src->m_bids[1].m_price;
    dst.BidVolume2 = src->m_bids[1].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 3) {
    dst.BidPrice3 = src->m_bids[2].m_price;
    dst.BidVolume3 = src->m_bids[2].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 4) {
    dst.BidPrice4 = src->m_bids[3].m_price;
    dst.BidVolume4 = src->m_bids[3].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 5) {
    dst.BidPrice5 = src->m_bids[4].m_price;
    dst.BidVolume5 = src->m_bids[4].m_volume;
  }

  // 卖五档
  if (EFH_CMD_MAX_LEVEL >= 1) {
    dst.AskPrice1 = src->m_asks[0].m_price;
    dst.AskVolume1 = src->m_asks[0].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 2) {
    dst.AskPrice2 = src->m_asks[1].m_price;
    dst.AskVolume2 = src->m_asks[1].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 3) {
    dst.AskPrice3 = src->m_asks[2].m_price;
    dst.AskVolume3 = src->m_asks[2].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 4) {
    dst.AskPrice4 = src->m_asks[3].m_price;
    dst.AskVolume4 = src->m_asks[3].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 5) {
    dst.AskPrice5 = src->m_asks[4].m_price;
    dst.AskVolume5 = src->m_asks[4].m_volume;
  }
}

void ConvertOptionToMarketData(const efh_cmd_option* src,
                               CFfexFtdcMdDepthMarketDataField& dst) {
  memset(&dst, 0, sizeof(dst));
  memcpy(dst.InstrumentID, src->m_symbol, sizeof(dst.InstrumentID));
  dst.LastPrice = src->m_last_px;
  dst.OpenPrice = src->m_open_px;
  dst.HighestPrice = src->m_high_px;
  dst.LowestPrice = src->m_low_px;
  dst.UpperLimitPrice = src->m_high_limit_px;
  dst.LowerLimitPrice = src->m_low_limit_px;
  dst.Volume = src->m_last_share;
  dst.Turnover = src->m_turnover;
  dst.OpenInterest = src->m_open_interest;
  snprintf(dst.UpdateTime, sizeof(dst.UpdateTime), "%06d", src->m_update_time);
  dst.UpdateMillisec = src->m_milliseconds;

  if (EFH_CMD_MAX_LEVEL >= 1) {
    dst.BidPrice1 = src->m_bids[0].m_price;
    dst.BidVolume1 = src->m_bids[0].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 2) {
    dst.BidPrice2 = src->m_bids[1].m_price;
    dst.BidVolume2 = src->m_bids[1].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 3) {
    dst.BidPrice3 = src->m_bids[2].m_price;
    dst.BidVolume3 = src->m_bids[2].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 4) {
    dst.BidPrice4 = src->m_bids[3].m_price;
    dst.BidVolume4 = src->m_bids[3].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 5) {
    dst.BidPrice5 = src->m_bids[4].m_price;
    dst.BidVolume5 = src->m_bids[4].m_volume;
  }

  if (EFH_CMD_MAX_LEVEL >= 1) {
    dst.AskPrice1 = src->m_asks[0].m_price;
    dst.AskVolume1 = src->m_asks[0].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 2) {
    dst.AskPrice2 = src->m_asks[1].m_price;
    dst.AskVolume2 = src->m_asks[1].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 3) {
    dst.AskPrice3 = src->m_asks[2].m_price;
    dst.AskVolume3 = src->m_asks[2].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 4) {
    dst.AskPrice4 = src->m_asks[3].m_price;
    dst.AskVolume4 = src->m_asks[3].m_volume;
  }
  if (EFH_CMD_MAX_LEVEL >= 5) {
    dst.AskPrice5 = src->m_asks[4].m_price;
    dst.AskVolume5 = src->m_asks[4].m_volume;
  }
}

void MarketAPI::shengli_loop() {
  msg_t* data = gate_.next();
  static CFfexFtdcMdDepthMarketDataField handler_data;
  if (data && handler_.handler) {
    if (data->type == sdk::ShelngliCmdType::EFH_CMD_OPTION) {
      ConvertOptionToMarketData(
          reinterpret_cast<efh_cmd_option*>(data->payload), handler_data);
    } else if (data->type == sdk::ShelngliCmdType::EFH_CMD_OPTION) {
      ConvertFutureToMarketData(
          reinterpret_cast<efh_cmd_future*>(data->payload), handler_data);
    } else {
      return;
    }
    handler_.handler((char*)&handler_data,
                     sizeof(CFfexFtdcMdDepthMarketDataField), handler_.arg);
    gate_.put_msg(data);
  }
}

static int get_msg_seq(void* data) {
  return ((CFfexFtdcMdDepthMarketDataField*)data)->SettlementID;
}
static int last = -1;

void MarketAPI::hk_thread_loop() {
  msg_t* data = gate_.next();

  if (data && handler_.handler) {
    handler_.handler(data->payload, data->payload_size, handler_.arg);
    gate_.put_msg(data);
  }
}

void MarketAPI::hk_thread_loop_batch_mode() {
  auto msg_list = gate_.next_batch(config_->system.batch_size);
  for (auto& msg : *msg_list) {
    if (handler_.handler) {
      handler_.handler(msg->payload, msg->payload_size, handler_.arg);
    }
    gate_.put_msg(msg);
  }
}

void MarketAPI::main_loop() {
  msg_t* data = gate_.next();

  if (data && handler_.handler) {
    int seq = get_msg_seq(data->payload);

    if (seq > last) {
      handler_.handler(data->payload, data->payload_size, handler_.arg);
      gate_.put_msg(data);
    }

    if (seq > last) {
      size_t diff = seq - last;
      if (diff > 1 && last != -1) {
        Logger::Critical("Missed {} messages, last seq = {}, seq = {}", diff,
                         last, seq);
      }
      last = seq;
    }
  }
}

void MarketAPI::start(func handler, void* arg, bool detach) {
  Logger::Info("Market API starting");
  int err = 0;
  try {
    for (auto& stream : streams_) {
      err = stream.second->open();
      if (err < 0) {
        Logger::Error("Failed to open stream {}: {}", stream.second->name(),
                      market_api_strerror(err));
      }
    }

    for (auto& thread : threads_) {
      thread.second->start();
    }

    gate_.open();

    config_->notify_ready();
    handler_.handler = handler;
    handler_.arg = arg;
  } catch (std::exception& e) {
    Logger::Error("Market API failed to start: {}", e.what());
    throw(e);
  }
  running_.store(true, X);
  Logger::Info("Market API started");
}

void MarketAPI::stop() {
  Logger::Info("Market API stopping");
  gate_.close();

  for (auto& stream : streams_) {
    stream.second->close();
  }

  for (auto& thread : threads_) {
    thread.second->stop();
  }
  status_.store(STOPPED, X);
  Logger::Info("Market API stopped");
}

void MarketAPI::wait() {
  Logger::Info("Waiting for all threads to finish...");

  for (auto& thread : threads_) {
    Logger::Info("Waiting for thread: {}", thread.first);
    thread.second->join();
    Logger::Info("Thread {} has finished.", thread.first);
  }

  Logger::Info("All threads have completed execution.");
}

void FPGAThread::do_run() { api_->fpga_loop(); }
void HKFPGAThread::do_run() {
  if (config_->system.batch_mode) {
    api_->hk_thread_loop_batch_mode();
  } else {
    api_->hk_thread_loop();
  }
}
void NICThread::do_run() { api_->nic_loop(); }
void MainThread::do_run() { api_->main_loop(); }
void EFThread::do_run() { api_->ef_loop(); }

void ShengliThread::do_run() { api_->shengli_loop(); }

const char* market_api_strerror(int code) {
  size_t error_count = sizeof(error_table) / sizeof(error_table[0]);
  int adjusted_code = (code < 0) ? -code : code;
  if (adjusted_code >= OK && adjusted_code < OK + (int)error_count) {
    return error_table[adjusted_code].message;
  }
  return strerror(code);
}

#ifdef __cplusplus
extern "C" {
#endif

struct decl_cache_align market_sdk2 {
  std::unique_ptr<MarketAPI> api;
  func handler;
  void* arg;
  uint64_t start_timestamp;
  uint64_t end_timestamp;
};

const char* market_api_version() {
  return std::string(MARKET_API_VERSION).c_str();
}

market_sdk2* market_api_create(Config* config) {
  Logger::Info("Market API Version: {}", market_api_version());
  if (config == NULL) {
    Logger::Error("Error: Configuration is uninitialized.");
    return nullptr;
  }
  Logger::Info("Creating market API...");
  market_sdk2* api = new market_sdk2();
  api->api.reset(new MarketAPI(config));
  api->api->initialize();
  Logger::Info("Market API created.");
  return api;
}

int market_api_run_loop(market_sdk2* api, void (*handler)(char*, int, void*),
                        void* arg) {
  if (api == NULL) {
    Logger::Info("Error: API is uninitialized.");
    return -ERROR_UNINITIALIZED;
  }
  Logger::Info("Running market API loop...");
  api->handler = handler;
  api->arg = arg;
  api->api->start(handler, arg);
  Logger::Info("Market API loop started.");
  return OK;
}

int market_api_destroy(market_sdk2* api) {
  if (api == NULL) {
    Logger::Info("Error: API is uninitialized.");
    return -ERROR_UNINITIALIZED;
  }
  Logger::Info("Destroying market API...");
  delete api;
  Logger::Info("API memory freed.");
  Logger::Info("Logger shutdown complete.");
  return OK;
}

int market_api_exit(market_sdk2* api) {
  if (api == NULL) {
    Logger::Info("Error: API is uninitialized.");
    return -ERROR_UNINITIALIZED;
  }
  Logger::Info("Exiting market API...");
  api->api->stop();
  Logger::Info("API stop signal sent.");
  api->api->wait();
  Logger::Info("API stop completed, waiting finished.");
  api->api.reset(NULL);
  Logger::Info("API reset complete.");
  return OK;
}
#ifdef __cplusplus
}  // extern "C"
#endif