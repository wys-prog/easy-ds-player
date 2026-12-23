// Debug-only heap and ITCM checker.
// Link with: -Wl,--wrap=malloc,--wrap=free,--wrap=calloc,--wrap=realloc
// Build without LTO.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __NDS__
#include <nds.h>
#include <sys/reent.h>
extern "C" char __itcm_end[];
#endif

extern "C" {
void* __real_malloc(size_t);
void  __real_free(void*);
void* __real_realloc(void*, size_t);
}

namespace {
  constexpr uint32_t MAGIC = 0xC0FFEE42;
  constexpr uint32_t GUARD = 0xDEADBEA7;
  constexpr size_t TAIL = 16;
  constexpr uint8_t TAIL_BYTE = 0xA5;

  struct alignas(2 * sizeof(void*)) Block {
    uint32_t magic;
    uint32_t size;
    void* caller;
    Block* prev;
    Block* next;
    uint32_t guard;
  };

  Block* head = nullptr;
  void* lastCaller = nullptr;
  bool reporting = false;

  // printf() overwrites reent->deviceData. newlib functions such as opendir()
  // set that field, call malloc() and read it back, so it must be preserved.
  struct KeepReent {
#ifdef __NDS__
    void* saved = _REENT->deviceData;
    ~KeepReent() { _REENT->deviceData = saved; }
#else
    ~KeepReent() {}
#endif
  };

  // Define HEAPCHECK_LOG to print every allocation (very slow)
  void trace(const char* what, size_t size, const void* ptr) {
    printf("%s %u %p\n", what, static_cast<unsigned>(size), ptr);
  }

  uint8_t* userData(Block* b) { return reinterpret_cast<uint8_t*>(b + 1); }

  [[noreturn]] void stop() {
#ifdef __NDS__
    while (true) swiWaitForVBlank();
#else
    abort();
#endif
  }

  [[noreturn]] void fail(const char* what, const void* ptr, unsigned size, void* owner, void* now) {
    reporting = true;
    printf("\n%s\n ptr   %p\n size  %u\n alloc %p\n now   %p\n prev  %p\n",
           what, ptr, size, owner, now, lastCaller);
    fflush(stdout);
    stop();
  }

#ifdef __NDS__
  // ITCM is also mapped at address 0: a write through a null pointer changes it
  void checkItcm(void* now) {
    static uint32_t expected = 0;
    uint32_t sum = 2166136261u;
    for (auto* p = reinterpret_cast<const uint32_t*>(0x01ff8000);
         p < reinterpret_cast<const uint32_t*>(__itcm_end); ++p) {
      sum = (sum ^ *p) * 16777619u;
    }
    if (expected == 0) expected = sum;
    else if (sum != expected) fail("ITCM OVERWRITTEN", nullptr, 0, nullptr, now);
  }
#endif

  void check(void* now) {
    if (reporting) return;
#ifdef __NDS__
    checkItcm(now);
#endif
    for (Block* b = head; b; b = b->next) {
      if (b->magic != MAGIC || b->guard != GUARD) {
        fail("HEADER SMASHED", userData(b), b->size, b->caller, now);
      }
      const uint8_t* tail = userData(b) + b->size;
      for (size_t i = 0; i < TAIL; i++) {
        if (tail[i] != TAIL_BYTE) fail("OVERFLOW", userData(b), b->size, b->caller, now);
      }
    }
    lastCaller = now;
  }

  void* allocate(size_t size, void* caller) {
    check(caller);
    auto* b = static_cast<Block*>(__real_malloc(sizeof(Block) + size + TAIL));
    if (!b) {
      // Not corruption, but unchecked NULL results cause it
      printf("OUT OF MEMORY %u at %p\n", static_cast<unsigned>(size), caller);
      return nullptr;
    }
    *b = { MAGIC, static_cast<uint32_t>(size), caller, nullptr, head, GUARD };
    if (head) head->prev = b;
    head = b;
    memset(userData(b) + size, TAIL_BYTE, TAIL);
    return userData(b);
  }

  // Pointers from memalign or newlib internals have no header
  Block* ours(void* p) {
    Block* b = static_cast<Block*>(p) - 1;
    return b->magic == MAGIC && b->guard == GUARD ? b : nullptr;
  }

  void release(void* p, void* caller) {
    if (!p) return;
    check(caller);
    Block* b = ours(p);
    if (!b) {
      __real_free(p);
      return;
    }
    if (b->prev) b->prev->next = b->next; else head = b->next;
    if (b->next) b->next->prev = b->prev;
    b->magic = 0;
    __real_free(b);
  }
}

extern "C" {
  void* __wrap_malloc(size_t size) {
    KeepReent keep;
    trace("malloc", size, nullptr);
    return allocate(size, __builtin_return_address(0));
  }

  void __wrap_free(void* p) {
    KeepReent keep;
    trace("free", 0, p);
    release(p, __builtin_return_address(0));
  }

  void* __wrap_calloc(size_t n, size_t size) {
    KeepReent keep;
    trace("calloc", n * size, nullptr);
    if (size && n > SIZE_MAX / size) return nullptr;
    void* p = allocate(n * size, __builtin_return_address(0));
    if (p) memset(p, 0, n * size);
    return p;
  }

  void* __wrap_realloc(void* p, size_t size) {
    KeepReent keep;
    trace("realloc", size, p);
    void* caller = __builtin_return_address(0);
    if (!p) return allocate(size, caller);
    check(caller);
    Block* b = ours(p);
    if (!b) return __real_realloc(p, size);
    if (size == 0) {
      release(p, caller);
      return nullptr;
    }
    void* q = allocate(size, caller);
    if (q) {
      memcpy(q, p, size < b->size ? size : b->size);
      release(p, caller);
    }
    return q;
  }
  
  void heapCheck() {
    KeepReent keep;
    check(__builtin_return_address(0));
  }
}