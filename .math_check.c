#include <assert.h>
#include <stdint.h>
#include <ngx_math.h>

int main(void)
{
    size_t size;
    uintptr_t count;

    assert(ngx_priv_math_valid_size(0) == 0);
    assert(ngx_priv_math_valid_size(NGX_MATH_SIZE_SENTINEL - 1) == 0);
    assert(ngx_priv_math_valid_size(NGX_MATH_SIZE_SENTINEL) != 0);
    assert(ngx_priv_math_valid_size(SIZE_MAX) != 0);

    assert(ngx_priv_math_add_size(20, 22, &size) == 0 && size == 42);
    assert(ngx_priv_math_add_size(0, 0, &size) == 0 && size == 0);
    assert(ngx_priv_math_add_size(NGX_MATH_SIZE_SENTINEL - 1, 0, &size) == 0);
    assert(ngx_priv_math_add_size(NGX_MATH_SIZE_SENTINEL, 0, &size) != 0);
    assert(ngx_priv_math_add_size(SIZE_MAX, 1, &size) != 0);
    assert(size == NGX_MATH_SIZE_SENTINEL);

    assert(ngx_priv_math_mul_size(6, 7, &size) == 0 && size == 42);
    assert(ngx_priv_math_mul_size(0, SIZE_MAX, &size) == 0 && size == 0);
    assert(ngx_priv_math_mul_size(SIZE_MAX, 0, &size) == 0 && size == 0);
    assert(ngx_priv_math_mul_size(SIZE_MAX, 2, &size) != 0);
    assert(size == NGX_MATH_SIZE_SENTINEL);

    assert(ngx_priv_math_add_uint(20, 22, &count) == 0 && count == 42);
    assert(ngx_priv_math_add_uint(UINTPTR_MAX, 1, &count) != 0);
    assert(count == (uintptr_t) NGX_MATH_SIZE_SENTINEL);

    assert(ngx_priv_math_sat_add_size(SIZE_MAX, 1) == NGX_MATH_SIZE_SENTINEL);
    assert(ngx_priv_math_sat_mul_size(SIZE_MAX, 2) == NGX_MATH_SIZE_SENTINEL);
    assert(ngx_priv_math_acc2_size(1, 2, 3) == 6);
    assert(ngx_priv_math_acc3_size(1, 2, 3, 4) == 10);
    assert(ngx_priv_math_acc4_size(1, 2, 3, 4, 5) == 15);
    assert(ngx_priv_math_acc5_size(1, 2, 3, 4, 5, 6) == 21);

    assert(ngx_priv_math_align_up_size(5, 8, &size) == 0 && size == 8);
    assert(ngx_priv_math_align_up_size(0, 8, &size) == 0 && size == 0);
    assert(ngx_priv_math_align_up_size(5, 3, &size) != 0);
    assert(ngx_priv_math_align_up_size(5, 0, &size) != 0);
    assert(ngx_priv_math_align_up_size(SIZE_MAX, 8, &size) != 0);
    return 0;
}
