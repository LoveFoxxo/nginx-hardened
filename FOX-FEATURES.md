# nginx-1.31.9 · 加固魔改说明（Foxxo Hardened Build）

> 基于官方 nginx 1.31.9 源码做的鲁棒性加固分支。核心目标：在内存池、数组、链表、缓冲等所有尺寸分配路径上引入**带溢出检查的整数运算**，消除整数溢出导致的堆越界分配；并对连接、QUIC、HTTP/2、请求体等路径做收敛加固。

## 一、基线与范围

- 上游基线：nginx 1.31.9（`.upstream/` 保留原始上游源码快照，`.upstream.tar.gz` 为基线包）。
- 改动比对产物：`.source-differences.txt`、`.auto-differences.txt`、`.conf-differences.txt`、`.post-restore-differences.txt`、`.diff-summary.txt`。
- 校验与回滚脚本：`.analyze_diffs.py`、`.restore_features.py`、`.runtime_check.py`、`.math_check.c`、`.verify.cmd`。

## 二、自研核心：checked integer arithmetic（`src/core/ngx_math.h`）

新增无外部依赖的私有数学头文件，技术思路借鉴 Armadillo / OpenBLAS / LAPACK，但不链接任何外部库：

- 溢出哨兵：`NGX_MATH_SIZE_SENTINEL = SIZE_MAX >> 1`，把符号尺寸边界保留为不可分配的溢出哨兵值。
- 检查型接口（失败返回 `-1` 并把结果置为哨兵）：
  - `ngx_priv_math_valid_size(size)` 尺寸合法性校验；
  - `ngx_priv_math_add_size(a, b, *result)` / `ngx_priv_math_add_uint(a, b, *result)` 加法溢出检查；
  - `ngx_priv_math_mul_size(a, b, *result)` 乘法溢出检查（Clang / GCC≥5 走 `__builtin_mul_overflow`，其余编译器走保守除法回退）；
  - `ngx_priv_math_sat_add_size` / `ngx_priv_math_sat_mul_size` 饱和运算；
  - `ngx_priv_math_acc2_size … acc5_size` 多级累加（饱和）；
  - `ngx_priv_math_align_up_size(size, alignment, *result)` 向上对齐检查，对齐量必须为 2 的幂。
- 自测：`.math_check.c` 用断言覆盖合法运算、加法/乘法溢出、零因子、对齐非法、超大尺寸等边界。

## 三、加固覆盖的源码路径

### 1. 核心内存与容器（`src/core/`）
- `ngx_array.c / ngx_array.h`：数组容量 × 元素尺寸改走 `ngx_priv_math_mul_size`，溢出直接 `NGX_ERROR`，避免小数量 × 大元素尺寸回绕。
- `ngx_list.c / ngx_list.h`：链表节点尺寸、计数 × 尺寸做乘法与偏移溢出检查。
- `ngx_buf.c`：缓冲段数量 × 段尺寸乘法检查。
- `ngx_palloc.c`：内存池分配尺寸走检查型运算。
- `ngx_thread_pool.c`：线程池相关尺寸收敛。
- `ngx_connection.c / ngx_connection.h`、`ngx_cycle.c/.h`、`ngx_hash.c`、`ngx_file.c`、`ngx_log.c/.h`、`ngx_module.c`、`ngx_open_file_cache.c`、`ngx_output_chain.c`、`ngx_conf_file.c/.h`、`ngx_bpf.c`：日志级别传递、连接错误日志降噪、配置解析与输出链路径加固。

### 2. QUIC（`src/event/quic/`）
- `ngx_event_quic_transport.c`：传输层尺寸与缓冲运算接入溢出检查。

### 3. HTTP / HTTP/2（`src/http/`）
- `ngx_http_request.c/.h`、`ngx_http_request_body.c`、`ngx_http_header_filter_module.c`、`ngx_http_special_response.c`：请求、请求体、头过滤与特殊响应路径加固。
- `ngx_http_v2.c/.h`、`ngx_http_v2_filter_module.c`：HTTP/2 帧与流控尺寸收敛。

### 4. 构建与配置
- `CMakeLists.txt`、`configure`、`auto/cc/*`、`auto/modules`、`auto/sources`、`auto/options`、`auto/summary`、`auto/install`：接入私有数学头与新构建规则；`conf/nginx.conf` 随基线调整。

## 四、内置依赖（vendor，非自研改动）

- `security/`：`liboqs`、`mbedtls`、`openssl`、`wolfssl`（密码学/后量子参考依赖）。
- `math/`：`OpenBLAS`、`bandicoot-code`（Armadillo）、`ensmallen`、`mlpack`、`carma`（数值计算参考依赖）。
- 这些目录为外部上游源码，本分支的自研改动集中在 `src/core/ngx_math.h` 及其调用点与根目录脚本。

## 五、构建与校验

```bash
# 数学库边界自测
cc -I src/core .math_check.c -o math_check && ./math_check

# 运行时/差异校验
python .runtime_check.py
verify.cmd   # Windows 下的完整校验入口
```

## 六、安全说明

- 本分支为源码级加固实验版本，`security/`、`math/` 下的 vendor 依赖未做审计；生产部署前需独立评审。
- 溢出检查失败路径统一回退到错误码/哨兵值，不假设分配成功。
