## FEATURE: Multiply matrices with `matmul`, and take dot products along the last axis with `vecdot`

## OBJECTIVE

A caller multiplies matrices, a matrix by a vector, or stacks of matrices broadcast against each other; and takes the dot product of vectors along the last axis. Integer results that don't fit are errors, never a panic.

```lugha
let a = gw.from([2, 3], [0, 1, 2, 3, 4, 5])?;
let b = gw.from([3, 2], [0, 1, 2, 3, 4, 5])?;
let v = gw.from([3], [1, 2, 3])?;

gw.matmul(a, b)?            // array([[10, 13],
                            //        [28, 40]])
gw.matmul(a, v)?            // array([ 8, 26]): v as a column, then that axis removed
gw.matmul(gw.from([2], [1, -1])?, a)?   // array([-3, -3, -3]): as a row
gw.matmul(v, v)?            // array(14): a 0-D array
gw.vecdot(a, v)?            // array([ 8, 26]): each row of a with v

let stack = gw.reshape(gw.arange(0, 12, 1)?, [2, 2, 3])?;
gw.matmul(stack, b)?.shape()      // [2, 2, 2]: b with each matrix of the stack

gw.matmul(a, a)                   // Err(InnerLengthsDiffer([2, 3], [2, 3]))
gw.matmul(gw.full([], 2)?, a)     // Err(TooFewAxes(1, []))
gw.matmul(gw.full([1, 2], i64.MAX)?, gw.full([2, 1], 2)?)   // Err(Overflow([0, 0]))
```

## CONTEXT

- Read first: `src/arith.la` (`all_fit`), `src/broadcast.la` (`broadcast_shapes`, `broadcast_positions`), `src/reduce_axis.la`, `src/error.la`, and the design's section "Matrix multiply".
- Adds `src/linalg.la` and `test/linalg_test.la`; changes `src/error.la`, `src/lib.la` and `test/error_test.la`.
- The design rules this builds:
  - **`matmul` follows the array API standard**: a 1-D argument is treated as a row or a column and its added axis removed after, the axes before the last two broadcast, and 0-D arguments or inner dimensions that don't match are errors.
  - **It is a plain loop in i-k-j order**, so the inner loop walks rows of both arrays in memory order. BLAS belongs to a separate package.
  - **Integer arithmetic on values is checked**, returning an error naming the position that failed.
  - **Names follow the array API standard**: `matmul`, `vecdot`.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun matmul<T: Scalar>(a: NdArray<T>, b: NdArray<T>): Result<NdArray<T>, ArrayError>`:
  - A 1-D `a` of length `k` is treated as `[1, k]` and a 1-D `b` as `[k, 1]`; each added axis is removed from the result.
  - `a`'s last two axes `[n, k]` times `b`'s `[k, m]` give `[n, m]`: each value is the sum over `k` of the products, added in order of `k`.
  - The axes before the last two are broadcast together, and lead the result's shape.
  - `k` of 0 gives zeros.
- `public fun vecdot<T: Scalar>(a: NdArray<T>, b: NdArray<T>): Result<NdArray<T>, ArrayError>`: the dot product along the last axis of each, the other axes broadcast; the last axis is removed.
- Errors:
  - A 0-D argument: `TooFewAxes(1, shape)`.
  - The inner lengths differ (`a`'s last against `b`'s second to last for `matmul`, its last for `vecdot`): a new variant `InnerLengthsDiffer(a, b)` holding both full shapes, "shapes [2, 3] and [2, 3] have different inner lengths".
  - The leading axes can't be broadcast: `ShapeMismatch` holding both full shapes.
  - A result too large: `ShapeTooLarge`.
  - An integer product or running sum that doesn't fit: `Overflow` holding the index in the result; of several, the first in row-major order.
- Export both; doc comments; add them to the changelog.

### Must NOT Do

- **No BLAS** and no blocking or threads: the design puts fast multiply in a separate package.
- **No `vecdot` axis other than the last**: the array API's default, and Lugha has no default arguments; `permute_dims` moves another axis last.
- **No `@` operator**: there are no operators between two arrays, as the design decides.
- **No `tensordot`, `outer`, `inner` or `linalg.*`**: later PRPs as uses ask.

## DESIGN

`matmul` checks both shapes, then broadcasts the leading axes with `broadcast_shapes` and finds, with `broadcast_positions`, which matrix of each array every result matrix reads. For each pair it runs the i-k-j loop: for each row `i` and each `k`, `a[i, k]` times row `k` of `b` is added into row `i` of the result. The running values are `Option<T>`: a product or sum that doesn't fit becomes `None` and stays so, and `all_fit` turns the first `None` in row-major order into `Overflow` with its index, as `add` does. The added axes of 1-D arguments are taken out of the result's shape at the end.

`vecdot` is `matmul` of `a` with an added axis `[…, 1, k]` and `b` with an added axis `[…, k, 1]`, both added axes then removed, which gives the dot product along the last axis with the others broadcast. The errors are checked first, so they name the caller's shapes.

Floats are added in order of `k`, as a plain loop does; NumPy calls BLAS for floats, whose order of adding can differ in the last bits on large inputs. For integers NumPy wraps silently.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **`Overflow` holds the result's index, first in row-major order**, though the i-k-j loop meets overflows in another order: the running values carry `None` to the end so the report is the same as for `add`. An overflow in a running sum is reported even if later terms would bring it back, as `sum` decides.
- **`InnerLengthsDiffer` is new and holds the full shapes**, since the fix is in the caller's shapes; NumPy names the two lengths. `ShapeMismatch` for the leading axes holds the full shapes too, not just the broadcast parts.
- **`vecdot` works on the last axis only**: see Must NOT Do.
- **Element types are `Scalar`**, so integers, floats and a caller's own types all multiply, with checked arithmetic.
- **A new module, `linalg.la`**, named as the array API's `linalg` extension, where later functions will join it.

## TESTS

In `test/linalg_test.la`, each checked against NumPy:

- [ ] `matmul` of `[2, 3]` by `[3, 2]`, worked out by hand.
- [ ] A 1-D on the right, on the left, and on both sides (a 0-D result).
- [ ] A `[2, 2, 3]` stack by a `[3, 2]` matrix; batch broadcasting `[3, 1, 2, 3]` by `[4, 3, 5]` gives `[3, 4, 2, 5]`.
- [ ] `k` of 0 gives zeros; `n` or `m` of 0 gives an empty result.
- [ ] A float product, `[0.1, 0.2, 0.3]` by `[0.4, 0.5, 0.6]`, gives `0.32`.
- [ ] `vecdot` of `[2, 3]` with `[3]`, and broadcasting `[2, 1, 3]` with `[4, 3]` to `[2, 4]`.
- [ ] Each error: 0-D on either side for both, inner lengths differing for both, leading axes that don't broadcast, and an integer overflow at the right index, also when a later element overflows first in loop order.
- [ ] The originals are unchanged.

In `test/error_test.la`:

- [ ] `InnerLengthsDiffer` prints its message.

## ACCEPTANCE

- [ ] Both functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
