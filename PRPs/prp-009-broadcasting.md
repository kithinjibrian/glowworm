## FEATURE: Broadcast arrays of different shapes: `broadcast_shapes`, `broadcast_to`, and `zip_with` on shapes that broadcast

## OBJECTIVE

A caller combines arrays whose shapes differ but are compatible, as NumPy and the array API standard define it: shapes are lined up from the last axis, and each pair of lengths must be equal or one of them 1, which is repeated to match.

```lugha
gw.broadcast_shapes([[2, 3], [3]])?               // [2, 3]
gw.broadcast_shapes([[8, 1, 6, 1], [7, 1, 5]])?   // [8, 7, 6, 5]
gw.broadcast_shapes([[2, 1], [8, 4, 3]])          // Err(ShapeMismatch([2, 1], [8, 4, 3]))

let row = gw.arange(0, 3, 1)?;                    // array([0, 1, 2])
gw.broadcast_to(row, [2, 3])?                     // array([[0, 1, 2],
                                                  //        [0, 1, 2]])
gw.broadcast_to(row, [3, 1])                      // Err(CantBroadcastTo([3], [3, 1]))

let col = gw.reshape(gw.arange(0, 20, 10)?, [2, 1])?;   // [[0], [10]]
gw.zip_with(col, row, fun(x, y) = x + y)?         // array([[ 0,  1,  2],
                                                  //        [10, 11, 12]])
gw.zip_with(row, gw.zeros<i64>([2])?, fun(x, y) = x + y)
                                                  // Err(ShapeMismatch([3], [2])):
                                                  // "shapes [3] and [2] can't be broadcast together"
```

## CONTEXT

- Read first: `src/elementwise.la`, `src/manip.la`, `src/array.la`, `src/error.la`, `test/elementwise_test.la`, and the design's sections "Arithmetic", "Views" and "Names".
- Adds `src/broadcast.la` and `test/broadcast_test.la`; changes `src/elementwise.la`, `src/error.la`, `src/lib.la`, `test/elementwise_test.la` and `test/error_test.la`.
- The design rules this builds:
  - **Two arrays of different shapes are combined by broadcasting, as the array API standard defines it.** Shapes that can't be broadcast are an error naming both.
  - **Until views exist, every broadcast copies values.**
  - **Every way to make an array refuses the same shapes**, through `check_shape`.
  - **Names follow the array API standard**: `broadcast_to(x, shape)`, and NumPy's `broadcast_shapes`.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun broadcast_shapes(shapes: i64[][]): Result<i64[], ArrayError>`: the shape all of `shapes` broadcast to. Shorter shapes are padded with 1s on the left; on each axis, lengths must be equal or 1, and the result takes the one that isn't 1 (so 0 with 1 gives 0, but 0 with 3 is refused). No shapes give `[]`. Two shapes that can't be broadcast are `ShapeMismatch(the shape so far, the next shape)`. A result too large to count, such as `[2^32, 1]` with `[1, 2^32]`, is `ShapeTooLarge(result)`.
