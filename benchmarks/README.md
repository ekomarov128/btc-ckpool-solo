# Benchmarks

CPU benchmarks for ckpool's hot paths, run on every pull request by
[CodSpeed](https://codspeed.io) (see `.github/workflows/codspeed.yml`).

| Benchmark | What it measures |
| --- | --- |
| `BM_share_diff` | `share_diff()` from `stratifier.c`, run on every `mining.submit`: coinbase rebuild, merkle root, header double-SHA256 and share difficulty. With 0 and 12 merkle branches. |
| `BM_wb_merkle_bin_txns` | `wb_merkle_bin_txns()` from `stratifier.c`, run on every new block template: stores the transactions and computes the merkle branches. With 500 and 3000 transactions. |
| `address_to_txn_bench` | `address_to_txn()` from `libckpool.c` for P2PKH, P2SH and P2WPKH payout addresses. |
| `BM_json_parse_submit` | Parsing a `mining.submit` stratum message with the bundled jansson. |
| `BM_json_dump_notify` | Serialising a `mining.notify` message with the bundled jansson. |

The benchmarks use Google Benchmark through CodSpeed's compatibility layer and
are built with CMake, separately from the autotools build of ckpool. They link
the same sources as the `ckpool` binary. `ckpool_shim.c` compiles
`stratifier.c` in its own translation unit to reach its static functions. SHA256
uses the portable C code (no yasm assembly), so results do not depend on the
CPU of the build machine.

## Run locally

Requires CMake, a C/C++ compiler and git (Google Benchmark is fetched at
configure time).

```sh
cmake -S benchmarks -B build-bench -DCODSPEED_MODE=simulation
cmake --build build-bench -j --target ckpool_bench
codspeed run -m simulation -- ./build-bench/ckpool_bench
```

Without the [`codspeed` CLI](https://codspeed.io/docs/cli), configure without
`-DCODSPEED_MODE` and run `./build-bench/ckpool_bench` to get regular Google
Benchmark timings.
