/*
 * Compiles stratifier.c in this translation unit so its static functions can be
 * called from the benchmarks. Only deterministic, synthetic inputs are built
 * here: nothing talks to bitcoind or opens sockets.
 */
#include "../src/stratifier.c"

#include <malloc.h>

#include "ckpool_shim.h"

/* Defined in ckpool.c and read by logmsg() */
extern ckpool_t *global_ckp;

static ckpool_t shim_ckp;

void shim_init(void)
{
	if (global_ckp)
		return;
	/* Only warnings and errors are logged, to stderr */
	shim_ckp.loglevel = LOG_WARNING;
	global_ckp = &shim_ckp;
	/* Keep freed memory in the heap between iterations, as in a long running
	 * pool, so the benchmarks measure ckpool's work rather than the kernel
	 * mapping fresh pages. */
	mallopt(M_TRIM_THRESHOLD, 256 * 1024 * 1024);
	mallopt(M_MMAP_THRESHOLD, 32 * 1024 * 1024);
	/* Fixed hashtable seed so jansson does the same work on every run */
	json_object_seed(1);
	json_set_alloc_funcs(json_ckalloc, free);
}

/* Deterministic pseudo-random bytes */
static void fill_bytes(uchar *buf, int len, uint32_t seed)
{
	uint32_t x = seed * 2654435761u + 1;
	int i;

	for (i = 0; i < len; i++) {
		x ^= x << 13;
		x ^= x >> 17;
		x ^= x << 5;
		buf[i] = x & 0xff;
	}
}

struct shim_share {
	workbase_t wb;
	uchar enonce1bin[16];
	char nonce2[17];
	char nonce[9];
	uint32_t ntime32;
	uint32_t version_mask;
	char coinbase[1024];
	uchar hash[32];
	uchar swap[80];
};

shim_share_t *shim_share_new(int merkles)
{
	shim_share_t *share = ckzalloc(sizeof(shim_share_t));
	workbase_t *wb = &share->wb;
	int i;

	/* Sizes of a typical solo coinbase: height + pool tag before the
	 * extranonces, payout and witness commitment outputs after them. */
	wb->coinb1len = 58;
	wb->coinb1bin = ckalloc(wb->coinb1len);
	fill_bytes(wb->coinb1bin, wb->coinb1len, 1);
	wb->coinb2len = 120;
	wb->coinb2bin = ckalloc(wb->coinb2len);
	fill_bytes(wb->coinb2bin, wb->coinb2len, 2);
	wb->enonce1constlen = 0;
	wb->enonce1varlen = 4;
	wb->enonce2varlen = 8;
	fill_bytes(share->enonce1bin, wb->enonce1varlen, 3);

	wb->merkles = merkles;
	for (i = 0; i < merkles; i++)
		fill_bytes((uchar *)wb->merklebin[i], 32, 100 + i);
	fill_bytes((uchar *)wb->headerbin, 80, 4);

	strcpy(share->nonce2, "00000000a1b2c3d4");
	strcpy(share->nonce, "1d2e3f40");
	share->ntime32 = 0x65f1a2b3;
	share->version_mask = 0x00a6e000;
	return share;
}

double shim_share_diff(shim_share_t *share)
{
	int cblen;

	return share_diff(share->coinbase, share->enonce1bin, &share->wb, share->nonce2,
			  share->ntime32, share->version_mask, share->nonce,
			  share->hash, share->swap, &cblen);
}

void shim_share_free(shim_share_t *share)
{
	free(share->wb.coinb1bin);
	free(share->wb.coinb2bin);
	free(share);
}

struct shim_gbt {
	sdata_t sdata;
	workbase_t wb;
	json_t *txn_array;
	txntable_t *txns;
};

shim_gbt_t *shim_gbt_new(int ntxns, int txn_bytes)
{
	shim_gbt_t *gbt = ckzalloc(sizeof(shim_gbt_t));
	uchar *txbin = ckalloc(txn_bytes);
	uchar hash[32];
	int i;

	cklock_init(&gbt->sdata.txn_lock);
	gbt->txn_array = json_array();
	for (i = 0; i < ntxns; i++) {
		char *data, *txid, *whash;
		json_t *txn;

		fill_bytes(txbin, txn_bytes, 1000 + i);
		data = bin2hex(txbin, txn_bytes);
		gen_hash(txbin, hash, txn_bytes);
		txid = bin2hex(hash, 32);
		hash[0] ^= 0xff;
		whash = bin2hex(hash, 32);
		txn = json_pack("{ssssss}", "data", data, "txid", txid, "hash", whash);
		json_array_append_new(gbt->txn_array, txn);
		free(data);
		free(txid);
		free(whash);
	}
	free(txbin);
	return gbt;
}

int shim_gbt_merkle_bin_txns(shim_gbt_t *gbt)
{
	gbt->txns = wb_merkle_bin_txns(&shim_ckp, &gbt->sdata, &gbt->wb, gbt->txn_array, true);
	return gbt->wb.merkles;
}

/* Free what wb_merkle_bin_txns() allocated so it can run again from scratch */
void shim_gbt_reset(shim_gbt_t *gbt)
{
	txntable_t *txn, *tmp;

	HASH_ITER(hh, gbt->txns, txn, tmp) {
		HASH_DEL(gbt->txns, txn);
		clear_txn(txn);
	}
	free(gbt->wb.txn_data);
	free(gbt->wb.txn_hashes);
	json_decref(gbt->wb.merkle_array);
	memset(&gbt->wb, 0, sizeof(gbt->wb));
}

void shim_gbt_free(shim_gbt_t *gbt)
{
	shim_gbt_reset(gbt);
	json_decref(gbt->txn_array);
	free(gbt);
}
