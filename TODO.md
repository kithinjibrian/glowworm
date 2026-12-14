# TODO

What's next, most pressing first. Each item is one PRP.

- **Fix: `negative` gives `0.0` for `0.0`,** where IEEE 754, NumPy and `-a` give `-0.0`: it computes zero minus the value. Floats should negate directly.
- **`floor_divide`:** integer division rounding down, with division by zero an error.
- **Wrap long printed lines** at 75 characters, as NumPy does, with continuation lines indented under the first value.
- **Print floats as NumPy does,** with decimal points aligned and trailing zeros trimmed.
