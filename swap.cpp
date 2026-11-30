#include <stdio.h>

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

#include "f128.h"
#include "v3math.hpp"

namespace {

struct TickLiquidity {
    int tick;
    __float128 liqNet;
};

struct PoolData {
    int tickSpacing;
    // Range of initialized ticks; MIN_TICK/MAX_TICK while the net is empty.
    int startTick;
    int endTick;
    // 10^decimals of token0/token1.
    __float128 d0;
    __float128 d1;
    // tick -> index into liqInfos, so mint/burn updates find their ticks in O(1).
    std::unordered_map<int, int> tickToIndex;
    // Initialized ticks sorted by tick ascending.
    std::vector<TickLiquidity> liqInfos;
};

void reindex(PoolData* p) {
    std::sort(p->liqInfos.begin(), p->liqInfos.end(),
              [](const TickLiquidity& a, const TickLiquidity& b) { return a.tick < b.tick; });
    p->tickToIndex.clear();
    for (int i = 0; i < (int)p->liqInfos.size(); i++) {
        p->tickToIndex[p->liqInfos[i].tick] = i;
    }
    if (p->liqInfos.empty()) {
        p->startTick = MIN_TICK;
        p->endTick = MAX_TICK;
    } else {
        p->startTick = p->liqInfos.front().tick;
        p->endTick = p->liqInfos.back().tick;
    }
}

// Largest multiple of tickSpacing <= tick. C++ division truncates toward zero,
// so negative ticks need the extra step down.
int floorToSpacing(int tick, int tickSpacing) {
    int compressed = tick / tickSpacing;
    if (tick % tickSpacing < 0) {
        compressed--;
    }
    return compressed * tickSpacing;
}

// Index of the last element with tick <= target, or -1.
int findLeq(const std::vector<TickLiquidity>& data, int target) {
    int left = 0, right = (int)data.size() - 1, res = -1;
    while (left <= right) {
        int mid = left + (right - left) / 2;
        if (data[mid].tick <= target) {
            res = mid;
            left = mid + 1;
        } else {
            right = mid - 1;
        }
    }
    return res;
}

// Index of the first element with tick >= target, or -1.
int findGeq(const std::vector<TickLiquidity>& data, int target) {
    int left = 0, right = (int)data.size() - 1, res = -1;
    while (left <= right) {
        int mid = left + (right - left) / 2;
        if (data[mid].tick >= target) {
            res = mid;
            right = mid - 1;
        } else {
            left = mid + 1;
        }
    }
    return res;
}

// token0 in, token1 out: price moves down through lower initialized ticks.
double swapToken0ForToken1(const PoolData* v3, int curTick, int tickLimit, __float128 curLiq,
                           __float128 curPrice, __float128 amountIn) {
    __float128 token0InRemaining = v3->d0 * amountIn;
    __float128 token1Out = 0;

    int arrIndex = -1;
    if (curTick >= v3->startTick) {
        arrIndex = findLeq(v3->liqInfos, curTick);
    }

    TickLiquidity emptyTick{0, 0};
    const TickLiquidity* prevTickInfo = nullptr;
    if (arrIndex >= 0) {
        prevTickInfo = &v3->liqInfos[arrIndex];
    } else {
        // No initialized tick below: swap up to the next boundary with zero liquidity net.
        prevTickInfo = &emptyTick;
        emptyTick.tick = curTick < v3->startTick ? MIN_TICK
                                                 : floorToSpacing(curTick, v3->tickSpacing);
    }

    for (; curLiq > 0 && tickLimit > 0; tickLimit--) {
        __float128 nextTickPrice = getSqrtRatioAtTick(prevTickInfo->tick);
        __float128 sqrtTarget = getToken0TargetPrice(curLiq, curPrice, token0InRemaining);
        if (nextTickPrice < sqrtTarget) {
            // The input runs out before the next tick.
            token1Out += getAmount1ForLiquidity(curPrice, sqrtTarget, curLiq);
            break;
        }

        token0InRemaining -= getAmount0ForLiquidity(curPrice, nextTickPrice, curLiq);
        token1Out += getAmount1ForLiquidity(curPrice, nextTickPrice, curLiq);
        curLiq -= prevTickInfo->liqNet;
        curPrice = nextTickPrice;
        // Remaining can only drop to <= 0 when the given price lies on the wrong
        // side of the tick; stop rather than quote with negative input.
        if (token0InRemaining <= 0 || arrIndex <= 0) {
            break;
        }
        prevTickInfo = &v3->liqInfos[--arrIndex];
    }
    return (double)(token1Out / v3->d1);
}

// token1 in, token0 out: price moves up through higher initialized ticks.
double swapToken1ForToken0(const PoolData* v3, int curTick, int tickLimit, __float128 curLiq,
                           __float128 curPrice, __float128 amountIn) {
    // Start searching above the current tick: liquidity of an initialized tick equal
    // to the current tick is already active, matching position(compressed + 1) in
    // the Uniswap V3 pool.
    curTick += 1;
    int sizeLen = (int)v3->liqInfos.size();
    int arrIndex = -1;
    if (curTick <= v3->endTick) {
        arrIndex = findGeq(v3->liqInfos, curTick);
    }

    TickLiquidity emptyTick{0, 0};
    const TickLiquidity* nextTickInfo = nullptr;
    if (arrIndex >= 0) {
        nextTickInfo = &v3->liqInfos[arrIndex];
    } else {
        nextTickInfo = &emptyTick;
        // First multiple of tickSpacing above the original tick (curTick - 1).
        emptyTick.tick = curTick > v3->endTick
                             ? MAX_TICK
                             : floorToSpacing(curTick - 1, v3->tickSpacing) + v3->tickSpacing;
    }

    __float128 token1InRemaining = v3->d1 * amountIn;
    __float128 token0Out = 0;

    for (; curLiq > 0 && tickLimit > 0; tickLimit--) {
        __float128 nextTickPrice = getSqrtRatioAtTick(nextTickInfo->tick);
        __float128 sqrtTarget = getToken1TargetPrice(curLiq, curPrice, token1InRemaining);
        if (sqrtTarget <= nextTickPrice) {
            // The input runs out before the next tick.
            token0Out += getAmount0ForLiquidity(curPrice, sqrtTarget, curLiq);
            break;
        }

        token1InRemaining -= getAmount1ForLiquidity(curPrice, nextTickPrice, curLiq);
        token0Out += getAmount0ForLiquidity(curPrice, nextTickPrice, curLiq);
        curLiq += nextTickInfo->liqNet;
        curPrice = nextTickPrice;
        if (token1InRemaining <= 0 || arrIndex < 0 || arrIndex >= sizeLen - 1) {
            break;
        }
        nextTickInfo = &v3->liqInfos[++arrIndex];
    }
    return (double)(token0Out / v3->d0);
}

}  // namespace

