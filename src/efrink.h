/*
 * Author: zw
 * Date: 2025-01-05
 * Description:
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <arpa/inet.h>
#include <etherfabric/capabilities.h>
#include <etherfabric/ef_vi.h>
#include <etherfabric/memreg.h>
#include <etherfabric/pd.h>
#include <etherfabric/vi.h>

#ifdef __cplusplus
}
#endif

#include <cstdint>

#include "config.h"
#include "queue.h"
#include "types.h"

using ef_addr_t = ef_addr;

#define FLAG_RX_GOOD 1
#define FLAG_RX_BAD 0

#define PKT_BUF_SIZE 2048
#define PKT_BUFS_N (4096 * 4)

#ifndef ETH_ALEN
#define ETH_ALEN 6
#endif
#ifndef ETH_HLEN
#define ETH_HLEN 14
#endif

typedef unsigned char ci_uint8;
typedef signed char ci_int8;

typedef unsigned short ci_uint16;
typedef short ci_int16;

typedef unsigned int ci_uint32;
typedef int ci_int32;

typedef struct ci_ether_hdr_s {
  ci_uint8 ether_dhost[ETH_ALEN];
  ci_uint8 ether_shost[ETH_ALEN];
  ci_uint16 ether_type;
} ci_ether_hdr;

typedef ci_uint32 ci_ip_addr_t;

typedef struct ci_ip4_hdr_s {
  ci_uint8 ip_ihl_version;
  ci_uint8 ip_tos;
  ci_uint16 ip_tot_len_be16;
  ci_uint16 ip_id_be16;
  ci_uint16 ip_frag_off_be16;
  ci_uint8 ip_ttl;
  ci_uint8 ip_protocol;
  ci_uint16 ip_check_be16;
  ci_uint32 ip_saddr_be32;
  ci_uint32 ip_daddr_be32;
  /* ...options... */
} ci_ip4_hdr;

typedef struct ci_udp_hdr_s {
  ci_uint16 udp_source_be16;
  ci_uint16 udp_dest_be16;
  ci_uint16 udp_len_be16;
  ci_uint16 udp_check_be16;
} ci_udp_hdr;

struct pkt_buf {
  int flags;   /* packet status */
  unsigned id; /* packet buffer id */
  int rx_offset;
  ci_ether_hdr* eth;
  ci_ip4_hdr* ip4;
  ci_udp_hdr* udp;
  ef_addr_t ef_addr;
};

#define RX_DMA_OFF ROUND_UP(sizeof(struct pkt_buf), EF_VI_DMA_ALIGN)

#define QUEUE_SIZE PKT_BUFS_N

class EfDevice {
 public:
  using queue_t = AtomicQueue<struct msg_t*, QUEUE_SIZE, nullptr>;
  explicit EfDevice(Config* config);
  ~EfDevice() {}

  void init();
  void handle_rx(unsigned pkt_buf_i, int len, int is_good, int discard_type);
  void refill_rx();
  int vi_receive_fill_level() {
    ef_vi_rxq_state& qs = vi_.ep_state->rxq;
    return qs.added - qs.removed;
  }
  int poll_evq();
  void finish_rx(msg_t** msgs, int32_t n = 1) {
    if (msgs == nullptr) return;
    for (int32_t i = 0; i < n; i++) {
      refill_queue_.push(msgs[i]);
    }
  }

  msg_t* read() { return finish_queue_.pop(); }

  void put_msg(msg_t* msg) { refill_queue_.push(msg); }

  void close();
  size_t finish_queue_size() { return finish_queue_.size(); }

 private:
  ef_driver_handle dh_;
  ef_pd pd_;
  ef_vi vi_;
  ef_memreg memreg_;
  int rx_prefix_len_;
  int pktlen_offset_;
  int refill_level_;
  int refill_min_;
  int max_fill_;
  int shm_id_;
  void* pkt_bufs_;

  Config* config_;
  queue_t refill_queue_;
  queue_t finish_queue_;
  msg_t msg_buffer_[QUEUE_SIZE];
  ef_event evs_[QUEUE_SIZE];
};
