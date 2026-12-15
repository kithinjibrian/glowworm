# TODO

What's next, most pressing first. Each item is one PRP.

- **Reductions along an axis:** the same functions along one axis, optionally keeping it as length 1.
- **Transpose:** `permute_dims` and `matrix_transpose`.
- **Joining arrays:** `concat` and `stack`.
- **Slicing:** `slice(a, [..])` with `at`, `range`, `all`, `new_axis` and `ellipsis`, following Python's rules.
- **Matrix multiply:** `matmul` and `vecdot`, a plain loop in i-k-j order.
- **`remainder`:** the partner of `floor_divide`, taking the sign of the divisor.
- **Wrap long printed lines** at 75 characters, as NumPy does, with continuation lines indented under the first value.
- **Print floats as NumPy does,** with decimal points aligned and trailing zeros trimmed.
