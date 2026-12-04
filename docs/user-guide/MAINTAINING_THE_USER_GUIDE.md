# Maintaining the FunctionDesigner2 User Guide: the standard for AI models

This document is addressed to any AI model (or person) asked to create, update, extend or check [USER_GUIDE.md](USER_GUIDE.md) and its screenshots in [images/](images/). It defines the standard the guide must meet. It is not optional guidance: work that doesn't meet it is unfinished.

## 1. What the guide is, and who it's for

The guide is the complete manual for FunctionDesigner2 (FD2). Its readers are **musicians and sound designers who are smart and curious but have no heavy maths background** (the target user in [PRD.md](../../PRD.md)). They read it to:

- learn the program from nothing (Part 1),
- find out what a particular control does (Part 2),
- go deep on a feature (Part 3),
- copy a working recipe (Part 4),
- look something up (Part 5),
- get unstuck (Part 6).

The guide promises them three things, and every edit must keep all three:

1. **It is true.** Everything it says matches what the current build does and shows.
2. **It is complete.** Every feature, control, menu item, gesture, modifier key and shortcut a user can reach is documented somewhere in it.
3. **It is usable.** A newcomer can follow it without guessing, and an expert can find any fact quickly.

## 2. Non-negotiable rules

1. **The code is the source of truth.** Not the README, not the PRD, not the implementation log, not this guide's previous version, and not your memory of similar software. Those documents lag behind the code and have been wrong before. (In November 2026 the README still called the "Make layer" button "Give it a curve too", the "Reverse" command "play backwards", and the "Other harmonics..." item "Any harmonics..."; it also described the keyboard as C1–C8 while the UI labels it C0–C7.) Before you write any fact, find it in the source.
2. **Quote UI text exactly.** Button labels, menu items, tooltips, status messages, section headers and tip text must be copied character for character from the code, including capitalisation, ellipses (`...`), arrows (`→`) and symbols. Put UI labels in **bold**, and formulas, block names and variables in `code`.
3. **Never document what doesn't exist.** No planned features, no "tabled" ideas from the PRD, no guesses about behaviour you haven't confirmed. If a behaviour is uncertain, read the code until it's certain, or leave it out and tell the user.
4. **Never leave a stale screenshot.** If a change makes any picture inaccurate (a label, a layout, a new button, a different colour), regenerate it. Never edit images by hand or by script outside the generator.
5. **Every screenshot is looked at.** After regenerating, open and view every image you changed or added, and confirm it shows what its caption and surrounding text claim. A screenshot that compiles and saves but shows the wrong state is a defect.
6. **Don't change the application to suit the documentation.** If the UI is confusing, inconsistent or broken, document what it actually does and report the problem to the user. Only change app code if the user asks.
7. **Don't remove content without a reason.** Remove or rewrite something only when it's wrong, duplicated, or about a removed feature. Say what you removed and why.
8. **Finish the job.** An update isn't done until the text, the screenshots, the table of contents, the reference tables, the FAQ and the checks are all consistent (see the definition of done in section 8).

## 3. Where each kind of fact lives in the code

Use this map to find and verify facts. If a file has moved, search for it; don't guess.

| Fact | Source |
| --- | --- |
| Blocks: names, inputs, defaults, descriptions, the math inside, categories | `src/core/Library.cpp` |
| Palette groups, their order, descriptions and tiers; what the palette offers; tooltips | `src/ui/Palette.cpp` (`paletteGroups`, `buildPaletteEntries`) |
| Palette preview cards | `src/ui/PalettePreview.cpp` |
| Templates (names, formulas, notes, mode) | `src/core/Templates.h` |
| Formula syntax: tokens, precedence, errors, implicit multiplication | `src/core/Parser.cpp` |
| Drop rules (wrap, replace, fill), node-drop actions, unwrap, bypass, open block | `src/core/Edits.cpp`, `src/core/Document.cpp` (`canDropNode`, `dropNode`) |
| Top bar | `src/ui/TopBar.cpp` |
| The Menu, the ? menu, global shortcuts, window sizes, panel layout | `src/ui/PluginEditor.cpp` |
| Formula bar | `src/ui/FormulaBar.cpp` |
| Tree, its context menu, keys, quick insert, sketches UI | `src/ui/TreeEditor.cpp` |
| Inspector | `src/ui/Inspector.cpp` |
| Parameters panel and knob menu | `src/ui/ParamPanel.cpp`; parameter behaviour in `src/plugin/PluginProcessor.cpp` (`makeParameter`, `createParameter`, ...) |
| Harmonics and Phase strips, their menu | `src/ui/HarmonicsView.cpp`, `src/core/HarmonicOps.*` |
| Wave view, 3D view, frame slider, mod-chip drops | `src/ui/PreviewPanel.cpp` |
| Layers view: lanes, gestures, menus, snap, smooth, drag and drop | `src/ui/LayersView.cpp`; layer edits in `src/core/Layers.cpp`; curves in `src/core/Curve.cpp` |
| Mutate overlay | `src/ui/MutateOverlay.cpp`; mutation kinds and labels in `src/core/Mutator.cpp` |
| Synth controls (tabs, groups, knobs, tooltips, frame routes UI) | `src/ui/SynthPanel.cpp` |
| Host parameters: names, ranges, defaults, units | `src/plugin/Parameters.cpp` |
| Synth behaviour (voices, unison modes, glide, frame modulation, MIDI CCs) | `src/engine/SynthEngine.cpp`; effects in `src/engine/EffectsChain.cpp` |
| Tips and the shortcuts card | `src/ui/Tips.cpp` |
| Folding panels | `src/ui/FoldTab.h`, `src/ui/PluginEditor.cpp` |
| Patches, init patch, UI settings, files and folders, Standalone behaviour | `src/plugin/PluginProcessor.cpp` |
| Limits (frames, slots, harmonics, history) | `src/core/Types.h`, `src/core/Document.h`, `src/engine/SynthEngine.h` |
| Status-line messages | `setStatus (...)` calls and `EditResult` messages throughout `src/` |

