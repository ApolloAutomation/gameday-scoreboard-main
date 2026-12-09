// Host stand-in: every heap is plain malloc
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>

#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)
#define MALLOC_CAP_DEFAULT (1 << 12)

inline void *heap_caps_malloc(size_t n, uint32_t) { return malloc(n); }
inline void *heap_caps_malloc_prefer(size_t n, size_t, ...) { return malloc(n); }
inline void *heap_caps_calloc(size_t c, size_t n, uint32_t) { return calloc(c, n); }
inline void heap_caps_free(void *p) { free(p); }
inline size_t heap_caps_get_free_size(uint32_t) { return 1u << 24; }
inline size_t heap_caps_get_largest_free_block(uint32_t) { return 1u << 24; }
