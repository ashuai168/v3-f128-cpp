#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Float128 carries a __float128 across the C ABI as raw bytes so that the
// header stays usable from cgo, which cannot represent __float128 directly.
typedef struct {
    uint8_t v[16];
} Float128;

// ======================================================
// Float128 arithmetic
// ======================================================
void Float128Add(const Float128* a, const Float128* b, Float128* result);
void Float128Sub(const Float128* a, const Float128* b, Float128* result);
void Float128Mul(const Float128* a, const Float128* b, Float128* result);
void Float128Div(const Float128* a, const Float128* b, Float128* result);
void Float128Sqrt(const Float128* a, Float128* result);
void Float128Pow(const Float128* a, const Float128* b, Float128* result);
bool Float128IsInf(const Float128* value);
bool Float128IsNan(const Float128* value);
int Float128Compare(const Float128* a, const Float128* b);
void StringToFloat128(const char* str, Float128* result);
void Float128ToString(const Float128* value, char* buffer, size_t size);
void Float64ToFloat128(double a, Float128* result);
double Float128ToFloat64(const Float128* a);

// ======================================================
// Uniswap V3 formulas
//
// Prices are sqrt prices already divided by 2^96 (sqrtPriceX96 / Q96).
// ======================================================
void GetAmount0ForLiquidity(const Float128* sqrtPriceA, const Float128* sqrtPriceB,
                            const Float128* liquidity, Float128* result);
void GetAmount1ForLiquidity(const Float128* sqrtPriceA, const Float128* sqrtPriceB,
                            const Float128* liquidity, Float128* result);
void GetToken0TargetPrice(const Float128* liquidity, const Float128* sqrtPrice,
                          const Float128* token0Remaining, Float128* result);
void GetToken1TargetPrice(const Float128* liquidity, const Float128* sqrtPrice,
                          const Float128* token1Remaining, Float128* result);
void GetSqrtPriceAtTick(int tick, Float128* result);

// ======================================================
// Liquidity net and swap
// ======================================================
typedef struct {
    int isToken1ToToken0;
    int tick;
    int tickLimit;
    uint64_t pdata;
    const Float128* amountIn;
    const Float128* curLiq;
    const Float128* sqrtPrice;
} SwapParams;

uint64_t NewLiquidityNet(const Float128* d0, const Float128* d1, int tickSpacing);
void FreeLiquidityNet(uint64_t pdata);
void SetLiquidityNets(uint64_t pdata, const int* ticks, const Float128* liqs, int len);
void UpdateLiquidity(uint64_t pdata, int lowerTick, int upperTick, const Float128* liq);
size_t LiquidityNetToString(uint64_t pdata, char* buffer, size_t size);
double UniswapV3Swap(SwapParams param);

#ifdef __cplusplus
}
#endif
