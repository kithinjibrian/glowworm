# TODO

What's next, most pressing first. Each item is one PRP.

- **Views, part 2:** `reshape` and `flatten` share values when the strides allow it and copy when they don't, as NumPy decides; `broadcast_to` shares values through zero strides.
- **More float functions:** `round`, `trunc`, `abs`, `pow`, `log10` and trigonometry on `Float`, each a method and a function.
- **Float `floor_divide` and `remainder`,** with NumPy's rules for infinity and the sign of zero.
- **Reducing over several axes at once,** as the array API's tuple of axes does.
- **Picking by lists of positions or by masks:** NumPy's advanced indexing, to read and to write.
- **The `glowworm_blas` package:** fast float `matmul` through BLAS, kept out of glowworm so it needs no `ffi` grant.
