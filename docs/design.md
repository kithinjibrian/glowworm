# glowworm's design

glowworm is a library of n-dimensional arrays in Lugha. This document says what an array is, the rules every part of the library keeps, and the questions still open. What it decides is followed; an open question is settled with the owner before the work that depends on it starts, and moves into the decided part when it is.

## What an array is

An `NdArray<T>` is a **shape** and a **flat list of values** that fills it.

- **The shape** is an `i64[]` of dimensions, one per axis. Its length is the array's rank, and the rank is not part of the type: a 2-D and a 3-D array of `i64` are both `NdArray<i64>`.
- **The values** are stored flat in **row-major order**: the last axis changes fastest. In a shape `[2, 3]`, the value at `[i, j]` is the value at `i * 3 + j`.
- **Its size** is the product of its dimensions. A shape `[]` is a 0-D array and holds one value. A dimension of 0 makes an array that holds none.
- **Element types are generic.** An array holds one type `T`, chosen when the program is compiled. There is no runtime element type and no promotion between types.

Lugha's arrays are values on a shared, copy-on-write buffer: copying an `NdArray` copies no values, and a write copies the buffer only while it is shared. So an array handed to `from` is never changed through the `NdArray`, and the `NdArray` is never changed by later writes to the caller's array.

## Rules every part keeps

1. **An array's shape always fits its values.** Every public way to make or change an array checks this, so no other function has to.
2. **A bad input is a value, not a crash.** A shape, index or value the caller passed that the library can't use returns a `Result` error saying what went wrong, naming the shape or index. The library never panics on what a caller passed.
3. **Operations touch nothing outside themselves.** Making and working on arrays take no capabilities (`Console`, `Fs`, `Clock`), so the same inputs always give the same answer.

## Making an array

`from(shape, values)` makes an array and checks the shape, in this order:

