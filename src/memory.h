#ifndef MEMORY_H
#define MEMORY_H

#include <emmintrin.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <atomic>
#include <cstddef>
namespace sdk {

#if defined(__GNUC__) || defined(__clang__)
#define ATOMIC_LIKELY(expr) __builtin_expect(static_cast<bool>(expr), 1)
#define ATOMIC_UNLIKELY(expr) __builtin_expect(static_cast<bool>(expr), 0)
#define ATOMIC_NOINLINE __attribute__((noinline))
#else
#define ATOMIC_LIKELY(expr) (expr)
#define ATOMIC_UNLIKELY(expr) (expr)
#define ATOMIC_NOINLINE
#endif

auto constexpr A = std::memory_order_acquire;
auto constexpr R = std::memory_order_release;
auto constexpr X = std::memory_order_relaxed;
auto constexpr C = std::memory_order_seq_cst;
auto constexpr AR = std::memory_order_acq_rel;

static constexpr size_t cache_line_size =
#if defined(__x86_64__) || defined(__i386__)
    64;
#elif defined(__s390x__) || defined(__zarch__)
    256;
#elif defined(__PPC64__)
    128;
#elif defined(__aarch64__)
    128;  // from Linux, may vary among different microarchitetures?
#else
#error "cache_line_size not defined for this architecture"
#endif

#define decl_cache_align __attribute__((aligned(cache_line_size)))

#define ALLOCATOR_PAGE_SIZE 4096

inline constexpr size_t log2ceil(size_t x) {
  return x > 1 ? (64 - __builtin_clzll(x - 1)) : 0;
}

static constexpr size_t page_size = ALLOCATOR_PAGE_SIZE;
static constexpr size_t page_bits = log2ceil(page_size);
static constexpr size_t huge_page_size =
#if defined(__x86_64__) || defined(__i386__) || defined(__s390x__) || \
    defined(__zarch__)
    1 << 21;  // 2M
#elif defined(__aarch64__)
    1 << 21;  // 2M
#elif defined(__PPC__)
    1 << 24;  // 16M
#else
#error "Huge page size is not defined for this architecture"
#endif

const size_t default_align = page_size;

using index_t = std::size_t;

#define KiB (1 << 10)  // 1 Kibibyte = 2^10 bytes
#define MiB (1 << 20)  // 1 Mebibyte = 2^20 bytes
#define GiB (1 << 30)  // 1 Gibibyte = 2^30 bytes

template <typename T>
inline constexpr T align_up(T v, T align) {
  return (v + align - 1) & ~(align - 1);
}

template <typename T>
inline constexpr T* align_up(T* v, size_t align) {
  static_assert(sizeof(T) == 1, "align byte pointers only");
  return reinterpret_cast<T*>(align_up(reinterpret_cast<uintptr_t>(v), align));
}

template <typename T>
inline constexpr T align_down(T v, T align) {
  return v & ~(align - 1);
}

template <typename T>
inline constexpr T* align_down(T* v, size_t align) {
  static_assert(sizeof(T) == 1, "align byte pointers only");
  return reinterpret_cast<T*>(
      align_down(reinterpret_cast<uintptr_t>(v), align));
}

inline bool isPowerOfTwo(unsigned int num) {
  // num & (num - 1) == 0 checks if only one bit is set
  return (num & (num - 1)) == 0;
}

inline void spin_loop_pause() noexcept { _mm_pause(); }

constexpr size_t default_buffer_capacity = 4 * MiB;

struct Consumer {
  std::atomic<size_t> tail_ = {0};
  std::atomic<size_t> head_ = {0};
  std::atomic<size_t> ref_ = {0};
};

struct Producer {
  std::atomic<size_t> tail_ = {0};
  std::atomic<size_t> head_ = {0};
};

enum class BufferStatus {
  kWriting = 0x01,
  kReading = 0x10,
  kFinished = 0x11,
};

constexpr size_t kBufferStatusMask = 0x11;
#define BUFFER_SET_WRITTING(ptr) ((uintptr_t)ptr | BufferStatus::kWriting)
#define BUFFER_SET_READING(ptr) ((uintptr_t)ptr | BufferStatus::kReading)
#define BUFFER_SET_FINISHED(ptr) ((uintptr_t)ptr | BufferStatus::kFinished)
#define BUFFER_IS_WRITING(ptr) ((uintptr_t)ptr & BufferStatus::kWriting)
#define BUFFER_IS_READING(ptr) ((uintptr_t)ptr & BufferStatus::kReading)
#define BUFFER_IS_FINISHED(ptr) ((uintptr_t)ptr & BufferStatus::kFinished)

struct mm_era {
  size_t size;
  size_t align;
  char* mem;
};

class MemoryBuffer {
  char* memory_;
  unsigned cpu_id_ = -1U;

  size_t size_ = 0;
  std::atomic<size_t> free_ = {0};

  size_t capacity_;

  size_t align_ = 1;
  bool spsc_ = false;
  bool initialized = false;
  static std::atomic<unsigned> cpu_id_gen_;
  alignas(cache_line_size) std::atomic<index_t> head_ = {0};
  alignas(cache_line_size) std::atomic<index_t> tail_ = {0};

  Consumer consumer_;
  Producer producer_;

 public:
  char* mem() { return memory_; }
  size_t mask(size_t idx) { return idx & (size_ - 1); }
  void* to_ptr(size_t idx) {
    return reinterpret_cast<void*>(memory_ + mask(idx));
  }
  // default align size is page size
  bool initialize(size_t object_size = 1);
  bool is_initialized() const;
  MemoryBuffer(size_t size, size_t align = 1, bool spsc = false)
      : size_(size), free_(size), align_(align), spsc_(spsc) {}
  ~MemoryBuffer() {
    if (size_ > 0) ::munmap(memory_, size_);
  };
  bool is_in_memory(char* ptr);
  bool is_empty() { return head_.load(X) == tail_.load(X); };
  bool is_full() { return free_.load(X) == 0; };

  unsigned cpu_id() const { return cpu_id_; }
  size_t size() const { return size_; }
  size_t free() const { return free_.load(X); }

  void* allocate(size_t size);
  void deallocate(size_t size);
  void reset() {
    head_.store(0, X);
    tail_.store(0, X);
    free_.store(size_, X);
  }
  void* front() {
    if (!is_empty()) return to_ptr(tail_.load(X));
    return nullptr;
  }
};

}  // namespace sdk

#endif  // MEMORY_H