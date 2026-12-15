## FEATURE: Print float arrays as NumPy does

## OBJECTIVE

A float array prints exactly as NumPy prints it: at most 8 decimals, trailing zeros trimmed, decimal points lined up, and scientific notation when the values span too wide a range. Arrays of other types print as before.

```lugha
gw.linspace(0.0, 1.0, 5)?          // array([0.  , 0.25, 0.5 , 0.75, 1.  ])
gw.sqrt(gw.linspace(0.0, 1.0, 5)?) // array([0.        , 0.5       , 0.70710678, 0.8660254 , 1.        ])
gw.from([3], [-1.5, 2.0, -0.0])?   // array([-1.5,  2. , -0. ])
gw.from([2], [1.5e10, 2.0])?       // array([1.5e+10, 2.0e+00])
gw.from([2], [0.001, 2.0])?        // array([1.e-03, 2.e+00]): the range is over 1000
gw.from([4], [inf, -inf, nan, 1.5])?   // array([ inf, -inf,  nan,  1.5])
gw.from([], [0.5])?                // array(0.5)
gw.from([2, 2], [1.5, -2.0, 0.25, 10.0])?
                                   // array([[ 1.5 , -2.  ],
                                   //        [ 0.25, 10.  ]])
gw.from([2], [1, 2])?              // array([1, 2]): integers unchanged
```

## CONTEXT

- Read first: `src/format.la`, `src/array.la` (its `Display` impl), `src/scalar.la` (`add_up`, a default method a type replaces), and the design's section "Printing".
- Changes `src/format.la`, `src/scalar.la` (or a new `src/print.la`, see Design), `src/array.la`, `src/lib.la`, `docs/design.md`, and the expected text of every test that prints a float array; adds `test/float_print_test.la`.
- The design rules this builds:
  - **Arrays print as NumPy prints them**, so a user can compare the two by eye and tests can take NumPy's output as their expected text.
  - **Floats follow IEEE 754**: `inf`, `-inf`, `nan` and `-0.` print as NumPy prints them.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- Float arrays print by NumPy's default rules (precision 8, `floatmode='maxprec'`, `suppress=False`), judged over the values printed (the edges, when the array is shortened):
  - **Scientific or not:** scientific when, among the finite non-zero values, the largest absolute value is at least `1e8`, the smallest is below `1e-4`, or the largest is more than 1000 times the smallest. Otherwise positional.
  - **Positional:** each value with the fewest decimals that give it back exactly, but at most 8, rounded from its exact binary value with ties to even; trailing zeros trimmed down to the decimal point (`1.`). Values are padded on the left to the widest whole part and on the right with spaces to the widest fraction, so the points line up.
  - **Scientific:** each mantissa with the fewest digits after the point that give it back, at most 8, then all padded with zeros to the most any has; exponents signed, with at least 2 digits, padded with zeros to the longest (`1.e+300`, `-1.e-300`); padded on the left to the widest whole part.
  - **Non-finite values** print as `inf`, `-inf` and `nan`, right-aligned to the width of the others, the width growing if they need it; NaN prints `nan`, as NumPy prints it, no longer Lugha's `NaN`.
  - **Negative zero** prints `-0.`.
  - **0-D** arrays use the same rules on their one value: `array(0.5)`, `array(1.)`, `array(1.e+10)`, `array(nan)`.
- Arrays of `i64`, `bool`, `string` and callers' types print as before.
- A new `public interface Printable` with a parent `Display` and a default method, `show_values(values: Self[]): string[]`, printing each value with its `Display`. glowworm implements it for `i64`, `bool` and `string` with the default, and for `f64` with NumPy's rules. `NdArray<T>` prints when `T: Printable`.
- Every test that prints a float array expects NumPy's text, which the tests can now take from NumPy itself.
- Export `Printable`; update the design; add it to the changelog, flagging that a caller's own element type needs `impl gw.Printable for T {}` to print in an array.

### Must NOT Do

- No wrapping of long lines: the next PRP.
- No `dtype=` on empty arrays (NumPy prints `array([], dtype=float64)`): glowworm has no dtype names; empty arrays print as now.
- No print options (precision, suppress, threshold): NumPy's defaults are the only ones until a use asks.
- No change to how a single `f64` prints outside an array (`"{x}"`): that is Lugha's.

## DESIGN

**Choosing per type.** The printing code is one generic function, and Lugha can neither specialise an `impl` for `NdArray<f64>` nor test a value's type. So element types say how a list of their values prints, through `Printable.show_values`, which is given every value that will be printed at once, since the float format depends on all of them. The default prints each with `Display`; `f64` replaces it. This is how `Scalar.add_up` lets `f64` sum differently.

**Digits.** Lugha's precision formatting (`"{x:.8}"`) is exact and rounds ties to even, matching NumPy: a scratch run gave `0.00195312` for `1/512`, `0.12` for `0.125` and `0.38` for `0.375`, as NumPy does. Positional values take Lugha's shortest form (`"{x}"`) when it has at most 8 decimals, else `"{x:.8}"` with trailing zeros trimmed. Scientific mantissas take the shortest digits when there are at most 9 significant ones; else the value is formatted exactly, with enough decimals to hold all its digits, and rounded to 9 significant digits with ties to even, re-normalising when rounding carries (`9.999999999e7` becomes `1.0e8`).

**Width.** `format.la` first picks the values to print (all of them, or the edges), asks `T.show_values` for their text, then lays the array out as now: each text right-aligned to the widest. The float texts arrive already equal in width, so lining up points needs nothing more.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **A `Printable` interface with a default, not guessing from the printed text.** Telling a float from its `Display` (looking for a `.`) would misprint a caller's type that prints like a float. The interface is explicit; its cost is one line, `impl gw.Printable for Cents {}`, for a caller's own element type, flagged in the changelog.
- **`nan`, not `NaN`**: NumPy prints `nan`, and the design follows NumPy's printing.
- **NumPy's rules are judged over the printed values only**, as NumPy does for a shortened array.
- **`Printable` lives beside `Scalar` and `Float` in `scalar.la`** if it stays under 200 lines; otherwise in its own `print.la`, which `format.la` uses.

## TESTS

In `test/float_print_test.la`, each expected text taken from NumPy:

- [ ] Positional: the objective's cases, `[1/3, 2/3]`, `[0.123456789, 1.0]`, `[1.0, 2.0, 3.0]`, `[0.0, -0.0]`.
- [ ] Ties: `[1/512, 1.0]` gives `0.00195312`.
- [ ] Scientific by each trigger: largest at least `1e8`, smallest below `1e-4`, range over 1000; `[99999999.0, 1.0]`, `[123456789.0, 0.5, 0.001]`, `[1e300, -1e-300]`.
- [ ] Non-finite values in positional and in scientific arrays, an array of only `nan`, and one of `inf` and `nan`.
- [ ] 0-D arrays: `0.5`, `1.0`, `nan`, `1e10`, `1/3`.
- [ ] A 2-D array lines up its points across rows.
- [ ] A shortened float array (over 1000 values) chooses its format from the printed edges only.
- [ ] Integer, `bool` and `string` arrays print as before; a caller's own type prints with an empty `impl gw.Printable`.

Every existing test printing a float array is updated to NumPy's text.

## ACCEPTANCE

- [ ] Float arrays print as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
