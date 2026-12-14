<!-- Save as PRPs/prp-{NNN}-{feature_name}.md — next unused 3-digit number, snake_case name -->

## FEATURE: [one sentence]

## OBJECTIVE
[What "done" looks like: a few lines of Lugha that use the feature, and what each one returns or prints.]

## CONTEXT
- Files to read first, and the files this creates or changes.
- The sections of the design it builds: state the rules, don't just name the sections.
- Open questions it depends on: none may be open.

## REQUIREMENTS

### Must Do
- [specific requirement]

### Must NOT Do
- [exclusion, and why]

## DESIGN
[Only what isn't obvious: new types, new errors, how a rule in the design becomes code.]

## CALLS MADE IN DISCOVERY
[Each question Claude decided, with the choice and the reason, for review at approval.]

## TESTS
- [ ] [happy path, each error, edge shapes (0-D, a dimension of 0, a dimension of 1); which test file each lives in]

## ACCEPTANCE
- [ ] [testable criterion]
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
