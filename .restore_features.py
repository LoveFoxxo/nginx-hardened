from pathlib import Path
import difflib
import shutil

root = Path(__file__).resolve().parent
base = root / '.upstream'
src = root / 'src'
keep = {
    'core/ngx_array.c', 'core/ngx_array.h', 'core/ngx_buf.c',
    'core/ngx_core.h', 'core/ngx_list.c', 'core/ngx_list.h',
    'core/ngx_palloc.c', 'core/ngx_thread_pool.c',
    'event/quic/ngx_event_quic_transport.c',
    'http/ngx_http.h', 'http/ngx_http_header_filter_module.c',
    'http/ngx_http_request.c', 'http/ngx_http_request.h',
    'http/ngx_http_request_body.c', 'http/ngx_http_special_response.c',
    'http/v2/ngx_http_v2.c', 'http/v2/ngx_http_v2.h',
    'http/v2/ngx_http_v2_filter_module.c', 'http/v2/ngx_http_v2_table.c',
    'http/v3/ngx_http_v3_encode.c', 'http/v3/ngx_http_v3_filter_module.c',
    'http/v3/ngx_http_v3_parse.c', 'http/v3/ngx_http_v3_request.c',
    'http/v3/ngx_http_v3_table.c',
}
log_markers = (
    'ngx_log_', 'NGX_LOG_', 'ngx_http_log', 'ngx_stream_log',
    'log_handler', 'set_log_request', 'ngx_debug_', 'debug_points',
)
hard_markers = (
    'ngx_priv_math_', 'allocation_failed', 'NGX_HTTP_SERVICE_UNAVAILABLE',
    'Explicit byte access', 'ngx_http_v2_write_uint',
)

def has_any(lines, markers):
    text = '\n'.join(lines)
    return any(marker in text for marker in markers)

merged = {}
for rel in sorted(keep):
    old_path = base / 'src' / rel
    new_path = root / '.pre-restore-src' / rel
    a = old_path.read_text(encoding='utf-8').splitlines(keepends=True)
    b = new_path.read_text(encoding='utf-8').splitlines(keepends=True)
    result = []
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(
            None, a, b, autojunk=False).get_opcodes():
        if tag == 'equal':
            result.extend(a[i1:i2])
        elif tag == 'insert':
            result.extend(b[j1:j2])
        elif tag == 'delete':
            result.extend(a[i1:i2])
        elif tag == 'replace':
            old = a[i1:i2]
            new = b[j1:j2]
            if (has_any(old + new, log_markers)
                    and not has_any(new, hard_markers)):
                result.extend(old)
            else:
                result.extend(new)
    merged[rel] = ''.join(result)

shutil.copytree(base / 'src', src, dirs_exist_ok=True)
shutil.copytree(base / 'auto', root / 'auto', dirs_exist_ok=True)
shutil.copytree(base / 'conf', root / 'conf', dirs_exist_ok=True)
for rel, text in merged.items():
    (src / rel).write_text(text, encoding='utf-8', newline='')
for rel in (
    'os/unix/ngx_linux_config.h', 'os/unix/ngx_posix_config.h',
    'os/unix/ngx_solaris_config.h', 'os/win32/ngx_win32_config.h',
):
    path = src / rel
    text = path.read_text(encoding='utf-8')
    text = text.replace('#define NGX_LISTEN_BACKLOG        511',
                        '#define NGX_LISTEN_BACKLOG        1022')
    text = text.replace('#define NGX_LISTEN_BACKLOG           511',
                        '#define NGX_LISTEN_BACKLOG           1022')
    path.write_text(text, encoding='utf-8', newline='')
print(f'restored upstream features and merged {len(merged)} hardened files')
