## FEATURE: Return an `ArrayError` enum from `from` instead of a string

## OBJECTIVE

A caller can tell which check refused an array, and read the shape and count involved, without matching message text. The messages printed stay the same.

```lugha
match gw.from([2, 3], [1, 2, 3]) {
    .Ok(a) => …,
    .Err(e) => {
        e == gw.ArrayError.WrongValueCount([2, 3], 3)   // true
        "{e}"                                           // "3 values don't fill shape [2, 3]"
    },
}

gw.from([-2, 3], data)              // Err(ArrayError.NegativeDimension([-2, 3]))
gw.from([2^32, 2^32], empty)        // Err(ArrayError.ShapeTooLarge([4294967296, 4294967296]))

fun load(): Result<gw.NdArray<i64>, Error> {
    let a = gw.from([2], [1, 2])?;  // an ArrayError becomes an Error
    Ok(a)
}
```

## CONTEXT

- Read first: `src/array.la`, `src/lib.la`, `test/glowworm_test.la`, `examples/main.la`, and the design's sections "Errors" and "Making an array".
- Adds `src/error.la` and `test/error_test.la`; changes `src/array.la`, `src/lib.la` and `test/glowworm_test.la`.
- The design rules this builds:
  - **Errors are an `ArrayError` enum**, one variant per kind of failure, each carrying the shapes, axis or index involved, with `Display` giving a message that names them.
  - **`from` moves to `ArrayError` before any other function returns errors**, so only one function changes.
  - **A bad input is a value, not a crash**: unchanged, but now a value a caller can inspect.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- Add `public enum ArrayError` in `src/error.la`, with `Eq`, and these variants:
  - `NegativeDimension(i64[])`: the shape.
  - `ShapeTooLarge(i64[])`: the shape.
  - `WrongValueCount(i64[], i64)`: the shape, and the number of values given.
- `impl Display` giving today's three messages exactly, and `impl Error`, so `?` turns an `ArrayError` into Lugha's `Error`.
- Change `from` to return `Result<NdArray<T>, ArrayError>`, same checks in the same order.
- Export `ArrayError` from `src/lib.la`.
- Doc comments on the enum and each variant, saying what each carries. The enum's doc comment says that variants will be added as the library grows, so a `match` on it should end with a `_` arm.
- Add the change to the changelog, marked as changing `from`'s error type.

### Must NOT Do

- Don't change any message's wording: a caller printing the error sees no difference.
- Don't add variants no function returns yet (shape mismatch, index out of range, axis): each comes with the PRP whose function returns it, with a test.
- Don't change the checks or their order.

## DESIGN

```lugha
public enum ArrayError {
    NegativeDimension(i64[]),
    ShapeTooLarge(i64[]),
    WrongValueCount(i64[], i64),
} with Eq

impl Display for ArrayError { fun show(self): string = match self { … }; }
impl Error for ArrayError {}
```

`array.la` imports it as a sibling module (`import error { ArrayError };`). All of this, including `with Eq` over a variant holding an `i64[]`, `"{e}"` through `Display`, `?` converting to `Error`, and a `match` with a `_` arm, was checked by compiling and running a scratch package.

## CALLS MADE IN DISCOVERY

- **Variant names say what was wrong** (`NegativeDimension`, `ShapeTooLarge`, `WrongValueCount`), not which function found it, so later functions can return the same variant. Alternative: one variant per function, such as `FromError(…)`.
- **Variants hold the values, not a message.** The message is built in `Display`, so callers get both. Alternative: carry the message string as well, which repeats it.
- **Only the three variants returned today.** Lugha's `match` must cover every variant, so adding one later breaks a caller's `match` that has no `_` arm. The library is young and has no outside users, so that cost is accepted, and the doc comment tells callers to keep a `_` arm. Alternative: add every planned variant now, unused and untested.
- **`with Eq`**, so tests and callers compare an error with `==`. It costs nothing, and `i64[]` already has `Eq`. Alternative: compare messages only.
- **Tests compare variants; each message is tested once.** `from`'s tests check `e == ArrayError.…`; `test/error_test.la` checks each variant's message. A message change then breaks one test, not every test that hits that error. Alternative: keep comparing messages everywhere.
- **The example needs no change**: it prints the error with `println`, and `Display` keeps the message.

## TESTS

- [ ] `test/glowworm_test.la`: every existing refusal now checks the variant, for example `WrongValueCount([2, 3], 3)`, `NegativeDimension([-2, -3])`, `NegativeDimension([-2, 3])`, `ShapeTooLarge([4294967296, 4294967296])` and `ShapeTooLarge([0, 4294967296, 4294967296])`. Its `error_of` helper takes `Result<T, ArrayError>`.
- [ ] `test/error_test.la`: each variant prints its message: `"shape [-2, 3] has a negative dimension"`, `"shape [4294967296, 4294967296] is too large"`, `"3 values don't fill shape [2, 3]"`.
- [ ] `test/error_test.la`: `?` turns `from`'s error into an `Error` in a function returning `Result<_, Error>`, and printing that `Error` gives the same message.

## ACCEPTANCE

- [ ] `from` returns `Result<NdArray<T>, ArrayError>`; `gw.ArrayError` is public
- [ ] Every message is unchanged; `lughac run examples/main.la` prints as before
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
