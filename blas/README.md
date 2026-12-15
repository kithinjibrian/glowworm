# glowworm_blas

Fast float matrix products for glowworm, through OpenBLAS.
`glowworm_blas.matmul(a, b)` is a drop-in for `glowworm.matmul(a, b)` on
`f64` arrays. It gives the same results and errors, and sends products of
two matrices to OpenBLAS's `dgemm`: a 400 × 400 product takes a few
milliseconds instead of seconds. Every other case (one-axis arrays,
stacks, lengths of 0) is glowworm's own `matmul`.

The package calls C, so it is kept apart from glowworm: a program that
doesn't use it needs neither OpenBLAS nor any grant.

## What it needs

- **OpenBLAS with its header and `pkg-config` file.** On Debian or Ubuntu:
  `sudo apt install libopenblas-dev`.
- **The `ffi` grant**, in the `lugha.toml` of the program that uses it:

  ```toml
  [packages]
  glowworm = "libs/glowworm"
  glowworm_blas = { path = "libs/glowworm/blas", allow = ["ffi"] }
  ```

  Without it the build stops with `error[E0333]`, naming this package and
  its C.

## Results

On values whose sums don't round, such as small whole numbers and halves,
the results equal `glowworm.matmul`'s exactly. On others they may differ
in the last bits, since BLAS adds in blocks rather than in order. NumPy's
`matmul`, which calls BLAS too, behaves the same way.

## Tests

`lughac test`, run in this folder, runs this package's tests. Run from
glowworm's top folder, it runs glowworm's tests and these together, so
OpenBLAS must be installed there too. `lughac test test` in the top folder
checks glowworm alone.
