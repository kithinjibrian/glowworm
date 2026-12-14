# TODO

What's next, most pressing first. Each item is one PRP.

- **Private fields and accessors:** `shape()`, `ndim()`, `size()`, and a package-only constructor that trusts its caller.
- **`ArrayError`:** an error enum in place of `from`'s strings, with the same messages.
- **Printing as NumPy does:** nested by axis, aligned, `array(7)` for 0-D, shortened past 1000 values.
- **Reading and writing values:** `get` and `set`, with negative indexes.
- **`Scalar` and the fill creators:** `Scalar` for `i64` and `f64`; `full`, `zeros`, `ones` and the `_like` forms.
