## FEATURE: Random arrays: `uniform`, `normal` and `integers` drawn from a caller's `Rng`

## OBJECTIVE

A caller fills an array of any shape with random values: floats spread evenly between two bounds, floats from a normal distribution, or whole numbers in a range. The numbers come from an `Rng` (Lugha's `std.random`) that the caller makes and passes in. The same seed always gives the same arrays, so examples and tests are repeatable, and the library still needs no capability.

```lugha
import std.random;

let mut rng = random.seeded(42);
gw.uniform(mut rng, 0.0, 1.0, [2])?          // array([0.08386297, 0.37898025])
gw.normal(mut rng, 0.0, 1.0, [2, 3])?        // a 2×3 array of standard normal values
gw.integers(mut rng, 1, 7, [5])?             // five dice rolls, each 1 to 6

let mut again = random.seeded(42);
gw.uniform(mut again, 0.0, 1.0, [2])?        // array([0.08386297, 0.37898025]) again

gw.integers(mut rng, 3, 3, [2])              // Err(BadDistribution("low 3 must be below high 3"))
gw.normal(mut rng, 0.0, -1.0, [2])           // Err(BadDistribution("std -1.0 must not be negative"))
```

## CONTEXT

- Read first: `src/create.la` (`full`, `check_shape`), `src/error.la`, the design's section "Rules every part keeps", and `lughac skill library/numbers-time-random` (`std.random`).
- Changes `src/error.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `src/sampling.la` and `test/sampling_test.la`.
- The design rules this builds:
  - **Operations touch nothing outside themselves**: no `Entropy`, and no hidden global generator. The randomness is the `Rng` the caller passes, so the same `Rng` state always gives the same array.
  - **A bad input is a value**: bounds or a deviation that make no distribution are an error, never a panic, though `Rng.between` panics on them.
  - **Every public way to make an array checks its shape**, as `full` does.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`uniform(mut rng, low: f64, high: f64, shape)`**: floats in `[low, high)`, each `low + (high − low) × u` with `u` from `rng.uniform()`. `low == high` gives `low` everywhere, as NumPy does.
- **`normal(mut rng, mean: f64, std: f64, shape)`**: floats from the normal distribution with that mean and standard deviation, from `rng.normal`. `std == 0` gives `mean` everywhere.
- **`integers(mut rng, low: i64, high: i64, shape)`**: `i64`s in `low..high`, `high` left out, as NumPy's `Generator.integers` and Lugha's `rng.between` do, each value equally likely.
- **The values are drawn in row-major order.** So an array of shape `[2, 3]` holds the same six numbers as six arrays of shape `[1]` drawn in turn, and the `Rng` has moved past them all when the call returns.
- **`integers` covers every range of `i64`s**, `i64.MIN..i64.MAX` included.
- **The `Rng` is a `mut` parameter**, so the caller's generator moves on, and two calls give different arrays. The call says so: `gw.uniform(mut rng, …)`.
- **A new error `BadDistribution(reason)`**, refused before anything is drawn, so a refused call leaves the `Rng` where it was:
  - `uniform`: `low` or `high` not finite, `low > high`, or `high − low` overflowing to infinity;
  - `normal`: `mean` or `std` not finite, or `std < 0`;
  - `integers`: `low >= high`.
- **The shape is checked as `full` checks it**: `NegativeDimension` and `ShapeTooLarge`. A dimension of 0 gives an empty array and draws nothing; shape `[]` gives a 0-D array of one value.
- Export the three functions; a doc comment each; update the design and the changelog.

### Must NOT Do

- **No hidden or global generator**, and no `Entropy` parameter: a caller who wants new numbers each run makes `random.from_entropy(entropy)` themselves.
- **No promise of NumPy's numbers**: Lugha's generator isn't NumPy's PCG64, so the same seed gives different values. The promise is the same values for the same seed within glowworm and Lugha's `std.random`.
- **Not yet:** `shuffle`, `permutation`, `choice`, other distributions (exponential, binomial, …), or bounds given as arrays. Each can be a later piece.

## DESIGN

`src/sampling.la` holds the three functions. It's named so since a module can't share a name with an imported one, and callers already import `std.random` as `random`. Each function checks its parameters and shape, then fills a `T[]` of the shape's size, value by value, and returns `trusted(shape, values)`.

**`integers` and wide ranges.** Lugha's `rng.between(low, high)` overflows and panics when `high − low` is beyond `i64.MAX`, as a probe showed for `i64.MIN..i64.MAX`. So `integers` uses `between` only when `high.checked_sub(low)` fits. Otherwise the range holds more than half of all `i64`s, and it draws `rng.next_u64().truncate<i64>()`, every `i64` equally likely, until one lands in `low..high`. That needs fewer than two tries on average and keeps every value equally likely.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5's `Generator` and Lugha's `std.random`:

- **The caller's `Rng` as a `mut` parameter**, as NumPy's `Generator` is an object the caller makes once and draws from: `rng = np.random.default_rng(42); rng.uniform(0, 1, (2, 3))`. A seed parameter would hand back the same numbers on each call with the same seed, a trap. Returning a new `Rng` with each array would clutter every call. A probe showed a `mut` parameter moves the caller's generator on, and the call is marked `mut rng`, so it's plain where it changes.
- **NumPy's `Generator` names**: `uniform`, `normal`, `integers` (with `high` left out, the `Generator` default). The array API standard has no random functions to follow.
- **Bounds are parameters, not defaults**: Lugha has no default arguments, so `uniform(mut rng, 0.0, 1.0, shape)` is spelled out. A separate `random` for `[0, 1)` would be one more name for the same call.
- **Refusing `low > high` in `uniform`**, where NumPy calls the results "officially undefined" and gives values anyway: an error is clearer than undefined values. `low == high` is allowed, as NumPy allows it.
- **Refusing `std < 0` and non-finite parameters**, as NumPy refuses `scale < 0` and infinite ranges. Lugha's `rng.normal` would quietly flip a negative deviation's sign.
- **One error, `BadDistribution`, with the reason as text**: the faults differ between the three functions and hold floats, which other errors don't. A caller can only report them, not repair them.
- **Wide `integers` ranges drawn by glowworm**, since Lugha's `between` panics on them: by rejection, which stays unbiased.
- **No NumPy goldens in tests**: different generators. Tests check the rules instead, with seeded values, so they never flake.

## TESTS

In `test/sampling_test.la`, every test with a fixed seed:

- [ ] The same seed gives the same arrays; two calls on one `Rng` give different arrays; a `[2, 3]` array holds the same values as six `[1]` arrays drawn in turn.
- [ ] `uniform` values lie in `[low, high)`; `low == high` gives `low`.
- [ ] `integers` values lie in `low..high` and, over 6 000 rolls of a die, each face comes up 900 to 1 100 times. `i64.MIN..i64.MAX` works.
- [ ] `normal` over 10 000 values has a mean within 0.05 of `mean` and a deviation within 0.05 of `std`; `std == 0` gives `mean`.
- [ ] `BadDistribution` for each fault listed, and the `Rng` hasn't moved after one (the next draw matches a fresh `Rng`'s).
- [ ] Shape `[]` gives one value, a dimension of 0 gives an empty array and draws nothing, and a negative dimension is `NegativeDimension`.

## ACCEPTANCE

- [ ] `uniform`, `normal` and `integers` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
