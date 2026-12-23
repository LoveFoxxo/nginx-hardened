cmake_minimum_required(VERSION 3.20)
project(nginx_noz_tests LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

find_package(GTest CONFIG REQUIRED HINTS T:/lib/cmake)

# Standalone nginx-NOZ hardening/optimization layer + QQ mail adapter.
add_library(noz STATIC
    ../../src/noz/ngx_noz_registry.c
    ../../src/noz/ngx_noz_pool.c
    ../../src/noz/ngx_noz_resume.c
    ../../src/noz/ngx_noz_chunk.c
    ../../src/noz/ngx_noz_swap.c
    ../../src/noz/ngx_noz_security.c
    ../../src/noz/ngx_noz_alert.c
    ../../src/mail/ngx_mail_qq.c
)
target_include_directories(noz PUBLIC
    ../../src/noz
    ../../src/mail
    ../../src/core
)
if(MSVC)
    target_compile_options(noz PRIVATE /W4 /D_CRT_SECURE_NO_WARNINGS)
endif()

add_library(noz_gtest_main STATIC gtest_main.cpp)
target_link_libraries(noz_gtest_main PUBLIC GTest::gtest)

enable_testing()

set(NOZ_TESTS
    test_math
    test_core_math
    test_alloc
    test_registry
    test_pool
    test_resume
    test_chunk
    test_swap
    test_security
    test_alert
    test_mail_qq
)

foreach(t IN LISTS NOZ_TESTS)
    add_executable(${t} ${t}.cpp)
    target_link_libraries(${t} PRIVATE noz noz_gtest_main)
    target_compile_features(${t} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${t} PRIVATE /W4 /EHsc)
    endif()
    add_test(NAME ${t} COMMAND ${t})
endforeach()

# Benchmark: baseline (linear scan / slot scan) vs NOZ dynamic structures.
add_executable(noz_bench bench.cpp)
target_link_libraries(noz_bench PRIVATE noz)
target_compile_features(noz_bench PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(noz_bench PRIVATE /W4 /EHsc)
endif()
