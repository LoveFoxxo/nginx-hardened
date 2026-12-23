# nginx-NOZ

> 基线：NGINX 1.31.9（Windows / MSVC 原生 CMake 端口）。
> 代号 **nginx-NOZ**：在**绝对安全的函数签名**前提下，对事件登记、连接池、并发准入、
> 崩溃重拾、分片调整、内存/磁盘交换等热路径做结构化与算法级优化；安全侧深度嵌入
> GM7（lifox-lib-security）加固原语，数学侧与 lifox-lib-math 参考库同心同体。

本仓库是源码级加固与优化实验，不是完整安全审计结论；生产部署前需独立评审。

## 一、设计宗旨

1. **安全签名优先**：所有进入分配、指针偏移、长度预估的尺寸都走检查型算术；
   失败返回错误码并写入溢出哨兵，不允许整数回绕继续流入后续逻辑。
2. **降时间复杂度，而不是一味缩小函数**：用哈希登记、空闲栈、世代校验、EMA 带宽
   收敛等结构把 O(n) 扫描替换为 O(1) 判定；热点路径保持最快执行流。
3. **可独立编译、可被测试直接对照签名**：`src/noz/` 不依赖完整 nginx 构建即可
   编译与基准；googletest 1.18.0 已融入测试树，用例直接对着函数签名编写。

## 二、源码扩张与嵌入落点

> 状态口径：**已接入** = 已落到 nginx 真实调用点并通过本体编译/冒烟；**待接入** = `src/noz/` 独立可编译层，尚未挂进进程生命周期。

| nginx 区域 | NOZ 模块 | 嵌入的安全/数学能力 | 状态 |
| --- | --- | --- | --- |
| `src/core` | `ngx_noz_math`、`ngx_noz_alloc`、`ngx_noz_security`、`ngx_noz_swap` | 检查型算术、分配/准入策略引擎、常数时间比较、数组尺寸守卫、内存/磁盘交换判定 | 检查型算术已接入 palloc/array/list/buf/request_body；分配引擎已用于 `ngx_noz_pool`；`swap` 待接入 |
| `src/event` | `ngx_noz_registry` | 事件/处理器动态登记，哈希 O(1) 派发 | 待接入（event 驱动已是槽位索引 O(1)，空闲连接为 LIFO 栈，不做冗余哈希） |
| `src/http` | `ngx_noz_pool`、`ngx_noz_resume` | 连接池动态伸缩、并发准入、已建立连接崩溃转储重拾 | 待接入真实 request/upstream 生命周期 |
| `src/stream` / `src/http` | `ngx_noz_chunk` | 流/包/分片大小动态带宽调整（EMA + 上下界钳制 + 迟滞死区） | 策略与单测就绪，死区已接入控制器；待挂真实缓冲/分片路径 |
| `src/http` | `ngx_noz_security`、`ngx_math` | 口令/SID 常数时间比较；sticky Cookie 长度逐项检查累加防溢出 | **已接入** `ngx_http_auth_basic_module.c`、`ngx_http_upstream_sticky_module.c` |
| `src/mail` | `ngx_mail_qq`、`ngx_noz_alert` | QQ/Foxmail 适配、本地一次性服务记录、告警 spool 帧；旁路 `noz-alertd` CLI 已可 record/list | 适配与 spool codec/CLI 就绪；nginx 致命点自动落盘与 SMTP/TLS drain 待接入 |
| `src/misc` | 复用上述头文件，作为模块级接入点 | 安全守卫与数学工具 | 待接入 |
| `src/os` | `ngx_noz_resume` 持久化钩子 | 世代单调校验、CRC 防篡改 | 待接入 |

## 三、深度改造 / 保护 / 优化的函数签名

### 3.1 检查型尺寸算术（`src/noz/ngx_noz_math.h`，沿用 `src/core/ngx_math.h` 语义）

