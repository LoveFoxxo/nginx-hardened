cmake_minimum_required(VERSION 3.20)

project(nginx VERSION 1.31.9 LANGUAGES C)

if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "This native CMake port currently requires 64-bit Windows and MSVC")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Configure with -A x64; the checked configuration is Windows x64")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(NGX_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${NGX_GENERATED_DIR}")
file(WRITE "${NGX_GENERATED_DIR}/ngx_auto_headers.h"
"#ifndef NGX_WIN32\n#define NGX_WIN32  1\n#endif\n")
configure_file(cmake/ngx_auto_config.h.in
    "${NGX_GENERATED_DIR}/ngx_auto_config.h" @ONLY)

set(NGX_MODULES
    ngx_core_module
    ngx_errlog_module
    ngx_conf_module
    ngx_events_module
    ngx_event_core_module
    ngx_select_module
    ngx_poll_module
    ngx_http_module
    ngx_http_core_module
    ngx_http_log_module
    ngx_http_upstream_module
    ngx_http_v2_module
    ngx_http_static_module
    ngx_http_autoindex_module
    ngx_http_index_module
    ngx_http_mirror_module
    ngx_http_try_files_module
    ngx_http_auth_basic_module
    ngx_http_access_module
    ngx_http_limit_conn_module
    ngx_http_limit_req_module
    ngx_http_geo_module
    ngx_http_map_module
    ngx_http_split_clients_module
    ngx_http_referer_module
    ngx_http_proxy_module
    ngx_http_fastcgi_module
    ngx_http_uwsgi_module
    ngx_http_scgi_module
    ngx_http_grpc_module
    ngx_http_proxy_v2_module
    ngx_http_tunnel_module
    ngx_http_memcached_module
    ngx_http_empty_gif_module
    ngx_http_browser_module
    ngx_http_upstream_hash_module
    ngx_http_upstream_ip_hash_module
    ngx_http_upstream_least_conn_module
    ngx_http_upstream_least_time_module
    ngx_http_upstream_random_module
    ngx_http_upstream_keepalive_module
    ngx_http_upstream_zone_module
    ngx_http_upstream_sticky_module
    ngx_http_write_filter_module
    ngx_http_header_filter_module
    ngx_http_chunked_filter_module
    ngx_http_v2_filter_module
    ngx_http_range_header_filter_module
    ngx_http_postpone_filter_module
    ngx_http_ssi_filter_module
    ngx_http_charset_filter_module
    ngx_http_userid_filter_module
    ngx_http_headers_filter_module
    ngx_http_copy_filter_module
    ngx_http_range_body_filter_module
    ngx_http_not_modified_filter_module
)

set(NGX_MODULES_SOURCE "\n#include <ngx_config.h>\n#include <ngx_core.h>\n\n")
foreach(module IN LISTS NGX_MODULES)
    string(APPEND NGX_MODULES_SOURCE "extern ngx_module_t  ${module};\n")
endforeach()
string(APPEND NGX_MODULES_SOURCE "\nngx_module_t *ngx_modules[] = {\n")
foreach(module IN LISTS NGX_MODULES)
    string(APPEND NGX_MODULES_SOURCE "    &${module},\n")
endforeach()
string(APPEND NGX_MODULES_SOURCE "    NULL\n};\n\nchar *ngx_module_names[] = {\n")
foreach(module IN LISTS NGX_MODULES)
    string(APPEND NGX_MODULES_SOURCE "    \"${module}\",\n")
endforeach()
string(APPEND NGX_MODULES_SOURCE "    NULL\n};\n")
file(WRITE "${NGX_GENERATED_DIR}/ngx_modules.c" "${NGX_MODULES_SOURCE}")

