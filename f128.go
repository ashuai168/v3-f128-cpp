// Package v3f128 quotes Uniswap V3 style swaps with GCC __float128 (quad
// precision) arithmetic through cgo.
package v3f128

/*
#cgo CXXFLAGS: -std=gnu++17 -O2
#cgo LDFLAGS: -lquadmath -lstdc++ -lm
#include <stdlib.h>
#include "f128.h"
*/
import "C"

import "unsafe"

var (
	Zero   = FromFloat64(0)
	One    = FromFloat64(1)
	NegOne = FromFloat64(-1)
	// Q96 is 2^96, the fixed-point scale of sqrtPriceX96.
	Q96 = FromString("79228162514264337593543950336")
)

// F128 is an immutable quad precision float. Methods return new values.
type F128 struct {
	value C.Float128
}

// FromString parses a decimal or hexadecimal floating point string. Invalid
// input yields 0, following strtoflt128.
func FromString(s string) *F128 {
	result := &F128{}
	cs := C.CString(s)
	defer C.free(unsafe.Pointer(cs))
	C.StringToFloat128(cs, &result.value)
	return result
}

func FromFloat64(v float64) *F128 {
	result := &F128{}
	C.Float64ToFloat128(C.double(v), &result.value)
	return result
}

func (f *F128) Add(x *F128) *F128 {
	result := &F128{}
	C.Float128Add(&f.value, &x.value, &result.value)
	return result
}

func (f *F128) Sub(x *F128) *F128 {
	result := &F128{}
	C.Float128Sub(&f.value, &x.value, &result.value)
	return result
}

func (f *F128) Mul(x *F128) *F128 {
	result := &F128{}
	C.Float128Mul(&f.value, &x.value, &result.value)
	return result
}

func (f *F128) Div(x *F128) *F128 {
	result := &F128{}
	C.Float128Div(&f.value, &x.value, &result.value)
	return result
}

func (f *F128) Pow(x *F128) *F128 {
	result := &F128{}
	C.Float128Pow(&f.value, &x.value, &result.value)
	return result
}

func (f *F128) Sqrt() *F128 {
	result := &F128{}
	C.Float128Sqrt(&f.value, &result.value)
	return result
}

func (f *F128) Neg() *F128 {
	return f.Mul(NegOne)
}

// Cmp returns -1, 0 or 1. NaN compares equal to everything.
func (f *F128) Cmp(x *F128) int {
	return int(C.Float128Compare(&f.value, &x.value))
}

func (f *F128) GreaterThan(x *F128) bool {
	return f.Cmp(x) > 0
}

func (f *F128) LessThan(x *F128) bool {
	return f.Cmp(x) < 0
}

func (f *F128) IsPositive() bool {
	return f.GreaterThan(Zero)
}

func (f *F128) IsInf() bool {
	return bool(C.Float128IsInf(&f.value))
}

func (f *F128) IsNan() bool {
	return bool(C.Float128IsNan(&f.value))
}

func (f *F128) Copy() *F128 {
	return &F128{value: f.value}
}

// String formats f with 36 significant digits.
func (f *F128) String() string {
	var buf [64]C.char
	C.Float128ToString(&f.value, &buf[0], C.size_t(len(buf)))
	return C.GoString(&buf[0])
}

func (f *F128) Float64() float64 {
	return float64(C.Float128ToFloat64(&f.value))
}

// GetAmount0ForLiquidity returns the token0 amount (in raw units) between two
// sqrt prices for the given liquidity. Prices are sqrtPriceX96 / Q96.
func GetAmount0ForLiquidity(liq, sqrtPriceA, sqrtPriceB *F128) *F128 {
	result := &F128{}
	C.GetAmount0ForLiquidity(&sqrtPriceA.value, &sqrtPriceB.value, &liq.value, &result.value)
	return result
}

// GetAmount1ForLiquidity returns the token1 amount (in raw units) between two
// sqrt prices for the given liquidity. Prices are sqrtPriceX96 / Q96.
func GetAmount1ForLiquidity(liq, sqrtPriceA, sqrtPriceB *F128) *F128 {
	result := &F128{}
	C.GetAmount1ForLiquidity(&sqrtPriceA.value, &sqrtPriceB.value, &liq.value, &result.value)
	return result
}

// GetToken0TargetPrice returns the sqrt price reached after selling remaining
// raw token0 into liq without crossing a tick.
func GetToken0TargetPrice(liq, sqrtPrice, remaining *F128) *F128 {
	result := &F128{}
	C.GetToken0TargetPrice(&liq.value, &sqrtPrice.value, &remaining.value, &result.value)
	return result
}

// GetToken1TargetPrice returns the sqrt price reached after selling remaining
// raw token1 into liq without crossing a tick.
func GetToken1TargetPrice(liq, sqrtPrice, remaining *F128) *F128 {
	result := &F128{}
	C.GetToken1TargetPrice(&liq.value, &sqrtPrice.value, &remaining.value, &result.value)
	return result
}

// GetSqrtPriceAtTick returns sqrt(1.0001^tick) in quad precision.
func GetSqrtPriceAtTick(tick int) *F128 {
	result := &F128{}
	C.GetSqrtPriceAtTick(C.int(tick), &result.value)
	return result
}
