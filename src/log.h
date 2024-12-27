#pragma once

#include <memory>
#include <mutex>
#include <string>

#include "config.h"


#include "spdlog/async.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "spdlog/sinks/stdout_color_sinks.h"
#include "spdlog/spdlog.h"

extern thread_local std::shared_ptr<spdlog::logger> logger;

class Logger {
 public:
  static void Init(const LogConfig& config);
  static spdlog::logger& GetInstance();

  template <typename... Args>
  static void Trace(const std::string& msg, Args&&... args);

  template <typename... Args>
  static void Debug(const std::string& msg, Args&&... args);

  template <typename... Args>
  static void Info(const std::string& msg, Args&&... args);

  template <typename... Args>
  static void Warn(const std::string& msg, Args&&... args);

  template <typename... Args>
  static void Error(const std::string& msg, Args&&... args);

  template <typename... Args>
  static void Critical(const std::string& msg, Args&&... args);

  // Template-based log method for arbitrary log levels
  template <typename... Args>
  static void Log(spdlog::level::level_enum level, const std::string& msg,
                  Args&&... args);

  static void Shutdown();

 private:
  static std::shared_ptr<spdlog::logger> logger;
  static std::once_flag init_flag;
};
template <typename... Args>
void Logger::Trace(const std::string& msg, Args&&... args) {
  GetInstance().log(spdlog::level::trace, msg, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Debug(const std::string& msg, Args&&... args) {
  GetInstance().log(spdlog::level::debug, msg, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Info(const std::string& msg, Args&&... args) {
  GetInstance().log(spdlog::level::info, msg, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Warn(const std::string& msg, Args&&... args) {
  GetInstance().log(spdlog::level::warn, msg, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Error(const std::string& msg, Args&&... args) {
  GetInstance().log(spdlog::level::err, msg, std::forward<Args>(args)...);
}

template <typename... Args>
void Logger::Critical(const std::string& msg, Args&&... args) {
  GetInstance().log(spdlog::level::critical, msg, std::forward<Args>(args)...);
}

// Template-based log method for arbitrary log levels
template <typename... Args>
void Logger::Log(spdlog::level::level_enum level, const std::string& msg,
                 Args&&... args) {
  GetInstance().log(level, msg, std::forward<Args>(args)...);
}