set(NGX_CORE_SOURCES
    src/core/nginx.c
    src/core/ngx_log.c
    src/core/ngx_palloc.c
    src/core/ngx_array.c
    src/core/ngx_list.c
    src/core/ngx_hash.c
    src/core/ngx_buf.c
    src/core/ngx_queue.c
    src/core/ngx_output_chain.c
    src/core/ngx_string.c
    src/core/ngx_parse.c
    src/core/ngx_parse_time.c
    src/core/ngx_inet.c
    src/core/ngx_file.c
    src/core/ngx_crc32.c
    src/core/ngx_murmurhash.c
    src/core/ngx_siphash.c
    src/core/ngx_md5.c
    src/core/ngx_sha1.c
    src/core/ngx_rbtree.c
    src/core/ngx_radix_tree.c
    src/core/ngx_slab.c
    src/core/ngx_times.c
    src/core/ngx_shmtx.c
    src/core/ngx_connection.c
    src/core/ngx_cycle.c
    src/core/ngx_spinlock.c
    src/core/ngx_rwlock.c
    src/core/ngx_cpuinfo.c
    src/core/ngx_conf_file.c
    src/core/ngx_module.c
    src/core/ngx_resolver.c
    src/core/ngx_open_file_cache.c
    src/core/ngx_crypt.c
    src/core/ngx_data.c
    src/core/ngx_json.c
    src/core/ngx_json_parse.c
    src/core/ngx_json_unescape.c
    src/core/ngx_proxy_protocol.c
    src/core/ngx_syslog.c
    src/event/ngx_event.c
    src/event/ngx_event_timer.c
    src/event/ngx_event_posted.c
    src/event/ngx_event_accept.c
    src/event/ngx_event_udp.c
    src/event/ngx_event_connect.c
    src/event/ngx_event_pipe.c
    src/os/win32/ngx_errno.c
    src/os/win32/ngx_alloc.c
    src/os/win32/ngx_files.c
    src/os/win32/ngx_shmem.c
    src/os/win32/ngx_time.c
    src/os/win32/ngx_process.c
    src/os/win32/ngx_thread.c
    src/os/win32/ngx_socket.c
    src/os/win32/ngx_wsarecv.c
    src/os/win32/ngx_wsarecv_chain.c
    src/os/win32/ngx_udp_wsarecv.c
    src/os/win32/ngx_wsasend.c
    src/os/win32/ngx_wsasend_chain.c
    src/os/win32/ngx_win32_init.c
    src/os/win32/ngx_user.c
    src/os/win32/ngx_dlopen.c
    src/os/win32/ngx_process_cycle.c
    src/os/win32/ngx_event_log.c
    src/event/modules/ngx_win32_select_module.c
    src/event/modules/ngx_win32_poll_module.c
)

set(NGX_NOZ_SOURCES
    src/noz/ngx_noz_security.c
)

set(NGX_HTTP_SOURCES
    src/http/ngx_http.c
    src/http/ngx_http_core_module.c
    src/http/ngx_http_special_response.c
    src/http/ngx_http_request.c
    src/http/ngx_http_parse.c
    src/http/modules/ngx_http_log_module.c
    src/http/ngx_http_request_body.c
    src/http/ngx_http_variables.c
    src/http/ngx_http_script.c
    src/http/ngx_http_upstream.c
    src/http/ngx_http_upstream_round_robin.c
    src/http/ngx_http_file_cache.c
    src/http/ngx_http_huff_decode.c
    src/http/ngx_http_huff_encode.c
    src/http/ngx_http_priority.c
    src/http/ngx_http_write_filter_module.c
    src/http/ngx_http_header_filter_module.c
    src/http/modules/ngx_http_chunked_filter_module.c
    src/http/v2/ngx_http_v2_filter_module.c
    src/http/modules/ngx_http_range_filter_module.c
    src/http/ngx_http_postpone_filter_module.c
    src/http/modules/ngx_http_ssi_filter_module.c
    src/http/modules/ngx_http_charset_filter_module.c
    src/http/modules/ngx_http_userid_filter_module.c
    src/http/modules/ngx_http_headers_filter_module.c
    src/http/ngx_http_copy_filter_module.c
    src/http/modules/ngx_http_not_modified_filter_module.c
    src/http/v2/ngx_http_v2.c
    src/http/v2/ngx_http_v2_table.c
    src/http/v2/ngx_http_v2_encode.c
    src/http/v2/ngx_http_v2_module.c
    src/http/modules/ngx_http_static_module.c
    src/http/modules/ngx_http_autoindex_module.c
    src/http/modules/ngx_http_index_module.c
    src/http/modules/ngx_http_mirror_module.c
    src/http/modules/ngx_http_try_files_module.c
    src/http/modules/ngx_http_auth_basic_module.c
    src/http/modules/ngx_http_access_module.c
    src/http/modules/ngx_http_limit_conn_module.c
    src/http/modules/ngx_http_limit_req_module.c
    src/http/modules/ngx_http_geo_module.c
    src/http/modules/ngx_http_map_module.c
    src/http/modules/ngx_http_split_clients_module.c
    src/http/modules/ngx_http_referer_module.c
    src/http/modules/ngx_http_proxy_module.c
    src/http/modules/ngx_http_fastcgi_module.c
    src/http/modules/ngx_http_uwsgi_module.c
    src/http/modules/ngx_http_scgi_module.c
    src/http/modules/ngx_http_grpc_module.c
    src/http/modules/ngx_http_proxy_v2_module.c
    src/http/modules/ngx_http_tunnel_module.c
    src/http/modules/ngx_http_memcached_module.c
    src/http/modules/ngx_http_empty_gif_module.c
    src/http/modules/ngx_http_browser_module.c
    src/http/modules/ngx_http_upstream_hash_module.c
    src/http/modules/ngx_http_upstream_ip_hash_module.c
    src/http/modules/ngx_http_upstream_least_conn_module.c
    src/http/modules/ngx_http_upstream_least_time_module.c
    src/http/modules/ngx_http_upstream_random_module.c
    src/http/modules/ngx_http_upstream_keepalive_module.c
    src/http/modules/ngx_http_upstream_zone_module.c
    src/http/modules/ngx_http_upstream_sticky_module.c
)

