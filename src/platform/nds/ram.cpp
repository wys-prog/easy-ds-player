// tcm_heap.cpp - DTCM/ITCM heap for the NDS ARM9, falling back to newlib's
// heap.
//
// Link with:
//   -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free
//
// WARNING: DMA and the ARM7 cannot access ITCM or DTCM. Buffers used by either
// must come from __real_malloc() (or memalign), not from malloc().

#include <nds/interrupts.h>
#include <nds/ndstypes.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "vram.hpp"

extern "C" {
void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *ptr, size_t size);
void __real_free(void *ptr);

void *__wrap_malloc(size_t size);
void *__wrap_calloc(size_t count, size_t size);
void *__wrap_realloc(void *ptr, size_t size);
void __wrap_free(void *ptr);
}

namespace {

static constexpr unsigned dtcmHeapSize = (3 * 1024) + 256;
static constexpr unsigned itcmHeapSize = 26 * 1024;

#ifndef ITCM_BSS
#define ITCM_BSS __attribute__((section(".itcm.heap")))
#endif

DTCM_BSS alignas(8) uint8_t dtcmMemory[dtcmHeapSize];
ITCM_BSS alignas(8) uint8_t itcmMemory[itcmHeapSize];

// Blocks are contiguous: [header][payload][header][payload]...
struct Block {
  uint32_t size;     // payload bytes (multiple of 8), bit 0 = in use
  uint32_t prevSize; // payload bytes of the previous block, 0 if first

  uint32_t bytes() const { return size & ~1u; }
  bool used() const { return size & 1u; }
  void *payload() { return this + 1; }
};

static_assert(sizeof(Block) == 8, "header must keep 8-byte alignment");

constexpr size_t alignUp(size_t n) { return (n + 7u) & ~size_t(7); }

// Disables interrupts so that IRQ handlers cannot see a half-updated heap.
struct IrqLock {
  decltype(REG_IME + 0) old;
  IrqLock() : old(REG_IME) { REG_IME = 0; }
  ~IrqLock() { REG_IME = old; }
};

class TcmHeap {
public:
  unsigned totalSize() const {
    return cap - sizeof(Block);
  }

  unsigned freeSize() const {
    if (!ready) return totalSize();

    unsigned free = 0;
    for (Block *b = first(); b; b = next(b)) {
      if (!b->used()) free += b->bytes();
    }
    return free;
  }

  unsigned usedSize() const {
    return totalSize() - freeSize();
  }

  constexpr TcmHeap(uint8_t *memory, unsigned capacity)
      : mem(memory), cap(capacity), ready(false) {}

  bool owns(const void *ptr) const {
    const uintptr_t p = reinterpret_cast<uintptr_t>(ptr);
    const uintptr_t base = reinterpret_cast<uintptr_t>(mem);
    return p >= base && p < base + cap;
  }

  void *allocate(size_t size) {
    if (size == 0 || size > cap - sizeof(Block))
      return nullptr;
    init();
    const uint32_t need = alignUp(size);

    for (Block *b = first(); b; b = next(b)) { // first fit
      if (b->used() || b->bytes() < need)
        continue;
      b->size |= 1u;
      split(b, need);
      return b->payload();
    }
    return nullptr;
  }

  void release(void *ptr) {
    Block *b = header(ptr);
    if (!b->used())
      return; // ignore double free
    b->size &= ~1u;
    mergeWithNext(b);

    if (Block *p = prev(b); p && !p->used())
      mergeWithNext(p);
  }

  bool resizeInPlace(void *ptr, size_t size) {
    if (size > cap - sizeof(Block))
      return false;
    const uint32_t need = alignUp(size);
    Block *b = header(ptr);

    if (need > b->bytes()) {
      Block *n = next(b);
      if (!n || n->used() || b->bytes() + sizeof(Block) + n->bytes() < need)
        return false;
      mergeWithNext(b);
    }
    split(b, need);
    return true;
  }

  size_t usableSize(void *ptr) const { return header(ptr)->bytes(); }

private:
  uint8_t *const mem;
  const unsigned cap;
  bool ready;

  Block *first() const { return reinterpret_cast<Block *>(mem); }

  static Block *header(void *ptr) { return static_cast<Block *>(ptr) - 1; }

  Block *next(Block *b) const {
    uint8_t *n = static_cast<uint8_t *>(b->payload()) + b->bytes();
    return n < mem + cap ? reinterpret_cast<Block *>(n) : nullptr;
  }

  Block *prev(Block *b) const {
    if (!b->prevSize)
      return nullptr;
    return reinterpret_cast<Block *>(reinterpret_cast<uint8_t *>(b) -
                                     b->prevSize - sizeof(Block));
  }

