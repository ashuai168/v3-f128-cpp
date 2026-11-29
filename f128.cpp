#include "f128.h"
#include "v3math.hpp"

extern "C" {

void Float128Add(const Float128* a, const Float128* b, Float128* result) {
    storeF128(result, loadF128(a) + loadF128(b));
}

void Float128Sub(const Float128* a, const Float128* b, Float128* result) {
    storeF128(result, loadF128(a) - loadF128(b));
}

void Float128Mul(const Float128* a, const Float128* b, Float128* result) {
    storeF128(result, loadF128(a) * loadF128(b));
}

void Float128Div(const Float128* a, const Float128* b, Float128* result) {
    storeF128(result, loadF128(a) / loadF128(b));
}

void Float128Sqrt(const Float128* a, Float128* result) {
    storeF128(result, sqrtq(loadF128(a)));
}

void Float128Pow(const Float128* a, const Float128* b, Float128* result) {
    storeF128(result, powq(loadF128(a), loadF128(b)));
}

bool Float128IsInf(const Float128* value) {
    return isinfq(loadF128(value));
}

bool Float128IsNan(const Float128* value) {
    return isnanq(loadF128(value));
}

int Float128Compare(const Float128* a, const Float128* b) {
    __float128 fa = loadF128(a);
    __float128 fb = loadF128(b);
    if (fa > fb) {
        return 1;
    }
    if (fa < fb) {
        return -1;
    }
    return 0;
}

void StringToFloat128(const char* str, Float128* result) {
    storeF128(result, strtoflt128(str, NULL));
}

void Float128ToString(const Float128* value, char* buffer, size_t size) {
    quadmath_snprintf(buffer, size, "%.36Qg", loadF128(value));
}

void Float64ToFloat128(double a, Float128* result) {
    storeF128(result, (__float128)a);
}

double Float128ToFloat64(const Float128* a) {
    return (double)loadF128(a);
}

void GetAmount0ForLiquidity(const Float128* sqrtPriceA, const Float128* sqrtPriceB,
                            const Float128* liquidity, Float128* result) {
    storeF128(result, getAmount0ForLiquidity(loadF128(sqrtPriceA), loadF128(sqrtPriceB),
                                             loadF128(liquidity)));
}

void GetAmount1ForLiquidity(const Float128* sqrtPriceA, const Float128* sqrtPriceB,
                            const Float128* liquidity, Float128* result) {
    storeF128(result, getAmount1ForLiquidity(loadF128(sqrtPriceA), loadF128(sqrtPriceB),
                                             loadF128(liquidity)));
}

void GetToken0TargetPrice(const Float128* liquidity, const Float128* sqrtPrice,
                          const Float128* token0Remaining, Float128* result) {
    storeF128(result, getToken0TargetPrice(loadF128(liquidity), loadF128(sqrtPrice),
                                           loadF128(token0Remaining)));
}

void GetToken1TargetPrice(const Float128* liquidity, const Float128* sqrtPrice,
                          const Float128* token1Remaining, Float128* result) {
    storeF128(result, getToken1TargetPrice(loadF128(liquidity), loadF128(sqrtPrice),
                                           loadF128(token1Remaining)));
}

void GetSqrtPriceAtTick(int tick, Float128* result) {
    storeF128(result, powq(SQRT_10001, (__float128)tick));
}

}  // extern "C"
