#include "shengli_stream.h"

#include <string>
#include <vector>

#include "log.h"

using std::string;
using std::vector;

struct Configer {
  int fut_bind_cpu;
  int opt_bind_cpu;
  int config_fut_symbol_enable;
  int config_opt_symbol_enable;
  int config_opt_filtrate_enable;

  std::string opt_category;
  std::vector<std::string> vec_opt_category;
  std::vector<std::string> multi_session;

  void init_param(efh_cmd_param& conf) {
    conf.m_fut_bind_cpu = fut_bind_cpu;
    conf.m_opt_bind_cpu = opt_bind_cpu;
    conf.m_b_config_fut_symbol = config_fut_symbol_enable == 1 ? true : false;
    conf.m_b_config_opt_symbol = config_opt_symbol_enable == 1 ? true : false;
    if (!conf.m_b_config_opt_symbol) {
      // 全合约模式下，是否要配置过滤的期权opt合约
      conf.m_b_filtrate_opt = config_opt_filtrate_enable == 1 ? true : false;
    } else {
      // 订阅模式下，期权opt品种过滤开关不生效
      conf.m_b_filtrate_opt = false;
    }

    conf.m_num_multi_session = multi_session.size();

    for (int i = 0; i < multi_session.size(); ++i) {
      char ip[32];
      strcpy(ip, multi_session[i].c_str());
      char* port_str = strchr(ip, ':');
      *port_str = 0;
      ++port_str;
      strcpy(conf.m_multi_sessions[i].m_ip, ip);
      conf.m_multi_sessions[i].m_port = atoi(port_str);
    }

    // boost::split(conf.m_vec_opt_category, opt_category,
    // boost::is_any_of(","), boost::token_compress_on);
    string_split(opt_category.c_str(), vec_opt_category,
                 ",");  // IO,HO,MO按逗号分隔存入vec_opt_category

    conf.m_num_category = vec_opt_category.size();
    for (int i = 0; i < vec_opt_category.size(); i++) {
      strcpy(conf.m_opt_category[i].m_category, vec_opt_category[i].c_str());
    }
  }

  void read_symbol(const char* file_name, efh_cmd_symbol* symbols_fut,
                   int& num_symbol_fut, int max_num) {
    char line_buff[2048];
    FILE* f = fopen(file_name, "r");

    num_symbol_fut = 0;
    if (!f) return;

    while (fgets(line_buff, sizeof(line_buff), f) != NULL) {
      for (; line_buff[strlen(line_buff) - 1] == '\n' ||
             line_buff[strlen(line_buff) - 1] == '\r';
           line_buff[strlen(line_buff) - 1] = 0);

      if (strlen(line_buff) <= 0 || strlen(line_buff) > 31) {
        printf("warnning invalied symbol %s\n", line_buff);
        continue;
      }

      if (num_symbol_fut >= max_num) {
        printf("warnning config symbol more than %d, after symbol not config!",
               max_num);
        break;
      }
      snprintf(symbols_fut[num_symbol_fut].m_symbol,
               sizeof(symbols_fut[0].m_symbol), "%s", line_buff);
      num_symbol_fut++;
    }
  }

