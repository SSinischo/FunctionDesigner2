# FunctionDesigner2: rules for coding agents

These apply to every AI agent working in this repo (Copilot, Claude, Codex...). Claude also reads `CLAUDE.md`.

## Keep the browser port 1:1

`web/` is a browser port of the JUCE plugin in `src/` (its own git repo: FunctionDesigner2_Web).
Every behavior, UI, or layout change made in `src/` must be ported to the matching file in `web/src/`
in the same task, and vice versa. Keep the port 1:1: same logic, names, and structure
(`src/ui/FormulaBar.cpp` → `web/src/ui/formulabar.js`, `src/core/Completion.cpp` → `web/src/core/completion.js`).
Where the browser genuinely can't match, note it in `web/README.md`.
A task that changes only one side is not finished.

## Commit when a task is done

Commit finished work without asking. Commit each repo separately: plugin changes from the root, web changes
from inside `web/`. Stage only the files for the task, never commit secrets, and never push unless asked.
