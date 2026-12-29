#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <nds.h>

#include "../heap.hpp"

extern "C" {
  void *__real_malloc(size_t size);
  void *__real_calloc(size_t count, size_t size);
  void *__real_realloc(void *ptr, size_t size);

  void *__wrap_malloc(size_t size) {
    void *p = __real_malloc(size);

    if (!p) {
      iprintf("\n[MALLOC FAILED] %luB/%luB\n", (unsigned long)size, nds::getAvailableHeap());
    }

    return p;
  }

  void *__wrap_calloc(size_t count, size_t size) {
    void *p = __real_calloc(count, size);

    if (!p) {
      iprintf("\n[CALLOC FAILED] %lu x %lu = %lu/%lu bytes \n", (unsigned long)count, (unsigned long)size, (unsigned long)(count * size), nds::getAvailableHeap());
    }

    return p;
  }

  void *__wrap_realloc(void *ptr, size_t size) {
    void *p = __real_realloc(ptr, size);

    if (!p && size) {
      iprintf("\n[REALLOC FAILED] %luB/%luB\n", (unsigned long)size, nds::getAvailableHeap());
    }

    return p;
  }
}