```c
ngx_noz_int_t  ngx_noz_valid_size(size_t size);
ngx_noz_int_t  ngx_noz_add_size(size_t a, size_t b, size_t *result);
ngx_noz_int_t  ngx_noz_mul_size(size_t a, size_t b, size_t *result);
ngx_noz_int_t  ngx_noz_add_uint(ngx_noz_uint_t a, ngx_noz_uint_t b,
                                ngx_noz_uint_t *result);
size_t         ngx_noz_sat_add_size(size_t a, size_t b);
size_t         ngx_noz_sat_mul_size(size_t a, size_t b);
ngx_noz_int_t  ngx_noz_align_up_size(size_t size, size_t alignment,
                                     size_t *result);
ngx_noz_int_t  ngx_noz_ema(double alpha, double prev, double sample,
                           double *out);
ngx_noz_int_t  ngx_noz_clamp_size(size_t value, size_t lo, size_t hi,
                                  size_t *out);
```

### 3.2 事件动态登记（`src/noz/ngx_noz_registry.h`）

```c
ngx_noz_registry_t *ngx_noz_registry_create(ngx_noz_uint_t capacity);
ngx_noz_int_t       ngx_noz_registry_register(ngx_noz_registry_t *reg,
                    ngx_noz_uint_t key, void *handler, const char *name);
void               *ngx_noz_registry_lookup(const ngx_noz_registry_t *reg,
                    ngx_noz_uint_t key);
const char         *ngx_noz_registry_name(const ngx_noz_registry_t *reg,
                    ngx_noz_uint_t key);
ngx_noz_uint_t      ngx_noz_registry_count(const ngx_noz_registry_t *reg);
void                ngx_noz_registry_destroy(ngx_noz_registry_t *reg);
```

### 3.3 HTTP 连接池动态算法（`src/noz/ngx_noz_pool.h`）

```c
ngx_noz_pool_t *ngx_noz_pool_create(size_t initial, size_t max);
ngx_noz_int_t   ngx_noz_pool_acquire(ngx_noz_pool_t *pool,
                    ngx_noz_uint_t *slot, void *conn);
ngx_noz_int_t   ngx_noz_pool_release(ngx_noz_pool_t *pool,
                    ngx_noz_uint_t slot);
ngx_noz_int_t   ngx_noz_pool_admit(const ngx_noz_pool_t *pool,
                    size_t requested);
size_t          ngx_noz_pool_busy(const ngx_noz_pool_t *pool);
size_t          ngx_noz_pool_capacity(const ngx_noz_pool_t *pool);
size_t          ngx_noz_pool_max(const ngx_noz_pool_t *pool);
void            ngx_noz_pool_destroy(ngx_noz_pool_t *pool);
```

### 3.4 已建立连接崩溃转储 / 重拾（`src/noz/ngx_noz_resume.h`）

```c
typedef struct {
    uint32_t key;  uint32_t generation;  uint32_t state;
    uint64_t rx;   uint64_t tx;
} ngx_noz_conn_state_t;

ngx_noz_int_t ngx_noz_resume_record(const ngx_noz_conn_state_t *in,
                    unsigned char *buf, size_t cap, size_t *outlen);
ngx_noz_int_t ngx_noz_resume_restore(const unsigned char *buf, size_t len,
                    uint32_t current_generation,
                    ngx_noz_conn_state_t *out);
```

### 3.5 流 / 分片动态调整（`src/noz/ngx_noz_chunk.h`）

```c
ngx_noz_int_t ngx_noz_chunk_init(ngx_noz_chunk_t *c, size_t min, size_t max,
                    size_t initial, double alpha);
void          ngx_noz_chunk_set_deadband(ngx_noz_chunk_t *c, size_t deadband);
size_t        ngx_noz_chunk_next(ngx_noz_chunk_t *c, size_t observed);
```

### 3.6 内存 / 磁盘交换效率判定（`src/noz/ngx_noz_swap.h`）

```c
typedef enum {
    NGX_NOZ_SWAP_HOLD = 0,  NGX_NOZ_SWAP_SPILL,  NGX_NOZ_SWAP_PROMOTE
} ngx_noz_swap_action_t;

ngx_noz_swap_action_t ngx_noz_swap_decide(const ngx_noz_swap_t *s);
```

### 3.7 安全加固封装（`src/noz/ngx_noz_security.h`，对接 GM7）

```c
ngx_noz_flag_t ngx_noz_ct_eq(const void *a, const void *b, size_t n);
ngx_noz_int_t  ngx_noz_guard_array(size_t count, size_t elem_size,
                    size_t *out);
```

