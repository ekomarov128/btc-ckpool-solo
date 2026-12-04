// CodSpeed benchmarks for the hot paths of ckpool.
//
// Build and run: see benchmarks/README.md.

#include <benchmark/benchmark.h>

#include <cstdlib>
#include <cstring>

#include <jansson.h>

#include "ckpool_shim.h"

static const struct ShimInit {
  ShimInit() { shim_init(); }
} shim_init_once;

// Every mining.submit from a miner: rebuild the coinbase with the extranonces,
// fold it through the merkle branches, hash the 80-byte header and compute its
// difficulty. Branches: 0 for an empty block, 12 for a ~3000 transaction block.
static void BM_share_diff(benchmark::State& state) {
  shim_share_t* share = shim_share_new(static_cast<int>(state.range(0)));
  for (auto _ : state) {
    double diff = shim_share_diff(share);
    benchmark::DoNotOptimize(diff);
    benchmark::ClobberMemory();
  }
  shim_share_free(share);
}
BENCHMARK(BM_share_diff)->Arg(0)->Arg(12);

// Every new block template from bitcoind: store the transactions and compute the
// merkle branches sent to miners. Transactions of 250 bytes.
static void BM_wb_merkle_bin_txns(benchmark::State& state) {
  shim_gbt_t* gbt = shim_gbt_new(static_cast<int>(state.range(0)), 250);
  if (shim_gbt_merkle_bin_txns(gbt) != static_cast<int>(state.range(1))) {
    state.SkipWithError("unexpected merkle branch count");
  }
  shim_gbt_reset(gbt);
  for (auto _ : state) {
    int merkles = shim_gbt_merkle_bin_txns(gbt);
    benchmark::DoNotOptimize(merkles);
    state.PauseTiming();
    shim_gbt_reset(gbt);
    state.ResumeTiming();
  }
  shim_gbt_free(gbt);
}
// Second argument: expected number of merkle branches.
BENCHMARK(BM_wb_merkle_bin_txns)->Args({500, 9})->Args({3000, 12});

// Solo mode: each user's payout address is decoded into an output script.
static void address_to_txn_bench(benchmark::State& state, const char* addr, bool script,
                                 bool segwit, int expected_len) {
  char p2h[64];
  if (address_to_txn(p2h, addr, script, segwit) != expected_len) {
    state.SkipWithError("unexpected output script length");
    return;
  }
  for (auto _ : state) {
    int len = address_to_txn(p2h, addr, script, segwit);
    benchmark::DoNotOptimize(len);
    benchmark::DoNotOptimize(p2h);
    benchmark::ClobberMemory();
  }
}
BENCHMARK_CAPTURE(address_to_txn_bench, p2pkh, "1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNa", false,
                  false, 25);
BENCHMARK_CAPTURE(address_to_txn_bench, p2sh, "3J98t1WpEZ73CNmQviecrnyiWrnqRhWNLy", true,
                  false, 23);
BENCHMARK_CAPTURE(address_to_txn_bench, p2wpkh, "bc1qar0srrr7xfkvy5l643lydnw9re59gtzzwf5mdq",
                  false, true, 22);

// Every stratum message from a miner is parsed by jansson.
static void BM_json_parse_submit(benchmark::State& state) {
  const char* msg =
      "{\"params\": [\"bc1qar0srrr7xfkvy5l643lydnw9re59gtzzwf5mdq.worker1\", \"1a2b\", "
      "\"00000000a1b2c3d4\", \"65f1a2b3\", \"1d2e3f40\", \"00a6e000\"], \"id\": 42, "
      "\"method\": \"mining.submit\"}";
  json_error_t check_err;
  json_t* check = json_loads(msg, 0, &check_err);
  if (!check) {
    state.SkipWithError("invalid JSON");
    return;
  }
  json_decref(check);
  for (auto _ : state) {
    json_error_t err;
    json_t* val = json_loads(msg, 0, &err);
    benchmark::DoNotOptimize(val);
    json_decref(val);
  }
}
BENCHMARK(BM_json_parse_submit);

// Every new block template: the mining.notify message is serialised for each
// miner (same flags as the connector).
static void BM_json_dump_notify(benchmark::State& state) {
  json_t* merkles = json_array();
  unsigned char bin[32];
  for (int i = 0; i < 12; i++) {
    for (int j = 0; j < 32; j++) bin[j] = static_cast<unsigned char>(i * 32 + j);
    char* hex = static_cast<char*>(bin2hex(bin, 32));
    json_array_append_new(merkles, json_string(hex));
    free(hex);
  }
  json_t* val = json_pack(
      "{s:[ssssosssb],s:n,s:s}", "params", "65f1a2b300000001",
      "4d5e6f708192a3b4c5d6e7f8091a2b3c4d5e6f708192a3b40000000000000000",
      "01000000010000000000000000000000000000000000000000000000000000000000000000ffffffff2003"
      "a1b2c3",
      "ffffffff0200f2052a01000000160014e8df018c7e326cc253faac7e46cdc51e68542c42",
      merkles, "20000000", "17034219", "65f1a2b3", true, "id", "method", "mining.notify");
  for (auto _ : state) {
    char* s = json_dumps(val, JSON_EOL | JSON_COMPACT);
    benchmark::DoNotOptimize(s);
    free(s);
  }
  json_decref(val);
}
BENCHMARK(BM_json_dump_notify);

BENCHMARK_MAIN();
