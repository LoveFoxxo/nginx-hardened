# nginx-NOZ load benchmark

Real-request before/after harness for algorithmic changes. Unlike the
standalone `tests/noz/bench.cpp` (which compares NOZ structures against a
self-written scan), this drives the actual built `nginx.exe` over HTTP.

## Run

```powershell
# build first: scripts\build-nginx.cmd
powershell -NoProfile -ExecutionPolicy Bypass `
  -File scripts\run-load-bench.ps1 `
  -Requests 20000 -Concurrency 16 -PayloadKB 1
```

The script prepares an isolated runtime under `build-nginx/bench/`
(config, logs, html, temp), starts one worker on `127.0.0.1:18080`,
warms up, runs `bench/loadgen.py`, stops nginx, and writes a JSON record to
`bench/results/`.

`loadgen.py` is stdlib-only, uses persistent keep-alive connections, and
reports QPS plus min/p50/p90/p95/p99/max/mean latency and error count.

## Baseline

Environment: Windows, MSVC Release static `/MT`, single worker, 1 KiB static
payload, keep-alive, same-box Python load generator. The Python client and
nginx share one machine, so these are **relative** numbers for same-harness
before/after comparison, not absolute capacity claims.

| Commit | Requests | Concurrency | QPS | p50 ms | p95 ms | p99 ms | Errors |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `7f978bc` | 20000 | 16 | 2516.6 | 5.92 | 10.96 | 14.66 | 0 |

Raw record: `results/bench-20261223-043936-7f978bc.json`.

## POST body buffering benchmark

`loadgen.py` also supports `--method POST --body-kb N`. The body harness adds a
stdlib drain upstream (`drain_server.py`) and a proxy config
(`nginx-body.conf`) so nginx exercises real request-body reception, buffering
and forwarding:

```powershell
python bench/run_body_bench.py --requests 2000 --warmup 200 --runs 3 `
  --body-kb 8,512 --body-buffer 16k
python bench/run_body_bench.py --requests 2000 --warmup 200 --runs 3 `
  --body-kb 512 --body-buffer 1m
```

Median of 3 runs, c=16, single worker, `proxy_request_buffering on`,
`client_max_body_size 64m`, same-box drain:

| Body | `client_body_buffer_size` | Path | QPS median | p50 ms | p99 ms | Errors |
| ---: | ---: | --- | ---: | ---: | ---: | ---: |
| 8 KiB | 16k | memory | 5526.8 | 1.81 | 17.63 | 0 |
| 512 KiB | 16k | temp file spill | 268.2 | 42.90 | 294.86 | 0 |
| 512 KiB | 1m | memory | 1721.0 | 8.82 | 18.43 | 0 |

Raw records: `results/body-20261223-050606-125115b.json` and
`results/body-20261223-050643-125115b.json`.

Interpretation (measured, not assumed):

- The large-body cost is **bytes + temp-file I/O + forwarding**, not chunk
  count. The receive loop already clamps each read to
  `min(buffer free, body rest)` and the initial allocation already applies a
  25% slack, shrinks to the exact known `Content-Length`, and floors zero at
  one byte (`ngx_http_request_body.c`). An EMA chunk controller there would add
  read iterations, so it was deliberately **not** inserted.
- Keeping 512 KiB in memory is ~6-7x QPS and ~15x lower p99 on this box, but a
  global large buffer multiplies per-connection memory by
  `worker_connections`.

## Opt-in admission: `noz_client_body_memory_max`

Instead of changing the default buffer, the NOZ admission path grants an exact
in-memory buffer only for a **known-length** body larger than the stock slack
threshold, within a per-request hard cap and a per-worker in-flight budget
(pool-cleanup accounted). Any denial — chunked/unknown length, over the
per-request cap, or over budget — falls back to the stock streaming/temp-file
path. Directives (default `0` = off, stock behavior):

```nginx
noz_client_body_memory_max    1m;   # per-request hard cap
noz_client_body_memory_budget 16m;  # per-worker in-flight bytes; 0 => 16x max
```

A/B on the same binary, 512 KiB POST, c=16, 2000 requests x3, single worker,
`client_body_buffer_size 16k`, drain upstream, 0 errors:

| Config | Path | QPS median | p50 ms | p99 ms |
| --- | --- | ---: | ---: | ---: |
| admission off (`max 0`) | temp-file spill | 238.3 | 56.85 | 244.67 |
| admission on (`max 1m`, `budget 16m`) | admitted memory | 1386.0 | 11.00 | 25.89 |

Raw records: `results/body-20261223-052140-248afab.json` (off) and
`results/body-20261223-052149-248afab.json` (on). Same-box numbers vary between
runs (an earlier paired run measured 295 -> 2071 QPS); the direction and order
of magnitude are stable, but compare medians from the same session/commit.
Correctness checks: a 2 MiB body with `max 1m` is denied and spills (200,
0 errors); a 1 MiB budget under c=16 denies excess concurrent bodies and
returns to spill performance without errors. `run_body_bench.py` saves every
run under `results/`.

Run:

```powershell
python bench/run_body_bench.py --requests 2000 --warmup 200 --runs 3 `
  --body-kb 512 --body-buffer 16k                         # off
python bench/run_body_bench.py --requests 2000 --warmup 200 --runs 3 `
  --body-kb 512 --body-buffer 16k --mem-max 1m --mem-budget 16m
```

### Paired interleaved A/B (preferred)

Single-arm medians from separate nginx restarts still drift with disk/load.
`run_body_ab.py` exposes `/off` and `/on` locations in **one worker**, warms
both, then alternates arm order each round and pairs the QPS ratios. It
defaults to 15 paired rounds and reports a deterministic 2000-resample
bootstrap 95% CI of the median ratio:

```powershell
python bench/run_body_ab.py --rounds 15 --requests 2000 --body-kb 512 `
  --mem-max 1m --mem-budget 16m
```

15 paired rounds, 512 KiB, c=16, 2000 requests/run, 0 errors
(`results/ab-20261223-054622-383cd39.json`):

| Arm | QPS mean ± stdev | median | CV |
| --- | ---: | ---: | ---: |
| off (spill) | 256.9 ± 67.8 | 242.2 | 26.4% |
| on (admitted) | 1853.8 ± 213.0 | 1836.1 | 11.5% |

Paired per-round QPS ratio: **median 7.57x**, mean 7.59 ± 1.81, median-ratio
95% bootstrap CI **[6.29, 8.51]**; paired p99 median reduction **93.5%**. The
spill arm's high CV is itself the finding: temp-file I/O is noisier than the
admitted memory path. Report paired ratios from the same session/commit rather
than pooling numbers across runs, restarts or days; increase rounds until the
bootstrap CI is narrow enough for the claim.

## Comparison rules

- Compare the same request count, concurrency, payload, worker count and
  machine; run at least three times and use the median.
- A claimed gain must be against the pre-change nginx binary/config measured
  by this harness, not against a synthetic linear-scan baseline.
- Latency percentiles and error count matter alongside QPS: a QPS increase
  with worse p99 or any error is not an acceptable optimization.
- Prefer paired interleaved runs in one worker (`run_body_ab.py`, >=15 pairs
  for a large effect), report mean±SD/CV and a bootstrap CI; do not average
  medians across separate restarts, commits or days.