### 3.8 QQ 邮箱适配（`src/mail/ngx_mail_qq.h`）

```c
ngx_noz_int_t ngx_mail_qq_config_load(ngx_mail_qq_config_t *cfg,
                    const char *account, const char *auth_file);
ngx_noz_int_t ngx_mail_qq_smtp_endpoint(const ngx_mail_qq_config_t *cfg,
                    char *buf, size_t cap);
ngx_noz_int_t ngx_mail_qq_local_service_record(const char *work_dir,
                    const char *tag, uint16_t local_port,
                    char *buf, size_t cap, size_t *out_len);
ngx_noz_int_t ngx_mail_qq_alert_envelope(const ngx_mail_qq_config_t *cfg,
                    const char *level, const char *message,
                    char *buf, size_t cap, size_t *out_len);
```

### 3.9 已就地改造的 nginx 真实函数

下列为 nginx 本体中实际替换比较/尺寸路径的函数（非独立库示例）：

```c
/* src/http/modules/ngx_http_auth_basic_module.c */
static ngx_int_t ngx_http_auth_basic_crypt_handler(ngx_http_request_t *r,
                    ngx_str_t *passwd, ngx_str_t *realm);
/*   ngx_strcmp(encrypted, passwd->data)
 *   -> 长度预检 + ngx_noz_ct_eq(...)，口令哈希常数时间比较 */

/* src/http/modules/ngx_http_upstream_sticky_module.c */
static void ngx_http_upstream_sticky_learn_peer(
                    ngx_http_upstream_sticky_peer_data_t *stp,
                    ngx_peer_connection_t *pc);
/*   会话学习命中分支中
 *   ngx_memcmp(pc->sid->data, sn->sid, sn->sid_len)
 *   -> 长度预检 + ngx_noz_ct_eq(...)，会话 SID 常数时间比较 */

/* src/http/modules/ngx_http_upstream_sticky_module.c */
static ngx_int_t ngx_http_upstream_sticky_cookie_insert(
                    ngx_peer_connection_t *pc,
                    ngx_http_upstream_sticky_peer_data_t *stp);
/*   多处 len += 名称/SID/路径/固定协议分隔符，随后单次 ngx_pnalloc(len)
 *   -> 逐项经 ngx_priv_math_add_size 检查累加（ngx_http_upstream_sticky_len_add），
 *      溢出在分配前返回 NGX_ERROR，避免回绕成小缓冲后的线性越界写 */
```

> `src/core` 分配/扩容/偏移路径（`ngx_palloc.c`、`ngx_array.c`、`ngx_list.c`、
> `ngx_buf.c`、`ngx_http_request_body.c` 等）沿用检查型算术
> `ngx_priv_math_valid_size` / `ngx_priv_math_sat_add_size`，与 `ngx_noz_math`
> 语义一致。

### 3.10 分配 / 准入策略引擎（`src/noz/ngx_noz_alloc.h`）

从 Lifox 内存准入实现抽象出的用户态纯策略（不拷贝 GPL 内核代码），全部带溢出
检查；`ngx_noz_pool` 的扩容已改用其中的几何增长与元素字节乘法：

```c
ngx_noz_int_t ngx_noz_alloc_ceil_units(size_t n, size_t unit, size_t *out);
ngx_noz_int_t ngx_noz_alloc_with_slack(size_t content, size_t slack, size_t *out);
ngx_noz_int_t ngx_noz_alloc_grow_geometric(size_t cur, size_t min_need,
                    size_t num, size_t den, size_t hard, size_t *out);
size_t        ngx_noz_alloc_grant_floor_half(size_t request);
ngx_noz_int_t ngx_noz_alloc_weighted_share(size_t total, size_t weight,
                    size_t weight_sum, size_t floor, size_t *out);
size_t        ngx_noz_alloc_hysteresis(size_t prev, size_t candidate,
                    size_t deadband);
ngx_noz_admit_t ngx_noz_alloc_admission(size_t held, size_t request,
                    size_t budget, size_t hard);   /* FULL / HALF / DENY */
ngx_noz_uint_t  ngx_noz_alloc_reject_threshold32(ngx_noz_uint_t bound);
ngx_noz_int_t ngx_noz_alloc_order_units(unsigned int order, size_t *out);
ngx_noz_int_t ngx_noz_alloc_fraction_budget(size_t total, size_t num,
                    size_t den, size_t floor, size_t *out);
ngx_noz_int_t ngx_noz_alloc_hard_from_budget(size_t budget, size_t mult,
                    size_t *out);
size_t        ngx_noz_alloc_grant_to_headroom(size_t held, size_t request,
                    size_t hard);
ngx_noz_int_t ngx_noz_alloc_shard_length(size_t total, size_t unit,
                    size_t index, size_t *out);
ngx_noz_int_t ngx_noz_alloc_dynamic_slack(size_t content, size_t num,
                    size_t den, size_t min_slack, size_t *out);
```

