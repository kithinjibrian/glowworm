## FEATURE: Change an array's shape without changing its values: `reshape`, `flatten`, `squeeze` and `expand_dims`

## OBJECTIVE

A caller gives an array a new shape holding the same values in the same row-major order: any shape of the same size, with one dimension left for glowworm to work out; flat; with length-1 axes taken out; or with one put in.

```lugha
let a = gw.arange(0, 6, 1)?;                // array([0, 1, 2, 3, 4, 5])
gw.reshape(a, [2, 3])?                      // array([[0, 1, 2],
                                            //        [3, 4, 5]])
gw.reshape(a, [3, -1])?                     // shape [3, 2]: -1 is worked out
gw.reshape(a, [4, -1])                      // Err(CantReshape([6], [4, -1]))
gw.reshape(a, [-1, -1])                     // Err(CantReshape([6], [-1, -1]))
gw.reshape(a, [2, -2])                      // Err(NegativeDimension([2, -2]))

let m = gw.reshape(a, [2, 3])?;
gw.flatten(m)                               // array([0, 1, 2, 3, 4, 5]), no Result

let b = gw.zeros<i64>([2, 1, 3, 1])?;
gw.squeeze(b, [1, 3])?                      // shape [2, 3]
gw.squeeze(b, [-1])?                        // shape [2, 1, 3]
gw.squeeze(b, [0])                          // Err(AxisNotLengthOne(0, [2, 1, 3, 1]))
gw.squeeze(b, [1, -3])                      // Err(RepeatedAxis([1, -3], [2, 1, 3, 1]))

gw.expand_dims(m, 0)?                       // shape [1, 2, 3]
gw.expand_dims(m, -1)?                      // shape [2, 3, 1]
gw.expand_dims(m, 3)                        // Err(AxisOutOfRange(3, [2, 3]))
```

## CONTEXT

- Read first: `src/array.la`, `src/create.la`, `src/error.la`, and the design's sections "What an array is", "Names" and "Views".
- Adds `src/manip.la` and `test/manip_test.la`; changes `src/array.la`, `src/error.la`, `src/lib.la` and `test/error_test.la`.
- The design rules this builds:
  - **Values are stored flat in row-major order**, so reshaping changes only the shape: the values and their order stay.
  - **Every way to make an array refuses the same shapes**, through `check_shape`.
  - **Names follow the array API standard**: `reshape(x, shape)`, `squeeze(x, axis)` and `expand_dims(x, axis)`.
  - **Until views exist, every reshape copies**; with Lugha's copy-on-write values, an array that only changes shape shares its values until one side is written to.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun reshape<T>(a: NdArray<T>, shape: i64[]): Result<NdArray<T>, ArrayError>`:
  - At most one entry may be `-1`; it becomes the size divided by the product of the others.
  - Any other entry below 0 is `NegativeDimension(shape)`, and a product too large to count is `ShapeTooLarge(shape)`, as `check_shape` gives them.
  - More than one `-1`, a `-1` beside a 0 dimension (any length would do), a size the others don't divide, or a size that doesn't match is `CantReshape(a's shape, shape)`.
- `public fun flatten<T>(a: NdArray<T>): NdArray<T>`: shape `[size]`; can't fail.
- `public fun squeeze<T>(a: NdArray<T>, axes: i64[]): Result<NdArray<T>, ArrayError>`: removes the named axes, each of length 1. A negative axis counts from the end. An axis outside the array is `AxisOutOfRange(axis, shape)`; one whose length isn't 1 is `AxisNotLengthOne(axis, shape)`; one named twice, however written, is `RepeatedAxis(axes, shape)`. `[]` removes nothing.
- `public fun expand_dims<T>(a: NdArray<T>, axis: i64): Result<NdArray<T>, ArrayError>`: inserts a length-1 axis at `axis` of the result, so `axis` may be from `-(ndim + 1)` to `ndim`; outside that is `AxisOutOfRange(axis, shape)`.
- Errors hold axes as the caller gave them. New variants and messages:
  - `CantReshape(i64[], i64[])`: `"can't reshape shape [6] into [4, -1]"`.
  - `AxisOutOfRange(i64, i64[])`: `"axis 3 is out of range for shape [2, 3]"`.
  - `AxisNotLengthOne(i64, i64[])`: `"axis 0 of shape [2, 1, 3, 1] can't be squeezed: its length isn't 1"`.
  - `RepeatedAxis(i64[], i64[])`: `"axes [1, -3] name one axis of shape [2, 1, 3, 1] twice"`.
