#pragma once
#include <cstdint>

struct msg_t {
  uint64_t start_timestamp;
  uint64_t end_timestamp;
  int type;
  int32_t payload_size;
  char* payload;
  int32_t raw_data_size;
  char* raw_data;
};
