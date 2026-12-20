/* nbtcc.h -- stable API of the nbtcc module (TCC as a loadable library).
 *
 * The module is called by index: entry order is the ABI (see
 * toolchain/abi/nbtcc.json).  The application and the module share no
 * symbols; everything the module needs from the host comes through
 * nbtcc_host, which the module validates before using.
 */
#ifndef NBTCC_H
#define NBTCC_H

#define NBTCC_ABI_MAJOR 1u
#define NBTCC_ABI_MINOR 0u
#define NBTCC_VER(maj, min) ((((unsigned)(maj)) << 16) | ((unsigned)(min) & 0xFFFFu))

/* Version of the host table layout.  Only append fields; bump this when
 * the meaning of an existing field changes. */
#define NBTCC_HOST_ABI 1u

typedef struct nbtcc_host {
    unsigned abi;                          /* must equal NBTCC_HOST_ABI */
    void *(*alloc)(unsigned bytes);        /* arena allocation */
    void  (*free)(void *p);
    void *(*realloc)(void *p, unsigned bytes);
    unsigned (*alloc_size)(void *p);
    void  (*log)(const char *s);           /* optional, may be NULL */
} nbtcc_host;

/* Entry 0.  Returns (major << 16) | minor. */
unsigned nbtcc_version(void);

/* Entry 1.  Store and validate the host table.  Returns 0 or -1. */
int nbtcc_set_host(const nbtcc_host *host);

/* Entry 2.  Compile `src` and write an ELF to `out_path`.
 * `opts` is a TCC option string (may be NULL); `files` is an optional
 * list of extra input files (runtime objects) linked into the output.
 * Returns 0 on success, negative on failure (see nbtcc_error()). */
int nbtcc_compile(const char *src, const char *out_path, const char *opts,
                  const char *const *files, int nfiles);

/* Entry 3.  Last error text, or "" when there is none.  Valid until the
 * next call into the module. */
const char *nbtcc_error(void);

/* Entry 4.  Drop the host table and reset the error state. */
void nbtcc_release(void);

#endif
