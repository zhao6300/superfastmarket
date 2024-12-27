#pragma once

#include <thread>

int32_t stringToInt32(const char* str, bool& success);

template <typename T>
class ThreadLocalSingleton {
 public:
  static T* getInstance() {
    if (instance == nullptr) {
      instance = new T();
    }
    return instance;
  }

  ~ThreadLocalSingleton() { delete instance; }

 private:
  static thread_local T* instance;

  ThreadLocalSingleton(const ThreadLocalSingleton&) = delete;
  ThreadLocalSingleton& operator=(const ThreadLocalSingleton&) = delete;
};

template <typename T>
thread_local T* ThreadLocalSingleton<T>::instance = nullptr;
int32_t hexstr_to_int32(const std::string& hex_str);
int32_t stringToInt32(std::string&& str, bool& success);
std::string stringToHex(const char* input, size_t length);
std::string stringToHex(const std::string& input);
int32_t ipv4_to_int32(const std::string& ip);
int64_t mac_to_int64(const std::string& mac);

using index_t = std::size_t;

template <class T>
constexpr T decrement(T x) noexcept {
  return x - 1;
}

template <class T>
constexpr T increment(T x) noexcept {
  return x + 1;
}

template <class T>
constexpr T or_equal(T x, index_t u) noexcept {
  return x | x >> u;
}

template <class T, class... Args>
constexpr T or_equal(T x, index_t u, Args... rest) noexcept {
  return or_equal(or_equal(x, u), rest...);
}

constexpr index_t align_to_power_of_2(index_t a) noexcept {
#if __SIZEOF_SIZE_T__ == 8
  return increment(or_equal(decrement(a), 1, 2, 4, 8, 16, 32));
#elif
  return increment(or_equal(decrement(a), 1, 2, 4, 8, 16));
#endif
}