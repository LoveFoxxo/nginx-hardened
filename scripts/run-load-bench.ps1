# nginx-NOZ real-load benchmark orchestrator (Windows / MSVC build).
# Prepares an isolated runtime prefix, starts the built nginx.exe, warms up,
# runs the stdlib load generator, stops nginx, and stores JSON results.
#
# Usage:
#   powershell -File scripts/run-load-bench.ps1
#   powershell -File scripts/run-load-bench.ps1 -Requests 50000 -Concurrency 32 -PayloadKB 16

[CmdletBinding()]
param(
    [string]$Exe = "",
    [int]$Port = 18080,
    [int]$Requests = 20000,
    [int]$Concurrency = 16,
    [int]$PayloadKB = 1,
    [int]$WarmupRequests = 2000,
    [string]$Python = ""
)

$ErrorActionPreference = "Stop"

$Repo = Split-Path -Parent $PSScriptRoot
if (-not $Exe) { $Exe = Join-Path $Repo "build-nginx\nginx.exe" }
if (-not (Test-Path $Exe)) { throw "nginx.exe not found: $Exe (run scripts\build-nginx.cmd first)" }

if (-not $Python) {
    $Python = if ($env:PYTHON) { $env:PYTHON } else { "python" }
}

$Prefix = Join-Path $Repo "build-nginx\bench"
$ConfDir = Join-Path $Prefix "conf"
$LogDir = Join-Path $Prefix "logs"
$HtmlDir = Join-Path $Prefix "html"
$TempDir = Join-Path $Prefix "temp"
$ResultsDir = Join-Path $Repo "bench\results"

foreach ($d in @($ConfDir, $LogDir, $HtmlDir, $TempDir, $ResultsDir)) {
    New-Item -ItemType Directory -Force -Path $d | Out-Null
}

Copy-Item -Force (Join-Path $Repo "bench\nginx-bench.conf") (Join-Path $ConfDir "nginx.conf")

# Exact-size static payload.
$payloadBytes = $PayloadKB * 1024
$payload = New-Object byte[] $payloadBytes
for ($i = 0; $i -lt $payloadBytes; $i++) { $payload[$i] = [byte](97 + ($i % 26)) }
[IO.File]::WriteAllBytes((Join-Path $HtmlDir "index.html"), $payload)

# Clean stale pid/log so a previous crashed run does not block startup.
Remove-Item -Force (Join-Path $LogDir "nginx.pid") -ErrorAction SilentlyContinue

$nginx = Start-Process -FilePath $Exe `
    -ArgumentList @("-p", "`"$Prefix`"", "-c", "conf/nginx.conf") `
    -WindowStyle Hidden -PassThru

function Wait-Port {
    param([int]$P, [int]$TimeoutMs = 8000)
    $deadline = (Get-Date).AddMilliseconds($TimeoutMs)
    while ((Get-Date) -lt $deadline) {
        try {
            $client = New-Object Net.Sockets.TcpClient
            $iar = $client.BeginConnect("127.0.0.1", $P, $null, $null)
            if ($iar.AsyncWaitHandle.WaitOne(300) -and $client.Connected) {
                $client.EndConnect($iar); $client.Close(); return $true
            }
            $client.Close()
        } catch { }
        Start-Sleep -Milliseconds 100
    }
    return $false
}

try {
    if (-not (Wait-Port -P $Port)) {
        $errLog = Join-Path $LogDir "error.log"
        if (Test-Path $errLog) { Get-Content $errLog -Tail 20 | Write-Host }
        throw "nginx did not listen on port $Port"
    }

    $loadgen = Join-Path $Repo "bench\loadgen.py"

    Write-Host "Warmup: $WarmupRequests requests ..."
    & $Python $loadgen --port $Port --requests $WarmupRequests --concurrency 8 | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "warmup load failed" }

    Write-Host "Measured run: $Requests requests, c=$Concurrency, payload=${PayloadKB}KiB ..."
    $json = & $Python $loadgen --port $Port --requests $Requests --concurrency $Concurrency
    if ($LASTEXITCODE -ne 0) { throw "measured load failed" }

    $result = $json | ConvertFrom-Json

    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $version = ((& cmd /c "`"$Exe`" -v 2>&1") | Out-String).Trim()
    $commit = ((& git -C $Repo rev-parse --short HEAD 2>$null) | Out-String).Trim()
    $ErrorActionPreference = $prevEap

    $envelope = [ordered]@{
        timestamp_utc = (Get-Date).ToUniversalTime().ToString("o")
        git_commit    = $commit
        nginx_version = $version
        payload_bytes = $payloadBytes
        worker_processes = 1
        result        = $result
    }

    $stamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $outFile = Join-Path $ResultsDir "bench-$stamp-$commit.json"
    $envelope | ConvertTo-Json -Depth 6 | Set-Content -Encoding UTF8 $outFile

    Write-Host ""
    Write-Host ("QPS={0}  p50={1}ms  p95={2}ms  p99={3}ms  errors={4}" -f `
        $result.qps, $result.latency_ms.p50, $result.latency_ms.p95, `
        $result.latency_ms.p99, $result.errors)
    Write-Host "Saved: $outFile"
}
finally {
    & $Exe -p $Prefix -c conf/nginx.conf -s stop 2>$null | Out-Null
    Start-Sleep -Milliseconds 600
    Get-Process nginx -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
}
