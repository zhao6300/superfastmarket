#include "memory.h"

#ifdef __cplusplus
extern "C" {
#endif

#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <unistd.h>

#ifdef __cplusplus
}
#endif

#include <atomic>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
namespace sdk {
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define ALIGN_SIZE(size, object_size) ((size) / (object_size) * (object_size))
#if defined(__cplusplus)
#define typeof(value) decltype(value)
#elif defined(__GNUC__) || defined(__clang__)
#define typeof(value) __typeof__(value)
#else
#define typeof(value) uintptr_t
#endif

#define SET_BIT(value, bit_index) ((value) |= ((typeof(value))1 << (bit_index)))
#define CLEAR_BIT(value, bit_index) \
  ((value) &= ~((typeof(value))1 << (bit_index)))
#define TOGGLE_BIT(value, bit_index) \
  ((value) ^= ((typeof(value))1 << (bit_index)))

#define ATOMIC_SET_BIT(value, bit_index, memory_order) \
  atomic_fetch_or(&(value), ((typeof(value))1 << (bit_index)), (memory_order))
#define ATOMIC_CLEAR_BIT(value, bit_index, memory_order) \
  atomic_fetch_and(&(value), ~((typeof(value))1 << (bit_index)), (memory_order))
#define ATOMIC_TOGGLE_BIT(value, bit_index, memory_order) \
  atomic_fetch_xor(&(value), ((typeof(value))1 << (bit_index)), (memory_order))

static thread_local uintptr_t local_expected_cpu_id =
    std::numeric_limits<uintptr_t>::max();
static constexpr unsigned cpu_id_shift = 36;
constexpr size_t mem_base_alloc = size_t(1) << 44;
static constexpr uintptr_t cpu_id_and_mem_base_mask =
    ~((uintptr_t(1) << cpu_id_shift) - 1);

static char* mem_base() {
  static char* known;
  static std::once_flag flag;
  std::call_once(flag, [] {
    void* r = ::mmap(NULL, 2 * mem_base_alloc, PROT_NONE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (r == MAP_FAILED) {
      abort();
    }
    ::madvise(r, 2 * mem_base_alloc, MADV_DONTDUMP);
    char* cr = reinterpret_cast<char*>(r);
    known = align_up(cr, mem_base_alloc);
    ::munmap(cr, known - cr);
    ::munmap(known + mem_base_alloc,
             cr + 2 * mem_base_alloc - (known + mem_base_alloc));
  });
  return known;
}

static mm_era mmap_mem(size_t size, size_t align, unsigned cpu_id) {
  auto base = mem_base() + (size_t(cpu_id) << cpu_id_shift);
  size = isPowerOfTwo(align) ? align_up(size, align) : size;
  int protect_flags = PROT_READ | PROT_WRITE;
  int flags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED;
  auto r = ::mmap(base, size, protect_flags, flags, -1, 0);
  if (r == MAP_FAILED) {
    abort();
  }

  if (size > huge_page_size) ::madvise(base, size, MADV_HUGEPAGE);

  return mm_era{size, align, (char*)r};
}

bool is_in_memory(void* ptr) {
  auto begin = mem_base();
  auto end = begin + mem_base_alloc;
  return ptr >= begin && ptr < end;
}

constexpr bool is_page_aligned(size_t size) {
  return (size & (page_size - 1)) == 0;
}

std::atomic<unsigned> MemoryBuffer::cpu_id_gen_;

bool MemoryBuffer::is_initialized() const { return initialized; }

bool MemoryBuffer::initialize(size_t object_size) {
  if (is_initialized()) {
    return true;
  }

  cpu_id_ = cpu_id_gen_.fetch_add(1, X);

  mm_era era = mmap_mem(size_, align_, cpu_id_);
  memory_ = era.mem;

  size_ = ALIGN_SIZE(era.size, object_size);
  free_ = size_;
  initialized = true;
  return true;
}

bool MemoryBuffer::is_in_memory(char* ptr) {
  auto end = memory_ + size_;
  return ptr >= memory_ && ptr < end;
}

void* MemoryBuffer::allocate(size_t size) {
  if (size == 0 || size > free_) return nullptr;
  auto head = head_.load(X);
  char* ptr = nullptr;
  if (spsc_) {
    head_.store(head + size, X);
    ptr = memory_ + mask(head);
  } else {
    do {
      if (ATOMIC_LIKELY(head_.compare_exchange_weak(head, head + size, X, X))) {
        ptr = memory_ + mask(head);
        break;
      }
      if (size > free_.load(X)) return nullptr;
    } while (true);
  }
  free_.fetch_sub(size, X);
  return reinterpret_cast<void*>(ptr);
}

void MemoryBuffer::deallocate(size_t size) {
  if (size == 0) return;
  auto tail = tail_.load(X);
  if (spsc_) {
    size_t alloc = size_ - free_.load(X);
    size = MIN(size, alloc);
    tail_.store(tail + size, X);
  } else {
    do {
      size_t alloc = size_ - free_.load(X);
      size = MIN(size, alloc);
    } while (
        ATOMIC_UNLIKELY(!tail_.compare_exchange_weak(tail, tail + size, X, X)));
  }

  free_.fetch_add(size, X);
}

}  // namespace sdk