- A package-visible `values()` method on `NdArray`, so `manip.la` can hand the same values to `trusted` with a new shape.
- Export the four functions; doc comments on them and the variants; add them to the changelog.

### Must NOT Do

- Don't accept other negative entries as unknown. NumPy treats any negative as `-1`; the array API says `-1`, and a `-2` is more likely a mistake than a request.
- Don't add `squeeze` with no axes (removing every length-1 axis): the array API requires the axes, and without default arguments it would be another function.
- Don't add views, `permute_dims` or `concat`: their own PRPs.

## DESIGN

`manip.la` takes `a.values()` and the new shape and calls `trusted`. No value is written, so Lugha's copy-on-write values mean the new array shares the old one's values: reshaping costs no copy until either array is written to, and then the other keeps its values.

`reshape` works out the `-1` before checking: the other entries go through `check_shape` (so `NegativeDimension` and `ShapeTooLarge` come first, as from every creator), then the `-1` is filled in, then the size is compared. A known product of 0 can't fix the `-1`, so NumPy refuses it, and so does glowworm.

Axes are turned non-negative by one package-visible helper, `normalize_axis(axis, ndim)`, which reductions and slicing will use too; it lives in `manip.la` until a second module needs it.

## CALLS MADE IN DISCOVERY

Behaviour was checked against NumPy 2.5.5 in a scratch environment.

- **`-1` only, not any negative**: see Must NOT Do.
- **`flatten` is kept, though the array API leaves it out** (it writes `reshape(x, [-1])`). It is short, common in NumPy, and can't fail, so it returns the array itself. Alternative: leave it to `reshape`.
- **One `CantReshape` variant for every shape that can't hold the values**, including two `-1`s and a `-1` beside a 0. The message shows both shapes, which says what is wrong. Alternative: a variant per reason, which callers have no use for telling apart.
- **`squeeze` takes a list of axes** (`[1, 3]`), the array API's tuple, and refuses one named twice, even as `1` and `-3`, as NumPy does. `[]` is allowed and changes nothing, as in NumPy.
- **`expand_dims` takes one axis**, counted in the result, as the array API does.
- **Axis errors hold the shape, not the number of axes**, so a message never says "1 axes" and shows the whole picture.
- **`values()` is package-visible**, not public: callers read values through `get` until there is a reason to hand out the flat list.

## TESTS

In `test/manip_test.la`:

- [ ] `reshape` to `[2, 3]`, `[3, 2]` and back keeps the values in order.
- [ ] `reshape` with `-1` in each position, including `[-1]` alone.
- [ ] `reshape` refuses: a size that doesn't match, two `-1`s, a `-1` the others don't divide, a `-1` beside a 0, and a `-2` (as `NegativeDimension`).
- [ ] `reshape` of a 0-D array to `[1]` and `[-1]`, and of `[1]` to `[]`.
- [ ] `reshape` of `[0, 4]` to `[2, -1]` gives `[2, 0]`; to `[-1]` gives `[0]`.
- [ ] `reshape` leaves the original's shape and values unchanged, and `set` on the result doesn't reach the original.
- [ ] `flatten` of a 2-D, a 0-D and an empty array.
- [ ] `squeeze` of `[2, 1, 3, 1]` by `[1, 3]`, by `[-1]`, and by `[]`.
- [ ] `squeeze` refuses: an axis of length 2, an axis out of range (`4` and `-5`), and the same axis twice as `[1, 1]` and `[1, -3]`.
- [ ] `expand_dims` of `[2, 3]` at `0`, `2`, `-1` and `-3`, and of a 0-D array at `0`.
- [ ] `expand_dims` refuses `3` and `-4` on `[2, 3]`.

In `test/error_test.la`:

- [ ] The four new variants print their messages.

## ACCEPTANCE

- [ ] The four functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
