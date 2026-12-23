#!/usr/bin/env python3
"""Real POST request-body benchmark for nginx-NOZ.

Starts a stdlib drain upstream and the locally built nginx with
bench/nginx-body.conf, then runs bench/loadgen.py several times per body size.
For each scenario it records every run and the median QPS / latency. This is a
characterization harness: it does not compare against a different binary by
itself; check out two commits and run identical parameters for before/after.

Stdlib only. Windows / MSVC build layout assumed (build-nginx/nginx.exe).
"""

import argparse
import json
import os
import statistics
import subprocess
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent


def wait_port(port: int, timeout: float = 8.0) -> bool:
    import socket
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.3):
                return True
        except OSError:
            time.sleep(0.1)
    return False


def git_commit() -> str:
    try:
        return subprocess.check_output(
            ["git", "-C", str(REPO), "rev-parse", "--short", "HEAD"],
            text=True, stderr=subprocess.DEVNULL).strip()
    except Exception:
        return "unknown"


def nginx_version(exe: Path) -> str:
    try:
        out = subprocess.run([str(exe), "-v"], capture_output=True, text=True)
        return (out.stderr or out.stdout).strip()
    except Exception:
        return "unknown"


def run_loadgen(python: str, port: int, requests: int, concurrency: int,
                body_kb: int, timeout: float, path: str = "/upload") -> dict:
    cmd = [
        python, str(REPO / "bench" / "loadgen.py"),
        "--port", str(port), "--path", path,
        "--method", "POST", "--body-kb", str(body_kb),
        "--requests", str(requests), "--concurrency", str(concurrency),
        "--timeout", str(timeout),
    ]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if proc.returncode != 0:
        sys.stderr.write(proc.stdout[-2000:] + "\n" + proc.stderr[-2000:])
        raise RuntimeError(f"loadgen failed for body_kb={body_kb}")
    return json.loads(proc.stdout)


def median_run(runs):
    """Pick the median run by QPS and summarize stable latency medians."""
    ordered = sorted(runs, key=lambda r: r["qps"])
    mid = ordered[len(ordered) // 2]
    lat = lambda key: statistics.median(r["latency_ms"][key] for r in runs)
    return {
        "median_qps_run": mid,
        "qps_median": statistics.median(r["qps"] for r in runs),
        "p50_median_ms": lat("p50"),
        "p95_median_ms": lat("p95"),
        "p99_median_ms": lat("p99"),
        "errors_total": sum(r["errors"] for r in runs),
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=str(REPO / "build-nginx" / "nginx.exe"))
    ap.add_argument("--port", type=int, default=18080)
    ap.add_argument("--drain-port", type=int, default=18091)
    ap.add_argument("--requests", type=int, default=3000)
    ap.add_argument("--warmup", type=int, default=300)
    ap.add_argument("--concurrency", type=int, default=16)
    ap.add_argument("--runs", type=int, default=3)
    ap.add_argument("--body-kb", default="8,512",
                    help="comma list of POST body sizes in KiB")
    ap.add_argument("--body-buffer", default="16k",
                    help="nginx client_body_buffer_size for this run")
    ap.add_argument("--mem-max", default="0",
                    help="noz_client_body_memory_max (0 disables admission)")
    ap.add_argument("--mem-budget", default="0",
                    help="noz_client_body_memory_budget (0 = 16x max)")
    ap.add_argument("--timeout", type=float, default=30.0)
    args = ap.parse_args()

    exe = Path(args.exe)
    if not exe.exists():
        raise SystemExit(f"nginx.exe not found: {exe}")

    prefix = REPO / "build-nginx" / "bodybench"
    for sub in ("conf", "logs", "temp/client_body", "temp/proxy"):
        (prefix / sub).mkdir(parents=True, exist_ok=True)

    conf_src = REPO / "bench" / "nginx-body.conf"
    conf_text = conf_src.read_text(encoding="utf-8").replace(
        "18080", str(args.port)).replace("18091", str(args.drain_port))
    conf_text = conf_text.replace(
        "client_body_buffer_size 16k;",
        f"client_body_buffer_size {args.body_buffer};")
    conf_text = conf_text.replace("__NOZ_MEM_MAX__", args.mem_max)
    conf_text = conf_text.replace("__NOZ_MEM_BUDGET__", args.mem_budget)
    (prefix / "conf" / "nginx.conf").write_text(conf_text, encoding="utf-8")

    pid_file = prefix / "logs" / "nginx.pid"
    if pid_file.exists():
        pid_file.unlink()

    python = sys.executable or "python"
    drain = subprocess.Popen(
        [python, str(REPO / "bench" / "drain_server.py"),
         "--port", str(args.drain_port)],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    nginx = None
    results = {}
    try:
        if not wait_port(args.drain_port):
            raise SystemExit("drain server did not start")

        nginx = subprocess.Popen(
            [str(exe), "-p", str(prefix), "-c", "conf/nginx.conf"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        if not wait_port(args.port):
            err = prefix / "logs" / "error.log"
            if err.exists():
                print(err.read_text(encoding="utf-8", errors="replace")[-3000:])
            raise SystemExit("nginx did not listen")

        print(f"Warmup {args.warmup} POSTs ...")
        run_loadgen(python, args.port, args.warmup, 8, 8, args.timeout)

        for kb in [int(x) for x in args.body_kb.split(",") if x.strip()]:
            runs = []
            for i in range(args.runs):
                r = run_loadgen(python, args.port, args.requests,
                                args.concurrency, kb, args.timeout)
                runs.append(r)
                print(f"  body={kb}KiB run{i+1}: qps={r['qps']} "
                      f"p99={r['latency_ms']['p99']}ms errors={r['errors']}")
            results[f"{kb}KiB"] = median_run(runs)
            m = results[f"{kb}KiB"]
            print(f"MEDIAN {kb}KiB: qps={m['qps_median']:.1f} "
                  f"p50={m['p50_median_ms']:.3f} "
                  f"p95={m['p95_median_ms']:.3f} "
                  f"p99={m['p99_median_ms']:.3f} "
                  f"errors={m['errors_total']}")

        stamp = time.strftime("%Y%m%d-%H%M%S")
        commit = git_commit()
        envelope = {
            "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "git_commit": commit,
            "nginx_version": nginx_version(exe),
            "workload": "post-buffered-proxy-to-drain",
            "requests_per_run": args.requests,
            "concurrency": args.concurrency,
            "runs_per_scenario": args.runs,
            "client_body_buffer_size": args.body_buffer,
            "noz_body_memory_max": args.mem_max,
            "noz_body_memory_budget": args.mem_budget,
            "proxy_request_buffering": "on",
            "scenarios": results,
        }
        out = REPO / "bench" / "results" / f"body-{stamp}-{commit}.json"
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(envelope, indent=2), encoding="utf-8")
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
