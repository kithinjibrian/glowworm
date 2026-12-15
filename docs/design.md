# glowworm's design

glowworm is a library of n-dimensional arrays in Lugha. This document says what an array is, the rules every part of the library keeps, and how each part works. Some parts are built and some are planned: what has shipped is in the changelog. What this document decides is followed; a question it doesn't answer is settled and written in here before the work that depends on it.

The choices below lean on a survey of NumPy, Rust ndarray, Julia, xtensor, gonum, Nx and the Python array API standard. Where a choice goes against what most of them do, it says why.

## What an array is

An `NdArray<T>` is a **shape** and a **flat list of values** that fills it.

- **The shape** is an `i64[]` of dimensions, one per axis. Its length is the array's rank, and the rank is not part of the type: a 2-D and a 3-D array of `i64` are both `NdArray<i64>`. There is no separate matrix type; one can be built on `NdArray` if a use ever asks for it.
- **The values** are stored flat in **row-major order**: the last axis changes fastest. In a shape `[2, 3]`, the value at `[i, j]` is the value at `i * 3 + j`.
- **Its size** is the product of its dimensions. A shape `[]` is a 0-D array and holds one value. A dimension of 0 makes an array that holds none.
- **The fields are private.** Only `array.la` sees `shape` and `data`. Other modules use package-visible accessors and one package-visible constructor that trusts its caller, so the check that a shape fits its values lives in one file. (Unmarked fields in Lugha are visible to the whole package; NumPy deprecated direct access to its fields for the same reason.)

Lugha's arrays are values on a shared, copy-on-write buffer: copying an `NdArray` copies no values, and a write copies the buffer only while it is shared. So an array handed to `from` is never changed through the `NdArray`, and the `NdArray` is never changed by later writes to the caller's array.

## Rules every part keeps

1. **An array's shape always fits its values.** Every public way to make or change an array checks this, so no other function has to.
2. **A bad input is a value, not a crash.** A shape, index or value the caller passed that the library can't use returns a `Result` error saying what went wrong, naming the shape or index. The library never panics on what a caller passed.
3. **Operations touch nothing outside themselves.** Making and working on arrays take no capabilities (`Console`, `Fs`, `Clock`), so the same inputs always give the same answer. glowworm calls no C, so a program using it never has to grant `allow = ["ffi"]`.

## Errors

Errors are an `ArrayError` enum, one variant per kind of failure, each carrying the shapes, axis or index involved, with `Display` giving a message that names them. Callers can tell errors apart without matching text. `from` returns `string` errors today; it moves to `ArrayError` before any other function returns errors, so only one function changes.

## Making an array

`from(shape, values)` makes an array and checks the shape, in this order:

1. **A negative dimension is refused**, naming the shape. This comes first because two negative dimensions multiply to a positive size: `[-2, -3]` would otherwise pass with six values.
2. **A shape whose size can't be counted in an `i64` is refused**, naming the shape. Lugha panics on integer overflow, so the size is a checked product. A dimension of 0 is left out of that product rather than ending it, so `[0, 2^32, 2^32]` is refused even though it would hold nothing: its other dimensions still can't be counted. NumPy does the same.
3. **A number of values that isn't the size is refused**, naming both.

A shape that can be counted but is too large to allocate, such as `[2^31, 2^31]` for `full`, is not refused: there is no portable limit to check against, and any fixed cap would refuse arrays some machine can hold. That is a known limit, and allocation crashes as Lugha does.

The other ways to make an array (`full`, `zeros`, `ones`, `arange`, `linspace`, `eye` and the `_like` forms) run the same shape checks.

## Element types

An array holds one type `T`, chosen when the program is compiled. There is no runtime element type and no promotion between types: both sides of an operation have the same `T`, and converting is an explicit `map`. The array API standard leaves promotion between integers and floats undefined, so this meets it.

Lugha's own `Num` bound covers only its built-in number types and can't produce a zero or a one, so glowworm has its own interfaces:

