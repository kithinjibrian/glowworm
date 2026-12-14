# Changelog

What has shipped, newest first.

## Unreleased

- **Reshaping:** `reshape(a, shape)` gives an array a new shape of the same size, working out one `-1`; `flatten(a)` makes it one axis; `squeeze(a, axes)` takes out length-1 axes; `expand_dims(a, axis)` puts one in. The values and their order never change, and nothing is copied until one side is written to. New errors: `CantReshape`, `AxisOutOfRange`, `AxisNotLengthOne` and `RepeatedAxis`.
- **Ranges and diagonals:** `arange(start, stop, step)` makes the integers from `start` up to, not including, `stop`; `linspace(start, stop, num)` makes `num` evenly spaced floats with both ends included and the last exactly `stop`; `eye(n_rows, n_cols, k)` makes ones on a diagonal and zeros elsewhere. A step of 0 is a `ZeroStep` error and a range too long to count a `RangeTooLong` one.
- **Filled arrays:** `full(shape, value)`, `zeros(shape)` and `ones(shape)` make an array with every value the same, refusing the same shapes as `from`; `full_like`, `zeros_like` and `ones_like` take the shape of an array you have. `zeros` and `ones` need the element type to be a `Scalar`, which `i64` and `f64` are and a type of your own can be.
- **Reading and writing one value:** `get(index)` reads the value at an index, one entry per axis, and `set(index, value)` writes it; a negative entry counts from the end of its axis. A wrong number of entries is `WrongIndexCount` and an entry outside its axis is `IndexOutOfRange`, both holding the index as given and the shape. Copies taken before a `set` keep their values.
- **Printing:** an array prints as NumPy does: values nested by axis inside `array(…)` and right-aligned to a common width; `array(7)` for a 0-D array; `array([], shape=[0, 4])` for an empty one with more than one axis; and past 1000 values, the first and last three entries of each long axis with the shape after. Long lines aren't wrapped yet, and floats print as Lugha prints them.
- **Errors say what kind they are (changes `from`'s error type):** `from` returns an `ArrayError` instead of a string, with a variant per check (`NegativeDimension`, `ShapeTooLarge`, `WrongValueCount`) holding the shape and count involved. The messages printed are unchanged, and `?` passes it up as Lugha's `Error`.
- **Reading an array's shape:** `shape()`, `ndim()` and `size()` give an array's dimensions, its number of axes and its number of values. Its fields are now private, so `from` is the only way to make an array.
- **Fix: a huge shape crashed `from`.** A shape whose size overflows an `i64`, such as `[2^32, 2^32]`, now returns an error naming the shape instead of crashing. A dimension of 0 doesn't hide the overflow.
- **The array type is exported:** callers can name `NdArray`, for example in a function that takes or returns an array.
- **Making an array:** `from(shape, values)` makes an `NdArray` from a shape and its values in row-major order. It refuses a shape with a negative dimension, and a number of values that isn't the product of the dimensions, with an error naming them. A 0-D array (shape `[]`) holds one value; a dimension of 0 holds none.