extern "C" {

uint64_t NewLiquidityNet(const Float128* d0, const Float128* d1, int tickSpacing) {
    PoolData* p = new PoolData();
    p->d0 = loadF128(d0);
    p->d1 = loadF128(d1);
    p->tickSpacing = tickSpacing;
    p->startTick = MIN_TICK;
    p->endTick = MAX_TICK;
    return (uint64_t)p;
}

void FreeLiquidityNet(uint64_t pdata) {
    delete (PoolData*)pdata;
}

void SetLiquidityNets(uint64_t pdata, const int* ticks, const Float128* liqs, int len) {
    PoolData* p = (PoolData*)pdata;
    p->liqInfos.clear();
    p->liqInfos.reserve(len);
    for (int i = 0; i < len; i++) {
        p->liqInfos.push_back({ticks[i], loadF128(&liqs[i])});
    }
    reindex(p);
}

// Mirrors Tick.update in Uniswap V3: liquidityNet += delta at the lower tick and
// -= delta at the upper tick. A negative delta is a burn.
void UpdateLiquidity(uint64_t pdata, int lowerTick, int upperTick, const Float128* liq) {
    PoolData* p = (PoolData*)pdata;
    __float128 delta = loadF128(liq);
    bool shouldReindex = false;

    auto itLower = p->tickToIndex.find(lowerTick);
    if (itLower != p->tickToIndex.end()) {
        p->liqInfos[itLower->second].liqNet += delta;
    } else {
        p->liqInfos.push_back({lowerTick, delta});
        shouldReindex = true;
    }

    auto itUpper = p->tickToIndex.find(upperTick);
    if (itUpper != p->tickToIndex.end()) {
        p->liqInfos[itUpper->second].liqNet -= delta;
    } else {
        p->liqInfos.push_back({upperTick, -delta});
        shouldReindex = true;
    }

    if (shouldReindex) {
        reindex(p);
    }
}

// Writes a human-readable dump into buffer (truncated to size) and returns the
// full length excluding the terminating NUL, like snprintf.
size_t LiquidityNetToString(uint64_t pdata, char* buffer, size_t size) {
    const PoolData* p = (const PoolData*)pdata;
    std::string out;
    char num[64];
    char line[160];

    quadmath_snprintf(num, sizeof(num), "%.36Qg", p->d0);
    snprintf(line, sizeof(line), "d0:%s\n", num);
    out += line;
    quadmath_snprintf(num, sizeof(num), "%.36Qg", p->d1);
    snprintf(line, sizeof(line), "d1:%s\n", num);
    out += line;
    snprintf(line, sizeof(line), "tickSpacing:%d tickLength:%zu\n", p->tickSpacing,
             p->liqInfos.size());
    out += line;
    snprintf(line, sizeof(line), "startTick:%d, endTick:%d\n", p->startTick, p->endTick);
    out += line;
    for (size_t i = 0; i < p->liqInfos.size(); i++) {
        quadmath_snprintf(num, sizeof(num), "%.36Qg", p->liqInfos[i].liqNet);
        snprintf(line, sizeof(line), "idx:%zu, tick:%d, liq:%s\n", i, p->liqInfos[i].tick, num);
        out += line;
    }

    if (buffer != nullptr && size > 0) {
        size_t n = std::min(out.size(), size - 1);
        memcpy(buffer, out.data(), n);
        buffer[n] = '\0';
    }
    return out.size();
}

// Returns the output amount in whole tokens (divided by 10^decimals). amountIn is
// in whole tokens and must already exclude the pool fee. Crosses at most
// tickLimit initialized ticks.
double UniswapV3Swap(SwapParams param) {
    const PoolData* v3 = (const PoolData*)param.pdata;
    __float128 curLiq = loadF128(param.curLiq);
    __float128 curPrice = loadF128(param.sqrtPrice);
    __float128 amountIn = loadF128(param.amountIn);
    if (param.isToken1ToToken0) {
        return swapToken1ForToken0(v3, param.tick, param.tickLimit, curLiq, curPrice, amountIn);
    }
    return swapToken0ForToken1(v3, param.tick, param.tickLimit, curLiq, curPrice, amountIn);
}

}  // extern "C"