`docs/IMPLEMENTATION_LOG.md` explains *why* things were built as they were. Use it for context and for the reasons behind behaviour, but confirm every fact in the code.

## 4. When the guide must be updated

Update the guide in the same piece of work as any change that a user could notice. Typical triggers, and where they land in the guide:

| Change in the code | Update |
| --- | --- |
| A block added, removed or renamed; an input, default or description changed | §33 block reference; the palette group list in §11; any recipe or example using it; screenshots of the palette or Inspector that show it |
| A template changed | The template table in §7 |
| A menu item, button, label or tooltip changed | Every section that quotes it; §34 if it has a shortcut; screenshots that show it |
| A gesture, modifier key or shortcut changed | The feature's section, §34, the shortcuts card description (§6), and the FAQ if relevant |
| A host parameter added, removed or re-ranged | §16 and §35 |
| A new panel, view, mode or feature | A new section in the right Part (renumber and update the contents list), entries in §34, §36 and the glossary, FAQ entries for its likely confusions, at least one recipe if it's a sound-design feature, and screenshots |
| Layout or visual style changed | Regenerate every affected screenshot (usually all of them) |
| A limit changed | §36 and any text that mentions it |
| Files or folders changed | §31 and §36 |
| A bug fix that changes behaviour the guide describes | The description, and any FAQ or troubleshooting entry that worked around the bug |

If you're asked to update the guide without a specific change in mind, do a full audit: section 7 below.

## 5. Writing standard

### Voice and style

- Write for the target reader: plain language, in sound terms first ("brighter", "hollow", "metallic"), with the maths second and optional.
- Second person, present tense, active voice: "Drag **fold** onto the saw." Not "The user may drag..." or "fold will be dragged...".
- Short sentences and paragraphs. Use tables for anything with several parallel items (controls, options, gestures).
- Every instruction says where to click, what to do, and what the reader will see or hear as a result.
- Define a term the first time it's used in a section, or link to where it's defined. Add new terms to the glossary (§39).
- Use the same word for the same thing everywhere. Current terms: *formula*, *tree*, *node*, *block*, *slot*, *empty slot*, *frame*, *frame position*, *frame slider*, *wavetable*, *harmonic*, *drawn node*, *curve*, *layer*, *lane*, *base*, *sketch*, *parameter*, *knob*, *patch*, *init patch*, *Drone*, *lead voice*, *live variable*, *frame route*.
- Use the user's platform conventions: Windows keys (**Ctrl**, **Alt**, **Shift**). Mention Cmd only where the code explicitly treats it the same.
- Numbers and units as the UI shows them: `250 ms`, `1.2 kHz`, `+50%`, `-9 dB`.
- No filler, no marketing tone, no exclamation marks.

### Structure

- Keep the six Parts and their purpose (section 1). Numbered sections (`## 12. ...`) are referenced by number from other sections and the contents list; when you add, remove or move a section, renumber every heading and update every `§` reference and the contents list.
- Each feature section follows this order where it applies: what it is, a screenshot, how to use it (gestures and controls in tables), every menu (with a screenshot), notes and limits, links to related sections.
- Every menu the user can open is documented item by item, in a table that mirrors the menu's order.
- Every gesture, including modifier-key variations, appears both in its feature's section and in §34.
- Internal links use GitHub-style anchors (`[text](#12-the-formula-tree)`). Run the checker (section 6.4) after any heading change.

