# FunctionDesigner2

## Keep the browser port 1:1

`web/` is a browser port of the JUCE plugin in `src/` (its own git repo: FunctionDesigner2_Web).
Every behavior, UI, or layout change made in `src/` must be ported to the matching file in `web/src/`
in the same task, and vice versa. Keep the port 1:1 to the best of our ability: same logic, names, and
structure. Where the browser genuinely can't match, note it in `web/README.md`.
Commit each repo separately (VST changes from the root, web changes from inside `web/`).
