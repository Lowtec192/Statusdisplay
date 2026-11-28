#pragma once
#include <cstddef>
#define MALLOC_CAP_8BIT 4
extern size_t g_largestBlock;
inline size_t heap_caps_get_largest_free_block(int) { return g_largestBlock; }
