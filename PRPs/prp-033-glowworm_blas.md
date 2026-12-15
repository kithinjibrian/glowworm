## FEATURE: `glowworm_blas`, a separate package for fast float `matmul` through OpenBLAS

## OBJECTIVE

A caller who multiplies large float matrices adds one package and grants it `ffi`, then calls `glowworm_blas.matmul(a, b)` in place of `gw.matmul(a, b)`: the same results and errors, hundreds of times faster. A 400 × 400 product takes about 3 ms instead of 2.6 s on this machine. glowworm itself stays free of C code and needs no grant.

```toml
# the caller's lugha.toml
[packages]
glowworm = "libs/glowworm"
glowworm_blas = { path = "libs/glowworm/blas", allow = ["ffi"] }
```

```lugha
import glowworm as gw;
import glowworm_blas as blas;

let a = gw.full([400, 400], 0.5)?;
blas.matmul(a, a)?          // as gw.matmul(a, a)? gives, through OpenBLAS's dgemm
blas.matmul(a, gw.ones<f64>([3, 3])?)
                            // Err(InnerLengthsDiffer([400, 400], [3, 3])), as gw.matmul
blas.matmul(gw.ones<f64>([2, 3, 4])?, gw.ones<f64>([4, 5])?)?
                            // a stack: gw.matmul does it, unaccelerated for now
```

A program without the grant is refused at build time: `error[E0333]: package glowworm_blas declares C code … but has no ffi permission`.

## CONTEXT

- Read first: `src/linalg.la` (`matmul`), `src/array.la` (`values`), the design's sections "Matrix multiply" and "Element types", and the Lugha reference pages `concepts/14-c-interop` and `concepts/13-modules-and-packages`.
- **In glowworm:** changes `src/array.la` (`values` becomes public), `docs/design.md`, `CHANGELOG.md`, `TODO.md` and `CLAUDE.md` (the layout, and what the test command now needs).
- **New:** the package `blas/`, holding:
  - `blas/lugha.toml`
  - `blas/src/lib.la`
  - `blas/glue.c`
  - `blas/test/matmul_test.la`
  - `blas/README.md`, saying what it needs: OpenBLAS's development package, and the `ffi` grant.
- The design rules this builds:
  - **Fast float `matmul` through BLAS lives in a separate package**, `glowworm_blas`, so that glowworm needs no `ffi` grant.
  - **A bad input is a value**: shapes are checked before C is called, and C is never given an input it would reject.
  - **Never add a package to `lugha.toml` without a PRP line saying why**: `glowworm_blas` depends on `glowworm` at `..`, for `NdArray` and its errors, and links OpenBLAS, for `dgemm`.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **glowworm:** `values(self): T[]` becomes `public`: an array's values in row-major order, gathered once for a view, shared until written for an array in the standard layout. Another package can't read an array's values efficiently without it; today only `get`, one index at a time, can.
