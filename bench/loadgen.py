#!/usr/bin/env python3
"""Minimal keep-alive HTTP load generator for nginx-NOZ local benchmarks.

Stdlib only. Emits one JSON object on stdout. This is a relative before/after
tool: run the same binary, config, payload, request count and concurrency.
"""

import argparse
import http.client
import json
import statistics
import threading
import time


def percentile(sorted_values, q):
    if not sorted_values:
        return 0.0
    idx = int(round((q / 100.0) * (len(sorted_values) - 1)))
    return sorted_values[idx]


def worker(host, port, path, total, counter, lock, latencies, errors,
           timeout):
    conn = None
    local = []
    err = 0

    while True:
        with lock:
            if counter[0] >= total:
                break
            counter[0] += 1

        try:
            if conn is None:
                conn = http.client.HTTPConnection(host, port, timeout=timeout)

            t0 = time.perf_counter()
            conn.request("GET", path, headers={"Connection": "keep-alive"})
            resp = conn.getresponse()
            body = resp.read()
            dt = (time.perf_counter() - t0) * 1000.0

            if resp.status != 200 or not body:
                err += 1
            else:
                local.append(dt)
        except Exception:
            err += 1
            try:
                if conn is not None:
                    conn.close()
            except Exception:
                pass
            conn = None

    if conn is not None:
        try:
            conn.close()
        except Exception:
            pass

    with lock:
        latencies.extend(local)
        errors[0] += err


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=18080)
    ap.add_argument("--path", default="/index.html")
    ap.add_argument("--requests", type=int, default=20000)
    ap.add_argument("--concurrency", type=int, default=16)
    ap.add_argument("--timeout", type=float, default=5.0)
    args = ap.parse_args()

    # Warmup is driven by the caller via a separate small run; keep this pure.
    counter = [0]
    lock = threading.Lock()
    latencies = []
    errors = [0]

    threads = []
    start = time.perf_counter()
    for _ in range(args.concurrency):
        th = threading.Thread(
            target=worker,
            args=(args.host, args.port, args.path, args.requests,
                  counter, lock, latencies, errors, args.timeout),
        )
        threads.append(th)
        th.start()

    for th in threads:
        th.join()

    elapsed = time.perf_counter() - start
    ordered = sorted(latencies)

    result = {
        "requests": args.requests,
        "successful": len(latencies),
        "errors": errors[0],
        "concurrency": args.concurrency,
        "elapsed_sec": round(elapsed, 4),
        "qps": round(len(latencies) / elapsed, 1) if elapsed > 0 else 0.0,
        "latency_ms": {
            "min": round(ordered[0], 4) if ordered else 0.0,
            "p50": round(percentile(ordered, 50), 4),
            "p90": round(percentile(ordered, 90), 4),
            "p95": round(percentile(ordered, 95), 4),
            "p99": round(percentile(ordered, 99), 4),
            "max": round(ordered[-1], 4) if ordered else 0.0,
            "mean": round(statistics.fmean(ordered), 4) if ordered else 0.0,
        },
    }

    print(json.dumps(result, indent=2))
    raise SystemExit(1 if errors[0] > 0 or not latencies else 0)


if __name__ == "__main__":
    main()