法则来源：`lifox_memory.c` 的 order 代价（`1<<order`）、ring0/ring3 分数预算与
保底、`hard = budget * (strict?1:2)`、brk 减半保底；`lifox_math.c` 的无偏拒绝
采样；以及分片末块边界修正与变长字段比例裕量。GPL 内核代码未拷入，仅取策略。

真实消费方：`ngx_noz_pool_grow()` 用几何增长 + 检查型字节乘法；
`ngx_noz_chunk` 通过 `ngx_noz_chunk_set_deadband()` 把 EMA 输出接入迟滞死区，
避免分片尺寸在边界反复重分配（默认死区 0，保持原行为）；
`ngx_http_request_body.c` 的大 body 缓冲准入调用
`ngx_noz_body_memory_grant()`（见 3.11）。其余法则已被表驱动单测钉住，等待匹配的
真实调用点，不为凑数塞进已是 O(1) 的结构。

### 3.11 大请求体内存准入（真实调用点，默认关闭）

`ngx_http_read_client_request_body()` 在已知 `Content-Length` 且 body 超过 stock
slack 阈值时，按“单请求硬顶 + 每 worker 在途预算 + 完整 headroom”决定是否分配
一块精确内存缓冲以避免临时文件落盘；任一条件不满足即回退原流式/落盘路径。预算通过
`ngx_pool_cleanup_t` 在请求池销毁时归还，worker 单线程无需加锁。

```c
/* src/noz/ngx_noz_alloc.h */
size_t ngx_noz_body_memory_grant(size_t held, size_t need, size_t threshold,
                    size_t per_request_max, size_t budget);

/* src/http/ngx_http_request_body.c */
static void ngx_http_noz_body_release(void *data);   /* pool cleanup 归还预算 */
```

```nginx
# http/server/location；默认 0，完全保持 nginx 原行为
noz_client_body_memory_max    1m;   /* 单请求允许免落盘的最大 body */
noz_client_body_memory_budget 16m;  /* 每 worker 在途准入字节；0 => 16x max */
```

真实 POST 负载（drain 上游、512 KiB、c=16、2000/run、单 worker、0 错误）。
单次 3-run 中位（`248afab`）：关闭 238 QPS/p99 244.7ms，开启 1386 QPS/25.9ms。
更稳的同进程交替配对 A/B（15 轮，`383cd39`）：off 256.9±67.8、on
1853.8±213.0 QPS，逐轮加速比中位 **7.57×**（均值 7.59±1.81，中位 95% bootstrap
CI [6.29, 8.51]），p99 中位降 **93.5%**；落盘臂 CV 26.4%、内存臂 11.5%。超限与
预算不足均验证正确回退且无错误。方法与原始 JSON 见 `bench/README.md`。

## 四、QQ / Foxmail 邮件适配说明

- 收发服务：SMTP `smtp.qq.com:465`（SSL）；授权方式为**独立 SMTP 授权码**，不是
  登录密码（授权码协议见 QQ 邮箱「安全设置 → POP3/IMAP/SMTP/Exchange/CardDAV 服务」
  与授权码管理页）。
- 授权码**不写进源码**：优先读环境变量 `NGINX_NOZ_MAIL_AUTHCODE`，其次读启动时
  指定的一次性文件；两者都缺省时返回 `NGX_MAIL_QQ_NO_CREDENTIAL`。
- 无 `nginx.conf` 但启用 mail 时，适配层仍可在工作目录写出一次性本地服务记录
  `noz-mail-local-<tag>.url`，指向 `http://127.0.0.1:<port>/`，供轻量本地接触使用。
