# FunctionDesigner2: Implementation Log

_Started 2026-11-25. Covers the first full implementation of [PRD.md](../PRD.md)._

This log records what was built and what decisions were made along the way: the UI choices, every conflict or inconsistency found in the PRD and how it was resolved, plus known limitations. Entries marked **Decision** were judgement calls made without input, so they're the ones to review.

---

## 1. Status

| Area | State |
| --- | --- |
| VST3 plugin (Windows x64) | Builds; loads and plays when hosted through JUCE's VST3 host code |
| Standalone app | Builds; launches and renders correctly |
| Core library (formula model, parser, compiler, renderer, edits, curves, layers, effects, audio import, mutator, undo) | 1209 unit checks pass |
| Plugin smoke test (audio, edits, state, editor, hosted VST3, mono/live variables, frame count, layers, FX, frame routes, audio import) | 463 checks pass |
| Tested in a real DAW | **Not yet.** Next step: Reaper, Ableton, FL Studio or Bitwig |

Build outputs (after `build.bat`):

- `build\Release\FunctionDesigner2_artefacts\Release\VST3\FunctionDesigner2.vst3`
- `build\Release\FunctionDesigner2_artefacts\Release\Standalone\FunctionDesigner2.exe`
- UI snapshots from the smoke test: `build\Release\fd2_plugin_smoke_artefacts\Release\ui_*.png`

---

## 2. Technical decisions

- **Framework: JUCE 9.0.6 (C++20, MSVC 2022, CMake + Ninja).** JUCE is the standard choice for VST3 plus Standalone from one codebase. It is cloned into `external/JUCE`. The UI is native JUCE components, not a WebView, so there is no WebView2 runtime dependency. **Decision.**
- **The core is independent of JUCE** (`src/core`). It holds the formula tree, parser/printer, compiler, renderer, edits, mutator and the document with undo. Any future editing surface (the tabled layer stack) or tool (Serum export) can reuse it. It is unit-tested without JUCE.
- **Vectorised evaluation.** A formula compiles to a register program. Each instruction processes a whole frame of samples at once, so interpreter overhead is paid once per frame instead of once per sample.
- **Wavetable: 2048 samples per frame, 16–256 frames (default 256), 11 band-limited mip levels.** Higher mip levels are stored at smaller sizes, and frames render in parallel. A 256-frame render takes about 3 ms for static formulas and 7–10 ms for formulas that use `frame`. Changed in revision 2; see section 7.
- **Rendering runs off the audio thread** (`RenderService`). Requests are coalesced, and the wavetable is reused when only the view changed. New tables reach the audio thread through a lock-free hand-off and crossfade over 1024 samples to avoid clicks. Memory is never freed on the audio thread.
- **Host parameters: a fixed pool of 16 slots ("Param 1"–"Param 16")** that user parameters bind to. This resolves the open question about mapping user parameters to the host. DAWs expect a fixed parameter list, so the user's names appear in FD2's UI but the host shows "Param N". The synth controls are 21 further host parameters.
- **Synth: 16 voices, unison up to 8 voices with detune and stereo spread, an amp ADSR, a mod ADSR and one LFO**, plus 5 frame-modulation amounts. Unison and detune were added to v1 at the user's request.

---

## 3. UI: what was built

All 13 suggestions from the UI review were implemented as described below, along with a few additions. **Decision** throughout, as authorised.

| # | Suggestion | What was built |
| --- | --- | --- |
| 1 | Smart default on drop | A **function wraps** the node it lands on: the node becomes its first input. A **value replaces** it. **Alt** flips the rule. Onto an empty slot, anything fills it. A green bubble during the drag says what will happen ("Wrap in fold()", "Replace with 0.5", "Swap", "Fill with…"). |
| 2 | Labelled input slots | Inputs show their names (`input:`, `amount:`, `cycles:`). Empty inputs are dashed and show the default they fall back to. |
| 3 | Unfinished formulas still play | Every input has a **default expression**, and empty slots use it. This goes further than the suggested neutral 0/1: `sin(_)` plays `sin(tau*phase)`, and `fold(_)` folds a sine. Deleting a node leaves an empty slot instead of breaking the formula. |
| 4 | Click to apply, quick insert | Clicking a palette block applies it to the selection with the same rules. The quick-insert box above the tree suggests matches; Enter applies. Typing anywhere in the tree jumps into it. A typed formula may use `_` for the selection, e.g. `_ * 2`. |
| 5 | Drag within the tree | Node onto node **swaps** them; **Ctrl** copies instead; onto an empty slot **moves**. Moving a node into its own branch is refused with an explanation. The view auto-scrolls while dragging. |
| 6 | Simple inputs on one line | When a node's inputs are all numbers, variables, parameters or empty slots (up to 3), they show as chips on its row. |
| 7 | Thumbnails on the right | A **Waves** toggle shows a waveform on each row. It's off by default, per your feedback, and follows the frame position and playing notes. |
| 8 | Bypass and unwrap | Bypass (Ctrl+B, the context menu or the Inspector) passes the first input through, and the formula shows `~` for it. Unwrap removes a node and keeps its input. |
| 9 | Hear selection | The **view** always follows the selection, with the whole output drawn faintly behind it. Whether selection changes the **audio** is the **Hear selection** toggle (off by default; it was called "Solo" before revision 2). The header always says what you're viewing and hearing. See conflict C3. |
| 10 | Formula text highlight | The formula bar is syntax-coloured by block category and highlights the selected node's text. Clicking text selects that node; double-click or Edit opens it for typing. An invalid edit shows the error and keeps the previous formula. |
| 11 | Fixed layout | Top bar, formula bar, preview and harmonics, then palette, tree and Inspector/Parameters, then status line, synth strip and keyboard. The window resizes from 1100×760 up to 2400×1600, with a compact top bar below 1300 px. |
| 12 | Drag to modulate | ENV, LFO, VEL, NOTE and WHEEL chips drag onto the **frame slider** and set that source's amount. WHEEL also drops onto a **parameter knob** to set mod-wheel depth. The slider shows a live marker for the newest playing note. |
| 13 | Palette | Search (which also matches descriptions, so "bright" finds saw, fold, falloff and so on), text labels, category colours, and **Sound blocks / Math / Yours** tiers. Tooltips give a plain-language description, the inputs, and "Inside:" with the block's math. |

**Added beyond the list:**