- **`glowworm_blas.matmul(a: NdArray<f64>, b: NdArray<f64>)`** gives what `gw.matmul(a, b)` gives:
  - **Two matrices** with each length at least 1 and at most `i32.MAX` (OpenBLAS's default build counts in 32-bit `int`) go to `cblas_dgemm`, row-major, through `blas/glue.c`.
  - **Every other case** goes to `gw.matmul`, so the results and errors are identical: one-axis arrays, stacks, a length of 0, a length too large for `int`, and every shape error.
- **The C side:**
  - It is declared `extern blocking fun`, so a long product runs on a helper thread and other tasks keep running.
  - Each array goes to C with its length as a parameter of its own, as Lugha requires. The glue passes the leading dimensions, and C writes the result into a `mut f64[]` Lugha made.
- **`blas/lugha.toml`:**
  - `[link] pkg-config = ["openblas"]` and `c = ["glue.c"]`;
  - `[packages] glowworm = ".."`.
- **`blas/README.md`** says what to install (`libopenblas-dev`, or the platform's OpenBLAS with `pkg-config`), the line a program adds to `lugha.toml`, and that results equal `gw.matmul`'s up to the last bits of rounding, since BLAS adds in its own order.
- **glowworm's design** records how the package is laid out, that it is a drop-in for float `matmul`, and that `values` is public. **`CLAUDE.md`** gets the package's folder, and says that `lughac test` from the top folder now runs both packages' tests, so it needs OpenBLAS, while `lughac test test` checks glowworm alone. **`CHANGELOG.md`** gets both changes, and the item comes off `TODO.md`.

### Must NOT Do

- **No C in glowworm itself**, and no `ffi` grant in its `lugha.toml`.
- **No accelerated stacks, `vecdot` or other BLAS routines** (`dgemv`, `ddot`): one routine, the one that matters most. Others follow if a use needs them.
- **No `f32`** (`sgemm`): glowworm's float functions are for `f64` so far.
- **No choice of BLAS at run time**, and no bundling of OpenBLAS: the platform's library is linked through `pkg-config`.

## DESIGN

`blas/src/lib.la`:

```lugha
extern blocking fun glowworm_dgemm(a: f64[], b: f64[], mut c: f64[], m: c_long, n: c_long, k: c_long);
```

`matmul` checks `a.ndim() == 2 && b.ndim() == 2`, then `a.shape()[1] == b.shape()[0]`, then that each of `m`, `n` and `k` is between 1 and `i32.MAX`. If all hold, it makes `c = [0.0; m * n]`, calls the glue with `a.values()` and `b.values()`, and returns `gw.from([m, n], c)`, which can't fail. Otherwise it returns `gw.matmul(a, b)`.

`blas/glue.c` calls `cblas_dgemm(CblasRowMajor, CblasNoTrans, CblasNoTrans, m, n, k, 1.0, a, k, b, n, 0.0, c, n)`. Every length is checked on the Lugha side, so OpenBLAS never reports an illegal parameter.

## CALLS MADE IN DISCOVERY

Probed in the scratchpad with OpenBLAS 0.3.32, a stand-in package, and a program granting it `ffi`:

- **An array's length is a parameter of its own**: Lugha passes only the pointer. The probe first gave `dgemm` shifted arguments ("parameter number 3 had an illegal value"), until each length was declared. The glue takes lengths explicitly.
- **400 × 400 took 3 ms through OpenBLAS**, against 2,647 ms for `gw.matmul` (100 × 100: 36 ms; 200 × 200: 325 ms), so the package is worth its separate grant.
- **The package's own tests need no grant**; a program using it without one stops with E0333, naming the package and its C. That makes the separate package cost nothing to callers who don't use it, as the design intended.
- **A drop-in, falling back to `gw.matmul`**, rather than a second set of shape rules: the errors and the unaccelerated cases stay exactly `gw.matmul`'s, and only the case BLAS does best is sent to C.
- **Results equal `gw.matmul`'s exactly on values that add without rounding.** On others they differ in the last bits, since BLAS adds in blocks: that is NumPy's behaviour too, as NumPy's `matmul` calls BLAS. Tests use values whose products and sums are exact.
- **`values` made public** rather than a new `to_list`: it already means "the values in row-major order", and one name inside and outside is simpler. Writes to the list don't reach the array, since Lugha copies a shared list on write.
- **`pkg-config = ["openblas"]`**, as installed here: it finds the header and library wherever the platform puts them.
- **Found while building:** `lughac test` reads every `.la` file under the current folder, so from the top folder it runs `blas/`'s tests too, and needs OpenBLAS. Chosen: keep the one command as the check for both packages, rather than splitting it or moving the package out; `lughac test test` checks glowworm alone.
- **The package lives in `blas/`** inside this repository, depending on glowworm at `..`, so the two change together; a caller points at it by path.

## TESTS

In `blas/test/matmul_test.la`, each expected result also checked against `gw.matmul`:

- [ ] A 2 × 3 by 3 × 2 product of small integers equals `gw.matmul`'s, printed.
- [ ] A 64 × 64 product of halves and small integers equals `gw.matmul`'s value for value.
- [ ] Views as inputs (a transpose, a strided slice) give the same as their copies.
- [ ] Shape errors (`InnerLengthsDiffer`, `TooFewAxes` for 0-D) equal `gw.matmul`'s.
- [ ] One-axis inputs, a stack and a length of 0 give `gw.matmul`'s result.
- [ ] NaN and infinity propagate as in `gw.matmul`, where both give the same (a NaN in `a` makes its row NaN).

In glowworm:

- [ ] `values()`: a view gives its values in row-major order, and writing to the list leaves the array unchanged. That it is public is shown by `blas/`, another package, calling it; glowworm's own tests see package items anyway.

## ACCEPTANCE

- [ ] `glowworm_blas.matmul` behaves as in the objective, and a 400 × 400 product is under 50 ms
- [ ] `lughac test` passes in the top folder (both packages) and in `blas/`; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO, CLAUDE.md and the README updated