- 崩溃 / 告警 / 异常是否转发给邮箱由 `alerts_enabled` 控制；默认关闭，显式开启后
  才生成邮件信封。

### 4.1 旁路告警 spool（alertd 第一层，已落地）

为避免在 worker 错误路径里同步做 TLS/SMTP 网络发送，告警先以 CRC 帧追加到本地
spool，再由独立 drain 进程投递。当前已落地持久帧 codec 与静态 CLI
`noz-alertd.exe`：

```bat
noz-alertd.exe record --spool logs\alerts.spool --level crit --gen 3 ^
                      --msg "worker exited on signal"
noz-alertd.exe list   --spool logs\alerts.spool
```

记录格式为单行 `<crc32>|<generation>|<unix_sec>|<level>|<message>`；换行与层级
分隔符被规范化，消息正文允许包含 `|`。`list` 校验失败的行会标记为 `CORRUPT`
并跳过（退出码 1），不中断整个 spool。对应签名：

```c
ngx_noz_int_t ngx_noz_alert_encode(uint32_t generation, uint64_t unix_sec,
                    const char *level, const char *message,
                    char *out, size_t cap, size_t *out_len);
ngx_noz_int_t ngx_noz_alert_decode(const char *line, size_t len,
                    ngx_noz_alert_view_t *out);
```

> 待接入：nginx 致命/退出点的非阻塞 spool 写入钩子，以及经
> `smtp.qq.com:465` 的 TLS drain 投递。

## 五、测试与基准

googletest 1.18.0 预编译库位于 `T:/`（静态 `/MT`，C++17），测试树在 `tests/noz/`。

```bat
scripts\build-noz-tests.cmd
```

- 11 个 gtest 套件、**50 个用例**全部通过（核心检查算术 / 分配策略与 body 准入
  引擎 / 数学 / 登记 / 连接池 / 自适应分片 / 重拾 / 交换 / 安全 / 告警 spool /
  邮件；近亲边界用例已合并为表驱动）。
- 基准对照「独立线性扫描基线」与「NOZ 动态结构」，记录见 `tests/noz/bench-result.txt`。
  注意：该基线是 NOZ 层自带的朴素扫描，**尚未替换为 nginx 现有实现**；与真实 nginx
  热路径的 ≥17% 对照在 P5 完成，当前提速数字不脱离该口径解读。
  在 MSVC Release 静态 MT 下：

| 操作 | 基线 ns/op | NOZ ns/op | 提速 |
| --- | ---: | ---: | ---: |
| 注册表查询 | ~313 | ~5.6 | 数千 % |
| 连接池取/放 | ~96 | ~3.1 | 约 30 倍 |

> 提速比例随条目数、编译器与硬件变化；上表为本地实测快照。与真实 nginx 实现的
> ≥17% 对照尚未完成，不据此宣称本体性能达标。

## 六、第三方依赖归属

参考源码集合以两个 Lifox 聚合仓为展示主干，详见 [VENDORS.md](VENDORS.md)：

- 安全：`https://github.com/LoveFoxxo/lifox-lib-security.git`（BoringSSL、GmSSL/GM7、
  liboqs、Mbed TLS、OpenSSL、wolfSSL）。
- 数学：`https://github.com/LoveFoxxo/lifox-lib-math.git`（Armadillo、Bandicoot、
  CARMA、cereal、ensmallen、MAGMA、mlpack）。

`security/`、`math/` 为外部 vendor 克隆树，不打包进主仓（见 `.gitignore`）。

## 七、边界与未完成

- `src/noz/` 为可独立编译的加固/优化层；接入完整 nginx 进程周期（worker 热备重启、
  真实 socket 事件挂载、上游模块替换）需单独一轮回归。
- GM7 私钥路径仍非常数时间；SM9 / 完整 SM2 解码 / X.509 链验证 / TLS 状态机未完成，
  见 `security/GM7/README.md`。
- 上游 NGINX 安全更新需持续回灌到本分支。

## 八、上游资料

- NGINX 官方文档 / 仓库：https://nginx.org/ ，https://github.com/nginx/nginx
- 许可证：[LICENSE](LICENSE)（BSD 2-Clause）。
