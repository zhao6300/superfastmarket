
#include "cpu.h"

#include <limits.h>
#include <stdio.h>
#include <unistd.h>

#include "log.h"
#include "memory.h"

using namespace sdk;
// get numa id
unsigned eal_cpu_socket_id(unsigned lcore_id) {
  unsigned socket;

  for (socket = 0; socket < RTE_MAX_NUMA_NODES; socket++) {
    char path[PATH_MAX];

    snprintf(path, sizeof(path), "%s/node%u/cpu%u", NUMA_NODE_PATH, socket,
             lcore_id);
    if (access(path, F_OK) == 0) return socket;
  }
  return 0;
}

// detect if cpu is ok
int eal_cpu_detected(unsigned lcore_id) {
  char path[PATH_MAX];
  int len =
      snprintf(path, sizeof(path), SYS_CPU_DIR "/" CORE_ID_FILE, lcore_id);
  if (len <= 0 || (unsigned)len >= sizeof(path)) return 0;
  if (access(path, F_OK) != 0) return 0;

  return 1;
}

int eal_parse_sysfs_value(const char *filename, unsigned long *val) {
  FILE *f;
  char buf[BUFSIZ];
  char *end = NULL;

  if ((f = fopen(filename, "r")) == NULL) {
    Logger::Error("{}(): cannot open sysfs value {}", __func__, filename);
    return -1;
  }

  if (fgets(buf, sizeof(buf), f) == NULL) {
    Logger::Error("{}(): cannot read sysfs value {}", __func__, filename);
    fclose(f);
    return -1;
  }

  *val = strtoul(buf, &end, 0);
  if ((buf[0] == '\0') || (end == NULL) || (*end != '\n')) {
    Logger::Error("{}(): cannot parse sysfs value {}", __func__, filename);
    fclose(f);
    return -1;
  }

  fclose(f);
  return 0;
}

unsigned eal_cpu_core_id(unsigned lcore_id) {
  char path[PATH_MAX];
  unsigned long id;

  int len =
      snprintf(path, sizeof(path), SYS_CPU_DIR "/%s", lcore_id, CORE_ID_FILE);
  if (len <= 0 || (unsigned)len >= sizeof(path)) goto err;
  if (eal_parse_sysfs_value(path, &id) != 0) goto err;
  return (unsigned)id;

err:
  Logger::Error(
      "Failed to read core ID for lcore %u from path: %s. Assuming core 0.",
      lcore_id, path);
  return 0;
}

static int socket_id_cmp(const void *a, const void *b) {
  const int *lcore_id_a = (const int *)a;
  const int *lcore_id_b = (const int *)b;

  if (*lcore_id_a < *lcore_id_b) return -1;
  if (*lcore_id_a > *lcore_id_b) return 1;
  return 0;
}

int rte_eal_cpu_init(cpu_config *config, lcore_config_t *lcore_config) {
  unsigned lcore_id;
  unsigned count = 0;
  unsigned int socket_id, prev_socket_id;
  int lcore_to_socket_id[RTE_MAX_LCORE];

  for (lcore_id = 0; lcore_id < RTE_MAX_LCORE; lcore_id++) {
    lcore_config[lcore_id].core_index = count;
    CPU_ZERO(&lcore_config[lcore_id].cpuset);
    socket_id = eal_cpu_socket_id(lcore_id);
    lcore_to_socket_id[lcore_id] = socket_id;

    if (eal_cpu_detected(lcore_id) == 0) {
      config->lcore_role[lcore_id] = ROLE_OFF;
      lcore_config[lcore_id].core_index = -1;
      continue;
    }

    CPU_SET(lcore_id, &lcore_config[lcore_id].cpuset);
    config->lcore_role[lcore_id] = ROLE_RTE;
    lcore_config[lcore_id].core_role = ROLE_RTE;
    lcore_config[lcore_id].core_id = eal_cpu_core_id(lcore_id);
    lcore_config[lcore_id].socket_id = socket_id;
    lcore_config[lcore_id].state = IDLE;

    Logger::Debug("Detected lcore {} as core {} on socket {}", lcore_id,
                  lcore_config[lcore_id].core_id,
                  lcore_config[lcore_id].socket_id);
    count++;
  }

  for (; lcore_id < CPU_SETSIZE; lcore_id++) {
    if (eal_cpu_detected(lcore_id) == 0) continue;
    Logger::Debug("Skipped lcore {} as core {} on socket {}", lcore_id,
                  eal_cpu_core_id(lcore_id), eal_cpu_socket_id(lcore_id));
  }

  config->lcore_count = count;
  Logger::Debug("Maximum logical cores by configuration: {}", RTE_MAX_LCORE);
  Logger::Info("Detected CPU lcores: {}", config->lcore_count);
  qsort(lcore_to_socket_id, RTE_DIM(lcore_to_socket_id),
        sizeof(lcore_to_socket_id[0]), socket_id_cmp);
  prev_socket_id = -1;
  config->numa_node_count = 0;
  for (lcore_id = 0; lcore_id < RTE_MAX_LCORE; lcore_id++) {
    socket_id = lcore_to_socket_id[lcore_id];
    if (socket_id != prev_socket_id)
      config->numa_nodes[config->numa_node_count++] = socket_id;
    prev_socket_id = socket_id;
  }
  Logger::Info("{}: Detected NUMA nodes: {}", __func__,
               config->numa_node_count);
  return 0;
}

CpuConfig::CpuConfig() { rte_eal_cpu_init(&cpu_config_, lcore_config_); }
CpuConfig &CpuConfig::instance() {
  static CpuConfig *instance = nullptr;
  if (instance == nullptr) {
    instance = new CpuConfig();
  }
  return *instance;
}

unsigned int CpuConfig::choose_unused_lcore() {
  for (unsigned int lcore_id = 0; lcore_id < RTE_MAX_LCORE; lcore_id++) {
    if (cpu_config_.lcore_role[lcore_id] == ROLE_RTE &&
        lcore_config_[lcore_id].state == IDLE) {
      return lcore_id;
    }
  }
  return RTE_MAX_LCORE;
}

int CpuConfig::bind_lcore(unsigned int lcore_id, rte_thread_t thread_id) {
  lcore_config_[lcore_id].state.store(RUNNING, X);
  lcore_config_[lcore_id].thread_id = thread_id;
  return 0;
}

int CpuConfig::bind_main_lcore(unsigned int lcore_id, rte_thread_t thread_id) {
  lcore_config_[lcore_id].state.store(RUNNING, X);
  lcore_config_[lcore_id].thread_id = thread_id;
  main_lcore_id_ = lcore_id;
  main_thread_id_ = thread_id;
  return 0;
}

unsigned int CpuConfig::choose_from_numa_nodes(unsigned int numa_node_id) {
  for (unsigned int lcore_id = 0; lcore_id < RTE_MAX_LCORE; lcore_id++) {
    if (cpu_config_.lcore_role[lcore_id] == ROLE_RTE &&
        lcore_config_[lcore_id].state == IDLE &&
        lcore_config_[lcore_id].socket_id == numa_node_id) {
      return lcore_id;
    }
  }
  return RTE_MAX_LCORE;
}