- **Inspector panel** (right side). It explains the selected node in sound terms, lists its inputs with their current values or defaults, and shows the math inside a block. It offers Open the box, Bypass, Unwrap, Make parameter and Save as block.
- **Open the box.** This replaces a sound block with the plain math inside it. It's the main way users learn the math, and the result plays exactly the same (unit-tested).
- **Make parameter.** Right-click a number to turn it into a knob. Its range is chosen around the number, and its value is kept.
- **Drone button (Space).** Holds the last note played (C3 at first), so the user can experiment hands-free (changed in revision 6). An on-screen keyboard covers C1–C8.
- **Status line.** Every action explains what it did ("Wrapped saw() in fold.").
- **Templates** (12: 8 waveform, 4 spectral), each with a note on what to try first.
- **Mutate** (top bar, Ctrl+M, or the tree's "Mutate selection"). It shows 8 variations as an overlay. Clicking one auditions it while you keep playing, Keep commits it (one undo step), and Cancel restores the original. With a node selected, only that subtree mutates.
- **3D view axis.** Frame position, or any parameter swept across its range.
- **Keyboard shortcuts.** Ctrl+Z/Y undo/redo, Ctrl+M Mutate, Space Drone. With the tree focused: arrows move the selection, Enter or F2 edits, Delete empties a slot, Ctrl+B bypasses, Ctrl+E opens the box, Ctrl+C/V/X copy, paste and cut.

---

## 4. Conflicts and inconsistencies, and how they were resolved

**C1. Note and velocity as formula variables (PRD Core concepts) don't fit the wavetable design (PRD Q1 = B).**
One wavetable is rendered for all voices, so the formula can't depend on per-note values without rendering a table per note. That costs about 15 ms of CPU and roughly 6 MB per note.
*Original resolution:* note and velocity were modulation sources for the frame position only.
*Revised (revision 2, at the user's request):* `note`, `velocity`, `env`, `lfo` and `wheel` are **live formula variables** that follow the **lead voice**. In Mono mode that is the note you hear; in Poly mode it is the newest note, and all held notes share it. The table re-renders as they change. Routing sources to the frame position still works and remains the per-note option in Poly mode.

**C2. "Modulation targets: user parameters" conflicts with per-note sources.**
Parameters reshape the shared wavetable, so an envelope or LFO on one note can't move a parameter for that note alone.
*Resolution:* **global** sources (the mod wheel and host automation) can move parameters, which re-renders the table at up to 30 Hz. **Per-note** sources (mod envelope, LFO, velocity, note) target the **frame position**. Dropping a per-note source on a parameter knob explains this in the status line. Since revision 2, envelope and LFO can also shape the formula directly through the live variables `env` and `lfo`, with the lead-voice caveat.

**C3. "Selecting any node shows and plays that node's output, as in FD1" (PRD) conflicts with predictable MIDI playing.**
Hearing the sound jump whenever you click a node is confusing while playing.
*Resolution:* selection changes what you see. The **Hear selection** toggle (top bar and the tree's context menu) makes it change what you hear too. With it on, clicking between nodes gives the quick A/B comparison the PRD describes.

**C4. Drawing harmonics vs. the formula as the single source of truth.**
*Resolution:* drawn harmonics are a variable, `drawn`. In waveform mode it is the drawn harmonics as a wave; in spectral mode it is the drawn level of each harmonic. The first time you draw, `+ drawn` is appended to the formula automatically (the status line says so) so the drawing is heard. Drawing works in both modes.

**C5. How spectral and waveform modes combine (PRD open question).**
*Resolution:* they are **two whole-formula modes** with a toggle in the top bar. Spectral-mode blocks are falloff, lowpass, highpass, formant and hollow. The Inspector warns when `harmonic` is used in waveform mode, or `phase` in spectral mode. A spectral block inside a waveform formula is possible later but was not needed for v1. **Decision.**

**C6. "Knobs only for parameters" (PRD) vs. making experimentation easy.**
*Resolution:* kept, with a bridge: right-click any number and choose **Make parameter**. A tree number can't be dragged like a knob.

**C7. Safe output "shows the scaling variables used".**
*Resolution:* the top bar shows `gain ×N  dc ±N` when Safe output is on, and `raw peak N (clips)` when it's off. Normalisation applies to the **whole table**, not per frame, so level changes across frames are preserved. With Safe output off you still get a **hard clip at full scale** for ear and speaker safety, so "raw" is not fully raw. **Decision.**

**C8. User functions (PRD: "any subtree can be saved as a reusable block").**
FD1 turned `param` nodes into inputs, and those nodes no longer exist.
*Resolution:* a user block is a saved snippet. Its empty slots (`_`) become its inputs, and wrapping fills the first one. It is inserted as plain math rather than as an opaque call, which keeps it portable and learnable. Trade-off: editing a saved block doesn't update places where it was already used. **Decision.**

**C9. Keyboard: typing letters in the tree starts quick insert,** so single-letter shortcuts like "B for bypass" would clash. *Resolution:* those shortcuts use Ctrl, e.g. Ctrl+B.

**C10. Host parameter names.** Hosts generally can't rename parameters at runtime. The DAW shows "Param 1–16" while FD2 shows your names; the knob tooltip says which slot it is.

**C11. 3D view.** The PRD asks for Serum-style stacked frames, with "at least X and one other variable". *Resolution:* the stacked view sweeps the frame by default, or any parameter across its range. The user kept the 3D view (it had been proposed for removal), so it stays.

---

## 5. Commercial considerations (not blocking development)

- **JUCE licence.** JUCE 9 is dual-licensed: AGPLv3 or the commercial JUCE 9 EULA. Personal use is fine. A closed-source commercial release needs the appropriate JUCE licence tier; check current terms before selling.
- **VST3 SDK.** JUCE bundles VST3 SDK 3.8.0. Check Steinberg's current SDK licence and VST logo guidelines before release.
- **Placeholders to replace before release:** company name "FunctionDesigner", manufacturer code `Fdsn`, plugin code `Fd2s`, and bundle ID `com.functiondesigner.fd2` (all in `CMakeLists.txt`). Changing the codes later breaks saved DAW projects, so settle them before any public build.
- **Code signing** of the `.exe` and `.vst3` on Windows (an annual certificate cost).
- **Distance from Serum:** no Serum names, assets or look are used. The dark theme and layout are FD2's own.

---

## 6. Known limitations and suggested next steps

1. **Test in real DAWs.** Verified so far: JUCE's VST3 host code (load, play, state round trip) and the Standalone app. Still to check: automation recording, project save/reload, multiple instances and CPU use.
2. **Presets.** There is no preset browser or preset files yet. State is saved with the DAW project, and the Standalone saves it via Options. Next: a file format (the formula text plus slots is already human-readable) and a browser.
3. **The on-screen keyboard can't be played from the computer keyboard,** because typing in the tree is reserved for quick insert. Options: a dedicated "play" focus mode, or Drone.
4. **The mod wheel moving parameters re-renders at up to 30 Hz,** so fast wheel moves sound stepped. Smoothing between tables or faster renders would fix this.
5. **No dependency-aware partial re-render.** Every change re-renders the whole table, which takes about 3–10 ms at 256 frames on a multi-core machine. Heavier formulas, or live variables re-rendering continuously, may need caching by subtree or fewer frames. Re-rendering for live variables uses a background core while notes play.
6. **Tabled per the PRD:** the layer-stack editor (the core's edits are UI-independent, so it can be added), A/B snapshots, knobs on any constant, Serum export, an effect mode, and macOS/AU/CLAP builds.
7. **`rand` and the `steps` oscillator are fixed per table.** They don't change per note or over time, by design, but users may expect per-note noise.
8. **Only the Release build has been exercised.** Debug builds compile the same code but are slower.

---

## 7. Revision 2: feedback round (2026-11-25)

| Request | What changed |
| --- | --- |
| More frames, default 256, user-settable | The frame count is part of each sound, chosen from the preview header (16 / 32 / 64 / 128 / 256, default 256) and undoable. To keep this fast, rendering now runs on up to 8 threads, and each mip level is stored at only the size it needs (4× the highest harmonic it keeps). A 256-frame table is about 6.5 MB instead of about 23 MB, and renders in about 3–10 ms. |
| `note` and `velocity` (plus envelopes and LFOs) as formula variables, first voice or mono | New **live variables**: `note`, `velocity`, `env` (mod envelope), `lfo` and `wheel`. A new **Mono mode** (Voice section: Poly/Mono, plus **Glide**) gives exact per-note behaviour: one voice, legato, last-note priority. In Poly mode they follow the **newest note** and every held note shares it (see the note below). The render thread polls the live values every 4 ms and re-renders when they change, at most about every 15 ms. It hands the new table straight to the synth, which crossfades to it over about 21 ms. The preview shows a live readout, e.g. "live: vel 0.80 (poly: newest note)". |
| Make the live-variable caveat clear | A show-once tip, with a **Switch to Mono** button when in Poly mode. Inspector notes on each live variable, a palette group "Playing (live)", tooltips, and the preview readout. |
| More show-once tips | `ui/Tips.*` covers welcome, live variables, frame, spectral, Hear selection, parameters, drawn harmonics, open the box, safe output off, and Mutate. Each shows once per user, stored in `%APPDATA%\FunctionDesigner2\FunctionDesigner2.tips` and shared by every instance. The **?** menu (top right) shows the welcome tip again, shows keyboard shortcuts, resets all tips, and turns tips on or off. Escape dismisses a tip. |
| Selection changing what you hear should be a toggle | **Hear selection** (renamed from "Solo"): off by default, in the top bar and the tree's context menu. |
| Update the PRD | Done. See "Resolved decisions" in [PRD.md](../PRD.md). |

**Note on "first voice".** In Poly mode the live variables follow the *newest* note, not the first, and all voices share the result. Giving only one voice its own table would make chords sound inconsistent: one note would change while the others stayed fixed. It would also mean rendering two tables and switching timbre whenever that voice ended. Last-note priority also matches Mono mode. This is listed as an open question in the PRD and is easy to switch. **Decision.**

**Other changes in this round:** the help button "?", Escape closes a tip, the 3D view draws at most about 96 slices so 256 frames stay readable, and the "frame" tip comes from the render result, so it also fires for blocks like `sweep` that use `frame` internally.

---

## 8. Revision 3: VST3 install and Mutate across the wavetable (2026-11-25)

| Request | What changed |
| --- | --- |
| The build should copy the VST3 automatically | `build.bat` installs the VST3 into `%CommonProgramFiles%\VST3` after every successful plugin build, using `robocopy /MIR`. If that folder isn't writable, it asks Windows for permission (UAC) and copies with elevated rights. If installing fails (permission refused, or the DAW has the plugin open), it explains why and the build still succeeds. `nocopy` skips the step; `FD2_VST3_DIR` redirects it. |
| Mutate the whole wavetable, not just the static wave | Mutate has a **Vary** choice: **Wave shape**, **Across the wavetable** or **Anything**. The motion mutations are: morph into a shape variation, number to sweep, number to wobble, a shaper with a sweeping amount, phase effects with sweeping depth (FM, sync, warp, quantize), spectral sweeps (lowpass, falloff, formant), and nudging existing sweep or wobble ranges. In motion mode a variation is only accepted if it changes across the frames, measured on an 8-frame fingerprint (frame motion of at least 0.12). The overlay gets its own frame slider and grows to cover the middle of the window; moving tiles draw as 3D stacks with the current frame highlighted. |

**Decisions.**

- In "Wave shape" mode, *number to sweep* moved out of the shape mutations and into the motion ones, so shape variations of a static sound stay static. This is unit-tested.
- Motion mutations keep frame 0 close to the original, so the sound you start from is still there at the start of the table.

**Not tested:** the UAC branch of the install step. It would have shown a permission prompt on your machine during my testing. The direct-copy branch was tested by installing into a temp folder.

---

## 9. Revision 4: morphing to a new wave, sketches and the node-drop menu (2026-11-25)

**Problem (from testing in Ableton).** The user had a wave they liked and wanted to morph (interpolate) it towards a second wave built with Mutate, and couldn't find a way. Three causes:

1. Mutate could only replace the formula.
2. There was only ever one top-level formula, so there was nowhere to build a second wave. FD1 allowed several.
3. Dropping an existing node onto another could only swap or copy it, never make it the parent. In FD1 this "wrap" was a drop zone.

| Change | Details |
| --- | --- |
| Mutate result options | **Keep**, **Keep as sketch**, **Morph to it** (`morph(your wave, variation)`, so frame 0 is your wave and the last frame is the variation) and **Blend with knob** (`mix(your wave, variation, blendN)`, with a new knob set to 0.5). They sit in the overlay's footer next to its frame slider. |
| Sketches | `DocState::sketches`: extra top-level trees that are undoable, saved with the sound, and shown below the formula under SKETCH n headers. They are compiled together with the formula as extra roots, so their nodes get thumbnails, views and the formula bar, and can be heard with Hear selection, without feeding the output. Start one by dropping onto the dashed zone or the empty area below the tree, or with **Copy to a new sketch**. A sketch's right-click menu offers Morph the formula into it, Blend, Use as the formula (swap), and Delete. |
| Node-drop menu | Dropping a node onto another node opens a menu: Swap, Copy here, **Put inside** (the dragged function or operator becomes the parent, taking the target into its first empty input), **Morph**, **Blend with a knob**, **Add**, **Multiply**. Combining always uses a copy of the dragged part. Dropping onto an empty slot still moves directly, and Ctrl still copies directly, so the common cases stay one gesture. |
| Formula bar and explanations | The formula bar shows and edits the tree that holds the selection (labelled SKETCH n). Its tooltip gives morph and mix examples. There is a new "Sketches" tip, and the Mutate tip explains the four result buttons. |

**Decisions.**

- The empty area below the tree now **starts a sketch** instead of targeting the formula's top node. This is what "two top-level nodes" means in practice. To wrap the whole formula, drop onto its top row.
- *Put inside* needs an empty input on the dragged node. When there isn't one, the option is disabled with the reason, rather than silently discarding an input.
- Combining (morph, blend, add, multiply) copies the dragged part, so a sketch survives being combined and can be reused or deleted.
- In the smoke test, the welcome tip appears in the snapshots because the test never dismisses it. That's expected.

---

## 10. Revision 5: varied mutations from any starting point, a rotatable 3D view, resizable panels (2026-11-25)

**Problem.** From a blank formula, Mutate only ever offered formant layers in spectral mode. On an empty formula the only mutation that applied was "add a layer", and in spectral mode that layer was always a formant. Batches in general could also be dominated by one kind of change.

| Change | Details |
| --- | --- |
| Starters | 12 waveform starters (an oscillator with 1–3 cycles, a narrow pulse, additive harmonics, FM, hard-sync saw, ring, blend, a shaped wave, a stepped wave, a phase-warped wave, a decaying sine burst, random steps) and 10 spectral starters (slope, hollow, filtered slope, two-formant vowel, highpass, comb via `cos(tau * harmonic / n)`, random spectrum via `abs(noise(harmonic + k))`, a single resonance, partly hollow, flat with a cutoff). They are used by four mutations: **seed** (fill an empty formula or an empty wave input), **layer** (mix or add a starter), **ring** (multiply part of the formula by a wave or spectral shape) and **replace** (swap a branch for a starter). |
| Batch variety | Every mutation has a kind; starters count by which starter they used. A batch allows at most 2 variations of each kind, relaxing to 3 after 250 attempts and to unlimited after 400. Variations must also differ from each other by a shape distance of 0.14 (relaxing to 0.08). There are up to 500 attempts per batch. A new unit test checks 8 starting points (blank, sine, saw, falloff, fold(saw) in both modes and all three Vary settings) × 3 seeds: each batch has at least 7 variations, no repeated description appears more than twice, and blank formulas aren't all formants. `FD2_VERBOSE=1 fd2_tests` prints the batches for review. |
| Rotatable 3D view | Each frame is a slice in 3D (x = phase, z = frame, y = level), projected with an orbit camera (yaw and pitch) and drawn back-to-front, so any angle works. Drag to rotate (pitch is limited to between level and top-down), scroll to zoom, double-click to reset. The axis labels follow the rotation. |
| Resizable panels | Splitter bars sit between the preview and the tree (height) and between the preview and the harmonics view (width). The sizes are kept by the processor, saved with the project, and reset with a double-click. Limits keep at least 140 px of preview, 160 px of harmonics and 200 px for the tree. |

**Notes.**

- The Standalone app was running during this build, which locks its `.exe`. I built and tested the VST3 and the test programs but left the running app alone, so the Standalone `.exe` is from the previous build until `build.bat` runs with the app closed.
- When the formula is blank, "Across the wavetable" variations combine a starter with a motion mutation, because every motion variation must move.

---

## 11. Revision 6: drone follows the last note, harmonics above the wave, centred wave (2026-11-25)

| Change | Details |
| --- | --- |
| Drone holds the last note played | Drone is now a latch. Turning it on holds the last note played, with its velocity (C3, middle C, before any note). While it is on, a new key moves the drone there: the old drone note is released, and the new key keeps sounding after you let go. Turning it off releases the note, or leaves it to the key if the key is still held. The button names the note ("Drone C3") and the status line confirms it. Note names follow the on-screen keyboard and Ableton (middle C = C3). The default note moved from MIDI 48 to 60, because 48 had been labelled C3 under the other naming convention. Smoke tests cover the latch: the note is held, moved, the old voice is released, and turning the drone off makes it silent. |
| Harmonics above the waveform | The preview row is now the harmonics strip (full width) on top of the wave view, as in Serum and FD1. The splitter between them sets the share; the outer splitter sets the row height. Saved as `harmonicsHeight` (replacing `harmonicsWidth`). The automatic layout gives the row half the space above the status line, with 30% of it for the harmonics. |
| Harmonics follow the frame | The bars always used the current frame, but only repainted when a render arrived, so moving the frame slider (or frame modulation) didn't update them. The view now checks the frame 30 times a second. It also uses one level scale across all frames instead of re-scaling each frame to its own peak, so level changes across the wavetable are visible. |
| Centred wave with neighbouring half cycles | Layout: half a cycle, one cycle, half a cycle (as in FD1). The main cycle is centred, and the halves of the previous and next cycles are drawn faintly behind dashed boundaries, so a jump where the wave repeats (a click) is easy to see. The 3D view is unchanged. |

**Conflict C12: drawn harmonics vs. a frame-following harmonics view.** `drawn` is one set of levels used by every frame, but the filled bars now change with the frame. It could look as if you are drawing into the current frame, as Serum's editor does. *Resolution:* keep one drawing for the whole wavetable, which is simple, works in both modes and keeps the formula as the source of truth. The strip says "drag: draw (all frames)", and the tooltip and PRD explain how to make a drawing move: combine `drawn` with `frame`, e.g. `morph(drawn, _)`. Frame-by-frame drawing (keyframes blended across the wavetable) is logged as an open question in the PRD.

---

## 12. Revision 7: every drawn node has its own drawing (2026-11-27)

**Problem.** `drawn` read one drawing shared by the whole document, so changing the drawing changed every `drawn` node at once. The orange drawn bars were also always on top of the harmonics view, even when the selected node had nothing to do with them.

| Change | Details |
| --- | --- |
| A drawing per node | `Node::levels` holds a `drawn` node's own 64 levels. `DocState::drawn`, `RenderRequest::drawn` and `MutateOptions::drawn` are gone. The compiler gives each `drawn` node its own register (`Program::drawnInputs`), and `fillDrawnRegisters` fills it once per buffer: the levels in spectral mode, their sine sum in waveform mode (the same output as before). `RegDrawn` was removed. |
| Copies are independent | `cloneTree` copies the levels, so a Ctrl-drag copy, a duplicate or a mutation starts with the same drawing and then changes on its own. Undo snapshots include the drawings. |
| Drawing targets the selection | With a `drawn` node selected, dragging edits that node only. With none selected, the first stroke adds `+ drawn` to the tree that holds the selection (or replaces an empty top) and selects it. A stroke that draws nothing leaves no undo step. Right-click clears only the selected drawing. |
| Harmonics view colours | Green bars: what the selected node's formula makes at the current frame, labelled "from the formula". Orange bars, on a warm-tinted, outlined field: the selected `drawn` node's own drawing, labelled "drawn (this node)", with a hint when it is empty. Orange bars appear only while a `drawn` node is selected. |
| Text edits and saving | Retyping the formula, a sketch or one node in the tree passes drawings to the new `drawn` nodes in order (`transferDrawings`). Projects save a `drawings` property per tree (one entry per `drawn` node). Projects from before this change had one shared `drawn` list, and every `drawn` node gets it on load. |
| Other | The render cache key and the Mutate overlay's "the document changed" check include the drawings, because drawing changes the sound without changing the text. The tip, the variable's description, the template note, the README and the PRD are updated. |

**Tests.** Core: two `drawn` nodes render independently in both modes, a copy is independent, retyping keeps the drawings in order, and undo restores one drawing without touching the other. Smoke: drawing with nothing selected adds a node, a second stroke adds a second node, drawing on one leaves the other alone, clear and undo, and save/load keeps each node's drawing. New snapshots: `ui_7a_drawn_selected.png` and `ui_7b_formula_selected.png`.

**Not kept:** copying a node to the clipboard copies text only, so a pasted `drawn` node starts empty. Saving a selection as a block works the same way.

## 13. Revision 8: phase strip and Serum's harmonic editor menu (2026-11-27)

**Request.** A collapsible, resizable window under the harmonics view to change each harmonic's phase, as in Serum's FFT area, and the same right-click options Serum has on both (Serum 2 User Guide, "FFT Area", pp. 278-280).

| Change | Detail |
|---|---|
| Phases per drawn node | `Node::phases` holds a `drawn` node's 64 phases (0..1 = 0..360 degrees; empty = all 0), next to its levels. Cloning, block expansion, retyping (`transferDrawings`), undo and the render/Mutate cache keys all carry them. Projects save a `phases` property per tree, in the same format as `drawings`; older projects load with all phases at 0. |
| Waveform mode | `fillDrawnRegisters` builds each harmonic as `level * sin(2 pi (h i / n + phase))`. With every phase at 0 the output is exactly what it was. |
| Spectral mode | The formula's math works on levels only, so phases are applied when the spectrum becomes a wave: each harmonic takes the phase of the loudest `drawn` node at that harmonic in the subtree being turned into a wave (`spectralPhases`). The audio, output and view each use their own subtree. |
| Phases reported | `RenderResult::viewPhases` (per frame, like `viewHarmonics`): from the FFT in waveform mode, from the phase table (plus 180 degrees for a negative level) in spectral mode. Rounding just below 360 degrees reads as 0. |
| Phase strip | `HarmonicsView` takes a channel (levels or phases); the editor has a second one under the harmonics. Green: the phases the selected node's formula makes (dimmer for quiet harmonics). Orange: the selected `drawn` node's phases, brighter where the node plays a harmonic. Grid lines at 90, 180 and 270 degrees. Phases can only be drawn on a selected `drawn` node (phases alone make no sound, so drawing them never adds a node). |
| Collapsible and resizable | Click the strip's title (or right-click > Hide the Phase Strip) to fold it to a 22 px bar; click the bar to open it. A splitter under it sets its height (double-click resets). Saved as `phaseHeight` and `phaseCollapsed` in the UI state. While open, the preview row grows by the strip's height. |
| Right-click menu (both strips) | Clear All, Clear HF (harmonic N to end), Clear LF (start to harmonic N), Generate Saw, Randomize Low N Bins, Randomize Low N Bins (with Half), Randomize All, Create Random Series Gaps, Progressive Fade, Shift Octave Up/Down, Repeat Bin Group (start to harmonic N), where N is the clicked harmonic. Drawing options: Draw Even/Odd Harmonics Only, Snap Vertical Draw to Quarters, and (levels) Scale Freq Values by Bin Index. The operations live in `core/HarmonicOps.*`; each is one undo step. With no `drawn` node selected, level commands that make something (generate, randomize) add one, as drawing does; the others are disabled. |

**Interpretations.** "With Half" uses whole or half steps: levels of 0, 50% or 100%, phases of 0 or 180 degrees. For phases, Generate Saw sets every phase to 0 (a saw's phases in this app's sine convention) and Clear sets phases to 0. Progressive Fade scales harmonic h by `1 - (h - 1) / 64`. Serum's Shift-Ctrl-click nudge in the phase area is not implemented.

**Tests.** Core: a 90-degree phase turns the sine into a cosine in both modes and is reported back; formula phases are reported; the loudest drawn node decides a spectral harmonic's phase; retyping and cloning keep phases; each operation. Smoke: phases need a selected drawn node, generating adds one, drawing phases leaves levels alone, an operation and its undo, save/load of phases and the strip's state, and the rendered phase. New snapshot: `ui_7c_phase_collapsed.png`; `ui_7a`/`ui_7b` now show the phase strip.

## 14. Revision 9: Mutate as the flagship (2026-11-27)

**Request.** Make Mutate the flagship feature: more options based on where you are in the wavetable; when you change one tile's distribution it should apply to every tile; make it easier to get interesting sounds from scratch; make the overlay easier to understand.

**Interpretation.** "Distribution" is read as a tile's motion profile: how its change is spread across the wavetable (start to end, a peak, a dip).

| Change | Details |
| --- | --- |
| One distribution for every tile | A **Where in the wavetable** row: Mixed, Start → End, End → Start, Around here, Except here, From here on, Up to here. Each button draws its envelope. Choosing one, from the row or a tile's right-click menu, retargets every tile (`retargetVariation` from each tile's as-generated source, so switching back and forth doesn't degrade). New batches keep it (`MutateOptions::profile`): moving variations use it, static ones are faded in from your sound with it, and wobbles are skipped. |
| Where you are | "Here" is the frame slider when the button is clicked; the anchor is marked on the overlay's slider. Two new profile shapes, `Rise` (from here on) and `Fall` (up to here), use a new motion block **`fade(from, to, start, end)`**, also in the palette. `sweepProfileAt()` gives any profile's envelope, for the icons and tests. |
| Faded at the right level | When only a part of the formula was mutated, a static variation is faded in at that part (`Variation::scopeNodeId`), not by copying the whole formula. |
| Starting from scratch | **Start from: Something new** (`MutateOptions::fresh`), and every empty formula or slot, builds a sound from a starter plus 0–2 enhancers (shaper, phase, harmonic, self-FM, symmetry, window, ring, layer) and, when Vary allows, motion. New sounds must have at least 4 clearly audible harmonics (`harmonicRichness`, relaxed to 2 late in a batch). Variety counts by starter. |
| Clearer tiles | Each tile shows: its number (its key), a kind label (NEW, SHAPER, PHASE, LAYER, MOTION, TWEAK, SWAP, WINDOW, SIMPLER), how it moves, the wave at the current frame over a faint copy of what it was made from, and a **change strip**: how different it is at each of 32 frames (`Variation::change`, compared slice by slice at equal loudness), with the current frame marked. Hover the strip to preview a frame; click it to move the frame slider there. Previews are now 32 frames (`kPreviewFrames`); acceptance still uses the 8-frame fingerprint. The 3D stacks were removed. |
| Breeding | **Mutate this one** (B) makes a new batch from the chosen tile. A trail (Start › #3 › #5) goes back, as does Backspace. Keep, sketch, morph and blend use the tile you're on. |
| Keys and help | With the overlay open: 1–8 audition, Enter keep, B breed, Backspace back. The Mutate tip, the shortcuts list, README and PRD are updated. |

**Decisions.**

- An anchored distribution keeps the anchor it was given; moving the slider afterwards doesn't move it, so you can scrub to hear before and after. Click the button again to re-anchor.
- With a distribution chosen, *Something new* fades your sound into the new one (e.g. From here on = your sound, then a new sound) instead of giving the new sound its own motion.
- From an empty formula there's nothing to fade from, so only variations that move follow the distribution; the overlay says so.
- Breeding uses the tile as heard (with its distribution), so frames outside an anchored region stay your sound across generations. The change strip and faint wave compare against the parent.
- The width of *Around here* and the pace of *Start → End* are in the tile's right-click menu rather than on more buttons.

**Tests.** Core (now 777 checks): a chosen profile applies to every variation and changes the right frames (around 0.7; nothing before the anchor for "from here on"), `sweepProfileAt`, *Something new* gives rich NEW variations, blank formulas no longer give plain sines, and retargeting a scoped static variation fades only that part. Smoke (193 checks): choosing *Around here* at frame 0.7 reshapes every tile, *Try again* keeps it, breeding and going back, *Something new*. New snapshots `ui_4c_mutate_around_here.png`, `ui_4d_mutate_bred.png`, `ui_4e_mutate_new_sound.png`.

**Not done.** The VST3 was built but not installed (`nocopy`), since installing asks for administrator rights. Not tried in a DAW yet.

## 15. Revision 10: layers across the wavetable (2026-11-28)

**Request.** Draw an arbitrary curve across the wavetable that says how strongly an operation is applied to the formula, with blend modes (additive, subtractive, FM...) and smoothing options (linear, exponential...). Example: add the 4th harmonic at the start and the end of the wavetable but not the middle. Typical use: "the 1st harmonic here, the 2nd and 5th here, the 7th here", quickly and intuitively. Decide whether this needs a separate mode; redesign UI or logic where needed and note it.

**Decision: alongside the existing behaviour, not a separate mode.** A layer is ordinary formula (`layer_add(saw(), sine(phase, 4), curve)`), so the formula stays the single source of truth and everything that works on formulas keeps working: undo, Mutate, sketches, the tree, the formula text, Hear selection, the 3D view, spectral mode, saving. A separate mode would have split the product in two, with a second render path and no way to mix layers with the other blocks. What does need its own surface is editing many curves on one frame axis, so that is a new **view**, the Layers tab, rather than a new mode.

### What was built

| Part | Details |
|---|---|
| `curve` variable (`core/Curve.*`) | A node that plays a drawn curve's value at each frame (0 to 1). Each `curve` node holds its own `Curve` (`Node::curve`: points from the first frame to the last, plus one smoothing shape), like a `drawn` node holds its drawing. No points = 1 everywhere. It compiles to one `OpCode::Curve` instruction that reads the frame register, so it costs one evaluation per frame and works in every render path (table, Mutate fingerprints, parameter sweeps). Any input can use it, e.g. `fold(saw(), curve)`. |
| Smoothing | Steps, Linear, Smooth (S-shaped), Exponential (hugs the low value: slow rises, quick drops, so fades sound even) and Logarithmic (hugs the high value). One choice per curve. |
| Curve tools | Ten ready-made shapes (full, off, fade in, fade out, start and end, middle only, around here, except here, from here on, up to here; "here" is the frame slider), invert, play backwards, and freehand painting: a stroke replaces the curve only where you painted (the old curve is pinned just outside it) and is simplified (Douglas-Peucker) to a few points, at most 64. Text form for saving: `s:0,1;0.5,0;1,1`. |
| Blend-mode blocks (Library, new **Layers** category) | `layer_add`, `layer_sub`, `layer_mix` (Blend: crossfade), `layer_ring` (Multiply) and `layer_fm` (FM, with a `depth` input), each `(base, wave, strength)`. The first four are blocks with plain-math bodies, so Open the box works. A layer from the palette starts with a full `curve` as its strength. |
| `dry` variable | Inside a layer's wave input, the layer's base, so `layer_mix(saw(), fold(dry, 0.7), curve)` is a dry/wet fold drawn across the wavetable. 0 elsewhere (the Inspector warns). Nested layers scope it correctly. Opening a layer block writes `dry` out as a copy of the base. |
| FM | `layer_fm` compiles its base with `phase` replaced by `phase + strength * depth * mod` (a phase override in the compiler, so it also reaches oscillators' default phase inputs and block bodies). `dry` in the modulator is the base at the unmodulated phase: self-FM. Waveform mode only; in spectral mode the Inspector and status line say so. |
| Layer stack and edits (`core/Layers.*`) | Layers stack through their base input. `findLayerStack` finds the stack to show (the one holding the selection, else the first in the tree). Edits: wrap in a layer, change blend mode (FM adds or drops `depth`; the wave and curve stay), remove (the base stays), move earlier/later (node ids follow the layer), and "give the base a curve" (the base becomes a layer added onto silence). `describeLayerWave` names a wave: "harmonic 4", "drawn harmonics", "fold of your sound". |
| Processor | `addLayers` (several in one undo step; drawn harmonics are selected so they can be drawn at once), `setLayerBlendMode`, `setLayerWave`, `removeLayer`, `moveLayer`, `toggleLayerMute`, `layerTheBase`, `makeStrengthACurve`, and curve painting as begin/update/end (one undo step per stroke; a click that changes nothing leaves none). Curves are saved per tree (`curves` property, one entry per curve node, in order) and are part of the render cache key and of Mutate's "document changed" check. |
| Mutate | Can swap a layer's blend mode, keeping its base, wave and curve. Curves survive every mutation (unit-tested). |
| Template | **Harmonic layers**: a sine with the 2nd harmonic at the start, the 5th in the middle and the 7th at the end. |
| Help | A show-once "Layers" tip (the first time a layer is added or the tab is opened), lane gestures in the shortcuts list, Inspector notes for curves, `dry` and layers, and palette previews for every new block and variable. |

### UI redesign (what changed and why)

1. **The middle panel has two tabs: Tree and Layers.** It was only the formula tree, with the title "Formula tree" in its header; the title is replaced by the two tabs. The Layers tab shows the number of layers ("Layers 3"). The Waves toggle only shows on the Tree tab. The chosen tab is saved with the project (`centreTab`). *Why:* lanes need width and height on a shared frame axis, and the tree and the lanes are two views of the same formula. A tab keeps the window layout unchanged for people who don't use layers.
2. **The Layers view.** A ruler across the wavetable (click or drag it to move the frame slider), a BASE row, and one lane per layer in the order they apply. Each lane has: a blend-mode chip coloured by mode (Add green, Subtract red, Blend blue, Multiply pink, FM cyan); what it plays (click to select it, so the Inspector explains it, the formula bar edits it, and drawn harmonics can be drawn in the Harmonics view); M (mute = bypass); earlier and later; remove; the strength at the current frame; and the curve, with the current frame marked. A strength that isn't a curve is shown dashed and becomes a curve with a click. A selected curve that drives some other input gets its own lane.
3. **Gestures:** drag paints; Shift-drag draws a straight line; dragging a dot moves it; double-click adds or removes a dot; values within 3% of the top or bottom snap to full or off. Right-click: smoothing, ready-made shapes, invert, play backwards, copy and paste, use this curve for every layer, blend mode, change what it plays, mute, order, remove.
4. **+ Add layer**, the fast path for "the 2nd and 5th harmonics here": a harmonic, **several harmonics at once** (type `2 5 7`: one lane each, one undo step), drawn harmonics, waves, effects on your sound (dry/wet), FM, multiply, a sketch or a copy of the selection. Spectral mode offers spectral shapes instead of waves, and no effects or FM. **New layers start** everywhere (the default), around the frame slider ("I want this harmonic *here*": move the slider, then add), or nowhere (paint it in). Saved with the project.
5. **Tree:** each `curve` row shows a small picture of its curve. The context menu has **Add a layer on this...** (opens the Layers tab and its add menu, aimed at that node) and **Draw this curve**. Double-clicking a curve opens it in the Layers tab instead of editing it as text.
6. **Palette:** a seventh sound-tier group, **Layers** (with a new icon), holding the five blocks plus `curve` and `dry`.
7. **`sweep`'s third input was renamed from `curve` to `skew`**, so it doesn't read like the new `curve` variable. Inputs are positional, so saved formulas are unaffected.

### Decisions

- **One block per blend mode**, not one block with a mode number, so the formula reads clearly (`layer_fm(...)`) and switching modes is a rename that keeps the inputs.
- **A curve's data lives in the node, not in the formula text** (as `drawn` does), so the text stays readable (`curve`, not a list of points). The same trade-off applies: copying a node to the clipboard or saving it as a block copies text only, so a pasted `curve` starts full.
- **New curves are full (1 everywhere)** so a new layer is heard at once. The "New layers start" setting changes this.
- **Recipe order in the view:** the base first, then the layers in the order they apply (innermost first). Order matters for Multiply and FM, hence the earlier and later buttons.
- **Exponential and logarithmic** are defined by which side the curve hugs, so they stay the same when a curve is played backwards.
- **Blend-mode colours** are fixed per mode, so a glance at the lanes tells what each one does.
- **`curve` and `dry` are now reserved names.** An older project with a parameter named `curve` or `dry` would read it as the variable. Parameters are auto-named `p1`, `blend1` and so on, so this only happens after a manual rename.

### Tests

- Core (1016 checks, up from 777): curve shapes, presets, painting (only where painted, in both directions, at the edges, simplification, the point cap), the text round trip, rendering a curve across frames, copies, save and load, retyping and undo; every blend mode's math, FM against the existing `fm` block, self-FM, bypass, `dry` scoping (including nested layers), Open the box with `dry`; "the 4th harmonic at the start and the end" checked on the harmonics of the rendered table; spectral layers; stack detection (nested, inside a wave, none); every edit, including reordering and giving the base a curve; Mutate on a layered formula keeps its curves; the template's curves.
- Smoke (243 checks, up from 193): adding several layers in one undo step, painting through the processor, the sound following the curve, empty clicks leaving no undo step, mode, mute and order, saving and loading curves and the tab, "around the frame slider", drawn-harmonic layers, turning a computed strength into a curve, layers around a chosen node, the template; and **mouse strokes on a lane** (freehand painting, a Shift line, dragging a dot, double-click to add and remove, one undo step per stroke). New snapshots: `ui_9a_layers.png`, `ui_9b_layers_modes.png`, `ui_9c_layers_loose_curve.png`, `ui_9d_tree_curves.png`, `ui_9e_layers_panel.png`.

### Not done

- Not tried in a DAW or by hand in the Standalone. The mouse gestures were exercised with simulated events only.
- Curves have one smoothing for the whole curve, not a bend per segment. There is no snapping to frames and no bipolar (-1 to 1) curve. These are open questions in the PRD.
- Mutate swaps blend modes but doesn't reshape curves yet.
- The VST3 was built with `nocopy` (installing asks for administrator rights).

## 16. Revision 11: menu, patches, folding panels, snapping and taller lanes (2026-11-29)

**Request.** Delete removes a layer. The keyboard and the synth panels at the bottom fold away to save height. Snapping for the layer curves, and lanes that can be made taller for precise drawing. The Harmonic menu in the layer editor shows just numbers, takes any harmonic number, or offers drawing in the harmonic bars. The formula can be folded and hidden. "New from template" becomes a Menu button for files and everything else, with an init patch (empty, but the user can save their own and reset it). Undo and Redo move into the menu. And: what does "Give it a curve too" do, and is it redundant?

### What was built

| Part | Details |
|---|---|
| **Menu** (top bar) | Replaces "New from template", Undo and Redo. Items: Undo, Redo (with shortcuts shown), New (your init patch / the empty one), New from template, Open patch..., Save, Save patch as..., Init patch (save this sound as the init patch; reset to empty), Show (formula bar, fold it to one line, synth controls, keyboard). |
| Patches | `FD2Processor::patchToTree / loadPatch / loadPatchFile / savePatchFile`. A `.fd2patch` file is XML: `FD2Patch` holding the host parameters (APVTS state) and the `Document` tree without user blocks. Loading is one undo step for the formula (`documentFromTree (tree, asEdit = true)`: pushes undo, keeps user blocks and the history); the synth settings change too and aren't undone. The default folder is `Documents\FunctionDesigner2\Patches`; Save overwrites the last loaded or saved file. |
| Init patch | `loadInitPatch`: the user's init patch if there is one (`%APPDATA%\FunctionDesigner2\Init.fd2patch`), else an empty formula with every host parameter at its default, the default frame count, no slots or sketches (one undo step). `saveAsInitPatch`, `resetInitPatch` (deletes the file). Tests point the file elsewhere with `initPatchFileOverride()`. |
| Folding panels | New `ui/FoldTab.h`: a 16 px strip on the left edge of the synth controls and of the keyboard (click to fold), or a 22 px bar when folded (click to open). Both folded share one bar. The formula bar's arrow (by FORMULA) folds it to one compact line (24 px, smaller font, ellipsis); editing unfolds it while you type. Right-click the bar to hide it; Menu > Show brings it back. All four states are saved with the project (`formulaFolded`, `formulaHidden`, `synthFolded`, `keyboardFolded`). `theme::drawDisclosure` is now shared with the phase strip. |
| Delete removes a layer | The Layers view takes keyboard focus when clicked. Clicking a lane selects its layer (unless the selection is already inside it, e.g. its drawn wave), so the highlighted lane is the one Delete (or Backspace) removes. The sound under it stays, as with the x button. |
| Snapping | A **Snap** button beside + Add layer ("Snap off" / "Snap 8x4"; click for the menu): on/off, columns across the wavetable (4, 8, 16, 32), steps of strength (2, 4, 5, 8, 10). With snap on, the grid is drawn in each lane; dragged dots, Shift lines and double-click dots land on it; and painting sets one dot per column edge the stroke passes (gaps filled for fast strokes), keeping the old curve outside, pinned at the next column edge on each side. Alt does the opposite of the setting for one gesture. Saved with the project (`curveSnap`, `curveGridColumns`, `curveGridRows`). |
| Taller lanes | Each layer lane (and a loose curve's lane) has an expand button (normal 50 px <-> 160 px), and its bottom edge can be dragged (50 to 480 px; double-click the edge to reset). Also in the lane's right-click menu. The header stays at the top of a tall lane, and a strength scale (0%, 25%...) appears beside the curve. Heights are kept per layer node in the processor (`uiLaneHeights`), so they survive closing the editor but not reloading the project (node ids are new then). |
| Harmonic menu | The Harmonic submenu is a grid of the numbers 1 to 32 (four columns of eight). **Any harmonics...** asks for numbers (`9`, `2 5 7`, `1-6`; at most 24, each 1 to 512), one lane each; when changing what a layer plays it takes one number. This replaces "Several harmonics at once". "Drawn harmonics" is now **Draw harmonics in the harmonic bars**: it adds a `drawn` layer and selects it so you draw it in the Harmonics view. `LayersView::parseHarmonicList` parses the numbers. |

### Decisions

- **A patch excludes the user's blocks and the panel layout.** Blocks are the user's library, and layout is a preference; neither should change when you open a sound. Project state (the DAW's save) still holds both.
- **Loading a patch or the init patch is undoable** for the formula, so trying patches is safe. Host parameters are not part of the undo history (as before), so the synth settings stay as loaded.
- **A new instance still starts with `saw()`**, not the init patch: the init patch is empty by default, and an empty first sound would fail the "first sound in a minute" goal. Starting from the user's own init patch is an open question in the PRD.
- **No Ctrl+S / Ctrl+O shortcuts.** Inside a DAW they would take the host's own save and open shortcuts whenever the plugin has focus.
- **Snapped painting sets dots, not steps.** The curve's smoothing still joins them, so a snapped stroke is steps only with Steps smoothing. This keeps one model (dots plus smoothing) instead of adding a second "step painting" mode.
- **Clicking a lane selects its layer**, so the highlight always shows what Delete will remove. With Hear selection on, that also changes what you hear (to the sound up to that layer), which is what Hear selection means.
- **The formula bar has two levels**: folded (one line, still clickable, still shows the whole formula's start) and hidden. Folding is one click on the bar; hiding is less discoverable on purpose (right-click or the Menu), so the formula isn't lost by accident.

### "Give it a curve too"

It wraps the BASE in a layer of its own (`layerTheBase`): the base becomes `layer_add(_, base, curve)`, so it gets a lane and you can draw where in the wavetable you hear it, for example the fundamental only at the start. It is the only button that does this, but the same command is in the BASE row's right-click menu, so the button duplicates that menu item. It takes no height of its own: it sits inside the BASE row (34 px), which is there anyway. Left as is, pending the user's call (see the summary for options).

### Tests

- Core: unchanged (1016 checks).
- Smoke (304 checks, up from 243): saving and loading a patch (formula and a synth setting come back; undo returns the previous formula; a file that isn't a patch gives an error and changes nothing), the empty init patch (empty formula, defaults, undoable), saving your own init patch, New starting from it, reset; typed harmonic lists; the panel settings surviving a project save and load; clicking a lane selects its layer and Delete removes it (undo brings it back); snapping a Shift line, a dragged dot and a painted stroke to the grid, and Alt making a free dot; dragging a lane's bottom edge taller and double-clicking it back; folding and hiding the formula bar, folding the synth controls and keyboard, the tree gaining the height, and everything returning to the same sizes. The top bar has Menu and no Undo or template buttons. New snapshots: `ui_9f_layers_snap_tall.png`, `ui_10a_panels_folded.png`, `ui_10b_formula_hidden_keyboard_open.png`.

### Not done

- Not tried by hand in the Standalone or a DAW. The file dialogs (Open, Save as) and the popup menus were not exercised by the tests; their actions were tested through the processor.
- If the host loads a project while the editor is open, the panel folding updates on the next layout, not at once (the same as the phase strip before).
- The VST3 was built with `nocopy`.

## 17. Revision 12: layout kept between sessions, fresh start from the init patch (2026-11-29)

### What was built

| Item | Notes |
|---|---|
| Layout in the user's settings | The editor layout (splitter sizes, phase strip, middle tab, new-layer start, formula bar / synth / keyboard folding, curve snap and grid, window size) moved out of the project state into `UI.settings` in the user's application data folder (`FD2Processor::uiSettingsFile()`, `loadUiSettings()`, `saveUiSettings()`). Every processor loads it when constructed; the editor saves it in its destructor, i.e. when the plugin window closes or the Standalone quits. The `UI` block is no longer written to or read from the project. |
| Start from the init patch | A new processor runs `loadInitPatch()` after construction (the user's own init patch, else the empty one), with no undo history and the status "Ready". `FD2Processor::startsWithInitPatch()` turns this off (the smoke test keeps `saw()` for its older checks). |
| Standalone doesn't restore the last sound | JUCE's Standalone wrapper replays its saved state on launch. With `wrapperType_Standalone`, `setStateInformation` now only takes the user's blocks from it and leaves the init patch in place. A DAW reloading a project still gets the whole sound. |
| Window size | The editor opens at the saved size; with none, 80% of the primary display's usable height (width 1360, or the screen width if smaller), within the limits. The maximum size grows to the screen size on large displays. |

### Decisions

- **Layout is a preference, not part of a sound or a project.** Two projects no longer open with different panel sizes; the last editor closed decides the next layout.
- **Saved on editor close, not processor destruction.** Every layout change comes from the editor, and saving there keeps headless instances (tests, a host scanning plugins) from writing the file.
- **User blocks still live in the project / Standalone state**, so the Standalone keeps them across launches even though the sound resets.
- `uiLaneHeights` stays per instance (it is keyed by node ids, which change per document).

### Tests

- Smoke (335 checks): a new instance starts empty with no undo; the phase strip, middle tab and panel settings come back through the UI settings file and not through project state; a Standalone instance keeps its sound and gains the saved blocks when state is replayed; the hosted VST3 now gets a sound via host-format state before playing its note.
- `PluginSmokeTest.cpp:528` (layer curve render) failed in some runs while the machine was at 100% CPU from other processes: `waitForRender` returned an older render. It passed with a longer wait. Timing only, not changed.

### Not done

- Not tried by hand in the Standalone or a DAW. Only the smoke test target (and the VST3 it depends on) was rebuilt: the Standalone app was open, so `build.bat` refused to run.

## 18. Revision 13: removing curve dots, smoothing drawn curves (2026-11-30)

**Request.** Make it easier to remove curve points in the layer editor. Add an option to smooth user-drawn curves.

### What was built

| Item | Notes |
|---|---|
| Eraser | **Ctrl-drag** (Cmd on a Mac) in a lane removes every dot whose x the stroke sweeps (a band 6 px either side of the mouse, whatever the dot's height), so a dense freehand curve can be cleared without hitting each dot. **Ctrl-click** removes the dots under the band. Holding Ctrl while hovering shows the band and turns the dots it would remove red. One undo step per stroke (`Drag::Erase`, through `beginCurveEdit` / `updateCurveEdit` / `endCurveEdit`). The last dot always stays (a curve with none is full everywhere): the one nearest where the eraser ended. Ctrl double-click doesn't add a dot. |
| Delete on a dot | **Delete / Backspace** removes the dot under the mouse (it is highlighted) before considering the selected layer. A second press without moving the mouse does nothing, so a double tap can't remove the layer. |
| Right-click a dot | The lane menu gets **Remove point (Del)** at the top of the Curve section. |
| Easier to hit | Dots are grabbed within 9 px (was 7). Tooltips over a dot: "Drag to move. Double-click or Del: remove. Ctrl-drag: erase." |
| Stroke smoothing | A **Smooth** button beside Snap ("Smooth off / low / med / high"; click for the menu). Freehand strokes are blurred as they are painted (`smoothSamples`, a Gaussian whose width is 0.8%, 2% or 4.5% of the wavetable: about 2, 5 and 12 frames of 256), so the hand's wobble is gone and the stroke needs fewer dots. Snapped painting and Shift lines aren't smoothed. Saved with the layout (`curveSmooth`). |
| Smooth an existing curve | Right-click a lane > **Smooth** > Low / Medium / High: `smoothCurve` samples the curve (512 points), blurs it and refits it with as few dots as it needs. Repeating it smooths further. A Steps curve becomes Linear (steps can't show a smooth line). |
| Interpolation | The lane menu's "Smoothing" submenu (steps, linear, smooth, exponential, logarithmic) is now **Interpolation**, so it isn't confused with the new smoothing. The PRD and README follow. |
| "+ Layer" | "+ Add layer" is now **+ Layer**, so the three buttons fit the narrowest lane header (210 px). |

### Decisions

- **The eraser is a vertical band, not a circle.** A curve has one value per x, so sweeping left to right is enough; there is no need to trace the line.
- **Smoothing blurs, then refits.** Blurring keeps the drawn shape's overall form while removing jitter. Refitting with the existing simplifier means the smoothed curve also has far fewer dots, which makes it easier to edit by hand.
- **The ends of a stroke hold their values while blurring**, so a smoothed stroke still meets the rest of the curve where it was drawn.

### Tests

- Core (1113 checks): `smoothSamples` flattens alternating jitter, leaves a flat line and a zero radius alone; `smoothCurve` turns a zig-zag ramp into the ramp with fewer than 12 dots, keeps plateaus at their level, turns Steps into Linear, and leaves an empty curve alone.
- Smoke (401 checks): a Ctrl-drag over 0.3 to 0.6 removes exactly the seven dots there and is one undo step; a Ctrl-click and a Ctrl double-click remove one dot and add none; erasing everything keeps the dot nearest the end; Delete removes the hovered dot, and a second Delete neither removes another nor the layer; a shaky stroke is 0.158 off with 35 dots unsmoothed, and 0.003 off with 11 dots with High smoothing; the setting survives the UI settings file.

### Not done

- Not tried by hand in the Standalone or a DAW. The popup menus (Remove point, Smooth, the Smooth button's menu) weren't exercised by the tests; what they call was.

## 18. Revision 13: the frame position drives effects (2026-11-30)

The request: connect the frame position to the FX, and decide whether some FX should be nodes in the tree. Both are done, because they do different jobs:

- **Effects as tree blocks** run on each frame of the wavetable, so `frame` (and so ENV, LFO, velocity... routed to the frame) moves them **separately for every note**, at no audio cost.
- **Frame routes to the effects chain** move the real, time-based effects (chorus, delay, reverb...), which can't live in a single cycle. They're shared by all notes, so they follow the **lead note**.

### What was built

| Item | Notes |
|---|---|
| Effects category (`lpf`, `hpf`, `bpf`, `notch`, `phaser`, `flanger`) | Sound blocks that process the whole cycle through its harmonics (`CycleFx` in `Library.h`; `OpCode::CycleFx`, `cycleFxResponse()` and `applyCycleFx()` in `Compiler.cpp`). Waveform mode: FFT, multiply each harmonic by the effect's complex response, inverse FFT (a direct DFT for sizes that aren't a power of two). Spectral mode: the harmonic levels are scaled by the response's gain. Cutoff/center is 0..1 mapped to harmonic 2^(10x) (0.5 = the 32nd), so `lpf(saw(), frame)` is an even-sounding sweep. Filters: analog 2-pole responses; `lpf`/`hpf` add a Butterworth stage (24 dB). `phaser`: six all-pass stages with feedback, like the effects-chain phaser. `flanger`: a copy delayed by 1/256 to 1/2 of a cycle, with feedback. Palette group with response previews, an icon and a colour; Mutate swaps within `lpf/hpf/bpf/notch` and `phaser/flanger`, and "Across the wavetable" can add a sweeping lowpass, phaser or flanger. |
| Frame routes | 4 host-automatable routes (`fr1T`..`fr4T` target choice, `fr1A`..`fr4A` amount -1..1), saved in patches like every host parameter. A target moves by amount × frame (0..1) from where its knob is. Targets: every continuous FX knob, master width, and the filter's cutoff and resonance (`FrameTarget` in `SynthEngine.h`; append-only, since the index is saved). |
| Engine | FX routes follow the lead voice's frame position, held after the notes stop so tails don't jump (before any note, the frame slider). It glides (~15 ms) and the FX settings update every 32 samples. Filter routes are per voice, in `updateVoiceControl`. |
| UI | FX tab: a **Frame →** group with a FRAME chip and one row per route (drag the bar for the amount, Shift for fine, double-click for +50%, right-click for presets, x to remove). Drag FRAME onto an FX or filter knob (the Filter group has its own chip), or right-click the knob, to route it. A routed knob shows an inner blue ring (how far frame 1 takes it) and a dot (where it is now). |

### Decisions

- **Which effects became blocks.** Only those that mean something for one repeating cycle: filters, phaser and flanger, as frozen versions whose sweep is the frame. Chorus, delay and reverb depend on time passing between cycles, so they have no single-cycle version; they stay in the chain and get frame routes instead. The distortion modes already exist as shapers (`softclip`, `clip`, `fold`, `crush`, `rectify`); only the asymmetric "Tube" has no block. **Decision.**
- **Tree effects are counted in harmonics, so they follow the pitch**, like a keytracked filter: `lpf` at 0.5 is the 32nd harmonic of every note. That's natural for a wavetable and the inspector says so. A fixed-Hz filter is the per-voice filter on the Voice tab. **Decision.**
- **Control inputs are read once per frame**, as their average over the cycle. Feeding `phase` into a cutoff therefore acts like its average (0.5).
- **Inside `layer_fm`'s base, an effect processes what it receives**, which is the base already played at the pushed phase. It is not "filter, then FM".
- **FX routes follow the lead note**, the same rule as the live variables. In Poly mode, for per-note movement, use a tree effect or a filter route.
- **Routes add to the knob (amount × frame), not around it**, so frame 0 always sounds like the knob. Up to 4 routes, which covers the cases tried; more is a one-line change plus host parameters.
- **Effect input `wet`, not `mix`**: input names may not shadow functions (`mix` is a block).

### Tests

- Core (1113 checks): an `effects` suite covering the responses (DC, stopband, bandpass peak, notch, the cutoff mapping), lowpass and highpass on a saw in both modes, the flanger's octave-up at time 1, wet 0 = dry, `lpf(saw(), frame)` getting brighter across the table, and the direct-DFT path for a 48-sample cycle.
- Smoke (404 checks): routing and re-routing, refusing non-FX knobs and a fifth route, clearing; frame → reverb mix gives no tail at frame 0 and a tail at frame 1 (peak 0.43); frame → cutoff on a dark LP 24 raises the RMS from 0.002 to 0.34; snapshots `ui_11c` (FX tab with routes), `ui_11d` (filter route) and `ui_11e` (Effects palette and `lpf(saw(), frame, 0.3)` in the tree).
- `PluginSmokeTest.cpp:1134` (Layers: a Ctrl-click should erase the dot under it) fails, and it fails the same way in a build from before this revision. Not touched. *(Fixed in revision 14: the check itself was wrong; see section 19.)*

### Not done

- Not tried by hand in the Standalone or a DAW. The VST3 was built with `nocopy`, so it is not installed yet.
- No "Tube" shaper block, and no frame routes for the distortion mode, ping-pong, or the synth-tab knobs.
- Routes can't be adjusted by dragging the ring on a knob (Serum-style); use the route row.

## 19. Revision 14: 512 frames, and audio imported as a wavetable (2026-11-30)

The request: support 512 frames, and let the user drag an audio sample onto the program to import it as a wavetable, in different modes like Serum, that can then be edited.

### What was built

| Item | Notes |
|---|---|
| 512 frames | `kMaxFrames` is 512 and `kFrameCountChoices` gains 512, so the frame-count menu, saving, rendering and the synth all take it. A 512-frame table is about 13 MB and renders in about twice the time of 256 (a 512-frame imported sample: 15 ms here). |
| `sample(phase, position)` | A new oscillator block (`FunctionDef::isSample`, `OpCode::Sample`) that plays the node's own imported table (`Node::sample`, a `shared_ptr<const SampleTable>`), linear between samples and between frames. `phase` defaults to `phase` (so phase tools and `layer_fm` work on it), `position` to `frame`. In spectral mode it gives the frames' harmonic levels (computed at import, `SampleTable::spectra`). Without a table it is silent. Not in the palette, and Mutate never creates one or sweeps its inputs. |
| Import modes (`src/core/Sample.*`) | **Pitch average** (median period of the whole file), **Pitch follow** (a period per cycle from a pitch map), **Zero snap** (pitch follow with cycle edges on upward zero crossings), **Frequency estimate** (per cycle, the harmonics at the tracked pitch over a two-cycle Hann window, resynthesized), **Fixed** (2048 or a typed size or note name), **FFT 256/512/1024/2048** (each frame is the magnitude spectrum of one window, bin k = harmonic k) and **Single cycle**. Pitch is YIN (cumulative mean normalized difference) with the correlation done by FFT, median-filtered against octave jumps. Cycles are stretched to 2048 samples with a windowed sinc that low-passes when shrinking. Several files at once: one frame per file, in natural file-name order. |
| Drag and drop | `FD2Editor` is a `FileDragAndDropTarget`. While audio files are dragged over it, `ImportOverlay` shows one row per mode (Fixed and FFT split by size); each target has a main area (import as the formula) and a **Sketch** strip (import into a new sketch). The overlay takes no mouse clicks, so the editor keeps the drag and forwards positions. Also **Menu > Import audio** (and **To sketch**) with a file browser. |
| Editing after import | The table is an ordinary node: wrap it, filter it, layer it, morph it, mutate it, or change its inputs (`sample(sync(phase, 2), wobble())`). The Inspector shows the file, frame count, mode and cycle length, and **Re-import** re-runs the import on the same audio in another mode (one undo step), keeping the node's inputs. |
| Document integration | Copies share the table (undo history, Mutate, sketches, cloning cost nothing). `transferDrawings` carries tables across text edits, like drawings and curves. The render cache key includes each table's serial. Importing as the formula switches to waveform mode and raises the frame count to the smallest choice that holds every imported frame. |
| Saving | Each distinct table once per document, as a `Sample` child (`sampleTableToString`: 16-bit samples in base64 with the name, mode and cycle length); each tree's `samples` property lists its `sample()` nodes' table indexes in pre-order. The encoded text is cached per table so `documentChanged()` doesn't re-encode on every edit. A 512-frame table makes the project state about 2.7 MB. |

### Decisions

- **The import becomes a formula node, not a separate oscillator.** FD2's editing surface is the formula, so an imported table is "editable" the way everything else is: through blocks, layers, Mutate and its inputs. Serum's per-frame wavetable editor (drawing into single frames, process menus) isn't reproduced. **Decision.**
- **Stereo is mixed to mono.** Serum uses the left channel (and the right for OSC B); FD2 has one oscillator, and a mix keeps both sides. **Decision.**
- **More cycles than 512: evenly spaced ones are kept** across the whole file, instead of Serum's first 256. The whole sound stays in the table, in bigger steps. **Decision.**
- **Leading and trailing silence (-40 dB below the peak) is skipped**; Fixed and FFT snap the start back to their own grid so a file rendered at an exact cycle length keeps its alignment. **Decision.**
- **Pitch average and Pitch follow crossfade each cycle's edge** (its last 1/32 into the audio before its start), which is what Serum suggests doing by hand with X-Fade Edges. Zero snap, Fixed, the FFT modes and Single cycle are left as they are. **Decision.**
- **FFT modes give every harmonic a fixed pseudo-random phase**, the same in every frame: the frames keep the snippets' spectra, morph smoothly into each other, and avoid the single spike that zero phases would make. **Decision.**
- **The pitch modes refuse unpitched audio** ("No pitch detected") rather than guessing; the FFT modes take anything. **Decision.**
- **The frame count only goes up on import** (to hold every frame). With fewer imported frames than the frame count, the table's frames blend, like Serum's interpolated tables. **Decision.**
- **The original audio is kept in memory only** (for Re-import) and isn't saved; projects and patches embed the 16-bit table, as Serum's "embed" option does. After reopening, Re-import is disabled. **Decision.**
- **At most 120 seconds of a file are read.** **Decision.**
- **Import runs on the message thread.** It takes well under a second for typical files (the 2 s test files take tens of milliseconds); a long file in a pitch mode could pause the UI briefly.

### Tests

- Core (1209 checks): 512 frames (choices, clamping, a 512-frame render with a sine at frame 0 and a saw at frame 511); a new `sample import` suite: pitch average finds a 400.5-sample period and cuts identical frames with saw-like harmonics; pitch follow keeps clean cycles through a 300 to 500 sample glide; zero snap starts every cycle on a rising zero crossing; frequency estimate removes added noise; Fixed 2048 returns the samples unchanged and Fixed 1024 doubles the frames; FFT puts a sine's bin on the right harmonic; single cycle and several files; the 512-frame cap and `maxFrames`; failures (noise in a pitch mode, silence, empty, null); note names; rendering `sample()` in both modes, phase tools in its phase, blending between frames, silence without a table; copies, retyping, undo and Mutate keep the table; the text round trip and malformed text.
- Smoke (463 checks): importing a WAV (146 frames, 300.5 samples per cycle), playing it, Re-import and its undo, a 1764-cycle file giving 512 frames and raising the frame count to 512, undo and redo through both imports, several files into a sketch, retyping, the project and patch round trips (the table saved, the audio not, Re-import refused after loading), and the editor: the overlay appears on a file drag, a drop on Pitch follow imports in that mode, dragging out changes nothing. Snapshots `ui_14a_import_overlay` and `ui_14b_imported`.
- The Layers Ctrl-click check (section 18) was a bug in the test, not in the eraser: `curve()` returns the curve by value, so `std::none_of (curve().points.begin(), curve().points.end(), ...)` walked from one temporary copy's start to another's end. That is undefined behaviour, and whether it "passed" depended on where the heap put the two copies. The curve itself was right (no dot at 0.5). The check now takes one copy first. Smoke: 463 checks, 0 failures.
- User guide: new section 29, screenshots `88_import_overlay`, `89_imported_sample` and an updated `16_frame_count_menu`. These three were generated with the in-progress theme redesign, so they look different from the older screenshots until the guide's images are regenerated for the new theme.

### Not done

- Not tried by hand in the Standalone or a DAW, and not with real-world recordings (only synthetic test signals). Pitch detection on difficult material (vocals, chords, noisy recordings) is untested.
- No per-frame editing of the imported table (Serum's wavetable editor), no image import, no Serum `.txt` side files, no single-cycle drop onto one frame of an existing table.
- No progress indicator or background thread for long imports.

## 20. Revision 15: dragging numbers in the tree (2026-12-01)

- **Drag a number up or down to change it**: its chip, or the title of its row. It changes by 1 every 6 pixels, or by 0.01 per pixel with **Shift**. Pressing or letting go of Shift mid-drag carries on from the current value, so the value doesn't jump. The cursor is an up/down arrow over a number. While dragging, the mouse can move past the screen edge (JUCE unbounded movement), as a JUCE slider does.
- **Direction decides.** Once the mouse has moved 3 pixels, mostly vertical means change the value, and mostly sideways means the usual node drag (move, swap, combine). **Decision.**
- **One undo step per drag.** `FD2Processor::beginNumberDrag / updateNumberDrag / endNumberDrag` work like curve painting: the node changes in place, it re-renders while you drag, and a drag that ends on the starting value leaves no undo step.
- Values are rounded to 1e-9 so that 0.01 steps don't show float noise (0.30000000000000004).
- **Empty slots drag from their default** when the default is a plain number (`sine()`'s `cycles: 1`, `fold`'s `amount`). `FD2Processor::draggableNumber` gives the start value. The drag turns the empty node into a number in place (same id, so it stays selected). If the drag ends on the default, it goes back to empty and leaves no undo step. Defaults that aren't numbers (`phase`, `sine()`) can't be dragged. An operator input with no spec counts as 0, which is what the tree shows ("uses 0").

### Tests

- Smoke (479 checks): a drag through two values is one undo step (undo and redo), and a drag that comes back to where it started leaves none. On `sine()`: `cycles` is draggable from 1 and `phase` isn't; dragging `cycles` to 3 gives `sine(_, 3)` and undoes back to empty; a drag that ends on the default leaves the slot empty and adds no undo step.
- User guide: "Drag a number" in Typing in the tree, and a row in the tree's shortcut table.

### Not done

- The mouse handling is untested (no simulated drag), and nobody has tried it by hand yet.

## 21. Revision 16: copy and paste layers, a shorter source menu (2026-12-03)

- **Copy, cut and paste layers** in the Layers view: Ctrl+C / Ctrl+X / Ctrl+V on the selected layer, or **Copy layer**, **Cut layer** and **Paste layer** in the lane menu (BASE's menu has **Paste layer** too). `copyOfLayer` copies the layer without its base (`layer_mix(_, drawn, curve)`); `pasteLayer` puts it over the target, which becomes its base. A pasted layer goes right after the selected one, or on top of the stack (placed as `addLayers` places them). A pasted non-layer node becomes a new Add layer playing it.
- **One clipboard for the tree and the Layers view.** `copyNodeToClipboard` puts the text on the system clipboard and keeps the node; `nodeFromClipboard` gives the kept node back (fresh ids) when the clipboard still holds its text, else parses the text. So drawn harmonics, curves and samples now survive Ctrl+C / Ctrl+V in the tree too, each paste with its own copy. **Decision:** matching on the text means text copied from elsewhere, or edited, pastes as plain formula, as before.
- **Shorter source menu.** The **Harmonic** grid, **Other harmonics...**, **FM** and **Multiply (ring)** are gone. Harmonics are a **Drawn harmonics** source; their numbers can be typed in the harmonic strip's right-click menu, **Enter Harmonics...** (`HarmonicsView::parseHarmonicList`, moved from `LayersView`, now up to 512 harmonics, no 24 limit; `FD2Processor::setDrawnHarmonics`). FM and Multiply are blend modes: the source menu's entries only changed the source (`setLayerWave` keeps the mode), so they did nothing more than a harmonic source would.

### Tests

- Core: copying a layer leaves its base empty, its text, pasting the kept copy (trimmed text, empty text) with its own drawing and curve, other text parsed, bad text failing, pasting over a node twice, refusing a non-layer.
- Smoke: `HarmonicsView::parseHarmonicList` (ranges, repeats, 100 at once), `harmonicListText`, and `setDrawnHarmonics` on a selected drawn node. Ctrl+C / Ctrl+V / Ctrl+X in the Layers view (the pasted layer comes after the selected one, with its own copy of the drawing), then the tree's paste of the copied layer over `saw()`.

- User guide: the source menu, lane menu, tree and Layers shortcuts, the harmonic editor menu (new screenshot `67_harmonics_enter`, replacing `67_layers_other_harmonics`), the FAQ and troubleshooting entries about copying drawings, and tutorial 32.5 (now built with Enter Harmonics and copy/paste).

### Not done

- Not tried by hand in the Standalone, a DAW or a browser; the key handling was driven from the tests (and a headless-Chrome script for the web port).
- Picking an **Effect (dry/wet)** source for a blank layer still leaves it an Add layer: `setLayerWave` keeps the layer's mode, so those entries' Blend mode is unused (as FM's and Multiply's were).