  void init() {
    if (ready)
      return;
    first()->size = (cap & ~7u) - sizeof(Block);
    first()->prevSize = 0;
    ready = true;
  }

  // Absorbs the following block if it is free. Keeps b's "used" bit.
  void mergeWithNext(Block *b) {
    Block *n = next(b);
    if (!n || n->used())
      return;
    b->size += sizeof(Block) + n->bytes();
    if (Block *after = next(b))
      after->prevSize = b->bytes();
  }

  // Shrinks used block b to 'need' bytes, returning the tail to the heap.
  void split(Block *b, uint32_t need) {
    const uint32_t spare = b->bytes() - need;
    if (spare < sizeof(Block) + 8)
      return; // too small to be useful

    b->size = need | 1u;
    Block *rest = next(b);
    rest->size = spare - sizeof(Block);
    rest->prevSize = need;
    if (Block *after = next(rest))
      after->prevSize = rest->bytes();
    mergeWithNext(rest);
  }
};

static_assert(dtcmHeapSize % 8 == 0 && itcmHeapSize % 8 == 0,
              "sizes must be 8-aligned");

TcmHeap dtcmHeap(dtcmMemory, dtcmHeapSize);
TcmHeap itcmHeap(itcmMemory, itcmHeapSize);

TcmHeap *ownerOf(const void *ptr) {
  if (dtcmHeap.owns(ptr))
    return &dtcmHeap;
  if (itcmHeap.owns(ptr))
    return &itcmHeap;
  return nullptr;
}

// DTCM first (best for data), then ITCM. nullptr if neither has room.
void *tcmAllocate(size_t size) {
  IrqLock lock;
  if (void *p = dtcmHeap.allocate(size))
    return p;
  return itcmHeap.allocate(size);
}

static constexpr unsigned smallVramRegions[] = {
  0x06890000,
  0x06894000,
  0x068A0000,
};

static constexpr unsigned bigVramRegion = 0x06898000;

void* placeInVram (size_t size) {
  if (size >= 12*1024 && size <= 16*1024) {
    if (! nds::isVramBankBusy((void*)smallVramRegions[0])) 
      return nds::takeVramBank((void*)smallVramRegions[0]);
    if (! nds::isVramBankBusy((void*)smallVramRegions[1])) 
      return nds::takeVramBank((void*)smallVramRegions[1]);
    if (! nds::isVramBankBusy((void*)smallVramRegions[2])) 
      return nds::takeVramBank((void*)smallVramRegions[2]);
  } else if (size >= 28*1024 && size <= 32*1024) {
    if (! nds::isVramBankBusy((void*)bigVramRegion))
      return nds::takeVramBank((void*)bigVramRegion);
  }

  return nullptr;
}

} // namespace

extern "C" void *__wrap_malloc(size_t size) {
  if (void *p = placeInVram(size)) return p;
  if (void *p = tcmAllocate(size)) return p;
  return __real_malloc(size);
}

extern "C" void *__wrap_calloc(size_t count, size_t size) {
  // On overflow, let the real calloc fail and set errno.
  if (size && count > SIZE_MAX / size)
    return __real_calloc(count, size);

  const size_t total = count * size;
  if (void *p = placeInVram(total)) {
    return memset(p, 0, total);
  }
  if (void *p = tcmAllocate(total))
    return memset(p, 0, total);
  return __real_calloc(count, size);
}

extern "C" void *__wrap_realloc(void *ptr, size_t size) {
  if (!ptr)
    return __wrap_malloc(size);

  TcmHeap *heap = ownerOf(ptr);
  if (!heap)
    return __real_realloc(ptr, size); // stays in main RAM

  if (size == 0) {
    __wrap_free(ptr);
    return nullptr;
  }

  size_t oldSize;
  {
    IrqLock lock;
    if (heap->resizeInPlace(ptr, size))
      return ptr;
    oldSize = heap->usableSize(ptr);
  }

  // Move: other TCM space, or main RAM. On failure the old block survives.
  void *moved = __wrap_malloc(size);
  if (!moved)
    return nullptr;
  memcpy(moved, ptr, oldSize < size ? oldSize : size);
  __wrap_free(ptr);
  return moved;
}

extern "C" void __wrap_free(void *ptr) {
#error unimplement this.
  if (TcmHeap *heap = ownerOf(ptr)) {
    IrqLock lock;
    heap->release(ptr);
  } else {
    __real_free(ptr); // also handles nullptr
  }
}

namespace nds::internal {
  unsigned totalTcmHeap() {
    return dtcmHeap.totalSize() + itcmHeap.totalSize();
  }

  unsigned freeTcmHeap() {
    IrqLock lock;
    return dtcmHeap.freeSize() + itcmHeap.freeSize();
  }

  unsigned usedTcmHeap() {
    return totalTcmHeap() - freeTcmHeap();
  }
}