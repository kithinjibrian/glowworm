# CLAUDE.md — glowworm

glowworm is a library of n-dimensional arrays, written in Lugha (`.la` files, compiled by `lughac`). An array is a shape (a list of dimensions) and a flat list of values that fills it.

So far, an `NdArray` is made with `from(shape, data)`. It refuses a shape with a negative dimension and a value count that doesn't fill the shape. It prints as `array([…])`.

Where things are recorded: **docs/design.md** (the library's design: arrays, shapes, the operations on them, and the questions still open), **docs/CODE_STYLE.md** (how code is written and commented), **PRPs/** (a spec per feature), **TODO.md** (what's next), **CHANGELOG.md** (what shipped) and git's log. Create each new file when it is first needed, not before.

---

## HOW WE WORK

- **Talk a new idea through before its PRP,** with small examples, so the user can judge the direction. For glowworm that means a few lines of Lugha that use the feature, and what each one gives back or prints.
- **Claude writes the code, tests and docs; the user sets the direction and approves each PRP and each merge.** Code follows the rules here and in `docs/CODE_STYLE.md`. Scratch experiments go in the scratchpad, not the project.
- **PRPs are small.** Each is one piece that can be built and tested in a sitting, so reviews stay focused.
- **A feature needs an approved PRP** in `PRPs/prp-{NNN}-{feature_name}.md` (next unused number, never reused; from `PRPs/TEMPLATE.md`). Without one: no code; run a discovery (`PRPs/DISCOVERY.md`): research first (the repository, the Lugha reference, and online sources such as how NumPy and other established array libraries solve the problem), decide every question that research or judgement can settle, and list those calls in the PRP for review; ask only what rests on the user (facts only they know, their priorities and scope, taste with no better answer, reopening a settled rule), one question at a time, each with a recommended answer; then write the PRP and wait for approval. Chores and small fixes skip the PRP when the user says so.
- **One PRP at a time.** If the scope grows mid-way: stop, say what you found, update the PRP and get approval before going on.
- **Git:** a local branch per PRP or chore, from `main`. Never push and never open a pull request. Stage files by name, never `git add -A`. Merge (`git checkout main && git merge --ff-only <branch>`) only when the user says it's okay, then delete the branch.
- **Test, then hand over.** The failing tests first, then the code, then the formatter's check and the tests (`lughac fmt --check` and `lughac test`). Report what passed and give the user the commands to try the feature themselves.
- **Never make a design choice silently.** Check `docs/design.md` first. What it decides is followed, not re-litigated. A question it doesn't cover, or one of its open questions, is settled by research, the rules already written and judgement: write the choice and its reason into the design and tell the user what you chose, so they can object. Stop and ask only a truly hard question: one where you can't say "the best answer is X, because Y", or that reopens a decided rule. The design document changes in the same piece of work as the code.
- **Lugha files stay at or under 500 lines**, tests included. At the limit, propose a split (file names and what moves) and wait.
- **Never add a package to `lugha.toml` without a PRP line saying why.**
- After shipping: update CHANGELOG, TODO (remove what's done) and this file if a command or rule changed.

## COMMIT MESSAGES

A commit message is read in `git log` by someone who has only the code and the log. It says what changed and why, and stands on its own.

- **Subject:** one line, at most 72 characters, no full stop, saying what the change does for someone using glowworm.
  - A feature: plain words. `Add reshape, which keeps the values and checks the new shape fits`
  - A bug fix: `Fix: ` and the bug as the user saw it. `Fix: a shape with a negative dimension was accepted`
  - Everything else (formatting, renames, docs, tooling): `Chore: ` and what. `Chore: split printing out of array.la`
- **Body,** after a blank line, wrapped at 72 characters, in full sentences:
  - why the change was needed, and what behaves differently now;
  - anything surprising: a trade-off, an approach tried and dropped, a limit left on purpose;
  - what it doesn't do yet, when someone would expect it to.
  A one-line chore needs no body.
- **Never in a commit message:**
  - PRP or open-question numbers, or any document's name (`design.md`, `TODO.md`): state the rule or the reason itself;
  - the conversation: "as discussed", "per the user", "Claude", sessions;
  - attribution lines (`Co-Authored-By`, "Generated with …");
  - a list of the files changed: the diff already says that.

Good:

```
Fix: a shape with a negative dimension was accepted

from only compared the shape's size with the number of values, so
[-2, -3] passed with six values, since -2 × -3 is 6. A negative
dimension is now refused before the size is worked out, with an error
naming the shape.
```

Bad:

```
PRP-002: implement shape checks per design.md

Done as discussed. Changed src/array.la, test/glowworm_test.la.
```

The bad one says where the work was planned and which files moved; it never says what changed or why.

## TESTING

- **Test first.** For every new function, a failing test, then the least code that passes it. Every new `public` function gets a happy-path test and one per error it can return. Test behaviour callers see.
- Tests are `@test` functions in `test/`, one file per area (`test/from_test.la`, `test/reshape_test.la`). Arrays used as test cases are written inline in the test, small enough to work out by hand.
- Edge shapes get a test wherever they apply: 0-D (shape `[]`, one value), a dimension of 0 (no values), and a dimension of 1.
- A rule in the design document that says what an operation gives (a shape, values, an error) has a test that states it.
- A task is done when `lughac fmt --check` is clean and `lughac test` passes, both run from the repository's top folder.

## SECURITY

- Never trust input (shapes, indexes, values read from files or CLI args) without validating it: a bad shape or an index out of range must be refused with an error, never a panic. The one exception is an operator (`+`, `-`, `*`, `/`, unary `-`), which can't return an error: it panics with the error its named function returns, and that function is the checked way.
- Never hardcode credentials, keys or tokens, not even in examples.

## PROTECTED FILES

Never read, modify or delete: `.env` and `.env.*`; `lugha.lock` (changes only as a side effect of `lughac`); `LICENSE` (if added, the user's). If a task seems to need one, stop and ask. If a `.claude/settings.json` is added, keep its deny rules in step with this list.

---

## COMMANDS

Run from the repository's top folder, the Lugha project.

```bash
lughac check src/lib.la                    # lex, parse, type-check; --diagnostics=json for tools
lughac run examples/main.la                # run the example
lughac test                                # run the @test functions of glowworm and blas/ (needs OpenBLAS)
lughac test test                           # glowworm's tests alone, without OpenBLAS
lughac fmt [paths…] [--check]              # format .la files
lughac explain E0401                       # an error code's page
lughac skill [page] [--list] [--search T]  # the Lugha language reference
```

## STACK

- **Lugha 0.18** (`lughac 0.18.x`): statically typed, compiled to native code, memory by reference counting. Read the Lugha skill (`lughac skill`) before writing Lugha.
- Packages beyond `std`: none for glowworm. `blas/` is a second package, `glowworm_blas`, which depends on glowworm and links OpenBLAS (`libopenblas-dev`); it calls C, so programs using it grant `allow = ["ffi"]`.

## ARCHITECTURE

glowworm is one library package, laid out as `lughac init --lib` made it: `src/lib.la` (the package entry, which re-exports what callers may use), its other modules beside it in `src/` (`array.la` holds `NdArray` and `from`), `test/` (tests, flat), `examples/` (programs to run), `docs/` (its design) and `blas/`, the separate `glowworm_blas` package for fast float `matmul` through OpenBLAS, with its own `lugha.toml`, `src/`, `test/` and C glue. The layout inside `src/` grows as pieces land.

The rules the library's code follows:

1. **Operations touch nothing outside themselves.** Making, reading and working on an array take no capabilities (`Console`, `Fs`, `Clock`), so the same inputs always give the same answer and stay testable. Printing and reading files are the caller's.
2. **A bad input is a value, not a crash.** A shape that doesn't fit its values, a negative dimension or an index out of range returns a `Result` error saying what went wrong, naming the shape or index; the library never panics on what a caller passed. The one exception is an operator, which can't return an error: it panics with the error its named function (`add`, `divide`, …) would return, as Lugha's `xs[i]` panics where `xs.get(i)` gives `None`. A caller who wants the error calls the function.
3. **An array's shape always fits its values.** Every public way to make or change an array checks this, so no other function has to.
4. **Values are stored flat, in row-major order** (the last dimension changes fastest), unless the design document decides otherwise.

## CODE STYLE

Read `docs/CODE_STYLE.md` before writing code. Every `public` item has a `/** … */` doc comment; every non-obvious decision inside a function has a `//` comment saying why. Comments never name history (versions, PRPs, question numbers) or documents (`.md` files): if a rule matters, state it.
