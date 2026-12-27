# Rewrites and the audits: what cost a round, by subject

Folded from the skill's lessons on 2026-12-27.

## Writing so that nothing traces

- **Renaming and reordering move nothing**: the gate renames for itself and compares control flow. What
  clears a unit is a split of our own: a value for what was three locals; a table for a ladder of ifs or
  for cases; a small type that owns a formula, a state type whose methods are the loop's body; a step
  as named phases with one `switch` on the mode; one rule where the source writes a test out several
  times; containers for arrays worked in place; a stack for a recursion.
- **A quirky single loop** is written from its behaviour as read-then-fold from the start (one function reads a
  term, one folds the terms).
- **An interface answered call by call** traces by its own order in a `switch` or a table of lambdas;
  one small named function per call beside a plain table of name and function passes.
- **A table is a unit too**: where its values follow a rule, make them by the rule and keep no table;
  where something outside the tree fixes them, it is reviewed with that reason and its origin's
  copyright line. Write rows `constexpr` with named fields, never as a run of `push_back`.
- **A header of plain records** is alike in any two headers: one subject a header, zeros as `double at[3]{}`.
- **Words count**: comments of five words in a row, test cases on a source's screen sizes. Word head comments
  from your own design; state results as relations.
- **The floats hold by exact identities only**: `a + -b` is `a - b`; `-1 * x` is `-x`; operands swapped; a
  product by a power of two. Never reassociate, factor, or turn a division into a product. Keep each
  comparison's sense for a NaN and the order of the random draws.
- A new helper is a new unit and is audited. Look for the kit's helper before writing a small one.
- After each file: its own tests (the goldens), then the trace audit on it. A constant no longer read
  is an error on Clang only (`make clang-syntax`).

## Reading a verdict

- What is an idiom is counted over OUR WHOLE side (eight functions hold it). So: judge a GPL-side
  rewrite with `make gpl-trace`, never `compare --ours=<few files>`; clearing a dozen units of one shape
  can flag an untouched one; adding functions can make a reviewed entry stale.
- **Before a push that adds many functions or rewrites several units, and after every merge of
  main, run `make gpl-tree` and `make gpl-trace` whole.** Precheck looks at the changed files only, and
  one way (a GPL-3.0-or-later file is only ever the source side). List only what the whole run still
  flags; delete what it calls stale in the same pull request.
- `(file scope)` against one small source may be a false alarm: run `compare` on two unrelated headers
  as a control. A function's own FAIL is real.
- `git blame` settles which side of a tree hit came first (`git fetch --unshallow origin main` first).
- **To find which part of our file flags**, cut the file ITSELF to a range and restore it (a copy
  beside it makes every shape an idiom and passes); inside one big function, blank ranges of its body.
  Take its entry out of the list first. No build running meanwhile.

## Changing the sources or the tool

- List a new source's files by name first and exclude every library, compiler and editor it ships (a
  single file too). A fork is marked `forkOf`, or it hides its game's routines as idioms.
- Judge the change by what goes STALE: a known trace that stops flagging when a source is ADDED is the
  tool's fault. Calibrate on both sides. Any change to `tools/similarity.mjs` runs all the audits whole.

## Lifting a feature

- What one game's feature leaves in a lower layer is off until a game or an operator sets it; each game
  decides whether it registers a setting. A test holds the default to the old behaviour.
- The guard reads the record of the checkout it runs in, so each worktree keeps its own; an edit made
  through an interpreter in the shell is not seen by it: keep the licence rule yourself.
