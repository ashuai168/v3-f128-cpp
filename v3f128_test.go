package v3f128

import (
	"math"
	"math/big"
	"strings"
	"testing"
	"time"
)

const prec = 256

func bf(v float64) *big.Float { return new(big.Float).SetPrec(prec).SetFloat64(v) }

func add(a, b *big.Float) *big.Float { return new(big.Float).SetPrec(prec).Add(a, b) }
func sub(a, b *big.Float) *big.Float { return new(big.Float).SetPrec(prec).Sub(a, b) }
func mul(a, b *big.Float) *big.Float { return new(big.Float).SetPrec(prec).Mul(a, b) }
func quo(a, b *big.Float) *big.Float { return new(big.Float).SetPrec(prec).Quo(a, b) }

// tickPrice matches the double precision tick price used inside the swap loop.
func tickPrice(tick int) *big.Float {
	return bf(math.Pow(1.0000499987500624960940234169938, float64(tick)))
}

func assertClose(t *testing.T, name string, got float64, want *big.Float) {
	t.Helper()
	assertWithin(t, name, got, want, 1e-12)
}

func assertWithin(t *testing.T, name string, got float64, want *big.Float, tol float64) {
	t.Helper()
	w, _ := want.Float64()
	if diff := math.Abs(got-w) / math.Abs(w); diff > tol {
		t.Fatalf("%s: got %.18g, want %.18g (rel diff %g)", name, got, w, diff)
	}
}

func TestF128KeepsQuadPrecision(t *testing.T) {
	got := One.Div(FromFloat64(3)).String()
	if want := "0.333333333333333333333333333333333"; !strings.HasPrefix(got, want) {
		t.Fatalf("1/3 = %s, want prefix %s", got, want)
	}
}

// Pool layout shared by the swap tests:
//
//	[-600, 600) liquidity l1, [60, 600) liquidity l2, current tick 0, sqrtPrice 1.
//
// token0 has 18 decimals and token1 has 6, so a swapped direction or scale
// would change the result by orders of magnitude.
var (
	d0 = 1e18
	d1 = 1e6
	l1 = 1e20
	l2 = 3e20
)

func newPool(t *testing.T) *LiqNet {
	t.Helper()
	net := NewLiqNet(FromFloat64(d0), FromFloat64(d1), 60)
	t.Cleanup(net.Free)
	net.SetLiquidityNets([]TickLiquidity{
		{Tick: 600, LiquidityNet: FromFloat64(-(l1 + l2))},
		{Tick: -600, LiquidityNet: FromFloat64(l1)},
		{Tick: 60, LiquidityNet: FromFloat64(l2)},
	})
	return net
}

func TestSwapToken0ForToken1WithinRange(t *testing.T) {
	net := newPool(t)
	amountIn := 1.0
	got := net.Swap(false, 0, FromFloat64(amountIn), FromFloat64(l1), One, 20)

	// The target price stays above tick -600, so no tick is crossed.
	L, in := bf(l1), bf(amountIn*d0)
	target := quo(L, add(L, in))
	want := quo(mul(L, sub(bf(1), target)), bf(d1))
	assertClose(t, "token0->token1", got, want)
}

// expectedCrossing returns the token0 output for a token1 input that crosses
// tick 60 and stops inside [60, 600).
func expectedCrossing(amountIn float64, tickLimit int) *big.Float {
	p60 := tickPrice(60)
	L1 := bf(l1)
	in1 := mul(L1, sub(p60, bf(1)))
	out := quo(mul(L1, sub(p60, bf(1))), p60)
	if tickLimit == 1 {
		return quo(out, bf(d0))
	}
	L := bf(l1 + l2)
	target := add(p60, quo(sub(bf(amountIn*d1), in1), L))
	out = add(out, quo(mul(L, sub(target, p60)), mul(target, p60)))
	return quo(out, bf(d0))
}

func TestSwapToken1ForToken0CrossesTick(t *testing.T) {
	net := newPool(t)
	amountIn := 2e12 // whole token1 (2e18 raw); crosses tick 60 but not tick 600
	got := net.Swap(true, 0, FromFloat64(amountIn), FromFloat64(l1), One, 20)
	assertClose(t, "token1->token0", got, expectedCrossing(amountIn, 20))
}

func TestSwapStopsAtTickLimit(t *testing.T) {
	net := newPool(t)
	amountIn := 2e12
	got := net.Swap(true, 0, FromFloat64(amountIn), FromFloat64(l1), One, 1)
	assertClose(t, "tickLimit=1", got, expectedCrossing(amountIn, 1))
}

