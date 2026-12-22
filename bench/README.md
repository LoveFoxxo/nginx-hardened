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

## Comparison rules

- Compare the same request count, concurrency, payload, worker count and
  machine; run at least three times and use the median.
- A claimed gain must be against the pre-change nginx binary/config measured
  by this harness, not against a synthetic linear-scan baseline.
- Latency percentiles and error count matter alongside QPS: a QPS increase
  with worse p99 or any error is not an acceptable optimization.
