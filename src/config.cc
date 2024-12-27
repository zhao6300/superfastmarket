#include "config.h"

#include <regex>
#include <variant>

#include "log.h"
#include "sdk2.h"

void printYamlNode(const YAML::Node& node, bool enable_debug) {
  if (!enable_debug) {
    return;
  }

  try {
    if (node.IsMap()) {
      for (const auto& kv : node) {
        std::cout << kv.first.as<std::string>() << ": " << kv.second << "\n";
      }
    } else if (node.IsSequence()) {
      for (std::size_t i = 0; i < node.size(); ++i) {
        std::cout << "- " << node[i] << "\n";
      }
    } else if (node.IsScalar()) {
      std::cout << node.as<std::string>() << "\n";
    } else {
      std::cout << "Node is null or undefined\n";
    }
  } catch (const YAML::Exception& e) {
    std::cerr << "Error printing YAML node: " << e.what() << "\n";
  }
  std::cout << std::endl;
}

void parseShengli(const YAML::Node& node, ShengliConfig* config) {
  config->name = node["name"].as<std::string>();
  config->type = node["type"].as<std::string>();
  config->description = node["description"].as<std::string>();
  config->enable = node["enable"].as<bool>();
  config->buffer_size = node["buffer_size"].as<int>();
  config->config_path = node["config_file"].as<std::string>();
  config->symbol_fut_file = node["symbol_fut_file"].as<std::string>();
  config->symbol_opt_file = node["symbol_opt_file"].as<std::string>();
  fprintf(stdout, "Shengli device added: %s\n", config->name.c_str());
}

void parseStreamConfig(const YAML::Node& node, Config* config) {
  for (const auto& item : node) {
    StreamConfig stream_config;
    stream_config.name = item["name"].as<std::string>();
    stream_config.device = item["device"].as<std::string>();
    stream_config.description = item["description"].as<std::string>();
    config->streams[stream_config.name] = stream_config;
    fprintf(stdout, "Stream config added: %s with device %s\n",
            stream_config.name.c_str(), stream_config.device.c_str());
  }
}

void parseMultipath(const YAML::Node& node, FpgaDevice* config) {
  for (const auto& item : node) {
    Multipath mp;
    mp.group = item["group"].as<int>();
    mp.src = item["src"].as<std::string>();
    mp.sport = item["sport"].as<int>();
    mp.dst = item["dst"].as<std::string>();
    mp.dport = item["dport"].as<int>();
    mp.description = item["description"].as<std::string>();
    config->multipaths.push_back(mp);
    fprintf(stdout, "Multipath config added: Group %d, Src %s, Dst %s\n",
            mp.group, mp.src.c_str(), mp.dst.c_str());
  }
}

void parseMulticast(const YAML::Node& node, FpgaDevice* config) {
  for (const auto& item : node) {
    Multicast mc;
    mc.group = item["group"].as<int>();
    mc.src = item["src"].as<std::string>();
    mc.sport = item["sport"].as<int>();
    mc.smac = item["smac"].as<std::string>();
    mc.dst = item["dst"].as<std::string>();
    mc.dport = item["dport"].as<int>();
    mc.dmac = item["dmac"].as<std::string>();
    mc.description = item["description"].as<std::string>();
    config->multicasts.push_back(mc);
    fprintf(stdout, "Multicast config added: Group %d, Src %s, Dst %s\n",
            mc.group, mc.src.c_str(), mc.dst.c_str());
  }
}

void parseHKFPGADevice(const YAML::Node& item,
                       std::vector<HKFPGADevice>* devices) {
  HKFPGADevice hk_device;
  hk_device.name = item["name"].as<std::string>();
  hk_device.type = item["type"].as<std::string>();
  hk_device.device_path = item["device_path"].as<std::string>();
  hk_device.description = item["description"].as<std::string>();
  hk_device.port = item["port"].as<int>();
  hk_device.buffer_size = item["buffer_size"].as<int>();
  hk_device.enable = item["enable"].as<bool>();
  hk_device.shot_cut_mode = item["shot_cut_mode"].as<bool>(true);
  hk_device.enable_promiscuous = item["enable_promiscuous"].as<bool>(false);
  devices->push_back(hk_device);
  fprintf(stdout, "HK FPGA device added: %s\n", hk_device.name.c_str());
}

