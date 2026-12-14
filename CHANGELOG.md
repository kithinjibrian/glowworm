# Changelog

What has shipped, newest first.

## Unreleased

- **Errors say what kind they are (changes `from`'s error type):** `from` returns an `ArrayError` instead of a string, with a variant per check (`NegativeDimension`, `ShapeTooLarge`, `WrongValueCount`) holding the shape and count involved. The messages printed are unchanged, and `?` passes it up as Lugha's `Error`.
- **Reading an array's shape:** `shape()`, `ndim()` and `size()` give an array's dimensions, its number of axes and its number of values. Its fields are now private, so `from` is the only way to make an array.
- **Fix: a huge shape crashed `from`.** A shape whose size overflows an `i64`, such as `[2^32, 2^32]`, now returns an error naming the shape instead of crashing. A dimension of 0 doesn't hide the overflow.
- **The array type is exported:** callers can name `NdArray`, for example in a function that takes or returns an array.
- **Printing:** an array prints as `array([…])`, its values in row-major order. The shape isn't shown, so a 2 × 3 array and a 6-long one print the same.
- **Making an array:** `from(shape, values)` makes an `NdArray` from a shape and its values in row-major order. It refuses a shape with a negative dimension, and a number of values that isn't the product of the dimensions, with an error naming them. A 0-D array (shape `[]`) holds one value; a dimension of 0 holds none.