- **`Scalar`**: `zero()`, `one()`, and `checked_add`, `checked_sub`, `checked_mul` and `checked_neg` returning `Option`; checked division joins with `floor_divide`. Implemented for `i64` and `f64` first; other types when a use asks for them.
- **`Float`**, beside it: `sqrt`, `exp`, `log`, `log10`, `pow`, `floor`, `ceil`, `round`, `trunc`, `sin`, `cos`, `tan`, `atan` and `atan2`, each following IEEE 754, which the float functions call, and `from_i64`, which `mean` divides by. A caller's own float type implements them all. For `f64` they come from Lugha's `std.math`, which gives NumPy's results to the bit; functions it lacks (`asin`, `acos`, the hyperbolics, `log2`) are left out rather than built from others less exactly.

**Integer arithmetic on values is checked.** Lugha panics on `i64` overflow and on integer division by zero, so an unchecked `sum` or `divide` would crash on values the caller passed, breaking rule 2. Integer operations go through `Scalar`'s checked forms and return an error naming the position that failed. Float operations need no check: they give `inf` or `NaN`, as IEEE 754 says. NumPy wraps integers silently instead; glowworm's rule is stricter.

## Arithmetic

Arithmetic is named functions returning a `Result`: `add(a, b)`, `subtract`, `multiply`, `divide` and the rest. Two arrays of different shapes are combined by **broadcasting**, as the array API standard defines it: shapes are aligned from the last axis, and each pair of dimensions must be equal or one of them 1. Shapes that can't be broadcast are an error naming both.

