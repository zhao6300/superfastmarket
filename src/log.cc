#include "log.h"

#include "spdlog/async.h"
#include "spdlog/sinks/rotating_file_sink.h"

thread_local std::shared_ptr<spdlog::logger> logger = nullptr;

std::shared_ptr<spdlog::logger> Logger::logger = nullptr;
std::once_flag Logger::init_flag;

void Logger::Init(const LogConfig& config) {
  std::call_once(init_flag, [&]() {
    std::vector<spdlog::sink_ptr> sinks;
    if (config.console) {
      auto console_sink =
          std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
      console_sink->set_pattern(config.format.empty() ? "[%^%l%$] %v"
                                                      : config.format);
      sinks.push_back(console_sink);
    }
    if (!config.file.empty()) {
      auto rotating_sink =
          std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
              config.file, config.size, config.count);
      rotating_sink->set_pattern(config.format.empty()
                                     ? "[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v"
                                     : config.format);
      sinks.push_back(rotating_sink);
    }
    if (config.sync) {
      logger = std::make_shared<spdlog::logger>("market_api", sinks.begin(),
                                                sinks.end());
    } else {
      logger = std::make_shared<spdlog::async_logger>(
          "market_api", sinks.begin(), sinks.end(), spdlog::thread_pool(),
          spdlog::async_overflow_policy::block);
    }
    logger->set_level(static_cast<spdlog::level::level_enum>(config.level));
    logger->flush_on(static_cast<spdlog::level::level_enum>(config.level));
  });
}

spdlog::logger& Logger::GetInstance() {
  if (!logger) {
    LogConfig default_config = {
        spdlog::level::err,                // Default log level
        "logs/market_api.log",             // Default log file
        10485760,                          // Default log file size (10 MB)
        3,                                 // Default number of backups
        60,                                // Default sync interval (60 seconds)
        true,                              // Default sync
        true,                              // Default console logging
        "[%Y-%m-%d %H:%M:%S] [%^%l%$] %v"  // Default log format
    };
    Init(default_config);  // Initialize with default configuration
  }
  return *logger;
}

void Logger::Shutdown() {
  if (logger) {
    spdlog::shutdown();
  }
}
