# FunctionDesigner2

A wavetable synth (VST3 and Standalone, Windows) where you design the waveform by building a math formula. You can do it visually (drag blocks into a tree), by typing, or by mutating what you have. The formula renders a band-limited wavetable, MIDI plays it, and envelopes, LFO, velocity, note and the mod wheel move through it.

- **User guide: [docs/user-guide/USER_GUIDE.md](docs/user-guide/USER_GUIDE.md)** (every feature, with screenshots)
- Product requirements: [PRD.md](PRD.md)
- What was built and why: [docs/IMPLEMENTATION_LOG.md](docs/IMPLEMENTATION_LOG.md)
- Browser port: `web/`, kept in its own repository, [FunctionDesigner2_Web](https://github.com/SSinischo/FunctionDesigner2_Web). This repository ignores `web/`.

## Build

Requirements: Visual Studio 2022 (or its Build Tools) with the C++ workload, which includes CMake and Ninja. JUCE 9.0.6 is already in `external/JUCE`.

```bat
build.bat                    :: Release: core tests, VST3, Standalone, smoke test
build.bat Release all test   :: ...and run the core unit tests
build.bat Release core       :: only the core library + its unit tests (fast)
build.bat Debug
```

After a successful build, `build.bat` also **installs the VST3** into `C:\Program Files\Common Files\VST3`:

- From an administrator prompt it copies directly; from a normal prompt Windows asks for permission (UAC).
- Close your DAW first, or the plugin file can't be replaced. If installing fails, the build still succeeds and tells you why.
- Add `nocopy` to skip installing (`build.bat Release all nocopy`), or set `FD2_VST3_DIR` to install somewhere else.

Outputs:

- VST3: `build\Release\FunctionDesigner2_artefacts\Release\VST3\FunctionDesigner2.vst3` (installed automatically, see above)
- Standalone: `build\Release\FunctionDesigner2_artefacts\Release\Standalone\FunctionDesigner2.exe`

Tests:

- `build\Release\fd2_tests.exe`: core unit tests (parser, evaluation, edits, renderer, mutator, undo).
- `build\Release\fd2_plugin_smoke_artefacts\Release\fd2_plugin_smoke.exe`: plays audio through the real plugin code, exercises edits and state, loads the built VST3 the way a DAW would, and saves UI snapshots (`ui_*.png`) next to the exe.

## Using it

1. Play a note, or press **Drone** (Space) to hold the last note you played. While Drone is on, playing another key moves it there.
2. Drag a block from the palette onto the tree, or select a node and click a block:
   - Functions **wrap** what they land on (drop `fold` on `saw()` to get `fold(saw())`).
   - Values **replace** it.
   - Hold **Alt** to replace instead of wrap.
3. Drag one node onto another to get a menu: swap, copy, **put inside** (make it the parent), **morph**, **blend**, add, multiply. **Ctrl**-drag copies directly.
4. **Delete** leaves an empty slot, which keeps playing its default.
5. Start typing in the tree to insert by name (`fold`, `0.5`, `_ * 2`).
6. Use the **Inspector** to see what a node does, and **Open the box** to see a block's math.
7. Right-click a number and choose **Make parameter** to get a knob. Parameters can be automated from the DAW (Param 1–16).
8. Drag **ENV / LFO / VEL / NOTE / WHEEL** onto the frame slider to make notes move through the wavetable.
9. **Mutate** (Ctrl+M) suggests 8 variations. Click one (or press 1–8) to audition it, then Keep (Enter) or Cancel.
   - **Start from:** *Your sound*, or *Something new* (fresh sounds built from a starter plus shapers, phase tricks or layers).
   - **Vary:** *Wave shape*, *Across the wavetable* (variations that move with the frame slider), or *Anything*.
   - **Where in the wavetable** applies to every tile: *Mixed*, *Start → End*, *End → Start*, or anchored at the frame slider: *Around here*, *Except here*, *From here on*, *Up to here*. Right-clicking a tile changes it for every tile too.
   - Each tile shows the variation at the current frame over your sound (faint), and a strip showing where in the wavetable it changes. Click the strip to jump there.
   - **Mutate this one** (B) breeds from the chosen tile; the trail at the top (or Backspace) goes back.
10. The **3D** view rotates when you drag it (scroll to zoom, double-click to reset). The harmonics strip above the wave follows the frame slider, and the **Phase** strip under it shows each harmonic's phase (click its title to fold it away). Drag the thin bars between panels to resize the harmonics, the phase strip, the wave and the tree.
11. **Spectral** mode: the formula sets each harmonic's level (`harmonic` = 1, 2, 3, …). You can also draw harmonics: select a `drawn` node (or just drag in the harmonics view to add one) and draw. Each `drawn` node keeps its own drawing, shown in orange, and its own phases, drawn in the Phase strip. The formula's own harmonics are green. Right-click either strip for Serum's harmonic editor commands: clear, generate saw, randomize (all, low bins, with half), random gaps, progressive fade, shift octave and repeat bin group, plus even/odd-only and snap-to-quarters drawing.
12. **Live variables** `note`, `velocity`, `env`, `lfo` and `wheel` follow what you play. They follow the lead voice: exactly in **Mono** mode, the newest note in Poly mode.
13. **Sketches:** drop a block or node in the dashed area below the tree to start a second formula you don't hear. Drag it onto your formula to morph or blend them. **Mutate → Morph to it** does this in one step for a variation.
14. **Hear selection** (top bar) makes clicking a node change what you hear. The **?** menu brings back tips and lists shortcuts.
15. **Menu** (top left): undo and redo, **New** (the init patch), **New from template**, **Open / Save patch** (`.fd2patch` files, in `Documents\FunctionDesigner2\Patches` by default), **Import audio** (see 19), and **Init patch**: save the current sound as the init patch, or reset it to the empty one. **Show** turns the formula bar, synth controls and keyboard on or off.
16. **Save vertical space:** the arrow by FORMULA folds the formula bar to one line (right-click it to hide it). The thin strips on the left of the synth controls and the keyboard fold them away to a slim bar; click the bar to bring them back.
17. **Layers** (the tab above the tree): put a harmonic, wave or effect on your sound only where you want it across the wavetable.
    - **+ Layer** adds a blank layer (muted until it has a source). Click its **Choose source** button for drawn harmonics (draw them, or right-click the harmonics strip > **Enter Harmonics...** and type `9`, `2 5 7` or `1-6`), a wave, an effect on your sound (dry/wet), a sketch or the selected part. FM and Multiply are blend modes, on the layer's mode chip. Or drop any palette block or tree node on the lane: layers work on any formula. Right-click **+ Layer** for where new layers' curves start.
    - Each layer is a lane. **Paint** it: high = strong, low = off. **Shift**-drag draws a straight line, a dot can be dragged, double-click adds or removes a dot.
    - Removing dots: **Ctrl**-drag (Cmd on a Mac) erases every dot it sweeps across, whatever its height; Ctrl-click takes one. **Delete** removes the dot under the mouse, and right-clicking a dot offers **Remove point**.
    - **Snap** (next to + Layer) puts dots on a grid (4 to 32 columns, 2 to 10 steps of strength); painting then sets one dot per column. **Alt**-drag does the opposite of the setting.
    - **Smooth** (next to Snap) irons the wobble out of freehand strokes as you paint (off, low, medium, high). Right-click a lane > **Smooth** smooths a curve that is already drawn (once per click).
    - Make a lane **taller** for precise drawing with its expand button, or drag its bottom edge (double-click the edge to reset).
    - Click a lane to select its layer; **Delete** removes it (the sound under it stays). **Ctrl+C** / **Ctrl+X** / **Ctrl+V** copy, cut and paste it (mode, source and curve, drawn harmonics included); a pasted layer goes right after the selected one. The clipboard is shared with the tree: a copied layer pastes over a tree node, and a copied tree node pastes as a new layer.
    - Right-click a lane for ready-made shapes (start and end, middle only, around here, fade in...), **interpolation** (steps, linear, smooth, exponential, logarithmic), smooth, invert, play backwards, copy and paste.
    - Click a lane's source to change what it plays, or drop a block or tree node on its header. Click its mode to change how it is applied: **Add**, **Subtract**, **Blend** (crossfade, dry/wet), **Multiply** (ring) or **FM**. **M** mutes it, the arrows change the order, **x** removes it.
    - Click the ruler above the lanes to move the frame slider. Try the **Harmonic layers** template.
    - Layers are formula blocks (`layer_add(saw(), sine(phase, 4), curve)`), so the tree, undo, Mutate and saving all work with them. A `curve` can also drive any input, e.g. `fold(saw(), curve)`.
18. **Effects that follow the frame** come in two kinds:
    - **In the tree** (the **Effects** blocks): `lpf`, `hpf`, `bpf`, `notch`, `phaser` and `flanger` process each frame of the wavetable. Plug `frame` into the cutoff, center or time, e.g. `lpf(saw(), frame)` or `phaser(saw(), frame)`, and they sweep as each note moves through the wavetable, separately for every note. Cutoffs count harmonics (0.5 = the 32nd), so they follow the pitch.
    - **On the effects chain**: drag **FRAME** (in the **Frame →** group on the FX tab, or in the Filter group) onto an FX or filter knob, or right-click the knob. The knob then moves by the route's amount as the frame goes from 0 to 1. A blue ring shows how far, and a dot shows where it is now. The effects are shared by all notes, so they follow the newest note's frame. The filter follows each note's own. There are 4 routes; drag a route's bar to set its amount, and click x to remove it.

19. **Import audio as a wavetable:** drag an audio file (WAV, AIFF, FLAC, Ogg, MP3) onto the window, or use **Menu > Import audio**.
    - While you drag, a panel shows the import modes, as in Serum: **Pitch average** (steady pitch; try it first), **Pitch follow**, **Zero snap**, **Frequency estimate**, **Fixed** (**2048** or **Custom...**: samples or a note name), **FFT** (**256** to **2048**, spectral, for anything) and **Single cycle**. Drop on a mode's main area to make it the formula, or on its **Sketch** strip for a new sketch. Several files become one frame each.
    - The import is a `sample(phase, position)` block: fold it, filter it, layer on it, mutate it, plug phase tools into its `phase`, or set its `position` (default `frame`) to freeze or travel through the recording.
    - Up to 512 frames; the frame count rises to fit. The Inspector's **Re-import** tries another mode on the same audio. The table is saved with the project and patches (the original file isn't needed).
20. **Frame count:** 16 to **512** frames (default 256), from the menu at the top right of the wave view.

## Repository layout

```
src/core     formula model, parser/printer, compiler + vectorised VM (incl. per-cycle effects), renderer, edits, curves, layers, audio import, mutator, document/undo (no JUCE)
src/engine   polyphonic wavetable synth (unison, envelopes, LFO, frame modulation, filter, effects chain, frame routes, table hand-off)
src/plugin   JUCE processor, host parameters, background render service, state
src/ui       editor: top bar, formula bar, preview/3D, harmonics, palette, tree and layers, inspector, parameters, synth strip, mutate, audio import overlay
tests        core unit tests and the plugin smoke test
external     JUCE 9.0.6
web          browser port (separate git repo, ignored here)
```