add_executable(nginx
    ${NGX_CORE_SOURCES}
    ${NGX_HTTP_SOURCES}
    ${NGX_NOZ_SOURCES}
    "${NGX_GENERATED_DIR}/ngx_modules.c"
)
target_include_directories(nginx PRIVATE
    src/core
    src/event
    src/event/modules
    src/event/quic
    src/os/win32
    src/http
    src/http/modules
    src/http/v2
    src/noz
    "${NGX_GENERATED_DIR}"
)
target_compile_definitions(nginx PRIVATE NO_SYS_TYPES_H=1)
target_compile_options(nginx PRIVATE
    /nologo /W4 /WX /GS /sdl /guard:cf
    "$<$<CONFIG:Release>:/O2>"
)
target_link_options(nginx PRIVATE /guard:cf /DYNAMICBASE /NXCOMPAT)
target_link_libraries(nginx PRIVATE kernel32 user32 advapi32 ws2_32)

# nginx-NOZ sidecar layer 1: durable alert spool CLI (static Release CRT).
add_executable(noz_alertd
    tools/noz-alertd.c
    src/noz/ngx_noz_alert.c
)
target_include_directories(noz_alertd PRIVATE src/noz)
target_compile_definitions(noz_alertd PRIVATE
    NO_SYS_TYPES_H=1
    _CRT_SECURE_NO_WARNINGS=1
)
target_compile_options(noz_alertd PRIVATE
    /nologo /W4 /WX /GS /sdl
    "$<$<CONFIG:Release>:/O2>"
)
target_link_options(noz_alertd PRIVATE /DYNAMICBASE /NXCOMPAT)

install(TARGETS nginx RUNTIME DESTINATION sbin)
install(DIRECTORY html/ DESTINATION html)
foreach(file IN ITEMS mime.types fastcgi_params fastcgi.conf uwsgi_params scgi_params nginx.conf)
    install(FILES "conf/${file}" DESTINATION conf RENAME "${file}.default")
    install(CODE "
        if(NOT EXISTS \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/conf/${file}\")
            file(INSTALL \"${CMAKE_CURRENT_SOURCE_DIR}/conf/${file}\"
                 DESTINATION \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/conf\")
        endif()
    ")
endforeach()
install(FILES conf/koi-win conf/koi-utf conf/win-utf DESTINATION conf)
install(CODE "
    foreach(dir IN ITEMS logs client_body_temp proxy_temp fastcgi_temp uwsgi_temp scgi_temp)
        file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/\${dir}\")
    endforeach()
")