  bool read_config(const char* file_name) {
    char line_buff[2048];
    char conf_key[512];
    char conf_val[1024];

    FILE* f = fopen(file_name, "r");
    if (!f) {
      perror("fopen");
      return false;
    }

    fut_bind_cpu = -1;
    opt_bind_cpu = -1;
    config_fut_symbol_enable = 0;
    config_opt_symbol_enable = 0;
    config_opt_filtrate_enable = 0;

    while (fgets(line_buff, sizeof(line_buff), f) != NULL) {
      int s_val = sscanf(line_buff, "%[^=]=%[^\r\n\t ]", conf_key, conf_val);
      if (s_val < 2) continue;

      if (conf_key[0] == '#') continue;

#define CONFIG_READ_VALUE_STR(__TAG) \
  if (strcmp(conf_key, #__TAG) == 0) (__TAG) = conf_val;
#define CONFIG_READ_VALUE_INT(__TAG) \
  if (strcmp(conf_key, #__TAG) == 0) (__TAG) = atoi(conf_val);
#define CONFIG_READ_VALUE_STR_VEC(__TAG) \
  if (strcmp(conf_key, #__TAG) == 0) (__TAG).push_back(conf_val);

      CONFIG_READ_VALUE_INT(fut_bind_cpu);
      CONFIG_READ_VALUE_INT(opt_bind_cpu);
      CONFIG_READ_VALUE_INT(config_fut_symbol_enable);
      CONFIG_READ_VALUE_INT(config_opt_symbol_enable);
      CONFIG_READ_VALUE_INT(config_opt_filtrate_enable);
      CONFIG_READ_VALUE_STR_VEC(multi_session);
      CONFIG_READ_VALUE_STR(opt_category);
    }
    fclose(f);

    return true;
  }
  bool string_split(const char* str_src, vector<string>& str_dst,
                    const string str_separator) {
    if (NULL == str_src) {
      return false;
    }

    str_dst.clear();

    size_t sep_len = str_separator.length();
    if (0 == sep_len) {
      return false;
    }

    size_t src_len = strlen(str_src);
    if (0 == src_len) {
      return true;
    }
    /// 这种情况，认为只有一个元素而返回
    if (src_len < sep_len)

    {
      str_dst.push_back(str_src);
      return true;
    }
    string srcstring = str_src;
    if (srcstring.substr(src_len - sep_len, sep_len) != str_separator) {
      srcstring += str_separator;
    }

    size_t lastIdx = 0;
    size_t idx = srcstring.find_first_of(str_separator);
    /// 这种情况，认为只有一个元素而返回
    if (idx == string::npos) {
      str_dst.push_back(str_src);
      return true;
    }

    while (idx != string::npos) {
      string strTemp = srcstring.substr(
          lastIdx, idx - lastIdx);  /// 有可能空字符串，也作为结果加入。
      str_dst.push_back(strTemp);
      lastIdx = idx + sep_len;
      idx = srcstring.find_first_of(str_separator, lastIdx);
    }
    return true;
  }
};

ShengliStream::ShengliStream(Config* config, const std::string& name)
    : StreamBase(config, name),
      shengli_config_(&config->shengli_device),
      handler_(nullptr),
      cmd_(nullptr),
      opt_buffer_(shengli_config_->buffer_size * sizeof(efh_cmd_option),
                  sdk::default_align),
      fut_buffer_(shengli_config_->buffer_size * sizeof(efh_cmd_future),
                  sdk::default_align),
      opt_free_queue_(shengli_config_->buffer_size),
      opt_finish_queue_(shengli_config_->buffer_size),
      fut_free_queue_(shengli_config_->buffer_size),
      fut_finish_queue_(shengli_config_->buffer_size) {
  opt_buffer_.initialize(sizeof(efh_cmd_option));
  fut_buffer_.initialize(sizeof(efh_cmd_future));
  msg_buffer_ = new msg_t[shengli_config_->buffer_size * 2];

  for (int i = 0; i < shengli_config_->buffer_size; i++) {
    msg_buffer_[i].payload =
        reinterpret_cast<char*>(opt_buffer_.allocate(sizeof(efh_cmd_option)));
    msg_buffer_[i].type = EFH_CMD_OPTION;
    msg_buffer_[i].raw_data_size = sizeof(efh_cmd_option);
    opt_free_queue_.push(&msg_buffer_[i]);

    msg_buffer_[i + shengli_config_->buffer_size].payload =
        reinterpret_cast<char*>(fut_buffer_.allocate(sizeof(efh_cmd_future)));
    msg_buffer_[i + shengli_config_->buffer_size].type = EFH_CMD_FUTURE;
    fut_free_queue_.push(&msg_buffer_[i + shengli_config_->buffer_size]);
  }
}

int ShengliStream::close() {
  if (cmd_) {
    cmd_->stop_efh_cmd();
    cmd_->close_efh_cmd();
    i_efh_cmd::destory_efh_cmd(cmd_);
  }
  marker_.reset();
  delete[] msg_buffer_;
  return 0;
}

msg_t* ShengliStream::next() {
  msg_t* msg = nullptr;
  if (round_ & 0x1) {
    if (opt_finish_queue_.empty()) {
      return nullptr;
    }
    msg = opt_finish_queue_.pop();
    round_ &= 0;
  } else {
    if (fut_finish_queue_.empty()) {
      return nullptr;
    }
    msg = fut_finish_queue_.pop();
    round_ |= 0x1;
  }
  return msg;
}

void ShengliStream::drop(size_t n) {
  // to do
}

void ShengliStream::trancate(size_t n) {
  while (opt_finish_queue_.size() > n) {
    auto item = opt_finish_queue_.pop();
    opt_free_queue_.push(item);
    marker_.inc_first(1);
  }

  while (fut_finish_queue_.size() > n) {
    auto item = fut_finish_queue_.pop();
    fut_free_queue_.push(item);
    marker_.inc_first(1);
  }
}

size_t ShengliStream::size() const { return marker_.size(); }
size_t ShengliStream::last() const { return marker_.last(); }
void ShengliStream::put_msg(msg_t* msg) {
  if (msg->type == EFH_CMD_OPTION) {
    opt_free_queue_.push(msg);
  } else if (msg->type == EFH_CMD_FUTURE) {
    fut_free_queue_.push(msg);
  }
  marker_.inc_first(1);
}

msg_t* ShengliStream::reserve(ShelngliCmdType type) {
  msg_t* msg = nullptr;
  if (type == EFH_CMD_OPTION) {
    msg = opt_free_queue_.pop();
  } else if (type == EFH_CMD_FUTURE) {
    msg = fut_free_queue_.pop();
  } else {
    Logger::Error("unsupported cmd type");
  }

  return msg;
}

void ShengliStream::commit(msg_t* msg) {
  if (msg->type == EFH_CMD_OPTION) {
    opt_finish_queue_.push(msg);
  } else if (msg->type == EFH_CMD_FUTURE) {
    fut_finish_queue_.push(msg);
  }
  marker_.inc_last(1);
}

class ShengliDevice : public i_efh_cmd_event {
  ShengliConfig* config_;
  ShengliStream* stream_;

 public:
  ShengliDevice(ShengliConfig* config, ShengliStream* stream)
      : config_(config), stream_(stream) {}
  ~ShengliDevice() {}
  /*
  @上报期货数据
  @param fut 期货快照数据
  */
  virtual void on_efh_recv_fut(const efh_cmd_future& fut) {
    msg_t* msg = stream_->reserve(ShelngliCmdType::EFH_CMD_FUTURE);
    if (msg) {
      memcpy(msg->payload, &fut, sizeof(efh_cmd_future));
      stream_->commit(msg);
    }
  }
  /*
  @上报期权数据
  @param fut 期权快照数据
  */
  virtual void on_efh_recv_opt(const efh_cmd_option& opt) {
    msg_t* msg = stream_->reserve(ShelngliCmdType::EFH_CMD_OPTION);
    if (msg) {
      memcpy(msg->payload, &opt, sizeof(efh_cmd_option));
      stream_->commit(msg);
    }
  }

  /*
  @info日志上报
  @param str_info 日志信息字符串
  */
  virtual void on_efh_log_info(const char* str_info) {
    Logger::Info("on info {}", str_info);
  }

  /*
  @debug日志上报
  @param str_debug 日志信息字符串
  */
  virtual void on_efh_log_debug(const char* str_debug) {
    Logger::Debug("on debug {}", str_debug);
  }

  /*
  @error日志上报
  @param str_error 日志信息字符串
  */
  virtual void on_efh_log_error(const char* str_error) {
    Logger::Error("on error {}", str_error);
  }
};

int ShengliStream::open() {
  Configer configer;
  efh_cmd_param param;
  configer.read_config(shengli_config_->config_path.c_str());
  configer.init_param(param);
  if (param.m_num_multi_session == 0) {
    Logger::Error(
        "The configuration of the 'multi_session' must be configured,it cannot "
        "be zero.");
    return -1;
  }

  if (param.m_num_category > 4) {
    Logger::Error(
        "The value of 'opt_category' in the configuration can be configured up "
        "to four, please reconfigure.");
    return -1;
  }

  if (param.m_b_config_fut_symbol)  // 订阅合约模式：期货fut
  {
    configer.read_symbol(shengli_config_->symbol_fut_file.c_str(),
                         param.m_symbols_fut, param.m_num_symbol_fut,
                         EFH_CMD_MAX_SYMBOL_FUT);
  }
  if (param.m_b_config_opt_symbol)  // 订阅合约模式，期权opt
  {
    configer.read_symbol(shengli_config_->symbol_opt_file.c_str(),
                         param.m_symbols_opt, param.m_num_symbol_opt,
                         EFH_CMD_MAX_SYMBOL_OPT);
  }

  handler_ = new ShengliDevice(shengli_config_, this);
  cmd_ = i_efh_cmd::create_efh_cmd();
  if (!cmd_ || !cmd_->init_efh_cmd(param, handler_)) {
    Logger::Error("i_cmd_ine_local init error!");
    return -1;
  }
  efc_cmd_harf_info info;
  memset(&info, 0, sizeof(info));
  cmd_->get_hard_info(info);

  Logger::Info("version sw {} hw {}", info.m_sw_version, info.m_hw_version);
  Logger::Info("get temperature {}", info.m_temperature);

  if (!cmd_->start_efh_cmd()) {
    Logger::Error("i_cmd_ine_local start error!");
    return -1;
  }
  round_ = 0;
  return 0;
}