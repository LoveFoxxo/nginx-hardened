NGINX (pronounced "engine x" or "en-jin-eks") is the world's most popular Web Server,
high performance Load Balancer, Reverse Proxy, API Gateway and Content Cache.

NGINX is free and open source software, distributed under the terms of a simplified
[2-clause BSD-like license](LICENSE).

Enterprise distributions, commercial support and training are available from [F5, Inc](https://www.f5.com/products/nginx).

# How it works
- Modules: built and distributed as static or dynamic modules.
- Configurations: provisioned via text-based config file(s) accepting "Directives".
- Runtime: a "master" process maintains worker processes; workers process HTTP requests.

# Downloading and installing
Stable and Mainline binaries are distributed from official NGINX package repositories.
Linux: add the official package repository and use the native package manager.
Windows: current Windows implementation is at Proof-of-Concept stage, dev/test only.

# Building from source
## Installing dependencies
sudo apt install gcc make
sudo apt install libpcre3-dev zlib1g-dev
sudo apt install libssl-dev   # if TLS is required

## Cloning
```bash
git clone https://github.com/LoveFoxxo/nginx-hardened.git
cd nginx-hardened
git submodule update --init --recursive
```

## Traditional auto build
```bash
sh configure
make
# binary at objs/nginx; install: sudo make install
```

## Native CMake build (Windows x64, MSVC)
```powershell
cmake -S . -B build/msvc -A x64
cmake --build build/msvc --config Release --parallel
ctest --test-dir build/msvc -C Release --output-on-failure
```

The CMake target links every enabled module and the MSVC runtime directly into
`nginx.exe`. PCH and release IPO/LTO are enabled by default; use
`-DNGX_ENABLE_PCH=OFF` or `-DNGX_ENABLE_IPO=OFF` when a toolchain needs the
portable fallback.

## 本次改动原因与新分支优先策略

请优先审查、构建和测试 `hardened-1.31.9-r2`。`main` 和已有分支继续作为可回退基线，不删除、不强推、不改写历史。构建体系与模块集合同时变化，先在新分支进行 A/B 验证，可以避免未经目标环境确认的性能优化或配置指令缺失直接影响稳定版本；验证通过后再决定是否合并，合并也不以删除旧分支为前提。

- **修复构建入口**：截图中的失败源于 `cd nginx-happened` 拼写错误；同时补齐 `configure` 遗漏的 `NGX_ERROR_LOG_PATH`、`NGX_HTTP_LOG_PATH` 和 `NGX_DEBUG` 生成逻辑，避免标准入口编译失败。
- **提速且守住质量**：PCH 与 `/MP` 降低重复编译成本，幂等生成避免无意义重编；Release IPO/LTO、`/OPT:REF`、`/OPT:ICF` 优化最终产物，CTest 防止构建成功后基础配置已经损坏。
- **精简攻击面**：`empty_gif` 和 `browser` 引用少且无其他模块依赖，本次直接删除源码和构建入口，而不是仅用条件编译掩盖。
- **保持静态合体**：所选模块和 MSVC CRT 直接链接进 `nginx.exe`，IPO/LTO 提供跨模块内联机会。当前 CMake 没有独立 `.so` 目标，因此未增加无实际作用的共享库开关。

验证边界：GCC 完整构建、配置测试和真实 HTTP 请求已通过，CMake 生成与测试注册已检查；合并前仍须在目标 Windows/MSVC 环境复验。

# Getting started
- SSL certificates / HTTPS: see nginx.org HTTP/2 docs
- Load balancing, rate limiting, content caching: see official guides

# Asking questions and reporting issues
See [SUPPORT.md](SUPPORT.md).

# Contributing code
See [CONTRIBUTING.md](CONTRIBUTING.md).

# Changelog
See [CHANGES](CHANGES).

# License
[2-clause BSD-like license](LICENSE)
