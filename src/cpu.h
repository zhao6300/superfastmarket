#pragma once

#include <sched.h>
#include <stdint.h>

#include <atomic>

#define PATH_MAX 1024        /* max bytes in pathname */
#define RTE_MAX_NUMA_NODES 4 /* max number of NUMA nodes */
#define SYS_CPU_DIR "/sys/devices/system/cpu/cpu%u"
#define CORE_ID_FILE "topology/core_id"
#define NUMA_NODE_PATH "/sys/devices/system/node"
#define RTE_MAX_LCORE 128 /* max number of lcores */
#define RTE_DIM(a) (sizeof(a) / sizeof((a)[0]))
#ifndef CPU_SETSIZE
#define CPU_SETSIZE RTE_MAX_LCORE
#endif
typedef cpu_set_t rte_cpuset_t;
typedef struct {
  uintptr_t opaque_id; /**< thread identifier */
} rte_thread_t;

enum lcore_state_t : uint8_t {
  WAIT = 0,
  /**< waiting for new command */
  RUNNING,
  /**< executing command */
  SUSPENDED,
  /**< suspended */
  IDLE,
};

enum rte_lcore_role_t {
  ROLE_RTE,
  ROLE_OFF,
  ROLE_SERVICE,
  ROLE_NON_EAL,
};

struct cpu_config {
  uint32_t lcore_count;     /**< Number of available logical cores. */
  uint32_t numa_node_count; /**< Number of detected NUMA nodes. */
  uint32_t numa_nodes[RTE_MAX_NUMA_NODES]; /**< List of detected NUMA nodes. */
  enum rte_lcore_role_t lcore_role[RTE_MAX_LCORE]; /**< State of cores. */
};

struct lcore_config_t {
  rte_thread_t thread_id;
  std::atomic<lcore_state_t> state; /**< lcore state */
  unsigned int socket_id;           /**< physical socket id for this lcore */
  unsigned int core_id;             /**< core number on socket for this lcore */
  int core_index;                   /**< relative index, starting from 0 */
  enum rte_lcore_role_t core_role;  /**< role of the core */
  rte_cpuset_t cpuset;              /**< cpu set which the lcore affinity to */
};

class CpuConfig {
  struct lcore_config_t lcore_config_[RTE_MAX_LCORE];
  cpu_config cpu_config_;
  std::atomic<bool> is_init_{false};
  rte_thread_t main_thread_id_;
  unsigned int main_lcore_id_;

 public:
  CpuConfig();
  ~CpuConfig() = default;
  static CpuConfig& instance();
  unsigned int lcore_to_socket_id(unsigned int lcore_id) {
    return lcore_config_[lcore_id].socket_id;
  }

  unsigned int lcore_to_core_id(unsigned int lcore_id) {
    return lcore_config_[lcore_id].core_id;
  }

  unsigned int choose_unused_lcore();
  rte_cpuset_t get_cpuset(unsigned int lcore_id) {
    return lcore_config_[lcore_id].cpuset;
  }

  unsigned int choose_from_numa_nodes(unsigned int numa_node_id);

  int bind_lcore(unsigned int lcore_id, rte_thread_t thread_id);
  int bind_main_lcore(unsigned int lcore_id, rte_thread_t thread_id);
};