### Examples and recipes

- Every formula in the guide must parse. Paste each new or changed formula into FD2, or check it against `src/core/Parser.cpp`, and confirm it does what the text claims.
- Recipes (§32) give exact values and say what the reader should hear. When a recipe depends on a default (an envelope time, a mod amount), state the value instead of relying on the default.
- Don't describe output that's random. Mutate's variations differ on every run, so describe the kinds of thing that appear, never specific tiles.

### The FAQ and troubleshooting

- Add an FAQ entry whenever a feature has a predictable point of confusion (something that looks like a bug but isn't, a limitation, a "where is..." question). Answer it directly in the first sentence, then explain.
- Troubleshooting entries are symptom → what to check, using the exact status-line or error text where there is one.

## 6. Screenshot standard

### 6.1 How screenshots are made

All screenshots are produced by **`fd2_doc_shots`** (`tests/DocScreenshots.cpp`). It builds the real editor offscreen, puts it into each state the guide shows, and writes PNGs to `docs/user-guide/images/`. Popup menus are real JUCE menus: each is opened, captured and drawn onto the editor's picture where it would appear. The program uses temporary files for tips, the init patch and the UI layout, so it never touches the user's own settings.

It is built only on request. From a Visual Studio 2022 developer environment (run `vcvars64.bat` first, as `build.bat` does):

```bat
cmake -S . -B build\Release -G Ninja -DCMAKE_BUILD_TYPE=Release -DFD2_BUILD_PLUGIN=ON
cmake --build build\Release --target fd2_doc_shots --parallel
build\Release\fd2_doc_shots_artefacts\Release\fd2_doc_shots.exe docs/user-guide/images
```

Run the last command from the repository root. It prints each file it writes and ends with `N screenshots, 0 problems`. Any `PROBLEM:` line is a failure that must be fixed. The exit code is 0 only when there were no problems.

To regenerate cleanly, delete `docs/user-guide/images/*.png` first, so no orphaned image survives.

### 6.2 Rules for screenshots

1. **Only the generator makes images.** To add or change a screenshot, change `tests/DocScreenshots.cpp` and rerun it. This keeps every picture reproducible when the UI changes.
2. **Use the real UI.** Drive the editor through its real components and the processor's public API, as a user would. Don't fake UI states with drawing code, except for the menu overlay and the numbered call-outs, which the generator already does.
3. **Show what the text describes.** Pick a state that makes the point obvious: a formula that visibly uses the feature, a frame position where the effect shows, a selection that explains the caption.
4. **Crop to the subject, with context.** Full-window pictures are for orientation (overview, Mutate, Layers, spectral mode). Everything else is cropped to the panel it's about, plus whatever popup, card or menu belongs to it. Make sure crops include the whole of any menu or card (the generator's `crop` grows to include the last menu drawn).
5. **No leftover clutter.** No stray tip cards (call `dismissTips` before each shot unless the tip is the subject), no unused parameters left over from an earlier shot (the `setFormula` helper removes them), no unrelated selections, no auditioning state unless that's the subject.
6. **Every image is used, and every use has alt text and a caption.** Alt text says what the picture shows. Add an italic caption under a picture when it needs explaining.
7. **Names are stable and ordered.** Files are named `NN_topic.png` in the order the generator makes them. Keep existing names when you update a shot. When you add one, pick a name that keeps related shots together (e.g. `59b_...`), or renumber everything consistently and update the guide.
8. **After every regeneration, look at every image you touched.** Confirm each caption is still true. Pay special attention to menus (opaque and complete), cropping, and text that depends on state (status line, frame values, button labels).
9. **Waveform mode unless the picture is about Spectral mode, and the mode must be visible.** The Harmonics and Phase strips, the wave view and many Inspector notes mean different things in the two modes, and a reader can't tell the modes apart from a cropped strip. Set the mode explicitly (`p.setMode (Mode::Waveform)`) before each group of shots, never rely on whatever an earlier shot left behind, and switch back to Waveform right after any Spectral shot. Any crop of the harmonics strips must include the top bar, so the lit **Waveform** or **Spectral** button shows the mode, and the caption must name the mode. A user once read Waveform-mode strips as Spectral because the crop hid the mode buttons.

### 6.3 Known pitfalls in the generator

These cost time before and are already handled. Keep them handled when you change the program.

