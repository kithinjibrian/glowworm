## FEATURE: Random order and random picks: `permutation`, `shuffle` and `choice`

## OBJECTIVE

A caller puts numbers or an array's rows in random order, or picks values at random from an array, with or without putting them back. These complete random arrays for what people do next: splitting data into training and test sets, resampling, and sampling without repeats. As with `uniform`, the randomness is the caller's seeded `Rng`, so the same seed gives the same order.

```lugha
let mut rng = random.seeded(42);
gw.permutation(mut rng, 5)?                    // the numbers 0 to 4 in random order, e.g. array([3, 0, 4, 1, 2])

let m = gw.reshape(gw.arange(0, 12, 1)?, [3, 4])?;
gw.shuffle(mut rng, m, 0)?                     // m's three rows in random order; m unchanged
gw.choice(mut rng, m, [2], 0, false)?          // two different rows of m, shape [2, 4]
gw.choice(mut rng, gw.arange(0, 6, 1)?, [3, 3], 0, true)?
                                               // a 3×3 array of values from 0..6, repeats allowed

gw.choice(mut rng, m, [5], 0, false)           // Err(BadDistribution("can't choose 5 of 3 without replacement"))
```

## CONTEXT

- Read first: `src/sampling.la` (`uniform`, `integers`, `BadDistribution`), `src/indexing.la` (`take`), and the design's section "Random arrays".
- Changes `src/sampling.la`, `src/lib.la`, `docs/design.md` and `CHANGELOG.md`; adds `test/shuffle_test.la`.
- The design rules this builds:
  - **The randomness is a caller's `Rng`, passed as `mut`**: the same seed gives the same results, and each call moves the generator on.
  - **Parameters that make no distribution are `BadDistribution`**, refused before anything is drawn.
  - **Operations give new arrays**: `a` is never changed.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`permutation(mut rng, n)`**: a 1-D `i64` array of `0..n` in random order, every order equally likely. `n == 0` gives an empty array.
- **`shuffle<T>(mut rng, a, axis)`**: a new array of `a`'s shape with the subarrays along `axis` in random order, every order equally likely, as NumPy's `permutation(a, axis)` gives. It is `take(a, permutation(len), axis)`.
- **`choice<T>(mut rng, a, shape, axis, replace)`**: picks positions along `axis` and gives `take(a, picks, axis)`. So the result's shape is `a`'s axes before `axis`, then `shape`, then `a`'s axes after `axis`, as NumPy's `choice(a, size, replace, axis=axis)` gives.
  - With `replace`, each pick is any position, every one equally likely.
  - Without `replace`, the picks are all different, every ordered set of them equally likely.
- **The draws use Fisher–Yates**, from `rng.below`:
  - `permutation` does the full shuffle.
  - `choice` without `replace` does the first `k` steps of it, where `k` is the number of picks.
  - `choice` with `replace` makes one `below` per pick.
  - The draws, and so the results, are fixed by the algorithm, so they stay the same from one version to the next.
- **Errors**, before anything is drawn, so a refused call leaves the `Rng` where it was:
  - `permutation`: `NegativeDimension([n])` when `n < 0`;
  - `shuffle` and `choice`: `AxisOutOfRange` when `axis` isn't one of `a`'s, a 0-D `a` included;
  - `choice`: `NegativeDimension` and `ShapeTooLarge` for `shape`, as `full`;
  - `choice` without `replace`: `BadDistribution` when there are more picks than the axis's length;
  - `choice` with `replace`: `BadDistribution` when the axis is empty and any pick is asked for.
- Export the three functions; a doc comment each; update the design and the changelog.

### Must NOT Do

- **No weights** (NumPy's `p`): each position is equally likely. Weighted picks can be a later piece.
- **No in-place shuffle**: glowworm's operations give new arrays, as Lugha's own `rng.shuffle(xs)` does.
- **No `permuted`** (each lane shuffled on its own), and no integer `a` standing for `arange(a)` as NumPy's `choice(5, …)` allows: `permutation` and `integers` cover those.

## DESIGN

In `src/sampling.la`, beside `uniform`, which stays under 300 lines.

- **A package helper, `fisher_yates(mut rng, n, k)`**, gives the first `k` positions of a random order of `0..n`: for `i` in `0..k`, swap position `i` with `i + rng.below(n - i)`.
  - `permutation(n)` is `fisher_yates(n, n)`.
  - `choice` without replacement is `fisher_yates(len, picks)`, reshaped to `shape`.
- **`choice` with replacement** draws `rng.below(len)` per pick.
- **`shuffle` and `choice`** pass their positions to `take`, which already handles every axis and shape. Its errors can't arise here, since the positions are in range.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5's `Generator`:

- **`shuffle` gives a new array**, as Lugha's `rng.shuffle(xs)` does, where NumPy's `shuffle` changes its argument. glowworm's operations never change their inputs, so this is NumPy's `permutation(a, axis)` under the name a Lugha programmer expects.
- **`axis` and `replace` are parameters, every one written out**, as Lugha has no defaults. `choice` follows NumPy's `axis` rule for the result's shape, so picking rows of a matrix gives rows.
- **`permutation(-1)` is refused**, where NumPy gives an empty array (it is `arange(-1)` shuffled). A negative count is a caller's mistake, and glowworm reports bad input rather than guessing.
- **Our own Fisher–Yates, not Lugha's `rng.shuffle`**: one algorithm serves `permutation` and `choice` without replacement. `choice` with `k` picks then costs `k` draws, not `n`, and the draws don't depend on how `std.random` shuffles.
- **`BadDistribution` for impossible picks**, reusing the error for parameters that make no distribution. Its reason reads as NumPy's: "can't choose 5 of 3 without replacement", "can't choose from an axis of length 0".
- **No NumPy goldens**: the generators differ. Tests check the rules, with fixed seeds.

## TESTS

In `test/shuffle_test.la`, every test with a fixed seed:

- [ ] `permutation(n)` holds each of `0..n` once; `permutation(0)` is empty; over 6 000 permutations of 3, each of the 6 orders comes up 900 to 1 100 times.
- [ ] `shuffle` along axis 0 and axis 1 of a `[3, 4]` array keeps each row (or column) whole and the same multiset of them; `a` is unchanged; the same seed gives the same result.
- [ ] `choice` without `replace` gives different rows, shape `[2, 4]` from `[3, 4]` along axis 0; `[3, 2]` along axis 1; all of an axis gives a reordering.
- [ ] `choice` with `replace` of shape `[3, 3]` from a 1-D array gives values from it; shape `[]` gives one pick with the axis dropped; picks from a length-1 axis are all the same.
- [ ] Over many picks with `replace`, each of 6 values comes up 900 to 1 100 times in 6 000.
- [ ] Each error listed, and the `Rng` unmoved after one; `choice` of 0 picks from an empty axis is fine.

## ACCEPTANCE

- [ ] `permutation`, `shuffle` and `choice` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