void parseDevice(const YAML::Node& node, Config* config) {
  for (const auto& item : node) {
    std::string type = item["type"].as<std::string>();

    if (type == "fpga") {
      FpgaDevice fpga_device;
      fpga_device.name = item["name"].as<std::string>();
      fpga_device.type = item["type"].as<std::string>();
      fpga_device.description = item["description"].as<std::string>();
      fpga_device.port = item["port"].as<int>();
      fpga_device.buffer_size = item["buffer_size"].as<int>();
      fpga_device.enable = item["enable"].as<bool>();
      fpga_device.enable_promiscuous =
          item["enable_promiscuous"].as<bool>(false);
      auto& multicast_node = item["multicast"];
      if (multicast_node) {
        parseMulticast(multicast_node, &fpga_device);
      }

      auto& multipath_node = item["multipath"];
      if (multipath_node) {
        parseMultipath(multipath_node, &fpga_device);
      }
      config->fpga_devices.push_back(fpga_device);
      fprintf(stdout, "FPGA device added: %s\n", fpga_device.name.c_str());
    } else if (type == "ethernet") {
      EthernetDevice ethernet_device;
      ethernet_device.name = item["name"].as<std::string>();
      ethernet_device.type = item["type"].as<std::string>();
      ethernet_device.description = item["description"].as<std::string>();
      ethernet_device.listen_addr = item["listen_addr"].as<std::string>();
      ethernet_device.listen_port = item["listen_port"].as<int>();
      ethernet_device.interface_addr = item["interface_addr"].as<std::string>();
      ethernet_device.multicast_addr = item["multicast_addr"].as<std::string>();
      ethernet_device.netmask = item["netmask"].as<int>();
      ethernet_device.buffer_size = item["buffer_size"].as<int>();
      ethernet_device.enable = item["enable"].as<bool>();
      ethernet_device.msg_size = item["msg_size"].as<int>(512);
      config->ethernet_devices.push_back(ethernet_device);
      fprintf(stdout, "Ethernet device added: %s\n",
              ethernet_device.name.c_str());
    } else if (type == "ef") {
      EfDeviceConfig ef_device;
      ef_device.name = item["name"].as<std::string>();
      ef_device.type = item["type"].as<std::string>();
      ef_device.interface = item["interface"].as<std::string>();
      ef_device.ethertype = item["ethertype"].as<std::string>();
      ef_device.enable = item["enable"].as<bool>();
      ef_device.buffer_size = item["buffer_size"].as<int>();
      ef_device.buffer_count = item["buffer_count"].as<int>();
      ef_device.poll_batch_size = item["poll_batch_size"].as<int>();
      ef_device.refill_batch_size = item["refill_batch_size"].as<int>();
      ef_device.timestamp = item["timestamp"].as<bool>(false);
      ef_device.filter_spec = item["filter_spec"].as<std::string>("");
      ef_device.description = item["description"].as<std::string>();
      config->ef_devices.push_back(ef_device);
      fprintf(stdout, "EF device added: %s\n", ef_device.name.c_str());
    } else if (type == "shengli_fpga") {
      parseShengli(item, &config->shengli_device);
    } else if (type == "hkfpga") {
      parseHKFPGADevice(item, &config->hk_fpga_devices);
    } else {
      fprintf(stderr, "Unknown device type: %s\n", type.c_str());
    }
  }
}

void parseSystem(const YAML::Node& node, Config* config) {
  config->system.cpu_id = node["cpu_id"].as<int>(0);
  config->system.numa_node = node["numa_node"].as<int>(0);
  config->system.affinity = node["affinity"].as<bool>(true);
  config->system.alignment = node["alignment"].as<int>(4096);
  config->system.buffer_size = node["buffer_size"].as<int>(4096);
  config->system.debug = node["debug"].as<bool>(false);
  config->system.ha_strategy =
      node["ha_strategy"].as<std::string>("active-standby");
  config->system.batch_mode = node["batch_mode"].as<bool>(false);
  config->system.batch_size = node["batch_size"].as<int>(32);
  const auto& log_node = node["log"];
  if (log_node) {
    config->system.log_config.level = log_node["level"].as<int>();
    config->system.log_config.file = log_node["file"].as<std::string>();
    config->system.log_config.size = log_node["size"].as<int>();
    config->system.log_config.count = log_node["count"].as<int>();
    config->system.log_config.interval = log_node["interval"].as<int>();
    config->system.log_config.sync = log_node["sync"].as<bool>();
    config->system.log_config.console = log_node["console"].as<bool>();
    config->system.log_config.format = log_node["format"].as<std::string>();
  }
}

