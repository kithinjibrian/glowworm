# TODO

What's next, most pressing first.

- **Export `NdArray`.** `src/lib.la` exports only `from`, so callers can't name the type of the array they get back.
- **Decide whether printing shows the shape.** Today a 2 × 3 array and a 6-long one print the same. NumPy nests the values by dimension (`[[1, 2, 3], [4, 5, 6]]`); another choice is to print the shape beside the values.
- **Write `docs/design.md`.** Record what is decided (row-major order, a shape always fits its values, errors as values) and the questions still open.
