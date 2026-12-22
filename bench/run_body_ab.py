#!/usr/bin/env python3
"""Paired on/off A/B benchmark for NOZ large-body admission.

Runs both endpoints in ONE nginx worker against the same drain:
  POST /off -> noz_client_body_memory_max 0 (stock temp-file spill)
  POST /on  -> NOZ budgeted in-memory admission

Each round measures both arms; the order alternates to cancel time drift.
Reports per-arm mean/median/sample-stdev/CV and the distribution of paired
QPS ratios. Stdlib only.
"""

import argparse
import json
import random
import statistics
import subprocess
import sys
import time
from pathlib import Path

import run_body_bench as rb


def stats(values):
    return {
        "mean": round(statistics.fmean(values), 2),
        "median": round(statistics.median(values), 2),
        "stdev": round(statistics.stdev(values), 2) if len(values) > 1 else 0.0,
        "cv_pct": round(
            100.0 * statistics.stdev(values) / statistics.fmean(values), 1
        ) if len(values) > 1 and statistics.fmean(values) else 0.0,
        "min": round(min(values), 2),
        "max": round(max(values), 2),
    }


def bootstrap_median_ci(values, rounds=2000, seed=0x4E4F5A,
                       lo=2.5, hi=97.5):
    """Percentile bootstrap CI for the sample median (deterministic)."""
    n = len(values)
    if n == 0:
        return [0.0, 0.0]
    if n == 1:
        return [round(values[0], 4), round(values[0], 4)]

    rng = random.Random(seed)
    medians = []
    for _ in range(rounds):
        sample = [values[rng.randrange(n)] for _ in range(n)]
        medians.append(statistics.median(sample))

    medians.sort()

    def pct(q):
        idx = int(round((q / 100.0) * (len(medians) - 1)))
        return round(medians[idx], 4)

    return [pct(lo), pct(hi)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=str(rb.REPO / "build-nginx" / "nginx.exe"))
    ap.add_argument("--port", type=int, default=18080)
    ap.add_argument("--drain-port", type=int, default=18091)
    ap.add_argument("--requests", type=int, default=2000)
    ap.add_argument("--warmup", type=int, default=100)
    ap.add_argument("--concurrency", type=int, default=16)
    ap.add_argument("--rounds", type=int, default=15)
    ap.add_argument("--body-kb", type=int, default=512)
    ap.add_argument("--body-buffer", default="16k")
    ap.add_argument("--mem-max", default="1m")
    ap.add_argument("--mem-budget", default="16m")
    ap.add_argument("--timeout", type=float, default=30.0)
    args = ap.parse_args()

    exe = Path(args.exe)
    if not exe.exists():
        raise SystemExit(f"nginx.exe not found: {exe}")

    prefix = rb.REPO / "build-nginx" / "bodybench"
    for sub in ("conf", "logs", "temp/client_body", "temp/proxy"):
        (prefix / sub).mkdir(parents=True, exist_ok=True)

    conf = (rb.REPO / "bench" / "nginx-body.conf").read_text(encoding="utf-8")
    conf = (conf.replace("18080", str(args.port))
                .replace("18091", str(args.drain_port))
                .replace("client_body_buffer_size 16k;",
                         f"client_body_buffer_size {args.body_buffer};")
                .replace("__NOZ_MEM_MAX__", args.mem_max)
                .replace("__NOZ_MEM_BUDGET__", args.mem_budget))
    (prefix / "conf" / "nginx.conf").write_text(conf, encoding="utf-8")

    pid = prefix / "logs" / "nginx.pid"
    if pid.exists():
        pid.unlink()

    python = sys.executable or "python"
    drain = subprocess.Popen(
        [python, str(rb.REPO / "bench" / "drain_server.py"),
         "--port", str(args.drain_port)],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    nginx = None
    try:
        if not rb.wait_port(args.drain_port):
            raise SystemExit("drain did not start")

        nginx = subprocess.Popen(
            [str(exe), "-p", str(prefix), "-c", "conf/nginx.conf"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        if not rb.wait_port(args.port):
            err = prefix / "logs" / "error.log"
            if err.exists():
                print(err.read_text(encoding="utf-8", errors="replace")[-3000:])
            raise SystemExit("nginx did not listen")

        for path in ("/off", "/on"):
            rb.run_loadgen(python, args.port, args.warmup, 8,
                           args.body_kb, args.timeout, path)

        off_runs, on_runs, ratios = [], [], []
        for i in range(args.rounds):
            # Alternate arm order so neither always runs in a colder window.
            order = ("/off", "/on") if i % 2 == 0 else ("/on", "/off")
            pair = {}
            for path in order:
                r = rb.run_loadgen(python, args.port, args.requests,
                                   args.concurrency, args.body_kb,
                                   args.timeout, path)
                if r["errors"]:
                    raise SystemExit(f"errors on {path}: {r['errors']}")
                pair[path] = r

            o, n = pair["/off"], pair["/on"]
            off_runs.append(o)
            on_runs.append(n)
            ratio = n["qps"] / o["qps"] if o["qps"] else 0.0
            ratios.append(ratio)
            print(f"round {i+1}: off={o['qps']:.1f} qps "
                  f"p99={o['latency_ms']['p99']:.1f} | "
                  f"on={n['qps']:.1f} qps "
                  f"p99={n['latency_ms']['p99']:.1f} | x{ratio:.2f}")

        def arm(runs):
            return {
                "qps": stats([r["qps"] for r in runs]),
                "p50_ms": stats([r["latency_ms"]["p50"] for r in runs]),
                "p95_ms": stats([r["latency_ms"]["p95"] for r in runs]),
                "p99_ms": stats([r["latency_ms"]["p99"] for r in runs]),
            }

        ratio_stats = stats(ratios)
        ratio_ci = bootstrap_median_ci(ratios)

        summary = {
            "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "git_commit": rb.git_commit(),
            "nginx_version": rb.nginx_version(exe),
            "workload": "paired-post-buffered-proxy",
            "requests_per_run": args.requests,
            "concurrency": args.concurrency,
            "rounds": args.rounds,
            "body_kb": args.body_kb,
            "client_body_buffer_size": args.body_buffer,
            "noz_body_memory_max": args.mem_max,
            "noz_body_memory_budget": args.mem_budget,
            "off": arm(off_runs),
            "on": arm(on_runs),
            "paired_qps_ratio": ratio_stats,
            "paired_qps_ratio_median_ci95": ratio_ci,
            "bootstrap_samples": 2000,
            "p99_reduction_median_pct": round(100.0 * (
                1 - statistics.median(
                    n["latency_ms"]["p99"] / o["latency_ms"]["p99"]
                    for o, n in zip(off_runs, on_runs))), 1),
            "runs": {"off": off_runs, "on": on_runs},
        }

        stamp = time.strftime("%Y%m%d-%H%M%S")
        out = (rb.REPO / "bench" / "results" /
               f"ab-{stamp}-{summary['git_commit']}.json")
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(summary, indent=2), encoding="utf-8")

        q = summary["paired_qps_ratio"]
        print("\n=== paired summary (mean +/- stdev, median) ===")
        print(f"off QPS {summary['off']['qps']['mean']} +/- "
              f"{summary['off']['qps']['stdev']} "
              f"(median {summary['off']['qps']['median']}, "
              f"CV {summary['off']['qps']['cv_pct']}%)")
        print(f"on  QPS {summary['on']['qps']['mean']} +/- "
              f"{summary['on']['qps']['stdev']} "
              f"(median {summary['on']['qps']['median']}, "
              f"CV {summary['on']['qps']['cv_pct']}%)")
        print(f"paired x ratio median {q['median']} "
              f"mean {q['mean']} +/- {q['stdev']}")
        print(f"median ratio 95% bootstrap CI {ratio_ci} "
              f"({args.rounds} pairs, 2000 resamples)")
        print(f"p99 median reduction {summary['p99_reduction_median_pct']}%")
        print(f"Saved: {out}")

    finally:
        subprocess.run([str(exe), "-p", str(prefix), "-c",
                        "conf/nginx.conf", "-s", "stop"],
                       capture_output=True)
        time.sleep(0.6)
        if nginx is not None and nginx.poll() is None:
            nginx.kill()
        drain.terminate()
        try:
            drain.wait(timeout=3)
        except subprocess.TimeoutExpired:
            drain.kill()


if __name__ == "__main__":
    main()
