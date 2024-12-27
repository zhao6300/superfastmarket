#pragma once

#include <sched.h>
#include <stdlib.h>
#include <unistd.h>

#include <atomic>
#include <limits>
#include <set>
#include <string>
#include <thread>

#include "config.h"
#include "memory.h"
using namespace sdk;

class Thread {
 protected:
  std::string name_;
  std::thread thread_;
  std::atomic<bool> stop_{false};
  unsigned cpu_id_;
  std::atomic<bool> started_{false};
  Config* config_;

 public:
  Thread(Config* config, const std::string& name, unsigned cpu_id = 0)
      : config_(config), name_(name), cpu_id_(cpu_id) {}
  virtual ~Thread() = default;
  virtual void do_run() = 0;
  const std::string& name() const { return name_; }
  void start();
  bool is_started() const { return started_.load(A); }
  void run();
  void stop() { stop_.store(true, R); }
  void join() {
    if (started_.load(A)) thread_.join();
  }
  unsigned cpu_id() const { return cpu_id_; }
  void set_cpu_id(unsigned cpu_id) { cpu_id_ = cpu_id; }
  std::thread::id get_thread_id() { return thread_.get_id(); }
};

void pin_this_thread(unsigned cpu_id);
unsigned nr_processing_units();
unsigned nr_processing_cores();
std::set<unsigned> get_current_cpuset();
