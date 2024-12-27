#include <jsoncpp/json/json.h>

#include <atomic>
#include <iostream>
#include <string>
#include <thread>
#include <vector>


// Error messages   
static const std::string error_messages[] = {
    "Success", "Unknown error", "Invalid configuration", "Network failure"};

// Atomic variables for thread-safe operations
std::atomic<int> active_threads(0);
std::atomic_flag thread_created = ATOMIC_FLAG_INIT;
std::atomic_flag stop_flag = ATOMIC_FLAG_INIT;

// Thread data structure
struct ThreadData {
  int32_t group_id;
  std::function<void(const std::string&, uint32_t, void*)> handler;
  void* arg;
};

class InsightSDKBase {
 public:
  InsightSDKBase(const std::string& cfg, const std::string& tag)
      : initialized(true), config_data(cfg) {}

  ~InsightSDKBase() {}

  std::string getConfigData() const { return config_data; }

 private:
  bool initialized;
  std::string config_data;
  std::mutex mutex;
};

// Global Config struct
struct Config {
  int sdk_login_mode;
  std::string sdk_license;
  std::string sdk_login_user;
  std::string sdk_login_pwd;
  int sdk_login_timeout;
  std::string sdk_remote_login_aurl;
  std::string sdk_remote_login_burl;
  int sdk_log_level;
  std::string sdk_network_interface;
  int sdk_network_interface_mtu;
  std::string sdk_network_protocol;

  // Network configurations
  int num_groups;
  std::vector<int> sdk_network_configs;
  std::vector<int> sdk_bind_cpuid;
  std::vector<int> select_bind_cpuid;
  std::vector<std::vector<std::string>> sdk_network_filters;

  // Multicast selection configurations
  int sdk_cache_switch;
  int sdk_data_type;
};

// Global Config struct
Config* g_config;

// Function to read configuration from a JSON file
int read_config_from_json(const std::string& filename) {
  Json::Value json;
  std::ifstream file(filename);
  file >> json;

  if (json.isObject()) {
    Json::Value sdk_config = json["sdk_config"];
    if (sdk_config.isObject()) {
      g_config->sdk_login_mode = sdk_config["sdk_login_mode"].asInt();
      g_config->sdk_license = sdk_config["sdk_license"].asString();
      g_config->sdk_login_user = sdk_config["sdk_login_user"].asString();
      g_config->sdk_login_pwd = sdk_config["sdk_login_pwd"].asString();
      g_config->sdk_login_timeout = sdk_config["sdk_login_timeout"].asInt();
      g_config->sdk_remote_login_aurl =
          sdk_config["sdk_remote_login_aurl"].asString();
      g_config->sdk_remote_login_burl =
          sdk_config["sdk_remote_login_burl"].asString();
      g_config->sdk_log_level = sdk_config["sdk_log_level"].asInt();
      g_config->sdk_network_interface =
          sdk_config["sdk_network_interface"].asString();
      g_config->sdk_network_interface_mtu =
          sdk_config["sdk_network_interface_mtu"].asInt();
      g_config->sdk_network_protocol =
          sdk_config["sdk_network_protocol"].asString();

      Json::Value network_configs = sdk_config["sdk_network_configs"];
      if (network_configs.isArray()) {
        g_config->num_groups = network_configs.size();
        g_config->sdk_network_configs.resize(g_config->num_groups);
        g_config->sdk_bind_cpuid.resize(g_config->num_groups);
        g_config->select_bind_cpuid.resize(g_config->num_groups);
        g_config->sdk_network_filters.resize(g_config->num_groups);
        for (int i = 0; i < g_config->num_groups; ++i) {
          Json::Value group_config = network_configs[i];
          g_config->sdk_network_configs[i] =
              group_config["sdk_network_configs"].asInt();
          g_config->sdk_bind_cpuid[i] = group_config["sdk_bind_cpuid"].asInt();
          g_config->select_bind_cpuid[i] =
              group_config["select_bind_cpuid"].asInt();
          Json::Value filters = group_config["sdk_network_filters"];
          g_config->sdk_network_filters[i].resize(6);
          for (int j = 0; j < 6; ++j) {
            g_config->sdk_network_filters[i][j] =
                filters[j]["sdk-dest-host-ip"].asString();
          }
        }
      }

      Json::Value select_configs = sdk_config["sdk_select_configs"];
      if (select_configs.isObject()) {
        g_config->sdk_cache_switch = select_configs["sdk_cache_switch"].asInt();
        g_config->sdk_data_type = select_configs["sdk_data_type"].asInt();
      }
    }
  }

  return 0;
}

