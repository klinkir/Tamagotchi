#pragma once
// PSRAM and internal RAM are both ordinary memory on the PC.
#include <cstdlib>
#include <cstddef>
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
#define MALLOC_CAP_INTERNAL 4
#define MALLOC_CAP_DMA 8
inline void* heap_caps_malloc(size_t n,unsigned){return malloc(n);}
inline void* heap_caps_calloc(size_t n,size_t s,unsigned){return calloc(n,s);}
inline void heap_caps_free(void* p){free(p);}
inline size_t heap_caps_get_free_size(unsigned){return 16u*1024*1024;}
inline void* ps_malloc(size_t n){return malloc(n);}
