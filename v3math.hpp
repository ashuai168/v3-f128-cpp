#pragma once

#include <math.h>
#include <quadmath.h>
#include <string.h>

#include "f128.h"

#define MAX_TICK 887272
#define MIN_TICK -887272

// Float128 is byte-aligned; memcpy avoids misaligned __float128 access.
static inline __float128 loadF128(const Float128* p) {
    __float128 r;
    memcpy(&r, p->v, sizeof(r));
    return r;
}

static inline void storeF128(Float128* p, __float128 v) {
    memcpy(p->v, &v, sizeof(v));
}

// sqrt(1.0001), the per-tick sqrt price ratio.
static const __float128 SQRT_10001 = 1.0000499987500624960940234169938Q;

// The swap loop evaluates this once per crossed tick. double pow is about
// twice as fast as powq and its error is negligible for quoting; use
// GetSqrtPriceAtTick when full quad precision is required.
static inline __float128 getSqrtRatioAtTick(int tick) {
    return (__float128)pow(1.0000499987500624960940234169938, (double)tick);
}

// Sqrt price reached after selling `remaining` token0 into `liq`.
static inline __float128 getToken0TargetPrice(__float128 liq, __float128 sqrtp,
                                              __float128 remaining) {
    return liq * sqrtp / (liq + remaining * sqrtp);
}

// Sqrt price reached after selling `remaining` token1 into `liq`.
static inline __float128 getToken1TargetPrice(__float128 liq, __float128 sqrtp,
                                              __float128 remaining) {
    return sqrtp + remaining / liq;
}

static inline __float128 getAmount0ForLiquidity(__float128 sqrtpA, __float128 sqrtpB,
                                                __float128 liq) {
    if (sqrtpA > sqrtpB) {
        __float128 tmp = sqrtpA;
        sqrtpA = sqrtpB;
        sqrtpB = tmp;
    }
    return liq * (sqrtpB - sqrtpA) / sqrtpB / sqrtpA;
}

static inline __float128 getAmount1ForLiquidity(__float128 sqrtpA, __float128 sqrtpB,
                                                __float128 liq) {
    if (sqrtpA > sqrtpB) {
        __float128 tmp = sqrtpA;
        sqrtpA = sqrtpB;
        sqrtpB = tmp;
    }
    return liq * (sqrtpB - sqrtpA);
}
