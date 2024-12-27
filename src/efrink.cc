#include "efrink.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <fcntl.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>

#include <cstring>
#include <iomanip>
#include <memory>
#include <sstream>

#include "log.h"

#ifndef __x86_64__
#error Current code for x86_64 only
#endif

#ifndef MAP_HUGETLB
/* Not always defined in glibc headers.  If the running kernel does not
 * understand this flag it will ignore it and you may not get huge pages.
 * (In that case ef_memreg_alloc() may fail when using packed-stream mode).
 */
#define MAP_HUGETLB 0x40000
#endif

#ifdef __PPC__
#define huge_page_size (16ll * 1024 * 1024)
#elif defined(__x86_64__) || defined(__i386__)
#define huge_page_size (2ll * 1024 * 1024)
#elif defined(__aarch64__)
#define huge_page_size (2ll * 1024 * 1024)
#else
#error "Please define huge_page_size"
#endif

#define TRY(x)                                                              \
  do {                                                                      \
    int __rc = (x);                                                         \
    if (__rc < 0) {                                                         \
      Logger::Error("TRY({}) failed", #x);                                  \
      Logger::Error("at {}:{}", __FILE__, __LINE__);                        \
      Logger::Error("rc={} errno={} ({})", __rc, errno, strerror(errno));   \
      std::string error_message =                                           \
          "TRY(" #x ") failed at " + std::string(__FILE__) + ":" +          \
          std::to_string(__LINE__) + " rc=" + std::to_string(__rc) +        \
          " errno=" + std::to_string(errno) + " (" + strerror(errno) + ")"; \
      throw std::runtime_error(error_message);                              \
    }                                                                       \
  } while (0)

#define TEST(x)                                                 \
  do {                                                          \
    if (!(x)) {                                                 \
      Logger::Error("TEST({}) failed", #x);                     \
      Logger::Error("at {}:{}", __FILE__, __LINE__);            \
      std::string error_message = "TEST(" #x ") failed at " +   \
                                  std::string(__FILE__) + ":" + \
                                  std::to_string(__LINE__);     \
      Logger::Error(error_message);                             \
      throw std::runtime_error(error_message);                  \
    }                                                           \
  } while (0)

#define ROUND_UP(p, align) (((p) + (align) - 1u) & ~((align) - 1u))
#define IS_POW2(n) (((n) & (n - 1)) == 0)

#define PKT_BUF_FROM_ID(pkt_bufs, pkt_buf_i, buffer_size) \
  ((struct pkt_buf*)(((char*)(pkt_bufs)) +                \
                     ((size_t)(pkt_buf_i) * (buffer_size))))

static size_t sockaddr_size_by_family(int family) {
  switch (family) {
    case AF_INET:
      return sizeof(struct sockaddr_in);
    case AF_INET6:
      return sizeof(struct sockaddr_in6);
    case AF_UNIX:
      return sizeof(struct sockaddr_un);
  }
  return 0;
}

static size_t sockaddr_size(const struct sockaddr_storage* sa) {
  return sockaddr_size_by_family(sa->ss_family);
}

static int /*bool*/ all_digits(const char* str) {
  if (!*str) return 0;
  for (; *str; ++str)
    if (!isdigit(*str & 0xff)) return 0;
  return 1;
}

static int decode_hostport(char* str, size_t str_sz, const char* host,
                           const char** host_found, const char** port_found) {
  const char* port = NULL;
  const char* firstcolon = strchr(host, ':');
  const char* lastcolon = strrchr(host, ':');
  const char* percent = strchr(host, '%');
  const char* closesquare = strchr(host, ']');

  /* strings we want to parse:
   * 1234 (port-only)
   * 1.2.3.4
   * 1.2.3.4:1234
   * ffff::ffff
   * ffff::ffff%eth0
   * ffff::ffff%eth0:1234
   * [ffff::ffff]:1234
   * dellr630a
   * dellr630a:1234
   */

  if (all_digits(host)) {
    *host_found = NULL;
    *port_found = host;
    return 0;
  }

  /* Handle a specified port */
  if (lastcolon &&
      (firstcolon == lastcolon || (percent && lastcolon > percent) ||
       (closesquare && closesquare < lastcolon))) {
    int hostlen = lastcolon - host;
    if (hostlen >= str_sz) return -ENAMETOOLONG;
    strncpy(str, host, hostlen);
    str[hostlen] = '\0';
    host = str;
    port = lastcolon + 1;
  }

  /* Strip square brackets */
  if (host && host[0] == '[' && host[strlen(host) - 1] == ']') {
    if (host != str) {
      if (strlen(host) >= str_sz) return -ENAMETOOLONG;
      strcpy(str, host);
    }
    str[strlen(str) - 1] = '\0';
    host = str + 1;
  }

  *port_found = port;
  *host_found = host;
  return 0;
}

static int ci_hostport_to_sockaddr(int hint_af, const char* hp,
                                   struct sockaddr_storage* addr_out) {
  struct addrinfo hints;
  struct addrinfo* ai;
  char temp_str[256];
  const char* host;
  const char* port;
  int rc;
  size_t size;

  rc = decode_hostport(temp_str, sizeof(temp_str), hp, &host, &port);
  if (rc != 0) return rc;

  hints.ai_flags = AI_PASSIVE;
  hints.ai_family = hint_af;
  hints.ai_socktype = 0;
  hints.ai_protocol = IPPROTO_TCP; /* Solaris compatability */
  hints.ai_addrlen = 0;
  hints.ai_addr = NULL;
  hints.ai_canonname = NULL;
  hints.ai_next = NULL;
  if (getaddrinfo(host, port, &hints, &ai)) return -EINVAL;

  size = sockaddr_size((struct sockaddr_storage*)ai->ai_addr);
  if (!size)
    rc = -EPFNOSUPPORT;
  else
    memcpy(addr_out, ai->ai_addr, size);

  freeaddrinfo(ai);
  return rc;
}

static int consume_parameter(char** arg) {
  int val;
  char* param = strtok(*arg, ",");
  param = strchr(param, '=');
  ++param;
  if (!strlen(param)) {
    /* Nothing after the comma, so return an error.  The return value itself is
     * insignificant. */
    *arg = NULL;
    return 0;
  }
  val = atoi(param);

  *arg = strtok(NULL, "");

  return val;
}

int filter_parse(ef_filter_spec* fs, const char* s_in, struct in_addr* sa_mcast,
                 enum ef_filter_flags flags) {
  union {
    struct sockaddr_storage ss;
    struct sockaddr_in s4;
    struct sockaddr_in6 s6;
  } laddr, raddr;
  const char* type;
  const char* hostport;
  char* vlan;
  char* remainder;
  char* s;
  int rc = -EINVAL;
  int protocol;
  int i;

  ef_filter_spec_init(fs, flags);

  s = strdup(s_in);

  if ((type = strtok(s, ":")) == NULL) goto out;

  if (!strcmp("udp", type) || !strcmp("tcp", type)) {
    protocol = strcasecmp(type, "tcp") ? IPPROTO_UDP : IPPROTO_TCP;

    remainder = strtok(NULL, "");
    if (remainder == NULL) goto out;

    if (!strncmp("mcastloop-rx,", remainder, strlen("mcastloop-rx,"))) {
      ef_filter_spec_init(fs, EF_FILTER_FLAG_MCAST_LOOP_RECEIVE);
      strtok(remainder, ",");
      remainder = strtok(NULL, "");
      if (remainder == NULL) goto out;
    }
    if (!strncmp("vid=", remainder, strlen("vid="))) {
      int vlan_id = consume_parameter(&remainder);
      if (remainder == NULL) goto out;
      TRY(ef_filter_spec_set_vlan(fs, vlan_id));
    }

    if (strchr(remainder, ',')) {
      hostport = strtok(remainder, ",");
      remainder = strtok(NULL, "");
      if (remainder == NULL) goto out;
      TRY(ci_hostport_to_sockaddr(AF_UNSPEC, hostport, &laddr.ss));
      TRY(ci_hostport_to_sockaddr(laddr.ss.ss_family, remainder, &raddr.ss));
      if (laddr.ss.ss_family == AF_INET && raddr.ss.ss_family == AF_INET) {
        TRY(ef_filter_spec_set_ip4_full(
            fs, protocol, laddr.s4.sin_addr.s_addr, laddr.s4.sin_port,
            raddr.s4.sin_addr.s_addr, raddr.s4.sin_port));
      } else if (laddr.ss.ss_family == AF_INET6 &&
                 raddr.ss.ss_family == AF_INET6) {
        TRY(ef_filter_spec_set_ip6_full(fs, protocol, &laddr.s6.sin6_addr,
                                        laddr.s6.sin6_port, &raddr.s6.sin6_addr,
                                        raddr.s6.sin6_port));
      } else {
        fprintf(stderr, "ERROR: invalid families in local/remote hosts\n");
        goto out;
      }
      rc = 0;
    } else {
      TRY(ci_hostport_to_sockaddr(AF_UNSPEC, strtok(remainder, ","),
                                  &laddr.ss));
      if (laddr.ss.ss_family == AF_INET) {
        TRY(ef_filter_spec_set_ip4_local(fs, protocol, laddr.s4.sin_addr.s_addr,
                                         laddr.s4.sin_port));
        /*In multicast receive case local address will be the multicast address
         */
        if (sa_mcast) *sa_mcast = laddr.s4.sin_addr;
      } else if (laddr.ss.ss_family == AF_INET6) {
        TRY(ef_filter_spec_set_ip6_local(fs, protocol, &laddr.s6.sin6_addr,
                                         laddr.s6.sin6_port));
      } else {
        fprintf(stderr, "ERROR: invalid family in local host\n");
        goto out;
      }
      rc = 0;
    }
  }

  else if (!strcmp("eth", type)) {
    uint8_t mac[6];
    int vlan_id = EF_FILTER_VLAN_ID_ANY;

    remainder = strtok(NULL, "");
    if (remainder == NULL) goto out;

    if (!strncmp("vid=", remainder, strlen("vid="))) {
      vlan_id = consume_parameter(&remainder);
      if (remainder == NULL) goto out;
    }

    if (!strncmp("ethertype=", remainder, strlen("ethertype="))) {
      uint16_t ethertype = htons(consume_parameter(&remainder));
      if (remainder == NULL) goto out;
      TRY(ef_filter_spec_set_eth_type(fs, ethertype));
    } else if (!strncmp("ipproto=", remainder, strlen("ipproto="))) {
      uint8_t ipproto = consume_parameter(&remainder);
      if (remainder == NULL) goto out;
      TRY(ef_filter_spec_set_ip_proto(fs, ipproto));
    }

    for (i = 0; i < 6; ++i) {
      mac[i] = strtol(remainder, &remainder, 16);
      if (i != 5) {
        if (*remainder != ':') goto out;
        ++remainder;
        if (!strlen(remainder)) goto out;
      }
    }
    if (strlen(remainder)) goto out;
    TRY(ef_filter_spec_set_eth_local(fs, vlan_id, mac));
    rc = 0;
  }

  else if (!strcmp("ethertype", type)) {
    uint16_t ethertype;

    remainder = strtok(NULL, "");
    if (remainder == NULL) goto out;

    if (!strncmp("vid=", remainder, strlen("vid="))) {
      int vlan_id = consume_parameter(&remainder);
      if (remainder == NULL) goto out;
      TRY(ef_filter_spec_set_vlan(fs, vlan_id));
    }

    ethertype = htons(strtol(remainder, &remainder, 10));
    if (strlen(remainder)) goto out;

    TRY(ef_filter_spec_set_eth_type(fs, ethertype));
    rc = 0;
  }

  else if (!strcmp("ipproto", type)) {
    uint8_t ipproto;

    remainder = strtok(NULL, "");
    if (remainder == NULL) goto out;

    if (!strncmp("vid=", remainder, strlen("vid="))) {
      int vlan_id = consume_parameter(&remainder);
      if (remainder == NULL) goto out;
      TRY(ef_filter_spec_set_vlan(fs, vlan_id));
    }

    ipproto = strtol(remainder, &remainder, 10);
    if (strlen(remainder)) goto out;

    TRY(ef_filter_spec_set_ip_proto(fs, ipproto));
    rc = 0;
  }

  else if (!strcmp("multicast-all", type)) {
    if (strlen(type) != strlen(s_in)) goto out;
    TRY(ef_filter_spec_set_multicast_all(fs));
    rc = 0;
  }

  else if (!strcmp("unicast-all", type)) {
    if (strlen(type) != strlen(s_in)) goto out;
    TRY(ef_filter_spec_set_unicast_all(fs));
    rc = 0;
  }

  else if (!strcmp("multicast-mis", type)) {
    TRY(ef_filter_spec_set_multicast_mismatch(fs));
    if (strlen(type) != strlen(s_in)) {
      remainder = strtok(NULL, "");
      if (remainder == NULL || strncmp("vid=", remainder, strlen("vid=")))
        goto out;
      vlan = strchr(remainder, '=');
      ++vlan;
      if (!strlen(vlan)) goto out;
      TRY(ef_filter_spec_set_vlan(fs, atoi(vlan)));
    }
    rc = 0;
  }

  else if (!strcmp("unicast-mis", type)) {
    TRY(ef_filter_spec_set_unicast_mismatch(fs));
    if (strlen(type) != strlen(s_in)) {
      remainder = strtok(NULL, "");
      if (remainder == NULL || strncmp("vid=", remainder, strlen("vid=")))
        goto out;
      vlan = strchr(remainder, '=');
      ++vlan;
      if (!strlen(vlan)) goto out;
      TRY(ef_filter_spec_set_vlan(fs, atoi(vlan)));
    }
    rc = 0;
  }

  else if (!strcmp("sniff", type)) {
    if (strlen(type) == strlen(s_in)) {
      TRY(ef_filter_spec_set_port_sniff(fs, 1));
    } else {
      remainder = strtok(NULL, "");
      if (remainder == NULL) goto out;
      if (!strcmp("promisc", remainder))
        TRY(ef_filter_spec_set_port_sniff(fs, 1));
      else if (!strcmp("no-promisc", remainder))
        TRY(ef_filter_spec_set_port_sniff(fs, 0));
      else
        goto out;
    }
    rc = 0;
  }

  else if (!strcmp("tx-sniff", type)) {
    TRY(ef_filter_spec_set_tx_port_sniff(fs));
    rc = 0;
  }

  else if (!strcmp("block-kernel", type)) {
    TRY(ef_filter_spec_set_block_kernel(fs));
    rc = 0;
  }

  else if (!strcmp("block-kernel-unicast", type)) {
    TRY(ef_filter_spec_set_block_kernel_unicast(fs));
    rc = 0;
  }

  else if (!strcmp("block-kernel-multicast", type)) {
    TRY(ef_filter_spec_set_block_kernel_multicast(fs));
    rc = 0;
  }

out:
  free(s);
  return rc;
}

static std::vector<std::string> parseString(const std::string& input) {
  std::vector<std::string> tokens;
  std::istringstream stream(input);
  std::string token;

  while (stream >> token) {
    tokens.push_back(token);  // Add each token to the vector
  }

  return tokens;
}

static std::string hexdump(const void* pv, int len) {
  const unsigned char* p = static_cast<const unsigned char*>(pv);
  std::ostringstream oss;

  for (int i = 0; i < len; ++i) {
    const char* eos = " ";
    oss << std::setw(2) << std::setfill('0') << std::hex << (unsigned)p[i]
        << eos;
  }
  oss << "\n";
  return oss.str();
}

static const std::string& discard_type_to_str(int discard_type) {
  static const std::unordered_map<int, std::string> discard_map = {
      {EF_EVENT_RX_DISCARD_CSUM_BAD, "BAD_CHECKSUM"},
      {EF_EVENT_RX_DISCARD_MCAST_MISMATCH, "MCAST_MISMATCH"},
      {EF_EVENT_RX_DISCARD_CRC_BAD, "BAD_CRC"},
      {EF_EVENT_RX_DISCARD_TRUNC, "TRUNC"},
      {EF_EVENT_RX_DISCARD_RIGHTS, "RIGHTS"},
      {EF_EVENT_RX_DISCARD_EV_ERROR, "EV_ERROR"},
      {EF_EVENT_RX_DISCARD_OTHER, "OTHER"}};

  static const std::string unknown = "UNKNOWN";

  auto it = discard_map.find(discard_type);
  return (it != discard_map.end()) ? it->second : unknown;
}

EfDevice::EfDevice(Config* config)
    : config_(config), max_fill_(4096), dh_(-1) {}

void EfDevice::init() {
  unsigned vi_flags;
  auto& device = config_->ef_devices[0];

  TRY(ef_driver_open(&dh_));
  TRY(ef_pd_alloc_by_name(&pd_, dh_, device.interface.c_str(), EF_PD_DEFAULT));
  vi_flags = EF_VI_FLAGS_DEFAULT;
  if (device.timestamp) {
    vi_flags |= EF_VI_RX_TIMESTAMPS;
  }
  TRY(ef_vi_alloc_from_pd(&vi_, dh_, &pd_, dh_, -1, max_fill_, 0, NULL, -1,
                          static_cast<enum ef_vi_flags>(vi_flags)));
  rx_prefix_len_ = ef_vi_receive_prefix_len(&vi_);
  max_fill_ = ef_vi_receive_capacity(&vi_) - 16;

  Logger::Info("rxq_size={}", ef_vi_receive_capacity(&vi_));
  Logger::Info("max_fill={}", max_fill_);
  Logger::Info("evq_size={}", ef_eventq_capacity(&vi_));
  Logger::Info("rx_prefix_len={}", rx_prefix_len_);

  size_t alloc_size = device.buffer_size * device.buffer_count;
  alloc_size = ROUND_UP(alloc_size, huge_page_size);

  int flags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB;
  int protect_flags = PROT_READ | PROT_WRITE;

  pkt_bufs_ = mmap(NULL, alloc_size, protect_flags, flags, -1, 0);
  TEST(pkt_bufs_);
  unsigned i;
  for (i = 0; i < device.buffer_count; ++i) {
    struct pkt_buf* pkt_buf = PKT_BUF_FROM_ID(pkt_bufs_, i, device.buffer_size);
    pkt_buf->rx_offset = RX_DMA_OFF + rx_prefix_len_;
    pkt_buf->flags = FLAG_RX_BAD;
    pkt_buf->id = i;
    msg_buffer_[i].raw_data = reinterpret_cast<char*>(pkt_buf);
    msg_buffer_[i].raw_data_size = device.buffer_size;
    msg_buffer_[i].payload_size = 0;

    pkt_buf->eth = reinterpret_cast<ci_ether_hdr*>(msg_buffer_[i].raw_data +
                                                   pkt_buf->rx_offset);
    pkt_buf->ip4 =
        reinterpret_cast<ci_ip4_hdr*>((char*)pkt_buf->eth + ETH_HLEN);
    pkt_buf->udp = reinterpret_cast<ci_udp_hdr*>(pkt_buf->ip4 + 1);
    msg_buffer_[i].payload = reinterpret_cast<char*>(pkt_buf->udp + 1);

    refill_queue_.push(&msg_buffer_[i]);
  }

  TRY(ef_memreg_alloc(&memreg_, dh_, &pd_, dh_, pkt_bufs_, alloc_size));
  for (i = 0; i < device.buffer_count; ++i) {
    struct pkt_buf* pkt_buf = PKT_BUF_FROM_ID(pkt_bufs_, i, device.buffer_size);
    pkt_buf->ef_addr = ef_memreg_dma_addr(&memreg_, i * device.buffer_size);
  }

  refill_level_ = max_fill_ - device.refill_batch_size;
  refill_min_ = max_fill_ / 2;

  auto filter_list = parseString(device.filter_spec);
  for (auto& filter : filter_list) {
    ef_filter_spec filter_spec;
    if (filter_parse(&filter_spec, filter.c_str(), NULL, EF_FILTER_FLAG_NONE) !=
        0) {
      Logger::Error("ERROR: Bad filter spec '" + filter + "'");
      exit(1);
    }
    TRY(ef_vi_filter_add(&vi_, dh_, &filter_spec, NULL));
  }
}

constexpr static int32_t hdr_len =
    ETH_HLEN + sizeof(ci_ip4_hdr) + sizeof(ci_udp_hdr);

void EfDevice::handle_rx(unsigned pkt_buf_i, int len, int is_good,
                         int discard_type) {
  if (is_good) {
    msg_t& msg = msg_buffer_[pkt_buf_i];
    msg.payload_size = len - hdr_len;
    pkt_buf* pkt = reinterpret_cast<pkt_buf*>(msg.raw_data);
    pkt->flags = is_good ? FLAG_RX_GOOD : FLAG_RX_BAD;
    finish_queue_.push(&msg);
  } else {
    Logger::Error(
        "Discarded packet: type={} len={}, type_str = {}, pay_load_len = {}",
        discard_type, len, discard_type_to_str(discard_type), len - hdr_len);
  }
}

int EfDevice::poll_evq() {
  int i;
  auto& device = config_->ef_devices[0];
  int n_ev = ef_eventq_poll(&vi_, evs_, device.poll_batch_size);
  int n_ev_good = 0;
  for (i = 0; i < n_ev; ++i) {
    switch (EF_EVENT_TYPE(evs_[i])) {
      case EF_EVENT_TYPE_RX:
        /* This code does not handle scattered jumbos. */
        TEST(EF_EVENT_RX_SOP(evs_[i]) && !EF_EVENT_RX_CONT(evs_[i]));
        n_ev_good++;
        handle_rx(EF_EVENT_RX_RQ_ID(evs_[i]),
                  EF_EVENT_RX_BYTES(evs_[i]) - rx_prefix_len_, 1, 0);

        break;
      case EF_EVENT_TYPE_RX_DISCARD:
        handle_rx(EF_EVENT_RX_DISCARD_RQ_ID(evs_[i]),
                  EF_EVENT_RX_DISCARD_BYTES(evs_[i]) - rx_prefix_len_, 0,
                  EF_EVENT_RX_DISCARD_TYPE(evs_[i]));
        break;
      default:
        Logger::Error("Unexpected event type={}", (int)EF_EVENT_TYPE(evs_[i]));
        break;
    }
  }
  return n_ev_good;
}

void EfDevice::refill_rx() {
  auto current_level = vi_receive_fill_level();
  msg_t* msg = nullptr;
  if (current_level >= refill_level_) return;
  do {
    for (int i = 0; i < config_->ef_devices[0].refill_batch_size; ++i) {
      msg = refill_queue_.pop();
      if (!msg) {
        Logger::Error("refill_queue_ is empty");
        break;
      }
      pkt_buf* pkt = reinterpret_cast<pkt_buf*>(msg->raw_data);
      ef_vi_receive_init(&vi_, pkt->ef_addr + RX_DMA_OFF, pkt->id);
      current_level++;
    }
  } while (current_level < refill_min_);
  ef_vi_receive_push(&vi_);
  // Logger::Debug("current_level={}", current_level);
}

void EfDevice::close() {
  if (dh_ >= 0) {
    ef_driver_close(dh_);
    Logger::Info("EF device driver closed (dh: {})", dh_);
    dh_ = -1;
  }

  auto& device = config_->ef_devices[0];

  if (pkt_bufs_) {
    munmap(pkt_bufs_, device.buffer_size * device.buffer_count);
    Logger::Info(
        "EF device memory unmapped (buffer_size: {}, buffer_count: {})",
        device.buffer_size, device.buffer_count);
  }
}