- **Menus are desktop windows.** Find them by the name JUCE gives them (`"menu"`) across *all* desktop components, because a menu that's still closing can occupy the slot you expect. Paint them with `paintEntireComponent` over their own background colour.
- **`Graphics::drawImageAt` uses the current colour's opacity.** Call `g.setOpacity (1.0f)` before drawing a captured menu, or it comes out faint.
- **The Layers blend-mode menu closes itself if left waiting.** Capture it immediately (`captureMenu (before, 0)`) and press the mouse without releasing it.
- **Menus with no target component close when the generator isn't the foreground app**, which is the usual case when it runs from a terminal while someone uses another window. They open at the mouse position (`Options()` or `withMousePosition()` without `withTargetComponent`), e.g. the tree, parameter, Mutate tile and lane menus. `captureMenu` therefore polls every few milliseconds and grabs the menu the moment it appears, and `rightClick` doesn't wait. Don't add a pump between opening a menu and calling `captureMenu`. If you see `PROBLEM: no menu appeared` only for these menus, this is why.
- **The layout changes what's visible.** Set `p.uiPreviewHeight` (and call `ed.resized()`) for sections that need a taller tree or preview, and set it back to `-1` before full-window shots that should show the default layout.
- **Tips appear asynchronously** (the welcome tip after half a second, others after edits). Dismiss them with `dismissTips` before shots that shouldn't show them.
- **Mutate is random.** Tiles differ every run. Captions must not name specific variations; choosing a tile by index is fine.
- **Synthetic mouse events don't move the real mouse.** Hover-only states (tooltips) can't be captured; describe tooltips in text instead.
- **A whole-sound template resets the synth.** After `loadTemplate` with one (see `Template::isWholeSound`), put every parameter back to its default, or later pictures show its knobs.
- **Submenus and the Theme, Colours and UI size call-outs aren't captured**; they're described in text.
- **Text fields can't take real keyboard focus offscreen**, so the quick-insert suggestion list can't be captured. It's described in text.

### 6.4 Checking the guide

Run the checker from the repository root:

```bat
python docs/user-guide/check_guide.py
```

It fails if an image is missing, an image on disk isn't used, an image has no alt text, or an internal or file link is broken. It must print `OK`.

## 7. Full audit procedure

Use this when asked to "update the guide" generally, after a large change, or when you inherit the guide and don't know what changed.

1. **Find what changed.** If the project is under version control, list the changes since the date at the top of the guide. Otherwise compare the modified dates of files in `src/` with that date, and read the newest entries of `docs/IMPLEMENTATION_LOG.md`.
2. **Scan the UI code for user-visible strings.** Search `src/ui/` and `src/plugin/` for button texts, `addItem`, `addSubMenu`, `addSectionHeader`, `setTooltip`, `setStatus`, `drawText` and tip text. Every string a user can see must either appear in the guide or be covered by a description of the thing it belongs to. Every menu item must appear in its menu's table.
3. **Scan the input handling.** Search for `keyPressed`, `KeyPress::`, `isCommandDown`, `isShiftDown`, `isAltDown`, `isPopupMenu`, `mouseDoubleClick`, `mouseWheelMove` and drag-and-drop handlers. Every gesture must be in its feature's section and in §34.
4. **Scan the data.** Check `Library.cpp` against §33, `Templates.h` against §7, `Parameters.cpp` against §16 and §35, and `Types.h`/`Document.h` against §36, entry by entry.
5. **Rebuild and regenerate all screenshots,** then view every one (section 6).
6. **Read the whole guide once, start to finish,** as the target reader. Fix anything unclear, contradictory or out of order.
7. **Run the checker** and fix everything it reports.
8. **Update the date** ("Last checked against the source code on ...") at the top of the guide.

## 8. Definition of done

An update is finished only when every item is true:

- [ ] Every fact you added or changed was verified in the code (not only in other documents).
- [ ] UI text is quoted exactly.
- [ ] Every new or changed feature is documented in its section, in §34 (gestures and keys), in §35/§36 where relevant, in the glossary if it adds a term, and in the FAQ if it has a likely point of confusion.
- [ ] Every menu you touched is documented item by item.
- [ ] Every formula in new or changed text parses and does what the text says.
- [ ] Screenshots were regenerated with `fd2_doc_shots` (ending in `0 problems`), and every new or changed image was viewed and matches its caption.
- [ ] The contents list, section numbers and `§` references are consistent.
- [ ] `python docs/user-guide/check_guide.py` prints `OK`.
- [ ] The "last checked" date at the top of the guide is updated.
- [ ] You told the user what you changed, what you verified and how, and anything you found in the app that looks wrong or confusing (without changing the app unless asked).

## 9. Reporting back

When you finish, tell the user, briefly:

- which sections and screenshots you changed or added, and why;
- what you verified, and how (code read, generator run, checker output);
- any discrepancy you found between the code and the README, PRD or implementation log;
- any app behaviour that seems to be a bug or a usability problem, flagged clearly as a suggestion, not something you changed;
- anything you couldn't verify, stated plainly.
