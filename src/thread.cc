#include "thread.h"

#include <assert.h>

#ifdef __cplusplus
extern "C" {
#endif
#include <pthread.h>
#include <sched.h>
#ifdef __cplusplus
}
#endif
#include <set>

#include "log.h"

unsigned nr_processing_units() { return ::sysconf(_SC_NPROCESSORS_ONLN); }

unsigned nr_processing_cores() { return ::sysconf(_SC_NPROCESSORS_CONF); }

std::set<unsigned> get_current_cpuset() {
  cpu_set_t cs;
  int r = pthread_getaffinity_np(pthread_self(), sizeof(cs), &cs);
  assert(r == 0);
  std::set<unsigned> ret;
  unsigned nr = CPU_COUNT(&cs);
  for (int cpu = 0; cpu < CPU_SETSIZE && ret.size() < nr; cpu++) {
    if (CPU_ISSET(cpu, &cs)) {
      ret.insert(cpu);
    }
  }
  return ret;
}

void pin_this_thread(unsigned cpu_id) {
  cpu_set_t cs;
  CPU_ZERO(&cs);
  CPU_SET(cpu_id, &cs);
  int r = pthread_setaffinity_np(pthread_self(), sizeof(cs), &cs);
  assert(r == 0);
  (void)r;
}

void Thread::start() {
  thread_ = std::thread([this] {
    pthread_setname_np(pthread_self(), name_.c_str());
    if (config_->system.affinity && cpu_id_ != 0) {
      Logger::Info("Thread {} {} pinned to CPU {}", pthread_self(), name_,
                   cpu_id_);
      pin_this_thread(cpu_id_);
    }
    this->run();
  });
}

void Thread::run() {
  bool ready = false;
  started_.store(true, R);
  Logger::Info("Thread {} started", name_);
  do {
    ready = config_->wait_for_ready();
  } while (!ready && !stop_.load(A));
  while (!stop_.load(A)) {
    do_run();
  }
  Logger::Info("Thread {} stopped", name_);
}