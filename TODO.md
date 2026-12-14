# TODO

What's next, most pressing first. Each item is one PRP.

- **Reshape family:** `reshape` with one `-1` to infer, `flatten`, `squeeze` and `expand_dims`; they change only the shape.
- **`map` and same-shape `zip_with`:** apply a function to every value, or to the values of two arrays of the same shape, giving a new array of any element type.
- **Broadcasting and arithmetic:** `broadcast_shapes`, a broadcasting `zip_with`, and `add`, `subtract`, `multiply`, `divide`, `negative` returning a `Result`, with `Scalar`'s checked integer operations.
- **Wrap long printed lines** at 75 characters, as NumPy does, with continuation lines indented under the first value.
- **Print floats as NumPy does,** with decimal points aligned and trailing zeros trimmed.