func TestUpdateLiquidityBuildsSameNet(t *testing.T) {
	net := NewLiqNet(FromFloat64(d0), FromFloat64(d1), 60)
	t.Cleanup(net.Free)
	net.UpdateLiquidity(-600, 600, FromFloat64(l1))
	// Reuses tick 600 and inserts tick 60.
	net.UpdateLiquidity(60, 600, FromFloat64(l2))

	amountIn := 2e12
	got := net.Swap(true, 0, FromFloat64(amountIn), FromFloat64(l1), One, 20)
	assertClose(t, "updated net", got, expectedCrossing(amountIn, 20))

	dump := net.String()
	for _, want := range []string{"tickLength:3", "tick:-600", "tick:60,", "tick:600,", "startTick:-600, endTick:600"} {
		if !strings.Contains(dump, want) {
			t.Fatalf("String() missing %q:\n%s", want, dump)
		}
	}
}

// With no initialized ticks the swap stops at the adjacent tickSpacing
// boundary: floor(tick/spacing)*spacing below the price, the next multiple
// above it. Negative ticks and ticks one below a boundary used to round to the
// wrong side.
func TestSwapEmptyNetStopsAtAdjacentBoundary(t *testing.T) {
	cases := []struct {
		name     string
		t1t0     bool
		tick     int
		boundary int
	}{
		{"token0 in, positive tick", false, 30, 0},
		{"token0 in, negative tick", false, -30, -60},
		{"token1 in, negative tick", true, -30, 0},
		{"token1 in, tick below boundary", true, 59, 60},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			net := NewLiqNet(FromFloat64(d0), FromFloat64(d1), 60)
			t.Cleanup(net.Free)

			// Large enough input to reach the boundary in either direction.
			amountIn := 1.0
			if tc.t1t0 {
				amountIn = 1e12
			}
			p := tickPrice(tc.tick)
			pb := tickPrice(tc.boundary)
			sqrtPrice := FromString(p.Text('g', 40))
			got := net.Swap(tc.t1t0, tc.tick, FromFloat64(amountIn), FromFloat64(l1), sqrtPrice, 20)

			L := bf(l1)
			var want *big.Float
			if tc.t1t0 {
				want = quo(quo(mul(L, sub(pb, p)), mul(pb, p)), bf(d0))
			} else {
				want = quo(mul(L, sub(p, pb)), bf(d1))
			}
			// The price difference to an adjacent boundary is tiny, so the few-ulp gap
			// between Go math.Pow and C pow is amplified; the boundary bugs this
			// guards against are off by 1e-3 or more.
			assertWithin(t, tc.name, got, want, 1e-9)
		})
	}
}

// A swap that ends inside the current range must stop there instead of walking
// the remaining initialized ticks. Walking keeps the output unchanged, so the
// test compares cost: with 200 initialized ticks on each side, tickLimit=1000
// must cost about the same as tickLimit=1.
func TestSwapEndingInRangeDoesNotWalkTicks(t *testing.T) {
	net := NewLiqNet(FromFloat64(1e18), FromFloat64(1e18), 60)
	t.Cleanup(net.Free)
	const L = 1e21
	for i := -200; i < 200; i++ {
		net.UpdateLiquidity(i*60, (i+1)*60, FromFloat64(L*(1+0.5*math.Sin(float64(i)))))
	}
	liq := FromFloat64(L * (1 + 0.5*math.Sin(0)))
	sqrtPrice := GetSqrtPriceAtTick(30)
	amountIn := FromFloat64(0.1) // ~3% of the range [0, 60)

	cost := func(isToken1ToToken0 bool, tickLimit int) (time.Duration, float64) {
		best := time.Duration(math.MaxInt64)
		var out float64
		for round := 0; round < 5; round++ {
			start := time.Now()
			for i := 0; i < 500; i++ {
				out = net.Swap(isToken1ToToken0, 30, amountIn, liq, sqrtPrice, tickLimit)
			}
			best = min(best, time.Since(start))
		}
		return best, out
	}

	for _, dir := range []bool{false, true} {
		one, outOne := cost(dir, 1)
		all, outAll := cost(dir, 1000)
		if outOne != outAll {
			t.Fatalf("isToken1ToToken0=%v: output depends on tickLimit: %.17g vs %.17g", dir, outOne, outAll)
		}
		if ratio := float64(all) / float64(one); ratio > 3 {
			t.Fatalf("isToken1ToToken0=%v: tickLimit=1000 costs %.1fx tickLimit=1 (%v vs %v per 500 swaps); the loop walks ticks after the input is used up",
				dir, ratio, all, one)
		}
	}
}
