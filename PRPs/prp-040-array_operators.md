## FEATURE: Operators between arrays, and for integers, panicking where their named function returns an error

## OBJECTIVE

A caller writes `a + b`, `a - b`, `a * b` and `a / b` between two arrays, and `a + 1`, `a * 2` and `-a` on integer arrays as well as float ones. As in Lugha itself, where `xs[i]` panics and `xs.get(i)` returns an `Option`, an operator panics where its named function returns an error. That happens for shapes that can't broadcast, or an integer that overflows. The named functions stay as they are, so a caller who wants the error picks them.

```lugha
let a = gw.from([2, 3], [1, 2, 3, 4, 5, 6])?;
let row = gw.from([3], [10, 20, 30])?;
a + row                     // array([[11, 22, 33], [14, 25, 36]]): broadcasting, as gw.add
a * a - a                   // array([[ 0,  2,  6], [12, 20, 30]])
a * 2 + 1                   // integers now have the single-value operators too
-a                          // array([[-1, -2, -3], [-4, -5, -6]])

let x = gw.linspace(0.0, 1.0, 3)?;
x / (x + 1.0)               // array([0. , 0.33333333, 0.5 ])

a + gw.from([2], [1, 2])?   // panics: shapes [2, 3] and [2] can't be broadcast together
gw.add(a, gw.from([2], [1, 2])?)   // Err(…): the same error, as a value
gw.full([1], i64.MAX)? + 1  // panics: the overflow gw.add reports
```

## CONTEXT

- Read first: `src/array.la` (the float operators beside `NdArray`), `src/arith.la` (`add`, `subtract`, `multiply`, `divide`, `negative`), and the design's section "Arithmetic".
- Changes `src/array.la`, `docs/design.md`, `CLAUDE.md` and `CHANGELOG.md`; adds `test/array_operators_test.la`, and extends `test/operators_test.la` where the float operators' tests change.
- **This changes a rule.** The design said "there are no operators between two arrays", and CLAUDE.md's rule 2 and its security rule say the library never panics on what a caller passed. The rule becomes:
  > A bad input is a value, not a crash: a shape that doesn't fit its values, a negative dimension or an index out of range returns a `Result` error, naming the shape or index. The one exception is an operator (`+`, `-`, `*`, `/`, unary `-`), which can't return an error: it panics with the error its named function would return. A caller who wants the error calls that function, as Lugha's `xs.get(i)` stands beside `xs[i]`.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **Between two arrays,** each operator is its named function: the same broadcasting, values and errors, except that an error panics with the error's text.
  - `+`, `-` and `*` for every `Scalar` type, `i64` and `f64`.
  - `/` for floats only, as `divide` is.
- **With a single value on the right**, `a + k`, `a - k` and `a * k` for every `Scalar` type, and `a / k` for floats. Each is its named function with `k` as a 0-D array, so `a` keeps its shape and an integer overflow panics with `Overflow`'s text.
- **Unary `-`** for every `Scalar` type, as `negative`, panicking for `i64.MIN`.
- **Float results don't change**: `a * 2.0`, `-a` and the rest give exactly what they give today, `-0.0` included.
- **Operators chain,** as `a * a - a` and `x / (x + 1.0)` show, and compound assignment (`a += b`) works through them, as it already does for single values.
- Update the rule in CLAUDE.md (rule 2 and the security line) and the design's "Arithmetic" section, and add a CHANGELOG line.

### Must NOT Do

- **No change to the named functions**: they still return a `Result` and are the checked way.
- **No integer `/`**: Lugha's `/` truncates toward zero, and glowworm's integer division is `floor_divide`, which rounds down. An integer `/` would disagree with it. `%` is left out too, for the same reason (`remainder` follows the divisor's sign).
- **No single value on the left** (`2.0 * a`): that needs an impl on `f64` itself.
- **No comparison operators**: Lugha's `<` and `==` must give one `bool`, not an array. `less`, `equal` and the rest stay functions.

## DESIGN

The operator impls stay in `src/array.la`, since Lugha requires an impl to live beside its type or its interface. Each impl is one line calling the named function from `arith.la`, through a package helper `or_panic(r)`: `Ok(v)` gives `v`, and `Err(e)` panics with `"{e}"`. `array.la` importing `arith.la`, which imports it, is a cycle Lugha allows; `array.la` already imports `broadcast.la` the same way. The impls take the place of today's five float ones, and `array.la` grows from 406 to about 430 lines.

A single value `k` is passed to the named function as a 0-D array, `trusted([], [k])`, so one path gives every operator its broadcasting and its overflow check.

## CALLS MADE IN DISCOVERY

- **Panic with the named function's error text**, so the message names the shapes, as `gw.add`'s error does. Lugha adds the place in the code that panicked.
- **Every operator goes through its named function**, the float single-value ones included, rather than keeping their own loop. One path means one set of rules, and the cost is a 0-D broadcast, small next to the work per value.
- **`/` and `%` stay as they are for integers**, to keep `floor_divide` and `remainder` the only integer division, with one rounding rule.
- **A probe showed** that both `Add<T>` and `Add<NdArray<T>>` can be implemented for `NdArray<T>`, and that `a + b + 0.5` chains through both.
- **Tests see a panic through a task in an `independent` scope**, whose `join` gives `.Panicked(message)`. Lugha has no test marker for an expected panic. A probe showed this works inside `lughac test`.

## TESTS

In `test/array_operators_test.la`:

- [ ] `+`, `-`, `*` between integer arrays of the same shape, and broadcasting a row and a column, each equal to its named function's result.
- [ ] `+`, `-`, `*` and `/` between float arrays, with NaN, infinities and `-0.0`, equal to their named functions.
- [ ] Single values on integer arrays: `a + 1`, `a - 1`, `a * 2`, and `-a`; on 0-D and empty arrays.
- [ ] Chains, `a * a - a` and `x / (x + 1.0)`, and `+=` with an array and with a single value.
- [ ] A mismatched shape panics with the same text `gw.add` gives as its error; `gw.full([1], i64.MAX) + 1`, `* 2` and `-gw.full([1], i64.MIN)` panic with the overflow text.
- [ ] The float single-value operators' tests in `test/operators_test.la` still pass unchanged.

## ACCEPTANCE

- [ ] The operators behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, the design and CLAUDE.md's rules updated
