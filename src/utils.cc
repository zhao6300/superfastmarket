#ifdef __cplusplus
extern "C" {
#endif
#include <arpa/inet.h>
#include <net/if.h>
#include <netinet/ether.h>
#ifdef __cplusplus
}
#endif
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "utils.h"

int32_t stringToInt32(const std::string& str, bool& success) {
  return stringToInt32(str.c_str(), success);
}

int32_t stringToInt32(std::string&& str, bool& success) {
  return stringToInt32(str.c_str(), success);
}

int32_t stringToInt32(const char* str, bool& success) {
  char* endptr = nullptr;
  errno = 0;

  long value = strtol(str, &endptr, 10);

  if (errno == ERANGE || value > INT32_MAX || value < INT32_MIN) {
    success = false;
    return 0;
  }
  if (*endptr != '\0') {
    success = false;
    return 0;
  }

  success = true;
  return static_cast<int32_t>(value);
}

int32_t ipv4_to_int32(const std::string& ip) {
  struct in_addr addr;
  if (inet_pton(AF_INET, ip.c_str(), &addr) != 1) {
    return -1;
  }
  return ntohl(addr.s_addr);
}

int64_t mac_to_int64(const std::string& mac) {
  struct ether_addr* addr = ether_aton(mac.c_str());
  if (addr == nullptr) {
    return -1;
  }

  int64_t mac_int = 0;
  for (int i = 0; i < 6; ++i) {
    mac_int |=
        (static_cast<int64_t>(addr->ether_addr_octet[i]) << (40 - 8 * i));
  }

  return mac_int;
}

int32_t hexstr_to_int32(const std::string& hex_str) {
  return std::stoi(std::string(hex_str), nullptr, 16);
}

std::string stringToHex(const char* input, size_t length) {
  std::stringstream ss;
  for (size_t i = 0; i < length; ++i) {
    ss << std::hex << std::setw(2) << std::setfill('0')
       << (int)(unsigned char)input[i];
  }
  std::string hexStr = ss.str();
  if (hexStr.length() < 32) {
    hexStr.insert(hexStr.end(), 32 - hexStr.length(), '0');
  }
  if (hexStr.length() > 32) {
    hexStr = hexStr.substr(0, 32);
  }
  return hexStr;
}

std::string stringToHex(const std::string& input) {
  return stringToHex(input.c_str(), input.length());
}