1. **A negative dimension is refused**, naming the shape. This comes first because two negative dimensions multiply to a positive size: `[-2, -3]` would otherwise pass with six values.
2. **A shape whose size can't be counted in an `i64` is refused**, naming the shape. Lugha panics on integer overflow, so the size is a checked product. A dimension of 0 is left out of that product rather than ending it, so `[0, 2^32, 2^32]` is refused even though it would hold nothing: its other dimensions still can't be counted. NumPy does the same ([ctors.c](https://github.com/numpy/numpy/blob/main/numpy/_core/src/multiarray/ctors.c)).
3. **A number of values that isn't the size is refused**, naming both.

## Arithmetic between two arrays

**There are no operators between two arrays for now.** In Lugha an operator such as `+` must return the array itself, not a `Result`, so `a + b` on two arrays of different shapes could only panic, breaking rule 2. Arithmetic between two arrays is a named function returning a `Result`, such as `add(a, b)`.

Every library surveyed (Rust ndarray, gonum, Julia, Nx) panics on a shape mismatch in `a + b` instead. Operators can be added later without breaking anyone's code, once real use shows how much the nested calls cost; taking them away could not be done without breaking it.

## Printing

An array prints as `array([…])` with its values in row-major order, separated by `, `. The shape isn't shown, so `[2, 3]` and `[6]` holding the same values print the same. Whether that changes is question 5.

---

## Open questions

Each has a recommended answer and the realistic alternative. The research behind them is in the survey of NumPy, Rust ndarray, Julia, xtensor, gonum and Nx done for this design.

### 1. Should the fields be private?

`shape` and `data` have no visibility marked, which in Lugha means every module in glowworm can read them and build an `NdArray` without `from`'s checks. Other packages can't.

- **Recommended:** mark both `private`, with package-visible accessors and one package-visible constructor that trusts its caller, so rule 1 is kept in one file. NumPy deprecated direct access to its struct's fields for the same reason.
- **Alternative:** leave them package-visible and rely on review.

### 2. Should errors be a string or an enum?

`from` returns `Result<NdArray<T>, string>`.

- **Recommended:** an `ArrayError` enum carrying the shapes or index involved, with `Display` giving today's messages, before more functions depend on `string`. Callers can then tell errors apart without matching text.
- **Alternative:** keep `string`.

### 3. Does integer overflow inside the values crash?

Lugha panics on `i64` overflow and on integer division by zero, so a `sum` of large `i64` values, or a `divide` with a zero, would crash on values the caller passed, breaking rule 2.

- **Recommended:** element arithmetic goes through checked operations on integers (`checked_add`, `checked_mul`, `checked_div`) and returns an error naming the element. Floats need no check: they give `inf` or `NaN`.
- **Alternative:** follow Lugha and panic, and say so in rule 2.

### 4. Should a shape too large to allocate be refused?

A shape such as `[2^31, 2^31]` can be counted in an `i64` but can't be allocated, and making one would crash.

- **Recommended:** no cap for now, stated as a known limit.
- **Alternative:** refuse any shape above a fixed number of values.

### 5. How should an array print?

- **Recommended:** NumPy's form: values nested by axis (`array([[1, 2, 3], [4, 5, 6]])`), aligned to a common width, a 0-D array as `array(7)`, and long arrays shortened with `...` and the shape shown, past about 1000 values ([numpy.set_printoptions](https://numpy.org/doc/stable/reference/generated/numpy.set_printoptions.html)).
- **Alternative:** keep the flat values and print the shape beside them.

### 6. Which element types, and through which interface?

Lugha's `Num` bound covers only its built-in number types, and generic code can't produce a zero or a one from it.

- **Recommended:** glowworm's own `Scalar` interface (`zero()`, `one()`, the checked operations of question 3), with `Float` beside it for `sqrt`, `exp` and `mean`; `i64` and `f64` first, others when asked for. Converting between element types is an explicit `map`.
- **Alternative:** use `Num` only and pass a zero in as a parameter.

### 7. How do views work, when they come?

Transpose, slicing and broadcasting copy values until arrays can share a buffer.

- **Recommended:** add `strides: i64[]` and `offset: i64`, counted in elements and signed, over the same shared buffer, with Rust ndarray's rule that the lowest and highest reachable positions lie inside it. A view shares the buffer until it is written to, then gets its own copy: a write never reaches the array it was taken from. That rules out NumPy's surprise writes through views. Logical order stays row-major whatever the strides.
- **Alternative:** separate view types, as Rust ndarray has.

### 8. How are values read and sliced?

Lugha can't overload `a[i]` on a struct.

- **Recommended:** `get` and `set` methods taking an index per axis, a negative index counting from the end, and an error for an index out of range. Slicing takes one small value per axis (`at(i)`, `range(start, stop, step)`, `all()`, a new axis, an ellipsis) and follows Python's rules: stops are exclusive, out-of-range bounds clip, and a negative step walks backwards from the end. A step of 0 is an error.
- **Alternative:** Rust ndarray's rules, which apply the step after the range, so `1..3` with step `-1` gives `[2, 1]` where Python gives nothing.

### 9. Whose names?

- **Recommended:** the Python array API standard's, revision 2025.12 (`permute_dims`, `concat`, `matmul`, `vecdot`, `sum`, `argmax`), as free functions like `from`, with cheap accessors as methods. The standard leaves error handling out of scope, so returning `Result` doesn't conflict with it ([array API](https://data-apis.org/array-api/latest/)).
- **Alternative:** NumPy's older names (`transpose`, `dot`) or glowworm's own.

### 10. What do reductions of an empty array give?

- **Recommended:** `sum` gives 0 and `prod` gives 1; `min`, `max`, `argmin`, `argmax` and `mean` return an error.
- **Alternative:** `mean` of an empty float array gives `NaN`, as NumPy does with a warning.

### 11. Where does fast matrix multiply live?

Any Lugha package that calls C makes every package using it grant `allow = ["ffi"]`.

- **Recommended:** a plain loop in glowworm, and an optional `glowworm_blas` package that calls BLAS for `f64`, so glowworm itself calls no C.
- **Alternative:** link BLAS in glowworm.

### 12. Is a 2-D matrix type ever wanted?

- **Recommended:** no, until a use asks for one; the rank stays dynamic.
- **Alternative:** a `Matrix<T>` built on `NdArray<T>`, with checked 2-D shape.

### 13. Should arithmetic between an array and a single value be an operator?

`a * 2.0`, `a + 1.0` and `-a` keep the array's shape, so they can't fail on shape, and Lugha allows them as operators.

- **Recommended:** yes, alongside the named functions, once question 3 is settled for integers.
- **Alternative:** named functions only, the same as between two arrays.
