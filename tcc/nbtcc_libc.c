/* nbtcc_libc.c -- allocation for the TCC module, routed to the host arena.
 *
 * TCC allocates through malloc/realloc/free; the SDK's hp_libc versions go
 * to the firmware heap.  These strong definitions replace them (the
 * hp_libc object's copies are weakened at build time), so every byte TCC
 * takes is part of the application's arena and is returned on exit. */
#include "nbtcc.h"
#include <stddef.h>

const nbtcc_host *nbtcc_host_get(void);

void *malloc(size_t n)
{
    const nbtcc_host *h = nbtcc_host_get();
    if (!h) return NULL;
    return h->alloc((unsigned)n);
}

void free(void *p)
{
    const nbtcc_host *h = nbtcc_host_get();
    if (h && p) h->free(p);
}

void *calloc(size_t n, size_t sz)
{
    void *p;
    size_t total = n * sz;
    const nbtcc_host *h = nbtcc_host_get();
    if (!h) return NULL;
    p = h->alloc((unsigned)total);
    if (p) {
        unsigned char *b = (unsigned char *)p;
        unsigned i;
        for (i = 0; i < total; ++i) b[i] = 0;
    }
    return p;
}

void *realloc(void *p, size_t n)
{
    const nbtcc_host *h = nbtcc_host_get();
    if (!h) return NULL;
    if (!p) return h->alloc((unsigned)n);
    if (n == 0) { h->free(p); return NULL; }
    return h->realloc(p, (unsigned)n);
}
