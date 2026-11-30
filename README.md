# v3-f128

Uniswap V3 exact-input swap quotes in Go, computed in C++ with GCC
`__float128` (quad precision) through cgo.

The pool's initialized ticks live in C++ memory and a quote walks them in a
loop without Go allocations. Results are floating-point approximations
intended for searching and ranking routes, not for building exact on-chain
amounts.

## Requirements

- Linux on x86_64
- GCC/G++ with `libquadmath` (for example `build-essential` on Debian/Ubuntu)
- Go 1.21+ with cgo enabled

`__float128` and `libquadmath` are not available with Clang on macOS or on
arm64, so the package does not build there.

## Install

```sh
go get github.com/jessson/v3-f128-cpp
```

cgo compiles the C++ sources with the package. No separate shared library is
needed.

## Usage

```go
import v3 "github.com/jessson/v3-f128-cpp"

// 10^decimals of token0 and token1.
d0 := v3.FromString("1000000000000000000")
d1 := v3.FromString("1000000")

net := v3.NewLiqNet(d0, d1, 60) // tickSpacing 60
defer net.Free()

// Initialized ticks and liquidityNet from the pool's ticks(tick).
net.SetLiquidityNets([]v3.TickLiquidity{
    {Tick: -600, LiquidityNet: v3.FromString("100000000000000000000")},
    {Tick: 600, LiquidityNet: v3.FromString("-100000000000000000000")},
})

// Keep the net in sync with Mint/Burn events (negative delta for Burn).
net.UpdateLiquidity(-120, 120, v3.FromString("5000000000000000000"))

// Current pool state from slot0() and liquidity().
sqrtPrice := v3.FromString(sqrtPriceX96.String()).Div(v3.Q96)
liquidity := v3.FromString(poolLiquidity.String())

// Sell 1.5 token0 (fee already deducted) for token1, crossing at most 20
// initialized ticks.
fee := 0.003
amountIn := v3.FromFloat64(1.5 * (1 - fee))
out := net.Swap(false, currentTick, amountIn, liquidity, sqrtPrice, 20)
```

## Conventions

| Input | Meaning |
|---|---|
| `amountIn` | Whole tokens (not raw units), fee already deducted |
| `tick` | Current tick from `slot0()` |
| `liquidity` | Active liquidity from `liquidity()`, raw |
| `sqrtPrice` | `sqrtPriceX96 / 2^96` |
| `isToken1ToToken0` | `false` sells token0 for token1 (price moves down) |
| `tickLimit` | Maximum number of initialized ticks to cross |

`Swap` returns the output in whole tokens.

## Precision and limitations

- All accumulation uses `__float128`, so small swaps against deep liquidity
  and large `liquidityNet` cancellations keep their precision.
- Tick prices inside the swap loop are computed with double precision `pow`.
  Their relative error grows with `|tick|`: about 4e-15 near tick 0, 2.5e-11
  at `|tick|` = 200000 and 1e-10 at 800000. `GetSqrtPriceAtTick` provides the
  full quad precision value.
- The quote does not apply the pool fee. Deduct it from `amountIn` first.
- The quote stops after `tickLimit` initialized ticks even if input remains,
  so it undercounts output for swaps that cross more ticks.
- `Swap` only reads the net and may run concurrently. `SetLiquidityNets`,
  `UpdateLiquidity` and `Free` must not run concurrently with any other call
  on the same `LiqNet`.
- A `LiqNet` holds C++ memory that the Go garbage collector does not track;
  call `Free` when it is no longer needed.

## Performance

x86-64 has no hardware binary128 arithmetic, so every `__float128` operation
is a libgcc software routine; AVX-512 does not help. Measured on an AMD Ryzen
9 9950X, single thread, selling token0 into a pool with an initialized tick
every 60 ticks:

| | v3-f128 | Exact `uint256` Go port of SwapMath/TickMath |
|---|---|---|
| Swap inside the current range | ~270 ns | ~600 ns |
| Swap crossing ~30 initialized ticks | ~7.3 µs | ~12.2 µs |
| Per crossed tick | ~235 ns | ~385 ns |

One cgo call costs about 40 ns of this. The `uint256` port used for
comparison allocates on every step; an allocation-free exact implementation
would narrow the gap. A plain `float64` version of the same loop is about 8x
faster per tick, but loses precision when it subtracts nearly equal prices or
liquidities.

## Test

```sh
go test ./...
```

## License

MIT
