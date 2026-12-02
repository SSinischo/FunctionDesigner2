# FunctionDesigner2: Product Requirements (Draft)

_Last updated: 2026-11-30. Decisions made during implementation are folded in; see "Resolved decisions" and [docs/IMPLEMENTATION_LOG.md](docs/IMPLEMENTATION_LOG.md)._

## Overview

FunctionDesigner2 (FD2) is a playable wavetable synth where the user designs the waveform by building a math formula. The formula renders a wavetable, MIDI plays it, and modulation moves through it over time.

**Problem.** FunctionDesigner1 proved the idea: a formula edited as a tree, with a live waveform preview. But it was hard to use without already knowing the math. Users couldn't tell what each part of a formula contributed, or what to try next.

**Target user.** Someone smart and curious who is willing to learn but has no heavy math background. They only need basic ideas, like "sin is a repeating wave". FD2 should teach the math through intuition and experimenting. Raw math is encouraged but never required.

**Inspiration, not compatibility.** FD2 is inspired by Serum's formula parser but is deliberately not tied to its syntax or conventions. That frees FD2 to add its own functions and variables. An "Export for Serum" option may come later.

## Goals and non-goals (v1)

**Goals**

1. Users without a math background can make interesting sounds within minutes, by trying things rather than studying first.
2. Users can always see, and optionally hear, what any part of the formula does.
3. Experimenting is low-risk: output stays listenable and every change can be undone.
4. Sounds stay dynamic and playable in a DAW through MIDI, modulation and automatable parameters.
5. The architecture can change direction quickly. In particular, the editing surface can be swapped or extended later.

**Non-goals for v1**

- Audio effects: v1 is an instrument only, with no processing of incoming audio.
- A full synth: no built-in filters, effects chain, extra oscillators or arpeggiator. See "Synth scope" below.
- Compatibility with Serum's formula syntax or conventions.
- AI or natural-language formula generation.
- macOS, AU or CLAP builds.

## Core concepts

**Signal flow.** The formula is rendered into a wavetable, which is played as an oscillator:

1. The user builds a **formula**. It is stored as a tree (an AST) and also shown as text.
2. FD2 **renders** the formula into a band-limited wavetable: one waveform per frame. It re-renders whenever the formula, a parameter or a live variable changes.
3. **MIDI notes** play the wavetable.
4. **Modulation** (envelopes, LFO, velocity, note, mod wheel) moves the playhead through the frames and drives parameters.

**Wavetable size.** Each frame is 2048 samples. The number of frames is **user-set**: 16, 32, 64, 128, **256 (the default, as in Serum)** or 512. It is saved with each sound. Importing audio raises it when needed to hold every imported frame.

**Variables.** FD2 uses clearly named variables instead of Serum's w/x/y/z:

- **Shape variables**, which describe the wavetable:
  - `phase`: position within one cycle (0 to 1)
  - `frame`: position across the wavetable (0 to 1)
  - `harmonic`: spectral mode only
  - `drawn`: harmonics drawn by hand (each `drawn` node has its own drawing)
  - `curve`: a curve drawn across the wavetable, 0 to 1 (each `curve` node has its own curve)
  - `dry`: inside a layer's wave input, the sound under the layer
  - `rand`
  - Constants: `pi`, `tau`, `e`
- **Live variables**, which describe what is being played:
  - `note`: MIDI note number
  - `velocity`: 0 to 1
  - `env`: the mod envelope, 0 to 1
  - `lfo`: -1 to 1
  - `wheel`: the mod wheel, 0 to 1

  One wavetable is shared by all notes, so the live variables follow a single **lead voice**:
  - In **Mono** mode that is exactly the note you hear.
  - In **Poly** mode it is the most recent note, and every held note shares it.

  The UI says so with a show-once tip, a "Switch to Mono" button, Inspector notes and a live readout in the preview. For per-note movement in Poly mode, users build the change along `frame` and route a modulation source to the frame position.
- **User parameters**: named values controlled by knobs.

**Synth scope: minimal.** FD2 v1 includes only what's needed to play and shape the wavetable:

- 16-voice polyphony, or **Mono mode** (one voice, legato, last-note priority) with **glide**
- Unison and detune (up to 8 voices, with stereo spread)
- An amp envelope (ADSR), plus a mod envelope and an LFO
- 16 host-automatable parameter slots for user parameters