// Function to create a new SDK base object
InsightSDKBase* insight_sdk_exbase_new(const std::string& cfg,
                                       const std::string& tag) {
  if (cfg.empty() || tag.empty()) {
    return nullptr;
  }

  InsightSDKBase* base = new InsightSDKBase(cfg, tag);
  base->config = g_config;

  return base;
}

// Function to free the allocated SDK base object
void insight_sdk_exbase_free(InsightSDKBase* base) {
  if (base) {
    delete base;
  }
}

// Thread function that checks for the stop flag
void thread_function(ThreadData* data) {
  for (int i = 0; i < 5; ++i) {
    if (stop_flag.test_and_set()) {
      // Stop flag is set, exit the thread early
      break;
    }

    std::string message = "Message " + std::to_string(i + 1) + " from group " +
                          std::to_string(data->group_id);
    data->handler(message, message.length(), data->arg);
    std::this_thread::sleep_for(std::chrono::seconds(1));  // Simulate delay
  }

  // Decrement the atomic thread count
  active_threads--;

  // Clear the thread_created flag to allow re-creation
  thread_created.clear();

  delete data;
}

// Function to stop all threads
void insight_sdk_exbase_stop_threads() { stop_flag.test_and_set(); }

// Function to start a new thread
int32_t insight_sdk_exbase_loop(
    InsightSDKBase* base, int32_t groupid,
    std::function<void(const std::string&, uint32_t, void*)> handler,
    void* arg) {
  if (!base || !handler) {
    return -1;  // Failure
  }

  if (thread_created.test_and_set()) {
    return -1;  // Thread already created, return failure
  }

  std::thread thread(thread_function, new ThreadData{groupid, handler, arg});
  thread.detach();

  // Increment the atomic thread count
  active_threads++;

  return 0;  // Success
}

// Wait for all threads to complete
int32_t insight_sdk_exbase_loopexit(InsightSDKBase* base) {
  if (!base) {
    return -1;  // Failure
  }

  // Wait for all threads to complete
  while (active_threads.load() > 0) {
    std::this_thread::sleep_for(
        std::chrono::milliseconds(10));  // Sleep for 10ms
  }

  return 0;  // Success
}

int16_t insight_sdk_exbase_network_config_groups(InsightSDKBase* base) {
  if (!base) {
    return -1;  // Failure
  }

  // Return the actual number of available groups
  return 8;  // Example: 8 groups available
}

const std::string& insight_sdk_exbase_strerror(int32_t errno) {
  if (errno < 0 ||
      errno >= sizeof(error_messages) / sizeof(error_messages[0])) {
    return "Unknown error code";
  }

  return error_messages[errno];
}

// Example handler function for the thread to use
void example_handler(const std::string& message, uint32_t length, void* arg) {
  std::cout << "Handler received: " << message << std::endl;
}

int main() {
  // Initialize the global Config struct
  g_config = new Config();

  // Read configuration from a JSON file
  if (read_config_from_json("config.json") != 0) {
    std::cerr << "Error: Failed to read configuration from JSON file."
              << std::endl;
    return -1;
  }

  InsightSDKBase* base = insight_sdk_exbase_new("config_data", "tag_data");

  if (!base) {
    std::cout << "Error: " << insight_sdk_exbase_strerror(2) << std::endl;
    return -1;
  }

  std::cout << "SDK base object created successfully." << std::endl;

  // Start 3 threads with different group ids
  for (int i = 0; i < g_config->num_groups; ++i) {
    if (insight_sdk_exbase_loop(base, g_config->sdk_network_configs[i],
                                example_handler, nullptr) != 0) {
      std::cout << "Failed to create thread for group "
                << g_config->sdk_network_configs[i] << std::endl;
    }
  }

  // Simulate running for a while
  std::this_thread::sleep_for(
      std::chrono::seconds(5));  // Simulating some operation for 5 seconds

  // Stop all threads
  std::cout << "Stopping threads..." << std::endl;
  insight_sdk_exbase_stop_threads();

  // Wait for threads to exit
  if (insight_sdk_exbase_loopexit(base) != 0) {
    std::cout << "Error waiting for threads to exit." << std::endl;
  }

  // Free the base object
  insight_sdk_exbase_free(base);

  std::cout << "SDK base object freed and program finished." << std::endl;

  // No need to free g_config as it's a pointer to a dynamically allocated
  // object It will be automatically freed when the program exits

  return 0;
}
