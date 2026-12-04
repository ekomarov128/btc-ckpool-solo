/*
 * C entry points into ckpool internals for the benchmarks. Most of the hot
 * stratifier code is static, so ckpool_shim.c includes stratifier.c and
 * exposes the pieces that the benchmarks measure.
 */
#ifndef CKPOOL_SHIM_H
#define CKPOOL_SHIM_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* libckpool.h is C only, so the functions called directly from C++ are
 * declared here. They must match libckpool.h. */
int address_to_txn(char *p2h, const char *addr, const bool script, const bool segwit);
void *bin2hex(const void *vp, size_t len);

/* Set up the global state that ckpool code expects (logging, jansson). */
void shim_init(void);

/* A workbase and miner submission for share_diff(). */
typedef struct shim_share shim_share_t;
shim_share_t *shim_share_new(int merkles);
double shim_share_diff(shim_share_t *share);
void shim_share_free(shim_share_t *share);

/* A getblocktemplate transaction array for wb_merkle_bin_txns(). */
typedef struct shim_gbt shim_gbt_t;
shim_gbt_t *shim_gbt_new(int ntxns, int txn_bytes);
int shim_gbt_merkle_bin_txns(shim_gbt_t *gbt);
void shim_gbt_reset(shim_gbt_t *gbt);
void shim_gbt_free(shim_gbt_t *gbt);

#ifdef __cplusplus
}
#endif

#endif /* CKPOOL_SHIM_H */
