package v3f128

/*
#include "f128.h"
*/
import "C"

import "unsafe"

const (
	MinTick = -887272
	MaxTick = 887272
)

// TickLiquidity is an initialized tick and its liquidityNet, as returned by
// ticks(tick) on a Uniswap V3 pool.
type TickLiquidity struct {
	Tick         int32
	LiquidityNet *F128
}

// LiqNet holds the initialized ticks of one pool in C++ memory.
//
// Swap only reads the net and may run concurrently with other Swap calls.
// SetLiquidityNets, UpdateLiquidity and Free mutate it and must not run
// concurrently with any other call on the same LiqNet.
type LiqNet struct {
	pdata C.uint64_t
}

// NewLiqNet creates an empty liquidity net. d0 and d1 are 10^decimals of
// token0 and token1. Call Free when done; the memory is not garbage collected.
func NewLiqNet(d0, d1 *F128, tickSpacing int) *LiqNet {
	return &LiqNet{pdata: C.NewLiquidityNet(&d0.value, &d1.value, C.int(tickSpacing))}
}

// Free releases the C++ memory. The LiqNet must not be used afterwards.
func (l *LiqNet) Free() {
	if l.pdata != 0 {
		C.FreeLiquidityNet(l.pdata)
		l.pdata = 0
	}
}

// SetLiquidityNets replaces all initialized ticks.
func (l *LiqNet) SetLiquidityNets(ticks []TickLiquidity) {
	if len(ticks) == 0 {
		C.SetLiquidityNets(l.pdata, nil, nil, 0)
		return
	}
	cTicks := make([]C.int, len(ticks))
	cLiqs := make([]C.Float128, len(ticks))
	for i, t := range ticks {
		cTicks[i] = C.int(t.Tick)
		cLiqs[i] = t.LiquidityNet.value
	}
	C.SetLiquidityNets(l.pdata, &cTicks[0], &cLiqs[0], C.int(len(ticks)))
}

// UpdateLiquidity applies a mint (positive delta) or burn (negative delta) of
// the position [tickLower, tickUpper).
func (l *LiqNet) UpdateLiquidity(tickLower, tickUpper int, delta *F128) {
	C.UpdateLiquidity(l.pdata, C.int(tickLower), C.int(tickUpper), &delta.value)
}

// String dumps the token scales, tick range and every initialized tick.
func (l *LiqNet) String() string {
	n := C.LiquidityNetToString(l.pdata, nil, 0)
	buf := make([]byte, int(n)+1)
	C.LiquidityNetToString(l.pdata, (*C.char)(unsafe.Pointer(&buf[0])), C.size_t(len(buf)))
	return string(buf[:n])
}

// Swap quotes an exact-input swap and returns the output in whole tokens
// (divided by 10^decimals).
//
//   - amountIn is in whole tokens and must already exclude the pool fee.
//   - tick, liquidity and sqrtPrice are the pool's current slot0 tick, active
//     liquidity and sqrtPriceX96 / Q96.
//   - tickLimit caps the number of initialized ticks crossed; the quote stops
//     there even if input remains.
func (l *LiqNet) Swap(isToken1ToToken0 bool, tick int, amountIn, liquidity, sqrtPrice *F128, tickLimit int) float64 {
	t1t0 := 0
	if isToken1ToToken0 {
		t1t0 = 1
	}
	return float64(C.UniswapV3Swap(C.SwapParams{
		isToken1ToToken0: C.int(t1t0),
		tick:             C.int(tick),
		tickLimit:        C.int(tickLimit),
		pdata:            l.pdata,
		amountIn:         &amountIn.value,
		curLiq:           &liquidity.value,
		sqrtPrice:        &sqrtPrice.value,
	}))
}
