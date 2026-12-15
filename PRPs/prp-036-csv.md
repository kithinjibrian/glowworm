## FEATURE: Write arrays to CSV text and read them back, with `to_csv` and `from_csv`

## OBJECTIVE

A caller turns a 1-D or 2-D array of numbers into CSV text, and CSV text into an array, so data can come in from files, spreadsheets and NumPy (`np.savetxt(…, delimiter=",")`), and results can go out to them. Like every glowworm operation these touch no files: the caller reads and writes the text with `Fs`. NumPy's `.npy` format is the next PRP.

```lugha
let m = gw.from([2, 3], [1.5, -0.0, 0.0 / 0.0, 1.0e16, 2.0, 3.0])?;
gw.to_csv(m)?                 // "1.5,-0.0,NaN\n1.0e16,2.0,3.0\n"

let text = dir.read_file("data.csv")?;         // the caller reads the file
let data = gw.from_csv<f64>(text)?;            // shape [rows, columns]
gw.from_csv<f64>("1, 2\n\n# a comment\n3,nan\n")?
                              // array([[ 1.,  2.],
                              //        [ 3., nan]]): spaces, blank lines and comments skipped
gw.from_csv<i64>("1,2\n3\n")  // Err(RaggedLine(2, 1, 2))
gw.from_csv<i64>("1,x\n")     // Err(CantParse("x", 1, 2))
```

## CONTEXT

- Read first: `src/print.la` (`Printable`, how an element type says how its values print), `src/error.la`, and the design's sections "Rules every part keeps" and "Element types".
- Changes `src/error.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `src/csv.la` and `test/csv_test.la`.
- The design rules this builds:
  - **Operations touch nothing outside themselves**: no `Fs`. The text is the caller's to read and write.
  - **A bad input is a value**: text that isn't a table of numbers is an error naming the line and column, never a crash.
  - **An element type says what it can do through an interface**, as `Printable` and `FloorDivisible` do, since Lugha can't specialise.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **A public interface `FromText: Display`**, with `from_text(text: string): Option<Self>`. Implemented for `i64` and `f64`:
  - Spaces around the text are ignored, and a leading `+` is allowed.
  - `f64` also reads `nan`, `inf` and `infinity` in any case, with a sign, as Python's `float` does, since Lugha's `parse_f64` doesn't. That covers `NaN`, `-inf` and `Infinity`.
  - Anything else is `None`.
- **`to_csv<T: FromText>(a): Result<string, ArrayError>`** writes the array as NumPy's `savetxt(…, delimiter=",")` lays it out:
  - A 2-D array is one line per row, with values separated by `,`. A 1-D array is one value per line.
  - Every line ends with `\n`.
  - Each value is written as its `Display` gives it, which for `f64` is the shortest text that reads back to the same float. So a written array reads back exactly, `-0.0` and NaN included.
- **`from_csv<T: FromText>(text): Result<NdArray<T>, ArrayError>`** reads a table:
  - **The result is always 2-D**, `[lines, values per line]`, whatever the counts. A single row stays `[1, n]`, and text with no values gives `[0, 0]`.
  - Values are separated by `,`, and lines by `\n` or `\r\n`.
  - Blank lines, and lines whose first non-space character is `#`, are skipped, as NumPy's `loadtxt` skips them.
- **Three new errors:**
  - `CantParse(text, line, column)`: a value that isn't one, with 1-based line and column numbers counting every line of the text.
  - `RaggedLine(line, found, expected)`: a line with a different count of values than the first.
  - `NotCsvShape(shape)`: `to_csv` was given an array without one or two axes.
- Export `FromText`, `to_csv` and `from_csv`; a doc comment for each item; update the design and the changelog. `TODO.md` gets "NumPy's `.npy` format" as the next item.

### Must NOT Do

- **No file access**, and no `Fs` parameter.
- **No quoted fields, other delimiters, headers or column choices**: numbers only, `,` only, as `savetxt` and `loadtxt` with `delimiter=","` write and read them.
- **No squeezing on read**: see the calls below.
- No strings or bools: `FromText` is for `i64` and `f64`.

## DESIGN

`src/csv.la` holds `FromText`, its two impls, `to_csv` and `from_csv`.

**`to_csv`** checks the rank, then writes each row's values joined by `,`, each line ending in `\n`. A 1-D array writes one value per line, and an empty array writes nothing.

**`from_csv`** splits the text on `\n`, dropping a trailing `\r` from each line. It skips blank lines and `#` lines, splits the rest on `,`, and parses each field with `T.from_text`, keeping the 1-based line and column for errors. Every line must have as many values as the first kept line. The result is `from([lines, count], values)`.

`f64.from_text` trims the field, takes an optional sign, and compares the rest in lower case with `nan`, `inf` and `infinity`. Anything else goes to `parse_f64`, without a leading `+`, which it refuses. `i64.from_text` trims, drops a leading `+`, and calls `parse_i64`.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5 and Lugha's `parse_f64` and `parse_i64`:

- **Text, not files**: the library's first rule keeps `Fs` out, so reading and writing files is one line for the caller, and the functions are testable without files.
- **Always 2-D on read**: NumPy's `loadtxt` squeezes, so one row comes back `(n,)`, one column `(n,)` and one value `()`. A `[1, 3]` array then doesn't survive a round trip, and a file's shape decides the rank. A table has rows and columns, so glowworm always gives both, and `squeeze` or `flatten` turns it into 1-D when wanted. A 1-D array written as a column reads back as `[n, 1]`.
- **Values written as `Display` writes them**, not NumPy's `%.18e` (`1.500000000000000000e+00`): Lugha's shortest form reads back exactly and is what a person expects to see. NumPy reads it, `NaN` and `1.0e16` included.
- **`nan`, `inf`, a `+` and spaces are read by glowworm**, since Lugha's `parse_f64` refuses them and NumPy and other tools write them. Of 16 forms tried, `parse_f64` refused 11; glowworm reads 8 of those. It still refuses the empty field, `0x10` and `1_000`.
- **`#` lines and blank lines skipped**, as `loadtxt` does by default, so a file with a comment header reads.
- **1-based line and column numbers in errors**, as text editors count them, counting skipped lines too, so the number finds the line in the file.
- **An interface `FromText`**, as `Printable` is: the element type says how to read its values, and a caller's own number type can join in.

## TESTS

In `test/csv_test.la`, each expected text checked against NumPy's `loadtxt` and `savetxt`:

- [ ] `to_csv` of a 2-D float array with NaN, infinities, `-0.0` and a large value; of a 1-D array (one per line); of an integer matrix.
- [ ] `to_csv` of 0-D and 3-D arrays is `NotCsvShape`; an empty `[0, 3]` array writes `""`.
- [ ] A round trip of each written array reads back the same values, as `[rows, columns]`, `NaN` and `-0.0` included.
- [ ] `from_csv` with spaces, `\r\n`, blank lines, `#` lines, `nan`, `+inf`, `Infinity` and `1e+16`.
- [ ] A single row reads as `[1, n]`, a single value as `[1, 1]`, and an empty text as `[0, 0]`.
- [ ] `RaggedLine` and `CantParse` with their line and column numbers, counting skipped lines; `1.5` read as `i64` is `CantParse`.
- [ ] `FromText` directly: what each impl accepts and refuses.

## ACCEPTANCE

- [ ] `to_csv` and `from_csv` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