void parseSymbols(const YAML::Node& node, Config* config) {
  std::regex pattern(R"(([a-zA-Z0-9-]+)\[(\d+),(\d+)\])");
  for (const auto& symbol : node) {
    std::string symbol_str = symbol.as<std::string>();
    std::smatch matches;
    if (std::regex_match(symbol_str, matches, pattern)) {
      std::string prefix = matches[1].str();
      int start = std::stoi(matches[2].str());
      int end = std::stoi(matches[3].str());
      for (int i = start; i <= end; ++i) {
        config->symbols.insert(prefix + std::to_string(i));
      }
    } else {
      config->symbols.insert(symbol_str);
    }
  }
}

bool HighAvailabilityConfig::parseHighAvailability(const YAML::Node& node) {
  try {
    for (const auto& item : node) {
      std::string name = item["name"].as<std::string>();
      std::string strategy = item["strategy"].as<std::string>();

      std::shared_ptr<BaseConfig> config = nullptr;
      if (strategy == "active-standby") {
        config = std::make_shared<ActiveStandbyConfig>();
        auto activeStandbyConfig =
            std::dynamic_pointer_cast<ActiveStandbyConfig>(config);
        activeStandbyConfig->primary = item["primary"].as<std::string>();
        activeStandbyConfig->secondary = item["secondary"].as<std::string>();
        activeStandbyConfig->laggy = item["laggy"].as<int>();
        activeStandbyConfig->pressure = item["pressure"].as<int>();
        activeStandbyConfig->description =
            item["description"].as<std::string>();
      } else if (strategy == "active-active") {
        config = std::make_shared<ActiveActiveConfig>();
        auto activeActiveConfig =
            std::dynamic_pointer_cast<ActiveActiveConfig>(config);
        activeActiveConfig->primary = item["primary"].as<std::string>();
        activeActiveConfig->secondary = item["secondary"].as<std::string>();
        activeActiveConfig->description = item["description"].as<std::string>();
      } else {
        fprintf(stderr, "Error: Unknown strategy: %s\n", strategy.c_str());
        return false;
      }
      ha[name] = config;
    }
    return true;
  } catch (const YAML::Exception& e) {
    fprintf(stderr, "YAML parsing error: %s\n", e.what());
    return false;
  }
}

bool Config::wait_for_ready(std::chrono::milliseconds timeout_duration) {
  std::unique_lock<std::mutex> lock(mtx);
  if (ready.load(std::memory_order_acquire)) {
    return true;  // Already ready, no need to wait
  }
  auto status = cv.wait_for(lock, timeout_duration);
  if (status == std::cv_status::timeout) {
    Logger::Info("Timeout occurred while waiting for readiness.");
    return false;
  }
  // Check the condition after waking up
  return ready.load(std::memory_order_acquire);
}

// Function to notify waiting threads that the system is ready
void Config::notify_ready() {
  ready.store(true, std::memory_order_release);
  cv.notify_all();  // Wake up all waiting threads
}

#ifdef __cplusplus
extern "C" {
#endif
Config* config_create(const char* path) {
  std::string path_str(path);
  YAML::Node root = YAML::LoadFile(path_str);
  if (root.IsNull()) {
    throw std::runtime_error("Failed to load config file: " + path_str);
  }

  bool enable_debug = root["system"]["debug"].as<bool>();

  Config* config = new Config();
  config->enable_debug = enable_debug;

  for (const auto& kv : root) {
    auto section = kv.first.as<std::string>();

    if (section == "device") {
      parseDevice(kv.second, config);
    } else if (section == "system") {
      parseSystem(kv.second, config);
    } else if (section == "symbols") {
      parseSymbols(kv.second, config);
    } else if (section == "streams") {
      parseStreamConfig(kv.second, config);
    } else if (section == "high_availability") {
      config->high_availability.parseHighAvailability(kv.second);
    } else {
      std::cerr << "No parser found for section: " << section << "\n";
    }
  }

  printYamlNode(root, enable_debug);
  Logger::Init(config->system.log_config);
  return config;
}

void config_destroy(Config* config) {
  if (config) {
    delete config;
  }
}

int add_or_update_symbol(Config* config, const char* symbol) {
  if (config) {
    return config->add_or_update_symbol(symbol);
  }
  return -ERROR_INVALID_CONFIGURATION;
}

#ifdef __cplusplus
}  // extern "C"
#endif

