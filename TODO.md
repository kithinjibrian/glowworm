# TODO

What's next, most pressing first.

- **Decide whether printing shows the shape.** Today a 2 × 3 array and a 6-long one print the same. NumPy nests the values by dimension (`[[1, 2, 3], [4, 5, 6]]`); another choice is to print the shape beside the values.
- **Write `docs/design.md`.** Record what is decided (row-major order, a shape always fits its values, errors as values, no operators between two arrays for now: they could only panic on a shape mismatch, so array-with-array arithmetic is named functions returning a `Result`) and the questions still open.