Filters, an effects chain, extra oscillators, an arpeggiator and a full modulation matrix are left to other plugins or later versions.

## Central features

### Formula editor

- **Function tree.** The formula's AST, edited by dragging blocks from a palette onto it.
  - **Functions wrap** what they're dropped on; **values replace** it; **Alt** flips this.
  - Dropping a node onto another node opens a menu:
    - **Swap them**
    - **Copy here**
    - **Put inside** (the dragged node becomes the parent)
    - **Morph across the frames**
    - **Blend with a knob**
    - **Add**
    - **Multiply**
  - Dropping onto an empty slot moves the node; **Ctrl** copies directly.
  - Inputs are labelled by name. Empty inputs show, and play, their default, so an unfinished formula still makes sound.
  - Simple inputs show inline on their parent's row.
- **Sketches.** Extra top-level formulas below the main one, which you don't hear. Use them to build or mutate something new next to your sound.
  - Start one by dropping a block or node into the "start a sketch" area, or with **Copy to a new sketch**.
  - Combine a sketch with the formula by dragging it onto the formula, or from its right-click menu (morph, blend, use as the formula, delete).
  - Selecting a sketch shows it, and the formula bar edits it. **Hear selection** plays it.
  - Sketches are saved with the sound.
- **Click to apply and quick insert.** Clicking a palette block applies it to the selection. Typing in the tree inserts by name or formula (`fold`, `0.5`, `_ * 2`).
- **Formula text.** Always in two-way sync with the tree. It is syntax-coloured, highlights the selected node, and clicking the text selects that node.
- **Selection and listening.** Selecting a node always shows its output, with the whole formula drawn faintly behind it. Whether selecting also changes **what you hear** is a toggle, **Hear selection**: off by default, on to hear just the selected node.
- **Bypass, unwrap, open the box.** Bypass switches a node off temporarily, passing its input through. Unwrap removes a node but keeps its input. Open the box replaces a sound block with the math inside it.
- **Per-node mini waveforms** (an optional toggle).
- **Undo/redo** for every change, in the **Menu** (and Ctrl+Z / Ctrl+Y).
- **Menu** (top bar): undo and redo, New (the init patch), New from template, Open / Save / Save as patch, Init patch (save the current sound as the init patch, or reset it to empty), and Show (formula bar, synth controls, keyboard).
- **Patches.** A patch (`.fd2patch`, XML) holds the sound: the formula, sketches, drawings, curves, parameter slots, and every host parameter (synth settings and knob values). It doesn't hold the user's saved blocks or the panel layout. Loading one is one undo step for the formula; the synth settings change too.
- **Init patch.** *New* starts from the init patch: an empty formula with every setting at its default, unless the user saved their own (kept in the user's application data folder). *Reset* goes back to the empty one. A new plugin instance, and the Standalone app on every launch, starts from the init patch; a DAW project reload still restores its own sound.
- **Built to be swapped.** The formula model and its edits are independent of the tree UI.

### Building blocks

- **Two tiers.** *Sound blocks* are named, musical functions with labelled inputs:
  - oscillators: sine, saw, square, triangle, steps
  - shapers: fold, softclip, clip, bend, crush, rectify
  - combiners: mix, ring, morph
  - motion: sweep, peak, fade, wobble
  - phase tools: fm, sync, quantize, warp
  - spectral: falloff, lowpass, highpass, formant, hollow
  - layers: layer_add, layer_sub, layer_mix, layer_ring, layer_fm (see "Layers across the wavetable")
  - effects: lpf, hpf, bpf, notch, phaser, flanger (see "Effects and the frame position")

  *Math blocks* are the raw operators, functions, logic, variables and numbers.
- **Plain-language descriptions** for built-in blocks, in sound terms, shown in tooltips and the Inspector panel.
- **Inspector panel.** It explains the selected node: what it does, its inputs and their defaults, and the math inside a block.
- **User blocks.** Any part of a formula can be saved as a block. Its empty slots (`_`) become its inputs.
- **Starting templates.** 13 small formulas to start from, each with a note on what to try first (including **Harmonic layers**).

### Views

- **Harmonics view**: a strip **above** the waveform view, as in Serum, showing the harmonic levels at the current frame. It follows the frame slider and the playing note's frame position, uses one level scale for the whole wavetable, and lets you draw harmonics.
- **Layers view**: a tab beside the formula tree with one lane per layer across the wavetable (see "Layers across the wavetable").
- **Waveform view**: the selected node at the current frame, which follows the playing note. One cycle is shown **centred**, with half of the previous and next cycles faintly either side (as in FD1), so you can see how the wave joins up when it repeats.
- **3D wavetable view**: stacked frames, Serum-style. The depth axis is `frame` or any parameter swept across its range. Drag to rotate, scroll to zoom, double-click to reset.
- **Resizable layout**: splitters set the height of the preview row and how it is shared between the harmonics and the waveform. The sizes are the user's, not the project's: they are saved when the editor closes (or the Standalone quits) and every new instance opens with them. Double-click a splitter to reset it. The window opens at the size it last had; the first time, 80% of the screen's height.
- **Folding panels** to save vertical space, saved with the layout (above): the formula bar folds to one compact line (its arrow) or hides (right-click, or Menu > Show); the synth controls and the keyboard each fold to a slim bar (the strip on their left edge), and share one bar when both are folded.

### Spectral mode

In spectral mode the formula sets **how loud each harmonic is** (`harmonic` counts 1, 2, 3, …), and FD2 builds the wave from that. For example, `1/harmonic` gives a saw and `hollow() * falloff(1)` gives a square. Waveform and spectral are two whole-formula modes with a toggle.

### Drawn harmonics

Drawn harmonics are part of the formula, through `drawn` nodes, so the formula stays the single source of truth.

- **Each `drawn` node has its own drawing.** Changing one never changes another. Copies (Ctrl-drag, duplicate, mutations) start with the same drawing and are independent from then on.
- **Selecting a `drawn` node switches the harmonics view to drawing.** The bars turn orange and show that node's own drawing, and dragging edits it. Right-click clears it.
- **Otherwise the view shows the selected node's harmonics in green**: what the formula makes at the current frame. Orange drawn bars are not shown in this view.
- **Dragging when no `drawn` node is selected** adds a new one (`+ drawn`) to the tree that holds the selection and selects it, so the first drawing is heard straight away.
- A drawing is **the same at every frame**. To make a drawing change across frames, combine `drawn` with `frame` in the formula, e.g. `morph(drawn, _)`, or morph between two drawn nodes: `morph(drawn, drawn)`.
- Drawings survive retyping the formula (they are matched to `drawn` nodes in order) and are saved with the project. Projects saved before this change had one shared drawing, which every `drawn` node gets when the project loads.

### Layers across the wavetable

A **layer** applies something to the sound with a strength that changes across the wavetable, drawn as a curve. The typical use: "the 1st harmonic here, the 2nd and 5th there, the 7th at the end", or "add the 4th harmonic at the start and the end but not in the middle".

- **Layers are formula.** `layer_add(base, wave, strength)` adds `wave` to `base` as strongly as `strength` says at each frame. Strength is usually a `curve` node. Layers stack through their base: `layer_add(layer_add(saw(), sine(phase, 2), curve), sine(phase, 5), curve)`. So undo, Mutate, sketches, the 3D view, spectral mode and saving all work with them, and they combine with any other block.
- **Blend modes**, one block each, switchable in place without losing the wave or the curve:
  - **Add** (`layer_add`): `base + wave * strength`.
  - **Subtract** (`layer_sub`): `base - wave * strength`; subtracting a harmonic the sound has cancels it there.
  - **Blend** (`layer_mix`): crossfade from the base to the wave. With an effect on `dry`, e.g. `fold(dry, 0.7)`, it is a dry/wet control drawn across the wavetable.
  - **Multiply** (`layer_ring`): ring modulation, faded in by the strength (strength 0 leaves the sound untouched).
  - **FM** (`layer_fm`, with a depth input): the base is played at a phase pushed by the wave (`phase + strength * depth * wave`). Waveform mode only. `dry` in the modulator gives self-FM.
- **`dry`** is the layer's base inside its wave input (0 anywhere else). Opening a layer block writes `dry` out as a copy of the base, so it sounds the same.
- **Curves.** Points from first frame to last, 0 to 1, joined by one **interpolation** per curve: steps, linear, smooth (S-shaped), exponential (hugs the low side: slow rises, quick drops) or logarithmic (hugs the high side). No points means 1 everywhere. A curve node can drive any input, e.g. `fold(saw(), curve)`. Curves are kept per node like drawings: retyping keeps them in order, copies are independent, and they are saved with the project.
- **The Layers view** is a tab beside the formula tree:
  - A ruler from the first frame to the last, marking the frame position; click it to move the frame slider.
  - A **BASE** row (the sound under every layer, with "Give it a curve too" to make it a layer of its own) and one **lane** per layer in the order they apply: blend mode, what it plays ("harmonic 4", "drawn harmonics", "fold of your sound"), mute, earlier/later, remove, the strength at the current frame, and the curve.
  - **Paint** a lane to draw its curve; painting overwrites only where you paint. Shift-drag draws a straight line, a dot can be dragged, double-click adds or removes a dot. Ctrl-drag (Cmd on a Mac) erases every dot it sweeps across (a band across the lane, so the curve needn't be traced; the last dot stays); Delete removes the dot under the mouse. Right-click for ready-made shapes (full, off, fade in/out, start and end, middle only, around here, except here, from here on, up to here), interpolation, smooth (low, medium, high: blurs the curve and refits it with fewer dots), remove point (on a dot), invert, play backwards, copy/paste, and "use this curve for every layer".
  - **Snap** to a grid of columns across the wavetable (4, 8, 16, 32) and steps of strength (2, 4, 5, 8, 10): dragged dots, straight lines and new dots land on the grid, and painting sets one dot per column edge (the rest of the curve is kept). Alt-drag does the opposite of the setting. Saved with the layout.
  - **Smooth** strokes: off, low, medium or high (a blur about 2, 5 or 12 frames wide on a 256-frame table) applied to freehand painting as you paint. Snapped painting and straight lines aren't smoothed. Saved with the layout.
  - **Taller lanes** for precise drawing: an expand button on each lane, or drag its bottom edge (up to 480 px; double-click the edge to reset). A tall lane shows a strength scale.
  - **Delete** removes the selected layer. Clicking a lane selects its layer (unless the selection is already inside it).
  - **+ Layer**: a harmonic (a grid of the numbers 1 to 32), **any harmonics** typed as numbers (`9`, `2 5 7`, `1-6`; one lane each), drawn harmonics (selected so you can draw them in the harmonic bars straight away), a wave, an effect on your sound (Blend with `dry`), FM by a harmonic or by itself, Multiply by a harmonic, a sketch, or a copy of the selected part. New layers start **everywhere**, **around the frame slider**, or **nowhere** (a setting in the same menu).
  - The view shows the stack that holds the selection (else the first one in the tree that holds the selection). A selected `curve` that isn't a layer's strength gets a lane too. A strength that isn't a curve (a number, `sweep()`) is shown dashed and can be turned into a curve with a click.
- The tree draws each `curve` as a small picture and offers **Add a layer on this...**; double-clicking a curve opens its lane. The **Harmonic layers** template demonstrates the feature.

### Effects and the frame position

The frame position can drive effects in two ways.

- **Effect blocks in the formula** run on each frame of the wavetable, through its harmonics:
  - `lpf`, `hpf` (24 dB), `bpf` and `notch`, each `(input, cutoff, resonance)`.
  - `phaser(input, center, feedback, wet)`: notches around the center.
  - `flanger(input, time, feedback, wet)`: a comb of notches.

  Cutoff and center run from 0 to 1, spread evenly over harmonics 1 to 1024 (each 0.1 is an octave; 0.5 is the 32nd). Plug in `frame` for a sweep across the wavetable that every note plays separately (e.g. `lpf(saw(), frame)`). They count harmonics, so they follow the pitch like a keytracked filter. In spectral mode they scale the harmonic levels. Chorus, delay and reverb have no block, because they depend on time passing between cycles.
- **Frame routes** let the frame position move the effects chain and the filter. There are 4 routes, each with a target knob and an amount from -1 to 1. The target moves by amount × frame from where its knob is. To add one, drag the **FRAME** chip onto a knob or right-click the knob. Routed knobs show a ring and a live dot. The FX tab lists the routes with their amounts.
  - The effects are shared by all notes, so they follow the **lead note's** frame and hold it after the notes stop.
  - The filter is per voice, so it follows **each note's** frame.

### Importing audio as a wavetable

- **Drag an audio file** (WAV, AIFF, FLAC, Ogg, MP3) onto the window, or use **Menu > Import audio**. While dragging, a panel offers one row per import mode, as in Serum; dropping on a row's main area makes the import the formula, on its **Sketch** strip a new sketch. One undo step.
- **Modes:** pitch average (steady pitch), pitch follow (moving pitch, complex sounds), zero snap (moving pitch, simple waves), frequency estimate (harmonics at the pitch, resynthesized), fixed (2048 samples, or a typed length or note name), FFT 256/512/1024/2048 (spectral, for anything) and single cycle. Several files at once become one frame each.
- **The result is a `sample()` block**: `phase` and `position` (default `frame`) inputs, so it can be warped, synced, frozen, swept and processed like any oscillator, and in spectral mode it gives its harmonic levels.
- **Re-import** (Inspector) re-runs the import on the same audio in another mode while the audio is in memory.
- **Saved with the sound**: the table is embedded in projects and patches; the original audio is not.

### Safe output

On by default. It normalizes the level across the whole table, removes DC offset, and soft-limits the output. The UI shows the gain and DC offset it applied. With it off you hear the raw level, still hard-clipped at full scale for safety.

### Mutate

Mutate generates 8 variations of the formula, or of the selected part, to audition while playing; Keep commits one. Variations that do nothing are rejected: no-ops, silence, flat or DC-only output, and near-duplicates.

Each batch must be **varied**: at most two variations of the same kind of change, and they must differ clearly from each other.

Mutate can also **start from nothing**, by filling an empty formula or slot with a starter:

- **Waveform starters:** an oscillator, a narrow pulse, a few added harmonics, FM, hard sync, ring modulation, a blend, a shaped wave, a stepped wave, a phase-warped wave, a decaying burst, or random steps.
- **Spectral starters:** a slope, hollow, a filtered slope, a vowel, an airy (highpass) spectrum, a comb, a random spectrum, a single resonance, a partly hollow slope, or a flat spectrum with a cutoff.

The same starters are used to add layers, ring-modulate, or replace part of an existing formula.

**Vary** chooses what can change:

- **Wave shape:** static changes to the wave.
- **Across the wavetable:** every variation changes as the frame position moves, and frame 0 stays close to the original. These mutations morph into a variation, sweep or wobble numbers, add shapers whose amount sweeps, sweep phase effects (FM, sync, warp, quantize), sweep spectral shapes, and change existing sweep ranges.
- **Anything:** both kinds.

**Start from** chooses between changing your sound and **something new**: the selected part (or the whole formula) is replaced by a freshly built sound, a starter plus one or two enhancers (a shaper, a phase trick, an extra harmonic, self-FM, a window, ring or a layer), plus motion when Vary allows it. An empty formula or slot always starts this way. New sounds must be harmonically rich (at least 4 clearly audible harmonics, relaxed only if a batch can't be filled), so starting from scratch no longer offers a plain sine.

**Where in the wavetable** is one distribution shared by every tile. Changing it, from the row of buttons or from any tile's right-click menu, reshapes every tile, and new batches keep it:

- **Mixed:** each variation picks its own (random direction, peak or dip).
- **Start → End / End → Start:** your sound at one end of the wavetable, the variation at the other.
- Anchored at **where you are** (the frame slider): **Around here** (only the frames near it change), **Except here**, **From here on** (your sound until here, then into the variation) and **Up to here**.

Variations that move have their motion reshaped; static ones are faded in from your sound with the chosen distribution. The right-click menu also sets how wide *around here* is and the pace of a start-to-end change. A new motion block, `fade(from, to, start, end)`, makes the "from here on" and "up to here" shapes.

Each tile shows the variation at the current frame over a faint copy of what it was made from, a label for the kind of change (NEW, SHAPER, PHASE, LAYER, MOTION, TWEAK…), how it moves, and a **change strip**: how different it is at each point of the wavetable, with the current frame marked. Hovering the strip previews that frame; clicking it moves the frame slider there.

**Mutate this one** breeds a new batch from the chosen variation. A trail of generations at the top goes back. Shortcuts: 1–8 audition, B breed, Backspace back, Enter keep.

The overlay has its own frame slider for hearing the motion; the anchor of an anchored distribution is marked on it.

There are four ways to use the chosen variation (plus breeding from it, above):

- **Keep:** replace your wave with it.
- **Keep as sketch:** save it next to your wave.
- **Morph to it:** `morph(your wave, variation)`, fading from your wave to the variation across the frames.
- **Blend with knob:** `mix(your wave, variation, blend)`.

Mutate works on whichever formula or sketch holds the selection.

### Parameters

- Named values with knobs, used anywhere in the formula. Right-click a number and choose **Make parameter** to turn it into a knob.
- They appear in both the plugin and the Standalone, and are bound to host-automatable slots "Param 1"–"Param 16".
- Knobs are only for parameters. Constants are edited by typing.

### Modulation

- **Per-note sources** move the **frame position**: mod envelope, LFO, velocity and note. Users drag a source chip onto the frame slider.
- **Global sources** can move **parameters**: the mod wheel (drag WHEEL onto a knob) and host automation.
- **Live variables** bring note, velocity, env, lfo and wheel directly into the formula, following the lead voice (see "Variables").

### Onboarding: show-once tips

A short tip explains each concept the first time it matters:

- welcome
- live variables (with a "Switch to Mono" button)
- frames
- spectral mode
- Hear selection
- parameters
- drawn harmonics
- layers
- open the box
- safe output off
- Mutate

Each tip shows once per user, across sessions and instances. A "?" menu shows them again, lists keyboard shortcuts, and turns tips on or off. A status line also explains every action as it happens.

## Key user experiences

1. **First sound in a minute.** Pick a template or start from Saw. Press Drone (it holds the last note played) or play, drop *fold* onto the oscillator and hear it get grittier.
2. **Learning by opening the box.** Open *fold*, select the inner nodes one at a time, and read the Inspector.
3. **Stuck? Mutate.** Audition variations while playing, then keep one or undo.
4. **Morph to a new idea.** You like your wave. Mutate it, pick a variation, and choose **Morph to it**: frame 0 is your wave and the last frame is the variation. Alternatively, build the second wave in a **sketch**, then drag the sketch onto the formula and choose *Morph* or *Blend with a knob*.
5. **Making it move.** Use `frame` (e.g. via *sweep*). Check the 3D view, then drag ENV onto the frame slider so each note evolves.
6. **Playing it expressively.** Switch to Mono and use `velocity` or `env` in the formula, e.g. `fold(saw(), velocity)`, so harder notes fold more.
7. **Thinking in harmonics.** In spectral mode, shape `falloff()` and draw extra harmonics.
8. **Performing and automating.** Make a parameter, turn its knob, and automate it in the DAW.
9. **Harmonics where you want them.** Open the Layers tab, choose **+ Layer > Any harmonics** and type `2 5 7`. Paint each lane where that harmonic should be heard, or right-click it for a ready-made shape such as *Start and end, not the middle*. Change a lane's mode to FM or Blend, or add *Effect on your sound > Fold* and paint its dry/wet curve.

## Platform and constraints

- **Formats:** a VST3 plugin and a Standalone app, with the same UI.
- **OS:** Windows only for v1.
- **Audio:** an instrument, driven by MIDI. Real-time safe: rendering happens on a background thread, and tables are handed to the audio thread without locks and crossfaded.
- **Tech stack:** JUCE 9 (C++20). The formula core is independent of JUCE. See the implementation log.

## Resolved decisions

| Question | Decision |
| --- | --- |
| What FD2 is | A playable wavetable synth (formula → wavetable → MIDI) |
| Wavetable resolution | 2048 samples per frame. Frame count is user-set (16–512, default 256). 11 band-limited mip levels. |
| Importing audio | An imported file becomes a `sample(phase, position)` node holding its own table (up to 512 frames), edited like any other part of the formula. Modes follow Serum: pitch average, pitch follow, zero snap, frequency estimate, fixed size, FFT 256–2048, single cycle. Stereo is mixed to mono; more cycles than fit are thinned evenly; the table (not the audio) is saved with the sound. |
| How the waveform and spectral modes combine | Two whole-formula modes with a toggle |
| How parameters map to the host | A fixed pool of 16 slots ("Param 1–16"). Names are shown in FD2's UI. |
| Note, velocity, envelope and LFO in the formula | Yes, as live variables following the lead voice: exact in Mono, the newest note in Poly. Explained in the UI. |
| Modulating parameters per note | Not possible: parameters reshape the shared table. Per-note sources move the frame position; global sources move parameters. |
| Does selecting a node change what you hear? | Optional: the **Hear selection** toggle, off by default |
| Drawn harmonics vs. the formula as the source of truth | Drawings live in the `drawn` variable inside the formula |
| Drawn harmonics vs. a harmonics view that follows the frame | Each drawing is the same at every frame, labelled as such; morph between two drawn nodes for a drawing that changes. Frame-by-frame drawing is an open question. |
| What the Drone holds | The last note played (C3 until one is played). While it is on, playing a key moves the drone there. |
| Unison | In v1: up to 8 voices, detune and spread |
| More than one top-level formula | **Sketches**: extra formulas you don't hear, combined with the formula by dropping one onto it |
| Making an existing node the parent of another | The node-drop menu's **Put inside**, which uses the dragged node's first empty input |
| Applying something only in parts of the wavetable, with a drawn strength | **Layers**: blend-mode blocks with a `curve` strength, edited in a Layers view beside the tree. Not a separate mode: layers are formula, so they work with everything else |
| Blend modes | Add, Subtract, Blend (crossfade, dry/wet via `dry`), Multiply (ring) and FM (phase modulation of the base) |
| Curve interpolation | One choice per curve: steps, linear, smooth, exponential, logarithmic. Separate from smoothing, which irons wobbles out of the drawn shape |
| Connecting the frame position to effects | Both: effect blocks in the formula (per note, counted in harmonics) and 4 frame routes to the effects chain (lead note) and the filter (per note) |
| Which effects can be formula blocks | Filters, phaser and flanger, frozen per frame. Distortion already exists as shapers. Chorus, delay and reverb stay in the chain because they need time between cycles |

## Tabled and future ideas

- Layer-stack editor (top-to-bottom chain) as an alternative to the tree
- A/B snapshots
- Knobs on any constant (drag-to-scrub numbers in the tree)
- Export for Serum
- Effect mode (formulas that process incoming audio)
- Filters, an effects chain, extra oscillators, an arpeggiator
- Per-note live variables in Poly mode (would need a wavetable per voice)
- macOS, AU and CLAP builds

**Removed from FD1:** param nodes (replaced by parameters), drag-to-select boxes, Serum's w/x/y/z conventions, and drop previews (they conflict with live MIDI playing).

## Open questions

- [ ] Mutate: tune which kinds of mutation are offered, and how often, after user testing.
- [ ] A patch browser, and a file format for user blocks. Patches can be saved and opened as files now (Menu), but there is no browser yet.
- [x] Should a new plugin instance start from the user's init patch instead of `saw()`? Yes (Revision 12).
- [ ] Should the computer keyboard play notes in the Standalone? Typing currently goes to quick insert.
- [ ] Poly-mode live variables: is "newest note, shared" right, or should only the first voice get them?
- [ ] Frame-by-frame drawing: should drawn harmonics get keyframes (e.g. a drawing at the start and at the end of the wavetable, blended across the frames between)? Layers now cover much of this: a `drawn` node as a layer, with a curve.
- [ ] Curves: per-segment bend (like Serum's LFO editor) instead of one smoothing per curve? Bipolar curves (-1 to 1)?
- [ ] Should Mutate also reshape curves (e.g. move a layer's region), not just swap blend modes?

## Commercial considerations

These don't affect v1 development but must be checked before any commercial release.

- **Framework and SDK licensing.** JUCE 9 is AGPLv3 or commercially licensed; a closed-source release needs a JUCE licence. Also check the VST3 SDK's terms and Steinberg's VST logo guidelines.
- **Distance from Serum.** No Serum names, assets or look are used. Use "Serum" only to describe compatibility.
- **Third-party assets.** Use permissively licensed assets only, and keep a list of them.
- **Distribution.** Windows code signing has a cost. Replace the placeholder plugin and manufacturer codes before the first public build; changing them later breaks saved projects.
