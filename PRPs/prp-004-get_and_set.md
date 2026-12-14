## FEATURE: Read and write one value of an array by its index, with `get` and `set`

## OBJECTIVE

A caller reads or changes one value by giving one index per axis. A negative index counts from the end of its axis. An index that doesn't fit the shape is an error naming both, never a crash.

```lugha
let mut a = gw.from([2, 3], [1, 2, 3, 4, 5, 6])?;
a.get([1, 2])        // Ok(6)
a.get([-1, 0])       // Ok(4): -1 is the last row
a.get([0, 3])        // Err(IndexOutOfRange([0, 3], [2, 3]))
a.get([0, -4])       // Err(IndexOutOfRange([0, -4], [2, 3]))
a.get([1])           // Err(WrongIndexCount([1], [2, 3]))

let before = a;
a.set([0, 1], 20)    // Ok(())
a.get([0, 1])        // Ok(20)
before.get([0, 1])   // Ok(2): a copy taken earlier keeps its values

let z = gw.from([], [7])?;
z.get([])            // Ok(7): a 0-D array takes no indexes
```

## CONTEXT

- Read first: `src/array.la`, `src/error.la`, `test/accessor_test.la`, and the design's sections "Reading and slicing", "Errors" and "What an array is".
- Changes `src/array.la` and `src/error.la`; adds `test/get_set_test.la`; changes `test/error_test.la`.
- The design rules this builds:
  - **`get(index)` and `set(index, value)` take one index per axis. A negative index counts from the end. A wrong number of indexes, or an index out of range, is an error.**
  - **Errors are `ArrayError` variants carrying the shapes or index involved**, added by the PRP whose function returns them.
  - **Values are stored flat in row-major order**: the value at `[i, j]` of a `[2, 3]` array is at `i * 3 + j`.
  - **Lugha's arrays are copy-on-write values**: a write never reaches a copy taken earlier.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun get(self, index: i64[]): Result<T, ArrayError>` on `NdArray<T>`.
- `public fun set(mut self, index: i64[], value: T): Result<(), ArrayError>`; on an error the array is unchanged.
- Each index `i` on an axis of length `d` is accepted when `-d <= i < d`; a negative one stands for `d + i`.
- Two new `ArrayError` variants, with messages:
  - `WrongIndexCount(i64[], i64[])`, the index and the shape: `"index [1] needs one entry per axis of shape [2, 3]"`.
  - `IndexOutOfRange(i64[], i64[])`, the index and the shape: `"index [0, 3] is out of range for shape [2, 3]"`.
- Both errors hold the index as the caller gave it, negative entries included.
- Doc comments on both methods and both variants; add both to the changelog.

### Must NOT Do

- Don't return a 0-D array from `get`. The array API's indexing gives one, but that is slicing's job (`slice` with `at(i)` on every axis); `get` gives the value itself, as Rust ndarray's `get` and NumPy's `item` do.
- Don't add `item()`, slicing, or a way to read every value; each is its own PRP.
- Don't broadcast in `set`: it writes one value.

## DESIGN

A shared package-visible helper in `array.la`, `offset_of(shape, index): Result<i64, ArrayError>`, checks the count, checks and turns each negative index around, and returns `Σ index_k · stride_k` with row-major strides. `get` and `set` both call it, so they refuse the same indexes. The offset is less than the array's size, which `from` already proved fits in an `i64`, so it can't overflow.

`set` writes `self.data[offset] = value`. When nothing else shares the values, the write happens in place; when a copy shares them, Lugha copies once and the copy keeps the old values. Both were checked in a scratch package: 1000 `set` calls on an unshared array reported no copies under `LUGHA_COPY_REPORT=1`, and a copy taken before a `set` kept its value.

## CALLS MADE IN DISCOVERY

- **`get` returns the value, not a 0-D array.** It is the element accessor; a 0-D array would need unwrapping at every use. Alternative: follow the array API's indexing literally.
- **`set` is a `mut self` method returning `Result<(), ArrayError>`**, so `let mut a` is needed to call it, as for any Lugha value changed in place. Alternative: a `with(index, value)` returning a new array, which copies every time the caller keeps the old one.
- **Errors hold the index as given**, so a message shows what the caller wrote (`[0, -4]`), not a turned-around number they never wrote.
- **One variant per kind of mistake** (wrong count, out of range), not one `BadIndex`, as the design asks; the axis that failed isn't stored, since the message shows the whole index beside the whole shape.
- **Messages name the index and the shape, not counts**: `"index [1] needs one entry per axis of shape [2, 3]"` shows both lengths without a plural rule for 1 ("1 axes"). Alternative: spell out both counts.
- **No new module**: two methods and a helper keep `array.la` near 150 lines.

## TESTS

In `test/get_set_test.la`:

- [ ] `get` reads every value of a `[2, 3]` array in row-major order.
- [ ] `get` with negative indexes: `[-1, -1]` is the last value, `[-2, -3]` the first.
- [ ] `get` refuses an index one past the end and one before `-d`, with `IndexOutOfRange` holding the index as given.
- [ ] `get` refuses too few and too many indexes with `WrongIndexCount`.
- [ ] A 0-D array: `get([])` gives its value; `get([0])` is `WrongIndexCount`.
- [ ] An empty array (`[0, 4]`): `get([0, 0])` is `IndexOutOfRange`.
- [ ] `set` changes the value `get` then reads, and no other value.
- [ ] `set` with a negative index writes the value it names.
- [ ] `set` with a bad index returns the same errors as `get` and leaves the array unchanged.
- [ ] A copy taken before `set` keeps its old value.

In `test/error_test.la`:

- [ ] Each new variant prints its message.

## ACCEPTANCE

- [ ] `get` and `set` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
