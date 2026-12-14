# Discovery Protocol

Use when a feature request arrives without a PRP: any time a feature is described in a sentence or two without saying what it produces, how it fails, what it touches, and which open decisions it depends on.

Before discovery, make sure the user understands the idea behind the feature: talk it through with a small example first (see "How we work" in CLAUDE.md). Discovery is for deciding, not teaching.

## Research first

Most questions have an answer that can be found or reasoned out. Find it before thinking of asking. In this order:

1. **The repository.** The design, the code, the tests, CLAUDE.md and `docs/CODE_STYLE.md`. A rule written there is followed, not asked about again.
2. **The Lugha reference** (`lughac skill`). What the language and its standard library can and can't do often settles how a thing is built.
3. **Outside sources.** Search online for how established array libraries solve the same problem: for example NumPy's broadcasting rules, the Python array API standard, or how Julia, APL and ndarray (Rust) handle views, strides, slicing and axes. Prefer primary sources (specifications, official documentation) to blog posts.
4. **Your own judgement.** Consistency with the rules already written, the simplest choice that fits the design, naming, and scope that follows from the design.

## Decide

Decide every question that research or judgement can settle. Don't ask the user to confirm a choice you can defend. Record each such call in the PRP's "Calls made in discovery" section, with:

- the choice;
- the reason, and the source when research settled it;
- the realistic alternative you turned down.

The user reviews these calls when they approve the PRP, so a wrong call costs one line of feedback, not a stalled conversation.

When research shows that a rule in the design can't work as written, for example a contradiction or something Lugha can't do, don't quietly work around it. Propose the fix as a call in the PRP, and say which design rule changes.

## Ask only what rests on the user

Ask a question only when the answer depends on something only the user knows or only the user may choose:

- **Facts about their world** that no source can give: what glowworm will be used for, what its callers expect.
- **Priorities and scope:** what to build now and what to leave, when the trade-off is theirs to make.
- **Taste with no better answer:** where research and judgement leave two choices equally good.
- **Changes to what is already decided:** reopening a rule the design settles.

A question passes this test only if you can't say "the best answer is X, because Y". If you can say that, it's a call, not a question.

When a question does pass, ask one at a time and wait for the answer. Give a recommended answer, the reason for it, and the realistic alternatives, so the user can accept with one word (the AskUserQuestion tool, the recommendation first). Say what research found, so the user doesn't have to repeat it.

## What to cover

Work through each of these, by research or judgement first:

1. What it does: the call, and what it returns
2. Who uses it and when: a caller making an array, reading from one, or combining two
3. How it fails: the error on each failure path
4. Edge cases: 0-D arrays, a dimension of 0, a dimension of 1, shapes that don't match, an index out of range or negative, sizes too large for `i64`
5. Which existing files it reads or changes, and what it must never touch
6. Which rules in the design it builds, and whether it touches any open question
7. How success is verified: which tests and commands prove it

## After discovery

Write the PRP to `PRPs/prp-{NNN}-{feature_name}.md` from `TEMPLATE.md`, present it with its calls, and wait for explicit approval before writing any code.
