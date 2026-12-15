## FEATURE: Wrap long printed lines at 75 characters, as NumPy does

## OBJECTIVE

A long row of values wraps onto more lines, each indented under the first value, so a printed array stays within 75 characters wide and reads exactly as NumPy prints it.

```lugha
gw.arange(0, 30, 1)?
// array([ 0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15, 16,
//        17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29])

gw.reshape(gw.arange(0, 60, 1)?, [2, 30])?
// array([[ 0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15,
//         16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29],
//        [30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45,
//         46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59]])

gw.sqrt(gw.map(gw.arange(0, 1200, 1)?, fun(v) = v.round<f64>()))
// array([ 0.        ,  1.        ,  1.41421356, ..., 34.59768778,
//        34.6121366 , 34.62657939], shape=[1200])
```

## CONTEXT

- Read first: `src/format.la` (`write_axis`, `widest`, the constants), `src/print.la`, and the design's section "Printing".
- Changes `src/format.la` and `docs/design.md`; adds `test/wrap_test.la`.
- The design rules this builds:
  - **Arrays print as NumPy prints them**, which includes wrapping at NumPy's default line width of 75.
  - **Printing keeps no settings**: the width is fixed at NumPy's default.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- Arrays print as NumPy 2.x's `repr` with default options, wrapping included; ported from NumPy's `_formatArray` and `_extendLine` and the placing of `shape=` in its array repr:
  - The usable width is 75, less 1 for the closing `)`; each axis opened takes 1 more for its `]`. Along the last axis, a value is added to the line if the line with it stays within the width less the room for its `,` or `]`; otherwise the line ends (trailing spaces trimmed) and the value starts a new one.
  - A new line starts indented past `array(` and the brackets open so far, so values line up under the first.
  - A value is never wrapped onto a new line when the line holds nothing yet but its indent: wrapping wouldn't help.
  - The `...` of a shortened axis is placed like a value.
  - Sub-arrays keep their own lines and blank lines between them, as now.
  - When the array ends with `, shape=[…]`, that goes on a new line, indented past `array(`, if it wouldn't fit on the last line within 75.
- Arrays that fit print as before; every existing printing test passes unchanged.
- The rules apply to every element type, since they work on the texts `Printable` gives.

### Must NOT Do

- No line-width option: NumPy's default, as for every other print rule.
- No change to how values are formatted or which are shown.
- No `dtype=` and no quotes around strings: glowworm prints neither, as now.

## DESIGN

`write_axis` becomes a port of NumPy's recursive `_formatArray`: it carries the indent for wrapped lines (`hanging`, starting at one space past `array(`) and the width left (`width`, starting at 74), each level adding a space to the indent and taking 1 from the width. Along the last axis it builds lines with NumPy's `_extendLine` rule: a word goes on the current line unless the line plus the word passes the width less `max(len(","), len("]"))`, and the line holds more than its indent. Outer axes join their sub-arrays with `,` and as many line breaks as axes below, as now. The finished text drops its first indent, which `array([` stands in for.

`show_array` then appends `, shape=[…]` after a shortened array, on the same line if the last line plus ` shape=[…])` fits in 75, else on a new line indented by `len("array(")`.

The texts from `Printable` are already padded to one width, so wrapping needs only their lengths.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5's output:

- **A port of NumPy's own algorithm**, not a simpler rule: the place each line breaks depends on its details (the `)` and `]` reserved, the separator's width, never wrapping a line that holds only its indent), and the goal is the same text as NumPy, which the tests take as expected.
- **`shape=` placement follows NumPy's repr**, written as glowworm writes shapes (`[1200]`, not `(1200,)`); NumPy's decision uses its own text's length, so for shapes whose two forms differ in length the break could differ: glowworm decides with its own text, the rule NumPy states.
- **Strings print unquoted**, as glowworm prints them now, so a string array's breaks follow glowworm's text, not NumPy's quoted one.

## TESTS

In `test/wrap_test.la`, each expected text from NumPy:

- [ ] `arange(0, 30)`, `arange(0, 25)` and `arange(0, 26)`: wrapping at the boundary.
- [ ] Eleven floats that fit on one line stay on it.
- [ ] A `[2, 30]` and a `[2, 2, 20]` array: rows wrap with the deeper indent, blank lines kept.
- [ ] A shortened `[2000]` and `[2, 1000]` array: `...` placed like a value.
- [ ] A shortened `[1200]` float array that wraps, with `shape=` on the last line.
- [ ] A shortened array whose `shape=` moves to a new line.
- [ ] Values each wider than half the line, `[10^17; 5]`: one or two per line.
- [ ] A value wider than the whole line stays on the first line, wrapping not helping.
- [ ] Every existing printing test passes unchanged.

## ACCEPTANCE

- [ ] Long arrays print as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