**`divide` is true division, for floats only**, as the array API defines it: it gives `-3.5` for `-7 / 2`. glowworm doesn't promote integers to floats, so integers have no `divide`. Their division is the array API's `floor_divide`, which rounds down (not toward zero, as Lugha's `/` does) and refuses division by zero, with `remainder` as its partner. Both take floats too, by NumPy's own algorithm (`npy_divmod`, which works from the exact remainder, so `0.5` by `0.1` gives `4.`, not the `5.` that `floor(0.5 / 0.1)` gives), with its answers for infinities and signed zeros, and infinity or NaN for a zero divisor rather than an error. Lugha can't specialise a function for floats, so the per-value division is the `FloorDivisible` interface's: its default methods are the integer rules, so an integer type needs only an empty impl, and `f64` gives NumPy's.

**Float functions follow NumPy's rules**: they return an array, since a value outside a function's domain gives NaN or infinity rather than failing, except those of two arrays (`pow`, `atan2`), which broadcast and so return a `Result`. `round` takes a half to the even neighbour, as NumPy and the array API do, not away from zero as Lugha's does. `abs` is for integers and floats alike, beside `negative`: it returns a `Result` for `i64.MIN`, and gives `0.0` for `-0.0`, as NumPy does.

**There are no operators between two arrays.** In Lugha an operator such as `+` must return the array itself, not a `Result`, so `a + b` on two arrays of different shapes could only panic. Every library surveyed panics there instead. Operators can be added later without breaking anyone's code; taking them away could not be done without breaking it.

**Operators between an array and a single value are allowed:** `a * 2.0`, `a + 1.0`, `a - 1.0`, `a / 2.0` and `-a` keep the array's shape, so they can't fail on shape. For floats they can't fail at all. For integers they could overflow, and an operator can't return an error, so these operators are for `Float` types only; integers use the named functions.

## Reading and slicing

Lugha can't overload `a[i]` on a struct, so values are read and written with methods:

- **`get(index)` and `set(index, value)`** take one index per axis. A negative index counts from the end. A wrong number of indexes, or an index out of range, is an error.
- **`slice(a, [..])`** takes one small value per axis, a variant of the enum `Slice`: `At(i)` picks one position and drops the axis, `Range(start, stop, step)` keeps a stretch of it, `All` keeps all of it, `NewAxis` adds an axis of length 1, and one `Ellipsis` stands for every axis not named. Axes left over are kept whole. They are an enum's variants rather than functions because `all` is already a reduction and a function named `range` would hide Lugha's own; so a caller writes `gw.Slice.At(1)`. Python's open bounds are written with the extremes, which clipping turns into the ends: `Range(1, i64.MAX, 1)` is `1:`, `Range(-1, i64.MIN, -1)` is `::-1`. `At` on every axis gives a 0-D array; `get` gives a value.

Slices follow **Python's rules**, which the array API standard uses: stops are exclusive, bounds outside the axis clip to it, and a negative step walks backwards with Python's defaults. A step of 0 is an error. Rust ndarray applies the step after the range instead, so `1..3` with step `-1` gives `[2, 1]` where Python gives nothing; glowworm follows Python because most users will have learned slicing there.

**Masks pick and write by a bool array**: `extract(a, mask)` is NumPy's `a[mask]` and `a.set_mask(mask, values)` is `a[mask] = values`. The mask's shape is `a`'s leading axes (all of them for single values, fewer for rows or blocks, none for all or nothing), and the result's shape is the count of trues, then the axes left over; picked parts come in the mask's row-major order, and the result is always a new array. `set_mask` broadcasts `values` to that shape, as NumPy's assignment does, rather than cycling them as `np.place` does, so a wrong count is an error. A mask that doesn't fit is `CantMask`, naming both shapes; unlike NumPy's `extract`, a mask of the same size but another shape is refused, since it doesn't line up with the axes. Masks aren't `Slice` items: a mask spans several axes, and mixing the two is where NumPy's indexing rules surprise most.

**Lists of positions pick and write along one axis**: `take(a, indices, axis)` is the array API's `take` and `a.set_take(indices, axis, values)` writes there. `indices` is an `NdArray<i64>` of any shape, as NumPy's `take` takes it, and replaces the axis in the result's shape, so a 0-D one drops the axis; positions repeat and come in any order, negative ones counting from the end. A position outside the axis is `AtOutOfRange`, as for a slice's `At`, rather than wrapped or clipped as NumPy's `mode` allows. The axis is always given, since Lugha has no default arguments. `set_take` broadcasts `values` to the shape `take` gives, and a place named twice keeps the last value written, in row-major order, as NumPy's assignment does. Index arrays on several axes at once, inside `slice`, or per lane (`take_along_axis`) are left out: those are the rules of NumPy's that surprise most.

## Names

Functions take the array API standard's names, revision 2025.12: `permute_dims`, `matrix_transpose`, `expand_dims`, `squeeze`, `concat`, `stack`, `broadcast_to`, `matmul`, `vecdot`, `sum`, `argmax`, and so on. The standard is versioned and not tied to Python, and leaves error handling out of scope, so returning a `Result` doesn't conflict with it. Operations are free functions, as `from` is; cheap accessors (`shape()`, `ndim()`, `size()`, `get`) are methods, and so are the writes, `set` and `set_slice`: a `mut self` method writes in place, while a free function taking and giving back an array copies all its values on every call, even written `a = f(a, …)`. `from` keeps its name: it is the standard's `asarray`.

## Reductions

Reductions (`sum`, `prod`, `min`, `max`, `mean`, `argmin`, `argmax`, `all`, `any`) work over the whole array or along one axis, and can keep the reduced axis as length 1. Over an empty array, `sum` gives 0, `prod` gives 1, `all` gives true and `any` false: each is the value that changes nothing. `min`, `max`, `argmin`, `argmax` and `mean` have no such value, so they return an error. NumPy gives `NaN` with a warning for `mean`; an error says what happened. `argmin` and `argmax` give the first position on a tie. A float `sum` adds in pairs, as NumPy does, to keep rounding error small.

A **whole-array reduction takes the standard's name and gives a plain value**, not a 0-D array: `sum(a)` is a number. Lugha has no default arguments, so one function can't take an axis or not; **along an axis, the name gains `_axis`**: `sum_axis(a, axis, keep)`, as Rust ndarray names them. Floats are summed by NumPy's own pairwise method, so a float `sum` is NumPy's to the last bit. An integer `sum` or `prod` fails where its running total, in row-major order, stops fitting, even if a later value would bring it back: catching only totals that truly don't fit would need wider integers. `argmin` and `argmax` of a whole array give a row-major position, as the standard does.

**Along an axis** a reduction takes one axis, negative counting from the end, and a `keep` flag that leaves the axis as length 1 so the result broadcasts back. **Over several axes at once the name ends `_axes`** (`sum_axes(a, axes, keep)`, and likewise `prod`, `min`, `max`, `mean`, `all` and `any`), as the array API's tuple of axes does: a lane is the values whose other indexes are equal, read in row-major order over the reduced axes in increasing order, whatever order the list gives them; over every axis that is the whole array, so a float sum is `sum`'s to the bit. An empty list reduces nothing, as NumPy's `axis=()` does. A repeated axis is `RepeatedAxis`. `argmin` and `argmax` take one axis only, as in the standard, since a position over several axes isn't one number. Each lane, the values along the axis with the other indexes fixed, is reduced by the whole-array rules, floats summed pairwise lane by lane: NumPy's result exactly along the last axis, and at least as accurate along the others, where NumPy's order depends on memory layout. An axis of length 0 is an error for `min`, `max`, `argmin`, `argmax` and `mean` even when the result would have no values, as NumPy decides. `argmin_axis` and `argmax_axis` give positions along the axis.

## Sorting

`sort(a, axis, descending)` and `argsort(a, axis, descending)` are the array API's, every parameter written out since Lugha has no default arguments. **Sorting is always stable**, as the standard's default asks, so ties, `-0.0` and `0.0` among them, keep their order; NumPy's own default sort isn't stable, and glowworm matches its `stable=True`. **NaN goes last whether rising or falling**, as NumPy's `descending=True` does: a falling sort is the stable sort under the reversed comparison, not the rising one read backwards. The bound is `Num`, since NaN must be found as the value not equal to itself and `f64` isn't `Ord`; sorting strings would need a function of its own. Lanes come from the reductions' `lanes`, so a 0-D array is `AxisOutOfRange`, as the standard says.

**Searching uses the same order.** `searchsorted(sorted, values, side)` takes a one-axis `sorted` (else `NotOneAxis`) and a `Side`, an enum as `Slice` is, for the standard's `side="left"` or `"right"`. NaN counts as larger than everything. `sorted` isn't checked to be sorted: that would cost a pass over it, more than the binary search, and neither NumPy nor the standard checks; an unsorted one gives unspecified places, never a crash. `unique_values`, `unique_counts`, `unique_inverse` and `unique_all` look at all of an array's values and return structs with the standard's field names (`values`, `indices`, `inverse_indices`, `counts`), since Lugha has no named tuples. **Every NaN is distinct**, as the standard says; equal values are one, and the one kept, `-0.0` or `0.0`, is the first in row-major order, the same in all four (NumPy's `unique_values` can keep the other). Values are always sorted, though NumPy's `unique_values` leaves them unordered, as the standard allows. `inverse_indices` has the array's shape.

## Reading and writing

glowworm turns arrays into text and back, and **never touches a file**: the caller reads and writes with `Fs`, by the first rule. **CSV** is `to_csv(a)` and `from_csv<T>(text)`, laid out as NumPy's `savetxt` and `loadtxt` with `delimiter=","`: numbers only, one line per row, a 1-D array one value per line. Values are written as `Display` writes them, the shortest text that reads back to the same float, rather than NumPy's `%.18e`, so a round trip is exact, NaN and `-0.0` included. **Reading always gives `[lines, values per line]`**, never squeezed as `loadtxt` squeezes, so a table's shape doesn't depend on how many rows it has. Blank lines and `#` lines are skipped; spaces, `\r\n`, a leading `+`, and `nan`, `inf` and `infinity` in any case are read, though Lugha's `parse_f64` refuses them, since other tools write them. Errors count lines and columns from 1 among all the lines, as an editor does. How an element type reads its values is the `FromText` interface's, implemented for `i64` and `f64`.

## Random arrays

`uniform(mut rng, low, high, shape)`, `normal(mut rng, mean, std, shape)` and `integers(mut rng, low, high, shape)` take NumPy's `Generator` names and bounds (`high` left out of `integers`), every parameter written out. **The randomness is an `Rng` of Lugha's `std.random` that the caller makes and passes as a `mut` parameter**, as NumPy's `Generator` is an object the caller draws from. The library takes no `Entropy` and keeps no global generator, so the same seed gives the same arrays, and each call moves the caller's generator on, so two calls differ. A seed parameter instead would give the same numbers on every call with that seed. Values are drawn in row-major order, so a `[2, 3]` array holds what six `[1]` arrays drawn in turn would. Parameters that make no distribution are `BadDistribution`, refused before anything is drawn: bounds not finite, `low > high` (where NumPy gives "officially undefined" values), `std < 0` (which Lugha's `rng.normal` would quietly flip), or `low >= high` for `integers`. `integers` covers every `i64` range: when `high - low` is past `i64.MAX`, where `rng.between` overflows, it draws any `i64` until one fits. The numbers aren't NumPy's, as the generators differ.

**Random order and random picks** follow the same rules. `permutation(mut rng, n)` gives `0..n` in random order, and refuses a negative `n`, which NumPy turns into an empty array. `shuffle(mut rng, a, axis)` gives a new array with the slices along `axis` in random order: NumPy's `permutation(a, axis)`, under the name Lugha's `rng.shuffle(xs)` uses for the same thing, since glowworm never changes its inputs as NumPy's `shuffle` does. `choice(mut rng, a, shape, axis, replace)` picks slices along `axis`, the result shaped as `take` shapes it (`a`'s axes before `axis`, then `shape`, then those after). Both use glowworm's own Fisher–Yates on `rng.below`, the first `k` steps of it for `k` picks without replacement, so the draws don't depend on how `std.random` shuffles. Picks that can't be made, more than the axis holds without replacement or any from an empty axis, are `BadDistribution`. **Weighted picks** are `weighted_choice(mut rng, a, shape, axis, replace, weights)`, a function of its own, since a weights parameter on `choice` would make every call pass "no weights". Weights are any finite non-negative `f64`s, divided by their total, as Python's `random.choices` takes them: NumPy demands probabilities summing to 1 within a tolerance, which makes counts need dividing first. Without replacement the picks have the chances of drawing one at a time from what's left, NumPy's rule, and they're made by Efraimidis and Spirakis's keys (`ln(u) / w`, the largest first), in one pass, not one pass per pick. With replacement each pick is a binary search of the running totals, NumPy's method. A slice of weight 0 is never picked. Bad weights are `BadDistribution`, and a request for no picks always works.

## Printing

An array prints as NumPy does, so it reads the same to someone coming from there: values nested by axis inside `array(…)`, aligned to a common width, as in

```text
array([[1, 2, 3],
       [4, 5, 6]])
```

A 0-D array prints its one value, `array(7)`. An array of more than 1000 values is shortened to its first and last three along each axis, with `...` between and its shape shown after, as `shape=[110, 10]`: shapes are written as glowworm writes them everywhere, not as Python tuples. An empty array has no values to show its shape by, so one with more than one axis prints it: `array([], shape=[0, 4])`. No `dtype` is printed, since the element type is in the array's type. Printing keeps no settings: the threshold and edge counts are fixed at NumPy's defaults.

**Lines wrap at 75 characters as NumPy wraps them**, by a port of its layout code: a row continues on lines indented under its first value, a closing `)` and each `]` keep their room, a line holding only its indent never wraps, and a trailing `shape=[…]` moves to a line of its own when it wouldn't fit. The width is NumPy's default and isn't an option.

**Floats print as NumPy's defaults print them**: at most 8 decimals, the fewest that give a value back, rounded from its exact value with ties to even, trailing zeros trimmed to the point (`1.`); points lined up; scientific notation when, among the finite non-zero values printed, the largest is at least `1e8`, the smallest below `1e-4`, or the largest over 1000 times the smallest; and `inf`, `-inf`, `nan` and `-0.` as NumPy writes them. The format is judged over the values printed, so a shortened array is judged by its edges. Each element type says how a list of its values prints through the `Printable` interface, whose default prints each with `Display`; `f64` replaces it. Lugha can neither specialise the array's `Display` for floats nor test a value's type, so this is the one way to give floats their own rules, and a caller's own element type needs only `impl gw.Printable for T {}`.

## Views

Views add `strides: i64[]` and `offset: i64` to an array, counted in elements and signed, over the same shared buffer. A value at `[i0, …, in]` is at `offset + Σ i_k · strides_k`. A stride of 0 repeats values along an axis, which is how broadcasting avoids copies; a negative stride reverses an axis. The lowest and highest positions an array can reach must lie inside the buffer, the rule Rust ndarray keeps, and every slice, transpose and reshape of a valid array keeps it, so it is checked only where an array is made. Whether an array is contiguous is worked out from its shape and strides, never stored. Logical order stays row-major whatever the strides.

A view shares its buffer until it is written to, then gets its own copy: **a write never reaches the array a view was taken from.** That is what Lugha's arrays do already, and it rules out NumPy's surprise writes through views and through broadcasts. There is one array type, not Rust ndarray's separate owned and view types. Writing into part of an array is an explicit `set_slice`.

**What is a view.** `slice`, `permute_dims`, `matrix_transpose`, `expand_dims` and `squeeze` give views: each works out the new shape, strides and offset and copies no values. An `At` moves the offset and drops its axis, a `Range` multiplies the stride by its step, and a new length-1 axis has stride 0. `broadcast_to` gives a view too, with stride 0 on each axis it adds or stretches. `reshape` and `flatten` give a view whenever NumPy's no-copy rule for row-major order finds strides for the new shape: length-1 axes set aside, the lengths grouped from the left into runs of equal product, and each group's old axes contiguous with each other; otherwise they gather the values into a new array. `flatten` therefore shares as NumPy's `ravel` does, not copying as its `flatten` does: NumPy copies so that writes can't reach the original, which glowworm's never do. Every other operation reads an array's values in row-major order, which an array in the standard layout (offset 0, row-major strides, a buffer of exactly its values) gives without copying and a view gathers once.

**Writing into a view gives it its own values first**, in the standard layout, and then writes in place. Writing in place through the shared buffer would make Lugha copy all of it on the first write, however small the view, and a negative or zero stride can't be followed by one rule; gathering costs the view's size, once. The strides and offset are private: no caller can tell a view from a copy except by cost.

## Matrix multiply

`matmul` follows the array API standard: a 1-D argument is treated as a row or a column and its added axis removed after, the axes before the last two broadcast, and 0-D arguments or inner dimensions that don't match are errors. It is a plain loop in i-k-j order, so the inner loop walks rows of both arrays in memory order. Fast multiply through BLAS would make every program using glowworm grant `allow = ["ffi"]`, so it lives in a separate, optional package, **`glowworm_blas`, in `blas/`**, depending on glowworm at `..` and linking OpenBLAS through `pkg-config` and a small C file. Its `matmul` is a drop-in for glowworm's on `f64`: two matrices with every length from 1 to `i32.MAX` (OpenBLAS counts in 32-bit `int`) go to `cblas_dgemm`, and every other case, errors included, is glowworm's own `matmul`, so the two can't disagree on shapes. BLAS adds in blocks, so on values whose sums round the last bits may differ from glowworm's, as NumPy's do. The C call is `blocking`, running on a helper thread, and Lugha passes each array as a bare pointer, so every length crosses as a parameter of its own. Another package reads an array's values through the public `values()`, which gives them in row-major order; writing to that list never changes the array. `lughac test` from the top folder runs both packages' tests, so it needs OpenBLAS installed; `lughac test test` checks glowworm alone.

## Open questions

None.
