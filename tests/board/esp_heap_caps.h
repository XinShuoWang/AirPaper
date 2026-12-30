#pragma once
#include <stddef.h>
enum { MALLOC_CAP_DMA=1, MALLOC_CAP_INTERNAL=2, MALLOC_CAP_8BIT=4, MALLOC_CAP_SPIRAM=8 };
void *heap_caps_malloc(size_t, unsigned);
void heap_caps_free(void *);
inline size_t heap_caps_get_minimum_free_size(unsigned) { return 0; }
size_t heap_caps_get_largest_free_block(unsigned);
