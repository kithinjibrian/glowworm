## FEATURE: Weighted picks: `weighted_choice`, where each slice has its own chance

## OBJECTIVE

A caller picks slices of an array at random, each with its own weight, with or without putting them back, as NumPy's `choice(…, p=…)` does. Examples are simulating a loaded die, sampling classes in proportion to their sizes, or resampling by importance. Weights are any non-negative numbers: counts work as they are, without dividing by their total first.

```lugha
let mut rng = random.seeded(42);
let faces = gw.arange(1, 7, 1)?;
let loaded = gw.from([6], [1.0, 1.0, 1.0, 1.0, 1.0, 5.0])?;    // a six half the time
gw.weighted_choice(mut rng, faces, [10], 0, true, loaded)?      // ten rolls of the loaded die

let sizes = gw.from([3], [50.0, 30.0, 20.0])?;                  // counts, not chances
gw.weighted_choice(mut rng, gw.arange(0, 3, 1)?, [2], 0, false, sizes)?
                                                                // two different classes, by size

gw.weighted_choice(mut rng, faces, [2], 0, true, gw.from([2], [1.0, 1.0])?)
    // Err(BadDistribution("2 weights for an axis of length 6"))
```

## CONTEXT

- Read first: `src/sampling.la` (`choice`, `fisher_yates`, `axis_length`), and the design's section "Random arrays".
- Changes `src/sampling.la`, `src/lib.la`, `docs/design.md` and `CHANGELOG.md`; adds `test/weighted_test.la`.
- The design rules this builds:
  - **The randomness is a caller's `Rng`, passed as `mut`.**
  - **Parameters that make no distribution are `BadDistribution`**, refused before anything is drawn.
  - **`choice`'s shape rule**: `a`'s axes before `axis`, then `shape`, then those after.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`weighted_choice<T>(mut rng, a, shape, axis, replace, weights: NdArray<f64>)`** picks slices of `a` along `axis` and is shaped as `choice` is. Slice `i` is chosen with chance `weights[i]` divided by the total of the weights still in play.
  - With `replace`, every pick has the same chances.
  - Without `replace`, the picks are drawn one at a time, each from the slices not yet picked, as NumPy does. A slice with weight 0 is never picked.
- **Weights need not sum to 1.** They are divided by their total, so `[1, 1, 2]` and `[0.25, 0.25, 0.5]` give the same chances.
- **Errors**, all `BadDistribution`, refused before anything is drawn, after `axis` and `shape` are checked as `choice` checks them:
  - `weights` isn't one-axis, or its length isn't the axis's length;
  - a weight is negative, NaN or infinite, or their total is infinite;
  - picks are asked for and every weight is 0;
  - without `replace`, more picks than slices with a weight above 0.
- **Asking for no picks always works**, whatever the weights' values, so long as their shape fits.
- Export it; a doc comment; update the design and the changelog.

### Must NOT Do

- **No change to `choice`**: its calls stay as they are.
- **No weights for `permutation` or `shuffle`.**
- No other distributions.

## DESIGN

In `src/sampling.la`, beside `choice`. It will be about 300 lines.

- **With replacement:** build the running totals of the weights once. Each pick is a binary search for the first running total above `rng.uniform() × total`, as NumPy's `searchsorted(cdf, u, side="right")` does. A slice of weight 0 adds nothing to the running total, so no draw lands on it. If rounding puts the draw at the very top, the last slice with a weight above 0 is taken.
- **Without replacement:** each slice gets the key `ln(u) / w`, with `u` from `rng.uniform()` and `w` its weight, and the picks are the `k` largest keys, largest first. This is the method of Efraimidis and Spirakis (2006). It gives the picks, in order, with the same chances as drawing them one at a time and renormalising, in one pass of `n` draws and a sort, instead of `k` passes over the weights. A weight of 0 gives the key `-inf`, so it's never among the picks once the count is checked.
- The picks are passed to `take`, as `choice` does.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5's `choice(…, p=…)`:

- **A function of its own, `weighted_choice`**, rather than a `weights` parameter added to `choice`. Lugha has no defaults or overloading, so a new parameter would make every `choice` call pass a "no weights" value. It would also change a function that has just shipped.
- **Weights, not probabilities**: any non-negative weights, divided by their total, as Python's `random.choices(weights=…)` takes them. NumPy demands that `p` sum to 1 within a tolerance and refuses `[2, 1, 1, 0]`, which makes counts need dividing first and leaves tolerance to argue over. Probabilities that do sum to 1 work unchanged.
- **The weights are an `NdArray<f64>`**, so an array computed with glowworm (counts from `unique_counts`, scores) is passed straight in. Integer counts need converting to floats first, since glowworm doesn't mix element types.
- **Without replacement means drawn one at a time, as NumPy's chances are**, not a set chosen with chances fixed in advance, which has no simple rule.
- **Efraimidis–Spirakis keys** for that, rather than NumPy's loop, which draws, removes and redraws: same distribution, one pass. With replacement, the running totals and binary search are NumPy's own method.
- **`BadDistribution`, with NumPy's reasons in glowworm's words**, such as "weight -0.1 is negative" or "can't choose 3 of 2 slices with a weight above 0 without replacement". An empty request with all-zero weights is allowed, where NumPy refuses it because they don't sum to 1.

## TESTS

In `test/weighted_test.la`, every test with a fixed seed:

- [ ] With `replace` and weights `[1, 2, 3]`, 6 000 picks give each slice within 10% of 1 000, 2 000 and 3 000; a weight of 0 is never picked; weights ×4 give the same picks as the weights.
- [ ] Without `replace`, weights `[0, 1, 1, 0, 1]` and 3 picks give `1`, `2` and `4` in some order; the first of 2 picks from `[1, 2, 3]`, over 6 000 tries, follows the weights within 10%.
- [ ] Shapes as `choice`: `[2, 4]` from a `[3, 4]` array along axis 0, `[3, 2]` along axis 1, and a 0-D pick dropping the axis.
- [ ] Each error listed, with its reason; the `Rng` unmoved after one; no picks with all-zero weights is fine.
- [ ] `AxisOutOfRange` and `NegativeDimension` as `choice` gives them.

## ACCEPTANCE

- [ ] `weighted_choice` behaves as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