- `public fun broadcast_to<T>(a: NdArray<T>, shape: i64[]): Result<NdArray<T>, ArrayError>`: `a`'s values repeated to fill `shape`. `a`'s shape must broadcast to `shape` exactly: `shape` keeps its own lengths, and `a` may only add 1s. A `shape` with a negative or too large dimension is refused through `check_shape`; one `a` can't be broadcast to is `CantBroadcastTo(a's shape, shape)`.
- `zip_with` broadcasts: its result has the broadcast shape of `a` and `b`, and each value is `f` of the values of `a` and `b` that the index lands on. Shapes that can't be broadcast are `ShapeMismatch(a's shape, b's shape)`.
- `ShapeMismatch`'s message becomes `"shapes [3] and [2] can't be broadcast together"`.
- A new variant `CantBroadcastTo(i64[], i64[])`, holding the array's shape and the shape asked for: `"shape [3] can't be broadcast to [3, 1]"`.
- Export `broadcast_shapes` and `broadcast_to`; doc comments on them, the variant, and `zip_with`'s new behaviour; add them to the changelog.

### Must NOT Do

- Don't add arithmetic: the next PRP.
- Don't add views or strides: `broadcast_to` copies, as the design says until views exist. Broadcasting a small array to a huge shape allocates the huge one.
- Don't change `map`.

## DESIGN

`src/broadcast.la` holds `broadcast_shapes`, `broadcast_to` and one package-visible helper, `broadcast_positions(from: i64[], to: i64[]): i64[]`. For every index of `to` in row-major order, it gives the flat position in an array of shape `from` that the index lands on: `from`'s axes line up with `to`'s last ones, and an axis of length 1 always contributes position 0. It walks `to`'s indexes with a counter that steps the last axis first, adding `from`'s row-major stride on axes that aren't 1, so it never multiplies out a whole index.

`broadcast_to` is `trusted(shape, positions.map(fun(p) = values[p]))`. `zip_with` gets the broadcast shape from `broadcast_shapes([a.shape(), b.shape()])` and reads both arrays through their positions; when the shapes are already equal, it keeps today's direct pairing, which needs no positions.

The positions list costs one `i64` per value of the result. That is the simple, correct form; the design's walker that avoids it comes with the performance work after v1.

## CALLS MADE IN DISCOVERY

Behaviour was checked against NumPy 2.5.5 in a scratch environment.

- **`broadcast_shapes` takes a list of shapes** (`[[2, 3], [3]]`): Lugha has no variable argument count, and a list allows any number, as NumPy's does. Alternative: two shapes only.
- **`ShapeMismatch` is kept and its message changed**, as the map-and-zip_with PRP planned, so callers matching on it don't break. With more than two shapes, it holds the shape broadcast so far and the shape that didn't fit, which says where things went wrong.
- **`broadcast_to` gets its own variant**, `CantBroadcastTo`: it is one-way (`[3]` to `[3, 1]` fails, though the two broadcast together to `[3, 3]`), so "can't be broadcast together" would mislead.
- **The broadcast result is checked to be countable.** Two valid shapes can broadcast to one whose size overflows `i64`; NumPy refuses it too.
- **`broadcast_to` copies, and `zip_with` reads through positions**, not through a shared walker module yet: one helper serves both, and the walker can replace it without changing what callers see.

## TESTS

In `test/broadcast_test.la`:

- [ ] `broadcast_shapes` on the array API's examples: `[8, 1, 6, 1]` with `[7, 1, 5]` gives `[8, 7, 6, 5]`; `[2, 3]` with `[3]`; `[2, 1]` with `[1, 3]`; `[]` with `[2, 3]`.
- [ ] `broadcast_shapes` of three shapes, of one, and of none (`[]`).
- [ ] `broadcast_shapes` with 0: `[0]` with `[1]` gives `[0]`; `[0]` with `[3]` is refused.
- [ ] `broadcast_shapes` refuses `[2, 1]` with `[8, 4, 3]`, and `[2, 3]` with `[3, 2]`, as `ShapeMismatch`.
- [ ] `broadcast_shapes` refuses `[4294967296, 1]` with `[1, 4294967296]` as `ShapeTooLarge`.
- [ ] `broadcast_to` of `[3]` to `[2, 3]` and to `[0, 3]`, of a 0-D array to `[2, 2]`, and of `[2, 1]` to `[2, 3]` (repeating along the last axis).
- [ ] `broadcast_to` refuses `[3]` to `[3, 1]`, to `[1]`, and `[2, 3]` to `[3]`, as `CantBroadcastTo`; and `[-1]` as `NegativeDimension`.
- [ ] `broadcast_to` leaves the original unchanged.

In `test/elementwise_test.la`:

- [ ] `zip_with` of `[2, 1]` and `[3]` gives the `[2, 3]` table of sums.
- [ ] `zip_with` of a 0-D array with a `[2, 3]` one, in both orders.
- [ ] `zip_with` refuses `[3]` with `[2]`; the earlier test of `[2, 3]` with `[3, 2]` and `[6]` still refuses both.
- [ ] Equal shapes still give the same result as before.

In `test/error_test.la`:

- [ ] `ShapeMismatch`'s new message and `CantBroadcastTo`'s.

## ACCEPTANCE

- [ ] `broadcast_shapes`, `broadcast_to` and `zip_with` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