int Config::add_or_update_symbol(const std::string& symbol) {
  if (symbol.empty()) {
    return -SYMBOL_INVALID;
  }

  auto result = symbols.insert(symbol);
  if (result.second) {
    return OK;  // New symbol added
  } else {
    return -SYMBOL_UPDATED;  // Symbol already exists, updated
  }
}

extern "C" void config_print(Config* config) {
  if (!config) {
    std::cout << "Config is null." << std::endl;
    return;
  }

  std::ostringstream oss;

  // Print system configuration
  oss << "system:\n";
  oss << "  cpu_id: " << config->system.cpu_id << "\n";
  oss << "  affinity: " << (config->system.affinity ? "true" : "false") << "\n";
  oss << "  alignment: " << config->system.alignment << "\n";
  oss << "  buffer_size: " << config->system.buffer_size << "\n";
  oss << "  debug: " << (config->system.debug ? "true" : "false") << "\n";
  oss << "  batch_mode: " << (config->system.batch_mode ? "true" : "false")
      << "\n";

  // Print LogConfig inside SystemConfig
  oss << "  log:\n";
  oss << "    level: " << config->system.log_config.level << "\n";
  oss << "    file: " << config->system.log_config.file << "\n";
  oss << "    size: " << config->system.log_config.size << "\n";
  oss << "    count: " << config->system.log_config.count << "\n";
  oss << "    interval: " << config->system.log_config.interval << "\n";
  oss << "    sync: " << (config->system.log_config.sync ? "true" : "false")
      << "\n";
  oss << "    console: "
      << (config->system.log_config.console ? "true" : "false") << "\n";
  oss << "    format: " << config->system.log_config.format << "\n";

  // Print FPGA devices
  oss << "fpga_devices:\n";
  for (const auto& device : config->fpga_devices) {
    oss << "  - name: " << device.name << "\n";
    oss << "    type: " << device.type << "\n";
    oss << "    description: " << device.description << "\n";
    oss << "    port: " << device.port << "\n";
    oss << "    enable: " << (device.enable ? "true" : "false") << "\n";
    oss << "    buffer_size: " << device.buffer_size << "\n";

    // Print multipaths
    oss << "    multipaths:\n";
    for (const auto& mp : device.multipaths) {
      oss << "      - group: " << mp.group << "\n";
      oss << "        src: " << mp.src << "\n";
      oss << "        sport: " << mp.sport << "\n";
      oss << "        dst: " << mp.dst << "\n";
      oss << "        dport: " << mp.dport << "\n";
      oss << "        description: " << mp.description << "\n";
    }

    // Print multicasts
    oss << "    multicasts:\n";
    for (const auto& mc : device.multicasts) {
      oss << "      - group: " << mc.group << "\n";
      oss << "        src: " << mc.src << "\n";
      oss << "        sport: " << mc.sport << "\n";
      oss << "        smac: " << mc.smac << "\n";
      oss << "        dst: " << mc.dst << "\n";
      oss << "        dport: " << mc.dport << "\n";
      oss << "        dmac: " << mc.dmac << "\n";
      oss << "        description: " << mc.description << "\n";
    }
  }

  // Print Ethernet devices
  oss << "ethernet_devices:\n";
  for (const auto& device : config->ethernet_devices) {
    oss << "  - name: " << device.name << "\n";
    oss << "    type: " << device.type << "\n";
    oss << "    description: " << device.description << "\n";
    oss << "    listen_port: " << device.listen_port << "\n";
    oss << "    buffer_size: " << device.buffer_size << "\n";
    oss << "    listen_addr: " << device.listen_addr << "\n";
    oss << "    netmask: " << device.netmask << "\n";
    oss << "    multicast_addr: " << device.multicast_addr << "\n";
    oss << "    interface_addr: " << device.interface_addr << "\n";
  }

  // Print symbols
  oss << "symbols:\n";
  for (const auto& symbol : config->symbols) {
    oss << "  - " << symbol << "\n";
  }

  // Print custom settings
  oss << "custom_settings:\n";
  for (const auto& setting : config->custom_settings) {
    oss << "  - " << setting.first << ": " << setting.second << "\n";
  }

  // Output the YAML string
  std::cout << oss.str();
}
