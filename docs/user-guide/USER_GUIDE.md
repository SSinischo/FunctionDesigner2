# FunctionDesigner2 User Guide

_For FunctionDesigner2 v0.1 (VST3 and Standalone, Windows). Last checked against the source code on 2026-12-04._

FunctionDesigner2 (FD2) is a wavetable synthesizer where **you design the waveform by building a formula**. You can build that formula visually by dragging blocks into a tree, by typing it, by drawing harmonics and curves, or by asking FD2 to **Mutate** it into eight variations. The formula is turned into a wavetable, MIDI notes play it, and envelopes, an LFO, velocity, note position and the mod wheel move through it.

You don't need a maths background. Every block explains itself in plain sound terms, unfinished formulas still make sound, and every change can be undone.

![FunctionDesigner2](images/02_overview.png)

> **How to use this guide.** Part 1 gets you making sound. Part 2 walks through every panel on screen. Part 3 goes deep on each sound-design feature. Part 4 is a set of recipes. Part 5 is reference material: every block, every knob, every shortcut. Part 6 answers frequently asked questions. All screenshots come from the real plugin.
>
> **Colours** named in this guide, and shown in its pictures, are those of the default theme, **Nocturne**: amber for the sound, rose for knobs and sliders, blue for modulation and sketches, yellow for drawings and warnings. Other [themes](#themes-colours-and-ui-size) use their own.

---

## Contents

**Part 1: Getting started**
1. [What FunctionDesigner2 does](#1-what-functiondesigner2-does)
2. [Installing and opening FD2](#2-installing-and-opening-fd2)
3. [A tour of the window](#3-a-tour-of-the-window)
4. [Your first sound in five minutes](#4-your-first-sound-in-five-minutes)
5. [Five ideas that explain everything](#5-five-ideas-that-explain-everything)

**Part 2: The interface, panel by panel**

6. [The top bar](#6-the-top-bar)
7. [The Menu: new sounds, templates and patches](#7-the-menu-new-sounds-templates-and-patches)
8. [The formula bar](#8-the-formula-bar)
9. [The Harmonics and Phase strips](#9-the-harmonics-and-phase-strips)
10. [The wave view, the 3D view and the frame slider](#10-the-wave-view-the-3d-view-and-the-frame-slider)
11. [The block palette](#11-the-block-palette)
12. [The formula tree](#12-the-formula-tree)
13. [The Inspector](#13-the-inspector)
14. [The Parameters panel](#14-the-parameters-panel)
15. [The status line and show-once tips](#15-the-status-line-and-show-once-tips)
16. [The synth controls: Synth, Voice and FX tabs](#16-the-synth-controls-synth-voice-and-fx-tabs)
17. [The on-screen keyboard and the Drone](#17-the-on-screen-keyboard-and-the-drone)
18. [Arranging the window: splitters and folding panels](#18-arranging-the-window-splitters-and-folding-panels)

**Part 3: Sound design in depth**

19. [Writing formulas by hand](#19-writing-formulas-by-hand)
20. [Waveform mode and spectral mode](#20-waveform-mode-and-spectral-mode)
21. [Drawing harmonics and phases](#21-drawing-harmonics-and-phases)
22. [Making the sound move across the wavetable](#22-making-the-sound-move-across-the-wavetable)
23. [Modulation: per-note movement](#23-modulation-per-note-movement)
24. [Live variables and Mono mode](#24-live-variables-and-mono-mode)
25. [Parameters, knobs, automation and the mod wheel](#25-parameters-knobs-automation-and-the-mod-wheel)
26. [Sketches: a second formula to build in](#26-sketches-a-second-formula-to-build-in)
27. [Layers across the wavetable](#27-layers-across-the-wavetable)
28. [Effects and the frame position](#28-effects-and-the-frame-position)
29. [Importing audio as a wavetable](#29-importing-audio-as-a-wavetable)
30. [Mutate](#30-mutate)
31. [Saving: patches, the init patch, projects and your own blocks](#31-saving-patches-the-init-patch-projects-and-your-own-blocks)

**Part 4: Recipes**

32. [Recipes and use cases](#32-recipes-and-use-cases)

**Part 5: Reference**

33. [Block reference](#33-block-reference)
34. [Keyboard and mouse reference](#34-keyboard-and-mouse-reference)
35. [Host (DAW) parameters](#35-host-daw-parameters)
36. [Limits, files and folders](#36-limits-files-and-folders)

**Part 6: Help**

37. [Frequently asked questions](#37-frequently-asked-questions)
38. [Troubleshooting](#38-troubleshooting)
39. [Glossary](#39-glossary)

---

# Part 1: Getting started

## 1. What FunctionDesigner2 does

FD2 turns a formula into sound in four steps:

1. **You build a formula.** For example `fold(saw(), 0.6)`: a saw wave pushed through a wavefolder. FD2 keeps the formula as a tree of blocks and also shows it as text.
2. **FD2 renders a wavetable.** A wavetable is a stack of single-cycle waveforms called **frames**: 256 of them by default, each 2048 samples long. Your formula is worked out once for every frame, so if the formula depends on the frame position (the variable `frame`), each frame is different. The table is band-limited, so high notes don't alias.
3. **MIDI notes play the wavetable.** FD2 is a 16-voice polyphonic synth, with unison, envelopes, an LFO, a filter, a sub oscillator and an effects chain.
4. **Modulation moves through the wavetable.** The frame slider picks which frame you hear. An envelope, the LFO, velocity, the note number or the mod wheel can push each note through the frames, so the sound evolves as you play.

Everything you change re-renders the wavetable in the background, usually in a few milliseconds, and you hear the result straight away.

## 2. Installing and opening FD2

FD2 comes in two forms with the same interface:

| Form | Where it is | Use it when |
| --- | --- | --- |
| **VST3 plugin** | `C:\Program Files\Common Files\VST3\FunctionDesigner2.vst3` | You work in a DAW such as Ableton Live, Reaper, FL Studio or Bitwig. Load it on an instrument track. |
| **Standalone app** | `FunctionDesigner2.exe` (built to `build\Release\FunctionDesigner2_artefacts\Release\Standalone\`) | You want to play and design without a DAW. |

**Building from source.** If you have the source code, run `build.bat` from a Visual Studio 2022 command prompt (or a normal prompt with Visual Studio 2022 installed). It builds everything and copies the VST3 into the system VST3 folder. Windows may ask for permission, because that folder needs administrator rights. Close your DAW first, or the old plugin file can't be replaced. `build.bat Release all nocopy` builds without installing. After the first install, rescan plugins in your DAW (in Ableton: *Preferences > Plug-Ins > Rescan*).

**The Standalone app's audio and MIDI settings.** The Standalone window has an **Options** button in its title bar. Use it to choose your audio output device and turn on your MIDI keyboard.

**The first time you open FD2:**

- The window opens at 80% of your screen's height (at most 1360 pixels wide). After that it remembers whatever size you last used. You can resize it by dragging its corner, down to 1100 × 760.
- It starts from the **init patch**: an empty formula with every setting at its default. You can save your own sound as the init patch later (see [section 31](#31-saving-patches-the-init-patch-projects-and-your-own-blocks)).
- A **welcome tip** appears in the middle of the window. Click **Got it** or press **Escape** to close it.

![FD2 on first launch: an empty formula, silent, with the welcome tip](images/01_first_launch.png)

*FD2 on first launch. The formula is empty, so the top bar says **silent** and the wave view says **Silent**. The welcome tip summarises the most important gestures.*

> **When does FD2 start empty?** A new plugin instance and the Standalone app on every launch start from your init patch. A DAW project that you saved with FD2 in it reopens with its own sound, exactly as you left it.

## 3. A tour of the window

![The FD2 window with its main areas numbered](images/02_overview_annotated.png)

| # | Area | What it's for | Section |
| --- | --- | --- | --- |
| 1 | **Top bar** | The Menu, Waveform/Spectral mode, Safe output and its readout, Hear selection, the Drone, Mutate and the **?** help menu. | [6](#6-the-top-bar) |
| 2 | **Formula bar** | The formula as colour-coded text. Click to select part of it, double-click to type. | [8](#8-the-formula-bar) |
| 3 | **Harmonics and Phase strips** | How loud each harmonic is (and its phase) at the current frame, 64 bars at a time. Draw your own harmonics here. | [9](#9-the-harmonics-and-phase-strips) |
| 4 | **Wave view** | One cycle of the selected part of the formula at the current frame, the frame count and the **frame slider**. Switches to a rotatable **3D** view of every frame. | [10](#10-the-wave-view-the-3d-view-and-the-frame-slider) |
| 5 | **Block palette** | Every building block, in groups. Click one to apply it, or drag it into the tree. | [11](#11-the-block-palette) |
| 6 | **Tree and Layers tabs** | The formula as a tree you edit by dragging and typing, or the Layers view for drawing where things happen across the wavetable. | [12](#12-the-formula-tree), [27](#27-layers-across-the-wavetable) |
| 7 | **Inspector** ("Selected") | Explains the selected part in plain language, lists its inputs and offers Open block, Bypass, Unwrap and more. | [13](#13-the-inspector) |
| 8 | **Parameters** | Knobs for your named parameters, automatable from your DAW. | [14](#14-the-parameters-panel) |
| 9 | **Status line** | Says what the last action did ("Wrapped saw() in fold."). | [15](#15-the-status-line-and-show-once-tips) |
| 10 | **Synth controls** | Three tabs: Synth (envelopes, LFO, frame modulation, output), Voice (unison, voice, sub, filter) and FX (frame routes and effects). | [16](#16-the-synth-controls-synth-voice-and-fx-tabs) |
| 11 | **Keyboard** | Click to play notes from C0 to C7. | [17](#17-the-on-screen-keyboard-and-the-drone) |

The top bar on its own:

![The top bar](images/03_top_bar.png)

## 4. Your first sound in five minutes

This walk-through uses only clicks and drags. Each step tells you what you should hear.

**Step 1: Get a sound going.**
Open **Menu > New from template > Starting points > Saw**. The tree now holds `saw()`. Click a key on the on-screen keyboard (or play your MIDI keyboard), then press **Space**. Space turns on the **Drone**, which holds the last note you played so both hands stay free. The Drone button shows which note it's holding, e.g. **Drone C3**. You hear a bright, buzzy saw.

**Step 2: Fold it.**
In the palette, click the **Shapers** tile, then drag **fold** onto the `saw` row in the tree. While you drag, an amber bubble says **Wrap in fold()**. Drop it. The formula becomes `fold(saw())` and the sound turns brighter and more metallic.

![Dragging a block over a row: the bubble says what will happen](images/29_tree_drop_wrap.png)

*The bubble always tells you what a drop will do before you let go. A function **wraps** what it lands on; a value **replaces** it.*

**Step 3: Change the amount.**
The `fold` row shows a dashed **amount** slot. Dashed slots are empty and play their default, here 0.5. Double-click the slot, type `0.8` and press **Enter**. More folding means more harmonics.

**Step 4: Make it move.**
Click the **Motion** tile and drag **sweep** onto the `amount` value, holding **Alt** as you drop. Alt makes a function **replace** what it lands on instead of wrapping it; the bubble changes to **Replace with sweep()**. Now the amount goes from 0 to 1 across the wavetable. (Without Alt, sweep wraps the 0.8 and uses it as its starting value, `sweep(0.8)`, which moves from 0.8 to 1. That works too.) Drag the **frame slider** under the wave view and hear the folding increase. Click **3D** to see every frame stacked up.

**Step 5: Let each note move by itself.**
In the synth controls (Synth tab), drag the blue **ENV** chip onto the frame slider. Each note now sweeps through the wavetable as its mod envelope rises. Play a few notes: they start soft and grow brighter.

**Step 6: Try variations.**
Press **Ctrl+M** (or click **Mutate**). Eight variations appear. Click one, or press **1** to **8**, to hear it while you keep playing. Press **Enter** to keep it, or **Escape** to go back to your sound.

**Step 7: Save it.**
Open **Menu > Save patch...** and give it a name. Patches go to `Documents\FunctionDesigner2\Patches` by default.

> If anything goes wrong, **Ctrl+Z** undoes it. Almost every change in FD2 is one undo step.

## 5. Five ideas that explain everything

### 5.1 `phase`: where you are in one cycle

A waveform is one cycle that repeats. The variable `phase` runs from 0 at the start of the cycle to 1 at the end. Every oscillator reads `phase`: `sin(tau * phase)` is one sine cycle, and `2 * frac(phase) - 1` is a saw. You rarely need to type this yourself, because the oscillator blocks (`sine()`, `saw()`, ...) do it for you, but it explains why oscillators have a `phase` input. Plug something else into it and you bend time inside the cycle. That's how FM, sync and warp work.

### 5.2 `frame`: where you are in the wavetable

The wavetable is a stack of frames, and the variable `frame` runs from 0 (the first frame) to 1 (the last). A formula that doesn't use `frame` makes every frame the same; the wave view then says **static (no 'frame')**. A formula that uses `frame`, directly or through a motion block like `sweep`, changes across the wavetable. Which frame you *hear* is set by the **frame slider** plus any modulation you route to it.

### 5.3 Two modes: waveform and spectral

- In **Waveform** mode (the default), the formula draws the wave's shape: its value at each point of the cycle.
- In **Spectral** mode, the formula sets **how loud each harmonic is**. The variable `harmonic` counts 1, 2, 3, ..., so `1 / harmonic` is a saw and `hollow() * falloff(1)` is a square.

Switch with the **Waveform** and **Spectral** buttons in the top bar; the lit one is the current mode. See [section 20](#20-waveform-mode-and-spectral-mode). The Harmonics strip looks similar in both modes but means something different: in Waveform mode it *measures* the wave's harmonics, while in Spectral mode it *is* your formula, one bar per harmonic ([section 9](#formula-bars-in-spectral-mode)).

### 5.4 What you see versus what you hear

Clicking a part of the formula **selects** it. The wave view, the harmonics and the Inspector then show that part, with the whole formula drawn faintly behind it, and the formula bar highlights the selected part. What you **hear** stays the whole formula, unless you turn on **Hear selection** in the top bar (the **hearing** label in the top-left of the wave view shows what is currently audible).

### 5.5 Empty slots still play, and everything is undoable

Every input of every block has a **default**, which is shown in its empty (dashed) slot, e.g. `uses saw()`. An unfinished formula therefore still makes sound, and deleting a part leaves an empty slot instead of breaking anything. Every edit to the formula, its drawings and curves, its parameters, the mode, Safe output and the frame count can be undone with **Ctrl+Z** and redone with **Ctrl+Y** (or **Ctrl+Shift+Z**). The knobs in the synth controls are plugin parameters, like any synth's knobs, so they aren't part of the undo history. Your DAW's own undo may cover them.

---

# Part 2: The interface, panel by panel

## 6. The top bar

![The top bar](images/03_top_bar.png)

From left to right:

| Control | What it does | How to use it |
| --- | --- | --- |
| **Menu** | Undo and redo, new sounds, templates, opening and saving patches, the init patch, and which panels to show. | Click. See [section 7](#7-the-menu-new-sounds-templates-and-patches). |
| **Waveform** / **Spectral** | Chooses what the formula means: the wave's shape (Waveform) or the level of each harmonic (Spectral). The lit button is the current mode. | Click either one. Switching is one undo step. See [section 20](#20-waveform-mode-and-spectral-mode). |
| **Safe output** | When lit (the default), FD2 normalises the level across the whole wavetable, removes DC offset and soft-limits the output, so nothing you build is painfully loud. | Click to toggle. Switching it off shows a tip, because the raw level may be loud. Undoable. |
| **Readout** (next to Safe output) | What Safe output did: `gain x0.59  dc -0.000` (the gain it applied and the DC it removed). With Safe output off: `raw peak 2.50`, in yellow with `(clips)` when the raw level goes past full scale. Shows `silent` when the formula makes no sound. | Read only. |
| **Hear selection** | When lit, you hear only the selected part of the formula (or the selected sketch) instead of the whole formula. Useful for A/B comparisons while you click around the tree. | Click to toggle. In narrower windows, or at larger [UI sizes](#themes-colours-and-ui-size), it's labelled **Hear sel.** |
| **Drone** *note* | Holds the last note you played, so you can design hands-free. The button names the note, e.g. **Drone C3**. | Click, or press **Space** (standalone app only; in a DAW, Space is left to the DAW). While it's on, playing another key moves the drone to that key. See [section 17](#17-the-on-screen-keyboard-and-the-drone). |
| **Mutate** | Opens Mutate, which suggests eight variations of your sound or of the selected part. | Click, or press **Ctrl+M**. See [section 30](#30-mutate). |
| **?** | Help: show the welcome tip again, show the keyboard shortcuts, reset all tips, turn tips on or off. | Click. |

Safe output on and off, with a deliberately loud formula (`saw() * 2.5`):

![Safe output on: the readout shows the gain applied](images/08a_safe_output_on.png)

![Safe output off: the raw peak is shown in yellow because it clips](images/08b_safe_output_off.png)

> **Safe output and levels.** Normalisation uses one gain for the whole wavetable, not one per frame, so the level changes you designed across the frames are kept. With Safe output off you hear the raw level, but FD2 still hard-clips at full scale to protect your ears and speakers.

With **Hear selection** on, only the selected part plays. The top-left of the wave view says **hearing selected node** in yellow, so you can't forget it's on:

![Hear selection on: the header says HEARING selected node](images/82_hear_selection.png)

The **?** menu:

![The help menu](images/05_help_menu.png)

- **Welcome tip** shows the first tip again.
- **Keyboard shortcuts** shows a card with every shortcut (below).
- **Reset tips** makes every show-once tip appear again the next time it applies.
- **Tips on** (ticked) turns all tips on or off.

![The keyboard shortcuts card](images/06_shortcuts_tip.png)

## 7. The Menu: new sounds, templates and patches

![The main menu](images/04_main_menu.png)

| Item | What it does |
| --- | --- |
| **Undo** / **Redo** | The same as **Ctrl+Z** and **Ctrl+Y**. Greyed out when there's nothing to undo or redo. |
| **New** | Loads your **init patch**. If you've saved your own init patch, this reads **New (custom init)**. Otherwise it's an empty formula with every setting at its default. One undo step for the formula. |
| **New from template** ▸ | 56 templates in nine submenus: **Starting points**, **Leads**, **Basses**, **Pads**, **Keys & bells**, **Textures**, **Spectral**, **Layers** and **Equations** ([the templates](#the-templates)). |
| **Open patch...** | Opens a `.fd2patch` file. The default folder is `Documents\FunctionDesigner2\Patches`. |
| **Save patch...** / **Save '***name***'** | Saves to the last patch you opened or saved. If there isn't one yet, it asks for a name. |
| **Save patch as...** | Always asks for a name and folder. |
| **Import audio** ▸ | Imports an audio file as a wavetable, in the mode you pick: **Pitch average...**, **Pitch follow...**, **Zero snap...**, **Frequency estimate...**, **Fixed 2048...**, **Fixed......**, **FFT 256...** to **FFT 2048...** and **Single cycle...** (which lets you choose several files, one frame each). **To sketch** ▸ offers the same modes, putting the result in a new sketch. See [section 29](#29-importing-audio-as-a-wavetable). |
| **Init patch** ▸ | **Save as init patch** makes the current sound your starting point for New, for every new plugin instance and for every Standalone launch. **Reset init patch** deletes it, so FD2 goes back to starting empty. The submenu reads **Init patch (custom)** while you have one. |
| **Show** ▸ | Ticks for **Formula bar**, **Fold formula bar**, **Synth controls** and **Keyboard**. Untick one to hide or fold that panel. See [section 18](#18-arranging-the-window-splitters-and-folding-panels). |
| **Theme** ▸ | The look of FD2: seven themes, and **Colours...** ([below](#themes-colours-and-ui-size)). |
| **UI size (110%)...** | Scales text, buttons and menus ([below](#themes-colours-and-ui-size)). The item shows the current size. |

### The templates

Templates are ready-made formulas and whole sounds. When one loads, the status line says **Loaded '***name***':** followed by a note on what to try; those notes are the right-hand column of the tables below.

There are two kinds:

| Kind | Which | What loading it changes |
| --- | --- | --- |
| **Formula only** | Everything in **Starting points**; **Bright to dark**, **Hollow**, **Vowel** and **Draw your own** in **Spectral**; **Harmonic layers** in **Layers** | The formula, the mode, drawings and curves. Your synth settings stay. |
| **Whole sound** | All the others | The same, plus the synth: every synth knob, frame route and the frame slider goes back to its default, then the template sets its own (envelopes, LFO, unison, filter, effects, frame modulation, frame routes, gain). **Safe output** is switched on. |

With either kind:

- The formula change is one undo step. The synth knobs are plugin parameters, so **Ctrl+Z** doesn't bring back the ones a whole sound changed. Save a patch first if you want to keep them.
- Your parameters are replaced by the template's. A parameter used by a sketch you keep gets a new knob with a range of 0 to 1.
- A template with sketches of its own (**Sketchbook**) replaces your sketches. Other templates leave them alone.
- Some templates set the 3D view's depth axis to one of their knobs.

**Starting points** (one idea each, Waveform mode)

| Template | Formula | Note |
| --- | --- | --- |
| Sine | `sine()` | pure sine |
| Saw | `saw()` | plain saw |
| Square (PWM) | `square(_, _, sweep(0.5, 0.95))` | pulse width sweeps across frames |
| Folded sine | `fold(sine(), sweep(0, 1))` | fold depth sweeps across frames |
| FM growl | `sine(fm(phase, sine(_, 2), sweep(0, 0.8)))` | FM depth sweeps across frames |
| Sync sweep | `saw(sync(phase, sweep(1, 6)))` | sync ratio sweeps across frames |
| Bitcrushed | `crush(sine(_, 1), sweep(8, 2))` | bit depth falls across frames |
| Morph sine to square | `morph(sine(), square())` | sine to square across frames |
| Sketchbook | `lpf(saw(), 0.5, 0.3)`, with two sketches | two sketches: select one + Hear selection, or drag it onto the formula |

**Leads** (whole sounds)

| Template | Note |
| --- | --- |
| Sync screamer (knob `drive`) | env sweeps the sync ratio; mono legato, fifth unison |
| Talk box (Spectral mode) | S&H LFO picks vowels: 'oo', 'ah', 'ee' across frames |
| Mod wheel lead (knobs `fold_amt`, `bright`) | the mod wheel folds (blue dot); 3D view sweeps fold_amt |
| Velocity bite | live velocity: harder is brighter and dirtier (mono) |

**Basses** (whole sounds)

| Template | Note |
| --- | --- |
| Reese | a free LFO drifts a flanger comb; detuned pair + sub |
| Wobble | LFO > frame sweeps the filter baked into the table |
| Acid | env and velocity open a resonant lpf; legato glide |
| FM pluck bass | env decays the FM depth: bright attack, round body |
| Rubber bass | phase warp (CZ-style) on env; a frame route moves the voice filter |

**Pads** (whole sounds)

| Template | Note |
| --- | --- |
| Glass bloom | a slow env folds each note into glass; routes widen the FX |
| Choir (Spectral mode) | formants drift 'aah' to 'ooh' on a slow LFO |
| Phaser drift | an in-formula phaser swept by a slow LFO |

**Keys & bells** (whole sounds)

| Template | Note |
| --- | --- |
| FM e-piano | two FM pairs, body and tine; env and velocity brighten |
| Glass bells | ring-mod partials ring out into a pure sine |
| Noise pluck | a noise-burst pluck: env closes the lpf, higher notes stay brighter |
| Drawbar organ (Spectral mode) | drawn drawbars; env adds 3rd-harmonic percussion |
| Clav | velocity widens the pulse; FX phaser |

**Textures** (whole sounds)

| Template | Note |
| --- | --- |
| Chip tune | three automation lanes in whole steps; an S&H LFO picks one |
| Jet flanger | an in-formula flanger comb swept by a slow LFO |
| Grit drone | noise and rand through a wandering bandpass; octave unison |
| Filter crossing | a bandpass and a notch sweep past each other |
| Riser | hold a note: env climbs the table, frame routes open reverb and width |

**Spectral** (all in Spectral mode; the first four are formula only)

| Template | Note |
| --- | --- |
| Bright to dark (spectral) | spectral slope sweeps bright to dark |
| Hollow (spectral) | odd harmonics only |
| Vowel (spectral) | two formants sweep 'ah' to 'ee' |
| Draw your own (spectral) | editable drawn harmonics |
| Spectral comb | a cosine comb across the harmonics; the LFO slides it |
| Odd to even | the mod wheel morphs odd harmonics into even |
| Additive bell | each partial fades at its own rate (frame ^ n) |
| Resonant sweep | lowpass plus a formant riding its cutoff: a resonant filter made of spectra |
| Drawn morph | two drawings; the mod wheel morphs between them |

**Layers** (Waveform mode; open the **Layers** tab)

| Template | Note |
| --- | --- |
| Harmonic layers (formula only) | harmonics 2, 5, 7 at start, middle, end |
| Every blend mode | Add, Subtract, Blend, Multiply, FM: one lane each; hold a note |
| Harmonic sequencer | Steps curves gate harmonics; a saw LFO plays them in turn |
| Four-wave scanner | four waves crossfaded by four lanes; the LFO scans them |
| Strata pad | drawn shimmer, phaser dry/wet and FM, each on its own lane |
| Automation lanes | three AUTO lanes: sync ratio, cycles in whole steps, cutoff |
| Fold from here | a Blend layer of fold(dry) from the middle on; velocity > frame |

**Equations** (whole sounds made of plain maths, Waveform mode; select parts and read the Inspector)

| Template | Note |
| --- | --- |
| Chebyshev shaper (knob `order`) | cos(n acos x) is the nth Chebyshev polynomial: more drive, more harmonic n |
| CZ resonance | a saw-windowed cosine: the CZ resonant sweep |
| Laser chirp | exp() bunches 6 cycles into a chirp; env zaps it |
| XOR pulse | comparisons and != (XOR) gate two waves |
| Split sine (knob `split`) | if() joins two half-sines at split; the mod wheel moves it |
| Wavewrap | % wraps the wave around instead of folding it |
| Tanh stack | harmonics grow with frame, then tanh saturates the sum |
| Random cycles | noise + floor(frame): 16 random cycles; an S&H LFO picks one |
| Atan2 orbit | the angle around an ellipse: a square when flat, a saw when round; mod wheel |

### Themes, colours and UI size

**Menu > Theme** lists seven looks. A theme changes colours, fonts and how knobs, panels and plots are drawn, never the sound.

| Theme | Look |
| --- | --- |
| **Vector** | Cyan on blue-black. |
| **Lumen** | Light: ink and graph paper. |
| **Studio** | Warm charcoal, with LED-style meters. |
| **Folio** | Light: an editorial notebook. |
| **Slate** | Neutral grey, colour kept for the data. |
| **Console** | A light grey instrument with dark screens. |
| **Nocturne** (default) | Black, with amber for the sound and rose for knobs and sliders. |

A new theme takes effect the next time the FD2 window opens: the status line says e.g. **Theme: Slate (reopen window)**.

**Colours...** opens two colour pickers, **Main** and **Second**, and a **Reset** button that returns the theme's own colours. Changes show at once. Only **Nocturne** has pickable colours; with another theme the item is greyed out.

**UI size** opens a small panel that scales text, buttons and menus, while views and knobs stay the same size. Drag the slider (75% to 200%) or click **85%**, **100%**, **115%**, **125%**, **150%** or **175%**. **Reset**, or a double-click on the slider, returns to the default, 110%. Changes show at once, and the status line confirms them, e.g. **UI size: 125%**.

Theme, colours and UI size are your preferences, not part of a sound ([section 18](#18-arranging-the-window-splitters-and-folding-panels)).

### What a patch holds

A patch (`.fd2patch`, an XML file) holds **the sound**: the formula, the sketches, every drawing and curve, the parameter slots (names, ranges, mod-wheel depths), the mode, the frame count, Safe output and **every host parameter**, meaning all the synth knobs, knob values and frame routes. It does **not** hold your saved blocks (My blocks) or your window layout. Loading a patch is one undo step for the formula; the synth settings change too, but they aren't undone by Ctrl+Z.

> FD2 has no **Ctrl+S** or **Ctrl+O** on purpose: inside a DAW those keys belong to the host's own Save and Open.

## 8. The formula bar

![The formula bar with the selected part highlighted](images/09_formula_bar_selection.png)

The formula bar shows the formula as text that's always in sync with the tree.

- **Colours** match the block categories: oscillators gold, shapers salmon, motion green, spectral purple, and so on. Brackets and commas are grey. A bypassed part is greyed out.
- The **selected part** is highlighted in amber. Click any part of the text to select that part of the formula.
- The label on the left says what you're looking at: **FORMULA** (the formula you hear) or, in blue, **SKETCH 2** when the selection is inside a sketch. The bar always shows the tree that holds the selection.
- Two symbols can appear: **`_`** is an empty slot and **`~`** marks a bypassed part.
- It wraps onto up to four lines, then ends with **…**.

### Editing the formula as text

**Double-click** the text, click **Edit**, or right-click and choose **Edit as text**. The bar turns into a text field with the caret where you double-clicked:

![Editing the formula as text](images/10_formula_bar_editing.png)

| Key or action | Effect |
| --- | --- |
| **Enter** or **Apply** | Apply the edit (one undo step). |
| **Escape** | Cancel and go back to the formula as it was. |
| Click somewhere else | A valid edit is kept; an invalid one is thrown away and the status line says why. |

If the text has a mistake, FD2 keeps your previous formula, outlines the field in red and explains the problem underneath:

![A typing mistake: the edit is kept open with the error shown](images/11_formula_bar_error.png)

Retyping keeps your drawings and curves: each `drawn` and `curve` node in the new text takes the drawing of the one in the same position in the old text.

**Autocomplete.** While you type, a menu lists the functions, variables and parameters that match the word under the caret. Inside a function's parentheses, a hint shows the function's inputs with the one you are typing marked, a short description of the function, and what that input does and defaults to. The same menu appears when you edit a row or chip in the tree (see [Typing in the tree](#typing-in-the-tree)), and in quick insert for every name after the first.

| Key or action | Effect |
| --- | --- |
| **Up** / **Down** | Choose a match. |
| **Tab** or **Enter** | Insert the chosen match. A function gets its parentheses, with the caret inside. |
| Click a match | Insert it. |
| **Escape** | Close the menu (a second **Escape** cancels the edit). It stays closed until you type again. |
| `)` before an existing `)` | Steps over it, so closing the parentheses FD2 added doesn't double them. |

### Folding and hiding the bar

- Click the **arrow** (or the word FORMULA) to **fold** the bar to one compact line. A folded bar can still be clicked to select, and it unfolds while you type.
- Right-click the bar for **Fold to one line** / **Unfold**, **Hide** and **Edit as text**.
- **Hide** removes the bar completely. Bring it back with **Menu > Show > Formula bar**.

![The folded formula bar](images/12_formula_bar_folded.png)

## 9. The Harmonics and Phase strips

The strips at the top of the window show the **harmonics** (the sine-wave ingredients) of the selected part of the formula at the current frame. The top strip shows levels; the strip underneath shows each harmonic's **phase** (0 to 360 degrees). Each shows 64 bars at a time, harmonics 1 to 64 to begin with, and you can [zoom and scroll](#the-grid-zooming-and-scrolling) up to harmonic 512.

The strips have two views, named by the label on their left:

| Label | When you see it | Looks (Nocturne) | Can you draw on it? |
| --- | --- | --- | --- |
| **from the formula** | Most of the time: *formula bars*, worked out from the selected part | Amber, shading towards mauve as bars get quieter | No. Click it to [start a drawing](#starting-a-drawing). |
| **drawn (this node)** | A `drawn` node is selected, or a layer whose source is one: *drawn bars* | Yellow, in an outlined field | Yes. |

**What the formula bars mean depends on the mode**, which is the lit button in the top bar ([section 20](#20-waveform-mode-and-spectral-mode)):

| Mode | The formula says... | So the formula bars are... |
| --- | --- | --- |
| **Waveform** (the default) | the shape of the wave | **measured**: FD2 takes the wave the formula draws and works out which harmonics it contains. |
| **Spectral** | how loud each harmonic is | **the formula itself**: bar *h* is the formula's value with `harmonic` set to *h*. |

The pictures in this section are in Waveform mode, except the one under [Formula bars in Spectral mode](#formula-bars-in-spectral-mode). Each shows the top bar, so you can see which mode button is lit.

### Formula bars: what the formula makes

![Waveform mode with the formula saw(): harmonics and phases measured from the wave](images/17_harmonics_formula.png)

*Waveform mode (the **Waveform** button is lit) with the formula `saw()`. FD2 measures the saw's harmonics: harmonic 2 is half as tall as the first, harmonic 3 a third, and all start at the same phase.*

- Heights are **linear**: a bar half as tall is a harmonic half as strong. One scale is used for the whole wavetable, so moving the frame slider shows real level changes, not re-scaled bars. Anything about 60 dB below the loudest harmonic has no bar.
- **Hover** a bar to read it: a tag under the strip gives the harmonic number and its level in dB below the loudest (or **off**). In the Phase strip it gives the phase in degrees.
- The strip follows the frame slider and, while notes play, the newest note's frame position. The label says which frame you're on, and **(all frames alike)** when the formula doesn't depend on `frame`.
- In the Phase strip, quiet harmonics are drawn dimmer, because their phase hardly matters. Grid lines mark 90°, 180° and 270°.

### Formula bars in Spectral mode

![Spectral mode with falloff(1) * (0.2 + formant(12, 3)): each bar is the formula's value for that harmonic](images/17b_harmonics_spectral.png)

*Spectral mode (the **Spectral** button is lit) with the formula `falloff(1) * (0.2 + formant(12, 3))`: a saw-like slope with a bump around harmonic 12. The phases are all 0°, shown as dots along the bottom.*

In Spectral mode the strip doesn't measure anything. It plots your formula: FD2 works out the formula with `harmonic` = 1, 2, 3, ... and bar *h* is the answer for harmonic *h*. To read a spectral formula, read it along the bars. In the picture, `falloff(1)` makes the slope, and `formant(12, 3)` adds the bump centred on bar 12.

**How tall is a bar?** The loudest bar anywhere in the wavetable reaches the top, and every other bar is in proportion to it:

| Value, compared with the loudest bar | Level on hover | Bar height |
| --- | --- | --- |
| The same | 0.0 dB | Full |
| Half | −6.0 dB | Half |
| A tenth | −20.0 dB | A tenth |
| A hundredth | −40.0 dB | A sliver: hover to read it |
| A thousandth or less | **off** | No bar |

For example, `1 / harmonic` gives bar 2 half height and bar 10 a tenth. That is exactly the picture `saw()` makes in Waveform mode, because it's the same sound. Because only the ratio to the loudest bar matters, `2 / harmonic` looks the same as `1 / harmonic`; it's just louder.

**Negative values.** A bar shows the value's size, so `-1 / harmonic` has the same bars as `1 / harmonic`. The minus sign turns that harmonic upside down, and the Phase strip shows it as 180° added to its phase.

**The Phase strip in Spectral mode.** A spectral formula only sets levels, so phases come from the formula's `drawn` nodes. For each harmonic, the loudest drawn node's phase is used ([section 21](#21-drawing-harmonics-and-phases)). Harmonics with no drawn phase are at 0°, as in the picture.

**All of the spectrum is there.** In Spectral mode FD2 works out harmonics 1 to 512, and you hear them all (except that high notes drop the very top ones, which would alias). Scroll or zoom out to see past 64.

**Selecting a part** shows that part's own values, just as in Waveform mode. For example, select `formant(12, 3)` in the tree to see the bump on its own.

### The grid: zooming and scrolling

Both strips share one grid, set by the **−** *1x* **+** control under each title. The multiplier says how far apart the bars are: **1x** is one bar per harmonic, **8x** a bar for every 8th harmonic, **1/4x** a bar every quarter of a harmonic.

![Waveform mode with a drawn node on a 1/4x grid: bars at 1.25, 3.5, 7.75 and 13.25 sit between whole harmonics](images/18b_harmonics_grid.png)

*A drawn node on a **1/4x** grid. The bars at 1.25, 3.5, 7.75 and 13.25 are in-between harmonics.*

| Gesture | Effect |
| --- | --- |
| **−** / **+** | A finer / coarser grid: **8x**, **4x**, **2x**, **1x**, **1/2x**, **1/4x**, **1/8x**, **1/16x**, **1/32x**. |
| Click the multiplier | The **Grid** menu, with the same choices. |
| **Ctrl** + mouse wheel over a strip | Finer (wheel up) or coarser. |
| Mouse wheel over a strip | Scroll through the harmonics. A thin line above the bars shows where you are. |

Zooming keeps the harmonic you last drew or clicked where it is. The status line says the new grid, e.g. **Grid 1/4x**. Formula bars appear only at whole harmonics, so on a fine grid there are gaps between them.

**In-between harmonics** can be drawn on grids finer than 1x. In Waveform mode, a harmonic such as 1.25 doesn't fit a whole number of times into the cycle, so the wave jumps where it repeats, which adds an edge to the sound. In Spectral mode its level is shared between the whole harmonics on either side. On a coarser grid, a drawn harmonic that falls between bars shows as a thin pin with a dot.

### Starting a drawing

FD2 lets you draw harmonics by hand through a special variable, `drawn`. When no drawn node is selected, **click** either strip:

![Clicking the harmonics strip with no drawn node selected offers Copy Harmonics or Draw New](images/17c_harmonics_click_menu.png)

| Item | What it does |
| --- | --- |
| **Copy Harmonics** | A new `drawn` node holding the harmonics now shown, with the same heights and phases. Greyed out when there's nothing to copy. |
| **Draw New** | A new, empty `drawn` node, ready to draw. |

Where the new node goes depends on what you're looking at:

- Normally it is added to the formula or sketch that holds the selection (`+ drawn`; an empty formula is simply replaced), and selected. A copy added this way plays **on top of** the sound it was copied from. To hear the drawing alone, delete or replace the other part.
- In the **Layers** view with the base selected (the **BASE** lane, or **Base + layers**), it becomes a **new layer** on top of the stack instead, and the status line says so ([section 27](#27-layers-across-the-wavetable)).

### Drawn bars: drawing your own harmonics

Each `drawn` node in the formula keeps its **own** drawing of levels and phases for harmonics 1 to 512, in-between ones included. When a `drawn` node is selected, the strips show that node's drawing, labelled **drawn (this node)**. Selecting a layer whose source is drawn harmonics does the same, so you can draw straight into the layer.

![Waveform mode with saw() + drawn * 0.5 and the drawn node selected: its own levels and phases](images/18_harmonics_drawn.png)

*Waveform mode with the formula `saw() + drawn * 0.5` and the `drawn` node selected (highlighted in the formula bar). The strips show only that node's drawing, not the whole sound.*

A drawn bar's height is its level, from 0 at the bottom to 100% at the top. In Waveform mode that is how strong the harmonic's sine wave is in the drawn wave; in Spectral mode it's the value `drawn` gives the formula for that harmonic. Hover a bar to read it in dB.

| Gesture | What it does |
| --- | --- |
| **Drag** in the levels strip | Draw levels. Fast drags fill every bar in between. |
| **Drag** in the Phase strip | Draw phases. |
| **Click** either strip with no drawn node selected | **Copy Harmonics** or **Draw New** ([above](#starting-a-drawing)). |
| **Right-click** either strip | The harmonic editor menu (below). The clicked bar is the menu's **N**. |
| Click **Phase** (the strip's title) | Fold the Phase strip away to a slim bar. Click the bar to open it again. |

A drawing is the same at every frame. To make drawn harmonics change across the wavetable, combine them with `frame`, for example `morph(drawn, drawn)` (two drawings, morphing from one to the other) or a Layers lane ([section 27](#27-layers-across-the-wavetable)).

### The harmonic editor menu

![Right-clicking the harmonics strip](images/19_harmonics_menu.png)

| Command | Levels strip | Phase strip |
| --- | --- | --- |
| **Clear All** | Silence the drawing. | Set all phases to 0°. |
| **Clear HF (Harmonic N to End)** | Remove the clicked harmonic and everything above it (like a low-pass). | The same, for phases. |
| **Clear LF (Start to Harmonic N)** | Remove everything up to and including the clicked harmonic (like a high-pass). | The same, for phases. |
| **Generate Saw** | Levels 1/h, which make a saw, up to the last harmonic in view; nothing above. | All phases 0°. |
| **Randomize Low N Bins** | Random levels for harmonics 1 to N. | Random phases for harmonics 1 to N. |
| **Randomize Low N Bins (with Half)** | The same, using only 0%, 50% and 100%. | The same, using only 0° and 180°. |
| **Randomize All** | Random levels up to the last harmonic in view. | Random phases, the same way. |
| **Create Random Series Gaps** | Silence about a third of the harmonics at random. | The same, for phases. |
| **Progressive Fade** | Fade harmonics gradually towards the top: harmonic h is scaled by 1 − (h − 1)/L, where L is the last harmonic in view (64 to begin with). Harmonics above L are silenced. | The same, for phases. |
| **Shift Octave Up** / **Down** | Move harmonic h to 2h (up an octave) or 2h to h (down). | The same, for phases. |
| **Repeat Bin Group (Start to Harmonic N)** | Repeat harmonics 1 to N through the whole spectrum. | The same, for phases. |
| **Enter Harmonics...** | Type the whole harmonics to sound: `9`, `2 5 7`, or a range `1-6` (each 1 to 512). They are set to full level and every other harmonic is silenced; phases are kept. The box starts with the harmonics the drawing has now. | — |
| **Draw Even Harmonics Only** / **Draw Odd Harmonics Only** | While ticked, drawing only changes even (or odd) harmonics; the others are shaded. | The same. |
| **Snap Vertical Draw to Quarters** | While ticked, drawn values snap to 0, 25, 50, 75 or 100%. | Snaps to 0°, 90°, 180° or 270°. |
| **Scale Freq Values by Bin Index** | Levels strip only. While ticked, what you draw is divided by the harmonic number, so a flat stroke gives a saw-like 1/h slope. | — |
| **Grid** ▸ | **8x** to **1/32x**, as [above](#the-grid-zooming-and-scrolling). | The same. |
| **Hide Phase Strip** | — | Phase strip only: folds it away. |

Every command is one undo step. If no drawn node is selected, the commands that *create* something (Generate Saw, the Randomize commands, Enter Harmonics...) add a new one, in the same place as [Draw New](#starting-a-drawing) would; the others are greyed out, and the menu says so at the top. The four drawing options stay ticked until you close the editor; they aren't saved. **Even** and **odd** apply to whole harmonics only.

![Enter Harmonics...](images/67_harmonics_enter.png)

![The Phase strip folded away](images/20_phase_collapsed.png)

*The Phase strip folded to its title bar. Click it to open the strip again.*

## 10. The wave view, the 3D view and the frame slider

### The wave view

![The wave view: the selected part in amber over the whole formula in grey](images/13_wave_view.png)

- **The top overlay** inside the plot shows what you're **hearing** (*whole formula*, *selected node*, *selected (sketch)* or *variation* while you audition in Mutate — turning yellow while Hear selection or auditioning is active) on the left, and the frame count, 3D depth axis (in 3D view) and **Wave / 3D** switch on the right.
- **The main cycle** is drawn in the middle in bright amber. Half of the previous cycle and half of the next are drawn faintly on either side, behind dashed lines (labelled *previous* and *next cycle*). This shows how the wave joins up when it repeats: a jump at a dashed line can be heard as a click or buzz.
- When part of the formula is selected, the **whole formula's output** is drawn faintly in grey behind it.
- **The note in the bottom-left corner** gives extra facts: `-1..1` (normal range) or `peak 2.00 (scaled)` when the wave goes past ±1 and was scaled to fit; `spectral` in spectral mode; `static (no 'frame')` when every frame is the same; and a **live readout** such as `live: vel 0.80 (mono)` when the formula uses live variables ([section 24](#24-live-variables-and-mono-mode)).
- **Silent** appears in yellow when the formula makes no sound.
- While you audition a Mutate variation, the wave is drawn in yellow.
- **Hover** the plot to read a point on the wave: a crosshair follows the curve, with **x** (the position in the cycle, from -0.5 to 1.5 across the view) and **y** (the wave's value there).

![Hovering the wave view: a crosshair on the curve with its x and y values](images/13b_wave_crosshair.png)

### The frame count

The **256 frames** menu in the top-right of the plot sets how many frames the wavetable has: 16, 32, 64, 128, 256 or 512. Fewer frames make coarser steps across the wavetable but render faster; 512 frames take about twice as long to render as 256. The frame count is saved with the sound and is undoable. Importing audio raises it when the imported table has more frames (see [section 29](#29-importing-audio-as-a-wavetable)).

![Choosing the frame count](images/16_frame_count_menu.png)

### The frame slider

The slider under the view is the **frame position**: which frame plays when no modulation moves it. Its label reads **FRAME 0.40**. While notes play, the label follows the newest note's frame, and an amber triangle marks it on the slider:

![The live marker: the newest note's frame position, pushed by the mod envelope](images/80_live_frame_marker.png)

*The slider sits at 0.10, but the mod envelope has pushed the playing note to 0.49. The triangle and the FRAME label show where the note really is.*

| Gesture | Effect |
| --- | --- |
| Click or drag the slider | Set the frame position. |
| Mouse wheel over the slider | Nudge it. |
| Drag **ENV**, **LFO**, **VEL**, **NOTE** or **WHEEL** from the Synth tab onto the slider | Modulate the frame position from that source ([section 23](#23-modulation-per-note-movement)). The slider lights up while you hover. |

The frame position is a host parameter called **Frame**, so your DAW can automate it.

### The 3D view

Click **3D** to see every frame stacked from front (the first frame) to back (the last frame). The frame you're on is highlighted in amber.

The floor edges nearest you are labelled and move as you rotate. **phase** runs from 0 to 1 across one cycle. The depth axis is **frame**, from 0 (the first frame) to 1 (the last), matching the frame slider; when you sweep a parameter, it shows the parameter's name, minimum and maximum. An axis that looks short (seen nearly end-on, or in a small view) shows only its name.

![The 3D view of the FM growl template](images/14_view_3d.png)

| Gesture | Effect |
| --- | --- |
| **Drag** | Rotate: left and right turn the stack, up and down tilt it (from level with the stack to looking straight down). |
| **Mouse wheel** | Zoom in and out. |
| **Double-click** | Reset the camera. |
| **Right-click** in the view | Switch between Wave and 3D. |
| **Axis box** (next to the frame count) | What the depth axis shows: **frame** (the wavetable), or one of your **parameters** swept from its minimum to its maximum. |

With a 256-frame table, the 3D view draws about every third frame (at most about 96 slices) so the picture stays readable; the highlighted frame is always drawn.

Sweeping a parameter instead of the frame shows what a knob does across its whole range. Here a `width` parameter controls a square wave's pulse width:

![The 3D view sweeping the 'width' parameter](images/15_view_3d_parameter.png)

You can also pick a parameter for the axis from its knob's right-click menu: **Sweep in 3D view**.

## 11. The block palette

The palette on the left holds every building block. Blocks are sorted into **groups**, each with a coloured tile.

![The palette's group tiles](images/21_palette_groups.png)

The tiles come in three rows, or tiers:

- **Sound blocks**, musical building blocks with labelled inputs: **Oscillators**, **Shapers**, **Combine**, **Motion**, **Phase**, **Spectral**, **Effects**, **Layers**.
- **Math**: the raw ingredients. **Variables**, **Playing** (live values), **Numbers**, **Operators**, **Functions**, **Logic**.
- **Yours**: **Parameters** (your knobs) and **My blocks** (parts of formulas you've saved).

| Gesture | Effect |
| --- | --- |
| Click a tile | Open that group below the tiles. Click it again, or click **close** on the group's header, to close it. |
| Hover a tile | When the tiles are shown as icons only (a short window), the group's name and description appear below. Every tile also has a tooltip listing its blocks. |
| Hover a block | After a moment, a **preview card** appears (below). |
| **Click** a block | Apply it to the selected node (a function wraps it, a value replaces it). |
| **Alt+click** a block | Apply a function so that it **replaces** the selection instead of wrapping it. |
| **Drag** a block | Drop it onto any node in the tree, onto the "new sketch" area below the tree, or into the Layers view. |
| Right-click a block in **My blocks** | **Delete block '**name**'**. |

![The Shapers group open](images/22_palette_group_open.png)

When a group is open, its description appears above its blocks (if there's room) and the header shows the group name and how many blocks it holds. When the window is short, the tiles shrink to icons to leave room for the blocks.

### Preview cards

Hover over a block to see a card with its signature, a live example plot, a plain-language description, every input with its default, the math **inside the box**, and a usage hint:

![The preview card for fold](images/23_palette_hover_preview.png)

The plot is tailored to the block: shapers show the wave before (dashed) and after; spectral blocks show bars per harmonic; motion blocks show the value across the wavetable; live values show their range.

![The preview card for formant, a spectral block](images/24_palette_hover_formant.png)

### Searching

Type in **Search** to look through every group at once. Search matches block names, group names **and descriptions**, so a word like *bright*, *metallic* or *vowel* finds blocks by what they do.

![Searching for "bright"](images/25_palette_search.png)

- Each tile shows how many matches it has; groups with none are dimmed. Click a tile to jump to its matches.
- **Enter** applies the first match to the selection.
- **Escape** (or **clear** on the results header) clears the search.

### The Playing group, Parameters and My blocks

**Playing** holds the live values that follow what you play: `note`, `velocity`, `env`, `lfo` and `wheel` ([section 24](#24-live-variables-and-mono-mode)).

![The Playing group](images/27_palette_playing.png)

**Parameters** lists your knobs so you can drop one into the formula, plus **+ new**, which creates a new parameter.

**My blocks** holds parts of formulas you've saved with **Save...** in the Inspector or **Save as block...** in the tree's right-click menu:

![A saved block in My blocks](images/26_palette_my_blocks.png)

A saved block is stored as plain formula text. If it has empty slots (`_`), dropping it **wraps** what it lands on by filling the first `_`; if it doesn't, it **replaces** what it lands on. Saved blocks belong to you rather than to a sound: they're kept with your DAW project (and with the Standalone app's state), not in patches.

## 12. The formula tree

The **Tree** tab shows the formula as an outline. Each row is one part of the formula.

![The formula tree](images/28_tree.png)

### Reading the tree

- **Rows** are functions and operators. A small arrow on the left folds a row's inputs away or shows them.
- **Input labels** (`a:`, `input:`, `amount:`) say which input of the parent each row is.
- **Chips**: when every input of a node is a simple value (a number, a variable, a parameter or an empty slot), they're shown as small chips on the node's own row, e.g. `phase: phase  cycles: 1` on the `saw` row.
- **Empty slots** are dashed and say what they fall back to: `empty  uses saw()`. Empty chips show their default in faint text.
- The **coloured bar** on each row's left edge shows the block's category. The selected row has an amber outline.
- The subtitle says what kind of thing a row is: *block*, *number*, *variable*, *constant*, or a parameter's current value (`= 0.6`). A bypassed node says *bypassed* in yellow.
- A **curve**, whether it has its own row or is a chip on its parent's row, is drawn as a small picture of the curve across the wavetable.
- When the formula has sketches, headers divide the tree: **FORMULA** *output*, then **SKETCH 1** *muted*, and so on ([section 26](#26-sketches-a-second-formula-to-build-in)).
- Below everything is the dashed **+ New sketch** area ([section 26](#26-sketches-a-second-formula-to-build-in)).

Above the tree:

| Control | What it does |
| --- | --- |
| **Tree** / **Layers N** | Switch between the tree and the Layers view. The Layers tab shows how many layers the formula has. |
| **Insert at selection** | The quick-insert box (below). |
| **Waves** | Show a small waveform on every row (Tree tab only). |
| **Mutate selection** | Mutate just the selected part (Ctrl+M does the same). |

![Waves: a thumbnail of each node's output](images/37_tree_thumbnails.png)

*With **Waves** on, every row shows what that part of the formula outputs at the current frame. Thumbnails follow the frame slider and playing notes.*

A collapsed row summarises its inputs as chips, so long formulas stay compact:

![The fold row collapsed](images/36_tree_collapsed.png)

### Selecting

- **Click** a row or a chip to select it. Selecting changes what the views and the Inspector show. It changes what you hear only when Hear selection is on.
- **Up** and **Down** move through rows and chips in order.
- **Left** folds the selected row, or moves to its parent if it's already folded or has no inputs.
- **Right** unfolds the selected row, or moves to its first input.

### Dropping blocks: wrap, replace, fill

When you drop a palette block on a row or chip, or click a block in the palette while something is selected:

| What you drop | Onto a filled node | Onto an empty slot |
| --- | --- | --- |
| A **function** or **operator** (fold, sine, +, ...) | **Wraps** it: the node becomes the block's first input. | **Fills** the slot. |
| A **value** (a number, a variable, a parameter) | **Replaces** it. | **Fills** the slot. |
| A **saved block** with a `_` in it | Wraps it (fills the first `_`). | Fills the slot. |
| A function, operator or saved block with **Alt** held | **Replaces** it instead of wrapping. (Values always replace.) | Fills the slot. |

While you drag, the target is outlined in amber and a bubble says what will happen: **Wrap in softclip()**, **Replace with 0.5**, **Fill with triangle()**.

![Dropping a value on a node replaces it](images/30_tree_drop_replace.png)

![Dropping onto an empty slot fills it](images/31_tree_drop_fill.png)

The tree scrolls by itself when you drag near its top or bottom edge.

### Dragging one node onto another

Drag any row (or chip) and drop it on another:

- Onto an **empty slot**: the node **moves** there. Its old place becomes empty.
- With **Ctrl** held: a **copy** replaces the target.
- Onto any other node: a menu offers every way to combine them:

![The menu after dropping a node onto another](images/32_tree_node_drop_menu.png)

| Item | Result |
| --- | --- |
| **Swap** | The two parts change places. |
| **Replace with copy** | The target becomes a copy of the dragged part. |
| **Put inside** *name* | The dragged function becomes the target's parent: the target goes into the dragged node's first empty input. Greyed out if the dragged node has no empty input, or if one contains the other. |
| **Morph** *target* → *dragged* | `morph(target, dragged)`: the target at the first frame, the dragged part at the last. |
| **Blend (knob)** | `mix(target, dragged, blend1)` with a new knob, **blend1**, set halfway. |
| **Add** | `target + dragged`. |
| **Multiply (ring)** | `target * dragged`: ring modulation. |

The four combining commands use a **copy** of the dragged part, so the original stays where it was. You can't move a node into its own branch; the bubble says **Can't move into own branch**.

### The right-click menu

Right-click any row or chip:

![The tree's right-click menu](images/33_tree_context_menu.png)

| Item | When it appears | What it does |
| --- | --- | --- |
| **Edit as text (Enter)** | Always | Type a replacement for this part, in place. |
| **Bypass (Ctrl+B)** / **Turn back on** | Functions and operators | Switch the node off for now: it passes its first input through unchanged. Shown as `~` in the text. |
| **Unwrap** | Nodes with inputs | Remove the node and keep its first non-empty input. |
| **Open block (Ctrl+E)** | Sound blocks with math inside | Replace the block with the math inside it (see [section 13](#13-the-inspector)). |
| **Make parameter** | Numbers | Turn the number into a knob, keeping its value ([section 25](#25-parameters-knobs-automation-and-the-mod-wheel)). |
| **Automate** | Numbers, parameters and empty number inputs | Replace the value with a curve you draw across the wavetable, and open the Layers tab ([section 27](#automation-drawing-any-input-across-the-wavetable)). |
| **Copy formula (Ctrl+C)** | Always | Copy this part's text to the clipboard. |
| **Paste over (Ctrl+V)** | Always | Paste formula text from the clipboard here: wraps if the text has a `_`, replaces otherwise. |
| **Save as block...** | Always | Save this part to **My blocks**, under a name you type. |
| **Copy to new sketch** | Always | Start a new sketch with a copy of this part. |
| **Add layer** | Always | Open the Layers tab and add a blank layer around this node (instead of on top of the stack). |
| **Edit curve** | `curve` nodes | Show this curve in the Layers tab, ready to draw. |
| **Remove automation** | A `curve` that isn't a layer's strength | Put a number back: the curve's value at the current frame. |
| **Mutate... (Ctrl+M)** | Always | Mutate this part. |
| **Hear selection** | Always (ticked when on) | Toggle Hear selection. |
| **Expand** / **Collapse** | Rows with inputs | Show or fold the inputs. |
| **Sketch N** section | On a sketch's top node | **Morph formula to sketch**, **Blend formula with sketch**, **Swap with formula**, **Delete sketch** ([section 26](#26-sketches-a-second-formula-to-build-in)). |
| **Delete (Del)** | Always | Empty this slot. It keeps playing its default. |

On a number, the menu also offers **Make parameter** and **Automate**:

![The right-click menu on a number, with Make parameter and Automate](images/46_make_parameter_menu.png)

### Typing in the tree

**Edit in place.** Double-click a row or chip, or press **Enter** or **F2**, to type a replacement for it. Any formula is allowed: `0.8`, `sine(phase, 3)`, `saw() * 0.5`. **Enter** applies, **Escape** cancels, and clicking away applies. If the text has a mistake, the field turns red and the status line explains. The autocomplete menu from the formula bar works here too.

![Typing a new value in place](images/34_tree_inline_edit.png)

Double-clicking a `curve` node opens it in the Layers tab instead, because curves are drawn, not typed.

**Drag a number.** Drag a number (its row or chip) up or down to change it by 1 every 6 pixels. Hold **Shift** to step by 0.01 per pixel. You can press or let go of Shift mid-drag. Each drag is one undo step. Pressing or dragging a number doesn't select it, so the views keep showing what you had selected while you hear the number change; a plain click selects it. An empty slot whose default is a number (such as `cycles: 1` on `sine()`) drags from that default; if you let go on the default, it stays empty. Dragging sideways moves the node, as for any other node.

**Quick insert.** With the tree focused, just **start typing**. Your first character jumps into the **Insert at selection** box above the tree.

- Type a **name** (`fold`, `sweep`, `velocity`) and a list of matching blocks appears. **Up**, **Down** and **Tab** move through the list, **Enter** applies the highlighted one, and clicking an entry applies it.
- Type a **value or formula** (`0.5`, `sine(phase, 2)`) and press **Enter**: it replaces the selection.
- Use **`_` for the selection**: `_ * 2` doubles the selected part, `fold(_, 0.9)` folds it, `_ + sine(phase, 5)` adds a fifth harmonic to it.
- While you type a formula, the formula bar's [autocomplete](#editing-the-formula-as-text) completes each name after the first and shows a function's inputs inside its parentheses. **Enter** or **Tab** inserts the highlighted completion; press **Enter** again to insert the formula.
- **Escape** clears the box and returns to the tree.

Space is reserved for the Drone, so typing a space in the tree doesn't open quick insert.

### Other keys in the tree

| Key | Effect |
| --- | --- |
| **Delete** or **Backspace** | Empty the selected slot. |
| **Ctrl+B** | Bypass the selected node, or turn it back on. |
| **Ctrl+E** | Open the selected block. |
| **Ctrl+C** / **Ctrl+X** / **Ctrl+V** | Copy, cut (copy then empty) and paste over the selection. |

The clipboard gets the formula's text, and FD2 keeps the copied node too: pasting it back gives the node **whole**, each `drawn` node with its own copy of the drawing and each `curve` with its curve. A layer copied in the Layers view pastes here as well: it goes over the selection, which becomes the sound under it. Text copied from somewhere else (or edited) pastes as plain formula: a `drawn` node in it starts empty, and a `curve` starts full.

### Bypass

![fold bypassed: greyed out, labelled bypassed](images/35_tree_bypassed.png)

A bypassed node is greyed out, labelled *bypassed* and written `~fold(...)` in the formula text. It passes its first input straight through, so you can hear the difference a block makes without deleting it.

## 13. The Inspector

The **Selected** panel explains whatever is selected:

![The Inspector on fold](images/38_inspector_block.png)

- **The name** (in its category colour) and its **kind**: *Sound block: Shapers*, *Function: Functions*, *Operator*, *Number*, *Variable*, *Constant*, *Parameter* or *Empty slot*.
- **A description in sound terms**, the same text as the palette tooltip.
- **INPUTS**: every input, its current value (in blue) or its default (faint), and what it does.
- **INSIDE THE BOX**: the math a sound block is made of.
- **Warnings and notes** in yellow where they matter: a live variable's Poly/Mono behaviour, `harmonic` used in waveform mode, `phase` used in spectral mode, `dry` used outside a layer, FM in spectral mode. A curve shows its value at the current frame in its own units, how many points it has and its interpolation, plus its **Range** if it has one (e.g. *Range: 1 to 8, whole numbers*). A layer shows its blend mode.
- **scroll for more** appears when the text is longer than the panel. Use the mouse wheel.

![The Inspector on a live variable, with its Poly note](images/40_inspector_live_variable.png)

The buttons at the bottom change with the selection:

| Button | Appears for | What it does |
| --- | --- | --- |
| **Open block** | Sound blocks with math inside | Replaces the block with its math. It sounds exactly the same. |
| **Bypass** / **Turn on** | Functions and operators | The same as Ctrl+B. |
| **Unwrap** | Nodes with inputs | Removes the node and keeps its first input. |
| **Make parameter** | Numbers | Turns the number into a knob. |
| **Save...** | Anything except an empty slot | Saves the selection to My blocks. |

### Open the box

**Open block** (Ctrl+E) is the best way to learn how a block works. It replaces, for example, `fold(saw(), 0.6)` with the math inside: `sin(saw() * (1 + 0.6 * 7) * pi / 2)`. The sound doesn't change. Select the inner parts one by one and read the Inspector; press **Ctrl+Z** to get the block back.

![fold opened into its math](images/39_open_the_box.png)

Open block isn't offered for blocks with no plain math inside: the effects (`lpf`, `phaser`, ...) and `layer_fm`. A bypassed block must be turned back on before it can be opened.

## 14. The Parameters panel

Parameters are **named values with knobs**. Use one anywhere in the formula, turn its knob to change the sound live, and automate it from your DAW.

![Three parameters: drive, shimmer (which the mod wheel moves) and an unused p1](images/44_parameters.png)

- Each knob shows its **name** above and its **current value** below.
- A name in **faint grey** means the parameter isn't used in the formula. Its tooltip says **[unused]**.
- A **blue dot** means the mod wheel moves it. The tooltip says **[wheel]**.
- The tooltip also gives its range and its host slot, e.g. `drive: 0 to 1  (Param 1)`.
- **+ New** creates a parameter named `p1`, `p2`, ... with a range of 0 to 1 at 0.5.

| Gesture | Effect |
| --- | --- |
| Drag the knob up/down or left/right | Change the value. |
| Mouse wheel over the knob | Nudge the value. |
| Double-click the **name** | Rename it. |
| Drop the **WHEEL** chip on the knob | Let the mod wheel move it (+50%). |
| Right-click | The knob menu (below). |

![The parameter's right-click menu](images/45_parameter_menu.png)

| Item | What it does |
| --- | --- |
| **Rename...** | Change its name; the formula is updated everywhere it's used. Names may use letters, digits and `_`, and can't be a block or variable name. |
| **Set range...** | Set its minimum and maximum. The knob keeps the same value if it fits in the new range. |
| **Mod wheel** ▸ | How far the mod wheel pushes it: Off, +25%, +50%, +100%, -50%, -100% of its range. |
| **Insert at selection** | Put this parameter in the formula at the selection. |
| **Sweep in 3D view** | Make the 3D view's depth axis sweep this parameter. |
| **Remove** | Delete the parameter. Everywhere it's used, it becomes a plain number at its current value. |

See [section 25](#25-parameters-knobs-automation-and-the-mod-wheel) for how parameters connect to your DAW.

## 15. The status line and show-once tips

### The status line

The strip above the synth controls describes every action as it happens: *Wrapped saw() in fold.*, *Swapped them.*, *Curve updated*, *All 16 parameter slots in use*, *Can't use that: Missing ')'*. If something didn't do what you expected, look here first.

### Show-once tips

The first time a concept matters, FD2 shows a short tip card in the bottom-right corner (the welcome and shortcuts cards appear in the middle):

![The live variables tip, with its Switch to Mono button](images/07_tip_live_variables.png)

| Tip | Appears when |
| --- | --- |
| **FunctionDesigner2** (welcome) | FD2 opens for the first time. |
| **Live variables** | The formula first uses `note`, `velocity`, `env`, `lfo` or `wheel`. In Poly mode it offers **Switch to Mono**. |
| **Frame-dependent formula** | Frames first differ from each other. |
| **Spectral mode** | You first switch to Spectral. |
| **Hear selection** | You first turn on Hear selection. |
| **Parameters** | You first make a parameter. |
| **Drawn harmonics** | You first add a drawn node. |
| **Block opened** | You first open a block. |
| **Safe output off** | You first switch Safe output off. |
| **Sketches** | You first make a sketch. |
| **Mutate** | You first open Mutate. |
| **Layers** | You first add a layer or open the Layers tab. |
| **Keyboard shortcuts** | Only from the **?** menu. |

**Got it** (or **Escape**) closes a tip for good. **Turn tips off** turns them all off. Tips are remembered for you as a user, across sessions and across every FD2 instance. **? > Reset tips** brings them all back.

## 16. The synth controls: Synth, Voice and FX tabs

The strip at the bottom holds the synth's own settings. Pick a tab on its left: **Synth**, **Voice** or **FX**. An amber dot on **Voice** or **FX** means something on that tab is active, such as the filter, sub, unison, mono mode, glide, an octave shift or any effect with its mix up.

### Working with the knobs

| Gesture | Effect |
| --- | --- |
| Drag up/down or left/right | Turn the knob. |
| Hold **Ctrl** or **Alt** while dragging | Speed-sensitive dragging: move slowly for fine changes. |
| Mouse wheel | Nudge the knob. |
| Click the value under the knob | Type a value. Units are understood: `250 ms`, `1.2 kHz`, `50%`. |
| Right-click an FX or filter knob | The frame route menu ([section 28](#28-effects-and-the-frame-position)). |
| Hover | A tooltip says exactly what the knob does. |

Every knob is a host parameter: your DAW can automate it, and it's saved with your project and with patches. See [section 35](#35-host-daw-parameters) for the full list with ranges.

### The Synth tab

![The Synth tab](images/73_synth_tab.png)

| Group | Controls | What they do |
| --- | --- | --- |
| **Amp envelope** | Attack, Decay, Sustain, Release | The volume shape of every note. Defaults: 5 ms, 250 ms, 80%, 300 ms. |
| **Mod envelope** | Attack, Decay, Sustain, Release, plus the **ENV** chip | A second envelope for modulation. Drag **ENV** onto the frame slider, or use `env` in the formula. Defaults: 800 ms, 1.00 s, 50%, 500 ms. |
| **LFO** | Rate (0.02 to 20 Hz), shape (Sine, Triangle, Saw Up, Square, Saw Down, S&H), **Retrig**, plus the **LFO** chip | A slow oscillator for movement. With Retrig on (the default), it restarts with each note; off, it runs freely. |
| **Frame mod** | Env, LFO, Vel, Note, Wheel, plus the **VEL**, **NOTE** and **WHEEL** chips | How far each source pushes the frame position, from -100% to +100%. See [section 23](#23-modulation-per-note-movement). |
| **Output** | Gain (-48 to +6 dB, default -9 dB), Width (0% mono to 200% wide) | The master level and stereo width. |

### The Voice tab

![The Voice tab](images/74_voice_tab.png)

| Group | Controls | What they do |
| --- | --- | --- |
| **Unison** | Voices (1 to 8), Detune (0 to 100 cents), Spread (stereo), Blend (side-voice level), Phase (0% punchy, 100% smooth), mode | Stacks detuned copies of each note. Modes: **Linear** (even spacing), **Super** (tight core, wide edges, like a supersaw), **Octave** (adds copies an octave up and down), **Fifth** (adds a fifth and an octave above). |
| **Voice** | Poly (voice limit, 1 to 16), Glide (0 to 2 s), Oct (-3 to +3 octaves), Fine (±100 cents), Bend (pitch-bend range, 1 to 24 semitones), Vel>Amp (velocity sensitivity), mode | Mode: **Poly** (polyphonic), **Mono Leg** (one voice, legato, last-note priority: envelopes don't restart when notes overlap), **Mono Ret** (one voice, envelopes restart on every note). Glide works in every mode. |
| **Sub** | Level, octave (-2, -1 or 0 octaves), shape (Sine, Triangle, Saw, Square) | A simple sub oscillator under each note. |
| **Filter** | Type (Off, LP 12, LP 24, HP 12, BP 12, Notch), Cutoff (20 Hz to 20 kHz), Reso, Drive, Env (mod envelope to cutoff), LFO (to cutoff), Key (keyboard tracking), plus a **FRAME** chip | A filter on each voice. Drag its **FRAME** chip onto Cutoff or Reso so each note's frame position moves it. |

### The FX tab

![The FX tab](images/75_fx_tab.png)

The effects run in this order, on the whole synth (all notes together): **Distortion → Chorus → Phaser → Delay → Reverb**.

| Group | Controls |
| --- | --- |
| **Frame →** | The **FRAME** chip and a list of frame routes. See [section 28](#28-effects-and-the-frame-position). |
| **Distortion** | Drive, Tone, Mix, and the mode: Off, Soft, Hard, Tube, Fold, Crush, Rectify. |
| **Chorus** | Mix, Rate (0.05 to 8 Hz), Depth, Feedbk, Delay (2 to 25 ms). |
| **Phaser** | Mix, Rate, Depth, Feedbk (bipolar), Freq (100 Hz to 4 kHz). |
| **Delay** | Mix, Time (10 to 1500 ms), Feedbk, Tone, **Ping-Pong** (bounce echoes between left and right). |
| **Reverb** | Mix, Size, Damp, Width. |

Every effect starts with its Mix at 0% (Distortion starts Off), so a new sound is dry until you add effects.

## 17. The on-screen keyboard and the Drone

![The keyboard with notes held](images/84_keyboard.png)

- **Click** a key to play it. Where you click on the key sets the velocity: lower on the key is louder. **Drag** across keys to slide from note to note.
- The keyboard spans **C0 to C7** (MIDI notes 24 to 108). Note names follow Ableton's convention, where middle C (MIDI 60) is **C3**.
- Notes from your MIDI keyboard or DAW light up here too.
- The computer keyboard doesn't play notes, because typing goes to the tree's quick insert. Use a MIDI keyboard, click the on-screen keys, or use the Drone.

FD2 responds to MIDI notes and velocity, **pitch bend** (range set by **Bend** on the Voice tab), the **mod wheel** (CC 1) and the **sustain pedal** (CC 64).

### The Drone

![The top bar with the Drone holding G3](images/83_drone_on.png)

The **Drone** button (or **Space** in the standalone app) holds a note so you can keep both hands on the mouse.

- Turning it on holds **the last note you played**, at the velocity you played it. Before you've played anything, that's C3 (middle C).
- While it's on, playing another key **moves** the drone to that key, and the new note keeps sounding after you let go.
- Turning it off releases the note (or leaves it to your finger if you're still holding that key).
- The button always names the note it holds, or would hold.

In the standalone app, Space works whenever the FD2 window has keyboard focus and you aren't typing in a text field. When running as a plugin inside a DAW, Space is passed through to the DAW so its play/stop shortcut keeps working; use the **Drone** button instead.

## 18. Arranging the window: splitters and folding panels

### Resizing panels

Thin bars with three dots (**···**) sit between the main panels. Drag one to resize; **double-click** it to go back to the automatic size.

| Splitter | Sets |
| --- | --- |
| Under the Harmonics strip | The Harmonics strip's height. |
| Under the Phase strip | The Phase strip's height. |
| Under the wave view | How the window is shared between the top row (harmonics, phases, wave) and the middle row (palette, tree, Inspector). |

In the Layers view, each lane can be made taller too ([section 27](#27-layers-across-the-wavetable)).

### Folding panels to save space

![Synth controls and keyboard folded to one bar; formula bar folded to one line](images/85_panels_folded.png)

| Panel | Fold it | Bring it back |
| --- | --- | --- |
| **Formula bar** | Click its arrow (one compact line), or right-click > **Hide** | Click the arrow again, or **Menu > Show > Formula bar** |
| **Synth controls** | Click the thin strip along its left edge | Click the **SYNTH CONTROLS** bar |
| **Keyboard** | Click the thin strip along its left edge | Click the **KEYBOARD** bar |
| **Phase strip** | Click its **Phase** title | Click its bar |

When the synth controls and the keyboard are both folded, they share one bar. Everything you fold goes to the tree, which gets taller.

![The formula bar hidden and the keyboard open](images/86_formula_hidden.png)

### Your layout is remembered

The splitter sizes, the folded panels, the open tab (Tree or Layers), the harmonics grid and scroll position, the Layers view's snap, smoothing and new-layer settings, the theme, its colours, the UI size and the window size are **your preferences, not part of a sound**. They're saved when you close the FD2 window (or quit the Standalone app), and every new FD2 window opens with them. They aren't stored in patches or DAW projects.

At narrow sizes FD2 adapts: the top bar shortens **Hear selection** to **Hear sel.**, the palette tiles become icons, and the synth groups shrink to fit.

![FD2 at its minimum size, 1100 × 760](images/87_minimum_size.png)

---

# Part 3: Sound design in depth

## 19. Writing formulas by hand

You never have to type a formula: the palette and the tree build it for you. But typing is often quicker, and every formula you see can be typed back in. This section is the complete syntax.

### Numbers, names and calls

| You write | Meaning |
| --- | --- |
| `0.5`, `.25`, `3`, `1e-3`, `2.5E2` | Numbers. `1e-3` is 0.001. (`2e` on its own is `2 * e`, because an exponent needs digits after it.) |
| `phase`, `frame`, `harmonic`, ... | Variables ([table below](#variables-and-constants)). |
| `pi`, `tau`, `e` | Constants: 3.14159..., 6.28318... (one full turn) and 2.71828.... |
| `saw()`, `fold(saw(), 0.6)` | A block or function. Leave inputs out and they're empty, playing their defaults: `saw()` is `saw(_, _)`. |
| `sine(_, 3)` | `_` is an explicit empty slot. Here it means "default phase, 3 cycles". |
| `~fold(saw())` | `~` bypasses a block or operator: it passes its first input through. |
| `drive`, `width`, `cutoff2` | **Any other name is a parameter.** It gets a knob straight away, if one of the 16 slots is free. |

### Operators, from loosest to tightest

| Precedence | Operators | Meaning |
| --- | --- | --- |
| 1 | `a \|\| b` | or: 1 if either is not 0 |
| 2 | `a && b` | and: 1 if both are not 0 |
| 3 | `<` `>` `<=` `>=` `==` `!=` | comparisons: 1 where true, 0 where false |
| 4 | `+` `-` | add, subtract |
| 5 | `*` `/` `%` | multiply, divide (dividing by zero gives 0), wrap (`a % b` wraps a into 0 to b) |
| 6 | `-x` `!x` `~x` | negate, not, bypass |
| 7 | `a ^ b` (or `a ** b`) | power (right to left: `2^3^2` is `2^9`) |

Use brackets to group: `(saw() + sine()) * 0.5`.

**Implicit multiplication**: `2 phase`, `2pi`, `0.5 sine()` and `(a)(b)` all multiply.

**Pasted symbols**: `×`, `÷` and `−` are understood, so you can paste formulas back from the tree's labels.

**Common mistakes** and what FD2 says:

| Mistake | Message |
| --- | --- |
| `a = b` | *Use == to compare (a single = is not allowed)* |
| `fold(saw(), 0.6` | *Expected ',' or ')' in fold(...)* or *Missing ')' for fold* |
| `sine(phase, 2, 3, 4)` | *sine takes 2 inputs: sine(phase, cycles)* |
| `foo(1)` | *Unknown function 'foo'* |
| `()` | *Empty parentheses* |
| `fold(saw()))` | *Unmatched ')'* |

### Variables and constants

| Variable | Range | Meaning |
| --- | --- | --- |
| `phase` (or `x`) | 0 to 1 | Position within one cycle. In spectral mode it spans the harmonics instead (0 to 1 across them). |
| `frame` (or `z`) | 0 to 1 | Position across the wavetable (first frame to last). |
| `harmonic` | 1, 2, 3, ... | Spectral mode: the harmonic being worked out. In waveform mode it's always 1. |
| `drawn` | — | Harmonics you draw. Each `drawn` node has its own drawing ([section 21](#21-drawing-harmonics-and-phases)). |
| `curve` | 0 to 1 | A curve you draw across the wavetable. Each `curve` node has its own ([section 27](#27-layers-across-the-wavetable)). |
| `dry` | — | Inside a layer's wave input: the sound under the layer. 0 anywhere else. |
| `rand` | -1 to 1 | A fixed random value for each point of the wave: noise. It's the same every time the table renders. |
| `note` | MIDI note | The note being played (60 = middle C). Live. |
| `velocity` | 0 to 1 | How hard the note was played. Live. |
| `env` | 0 to 1 | The mod envelope. Live. |
| `lfo` | -1 to 1 | The LFO. Live. |
| `wheel` | 0 to 1 | The mod wheel. Live. |
| `pi`, `tau`, `e` | constants | 3.14159..., 6.28318..., 2.71828.... |

`x` and `z` are shorthands: FD2 reads them as `phase` and `frame`, and writes them back under those names.

The live variables follow **one lead voice**: see [section 24](#24-live-variables-and-mono-mode).

### Reserved names

Block names, function names, variable names (including `x` and `z`) and `_` can't be used as parameter names. `curve` and `dry` became reserved when layers were added, so an older sound with a parameter called `curve` or `dry` reads it as the variable instead.

### Typing tips

- Type into the **formula bar** to change everything, or **edit in place** in the tree to change one part.
- In quick insert, `_` stands for the selection: `fold(_, 0.9)` folds whatever is selected.
- If a formula gets long, select a part and press **Ctrl+C**: you get just that part's text.

## 20. Waveform mode and spectral mode

### Waveform mode

In **Waveform** mode the formula is the wave itself: FD2 works out its value at 2048 points of the cycle (`phase` from 0 to 1) for every frame. Start from an oscillator, then shape, combine and move it.

Some waveform formulas to try:

| Formula | Sound |
| --- | --- |
| `sine() + 0.5 * sine(phase, 2) + 0.33 * sine(phase, 3)` | Additive: three harmonics. |
| `fold(saw(), 0.7)` | Bright, metallic folded saw. |
| `sine(fm(phase, sine(_, 3), 0.4))` | FM bell. |
| `saw(sync(phase, 3.5))` | Hard-sync tear. |
| `square(_, _, 0.1)` | Thin, nasal pulse. |
| `ring(saw(), sine(phase, 7))` | Ring-modulated metallic tone. |
| `crush(sine(), 3)` | Lo-fi steps. |
| `rectify(sine())` | An octave up, with even harmonics. |

### Spectral mode

In **Spectral** mode the formula answers a different question: **how loud is each harmonic?** FD2 works out the formula once per harmonic, with `harmonic` set to 1, 2, 3 and so on, and builds the wave from those levels. This is often the most direct way to think about tone: *bright* means loud high harmonics, *hollow* means missing even harmonics, a *vowel* is a bump in the middle.

![Spectral mode: the Vowel template's two formants](images/70_spectral_mode.png)

The spectral blocks:

| Block | Example | Meaning |
| --- | --- | --- |
| `falloff(power)` | `falloff(1)` | 1/harmonic^power: 1 is saw-like, 2 is soft and dark, 0.5 is very bright. |
| `lowpass(cutoff, slope)` | `falloff(1) * lowpass(12)` | Keep harmonics below the cutoff harmonic. |
| `highpass(cutoff, slope)` | `falloff(1) * highpass(6)` | Remove harmonics below the cutoff harmonic. |
| `formant(center, width)` | `formant(8, 3)` | A bump around one harmonic, like a vowel or an instrument body. |
| `hollow(amount)` | `hollow() * falloff(1)` | Remove even harmonics: a square or clarinet. |

They combine by **multiplying** (shaping a spectrum) and **adding** (stacking spectra): `falloff(1) * (0.3 + formant(6, 2) + formant(14, 3))` is a saw with two vowel bumps.

You can also write spectra with plain maths: `1 / harmonic` (saw), `odd(harmonic) / harmonic` (square), `odd(harmonic) / harmonic ^ 2` (triangle-like), `harmonic == 3` (only the 3rd harmonic), `abs(noise(harmonic + 7))` (a random spectrum).

**Things to know about spectral mode:**

- The Harmonics strip plots the formula directly: bar *h* is its value for `harmonic` = *h*, in proportion to the loudest bar ([Formula bars in Spectral mode](#formula-bars-in-spectral-mode)).
- Oscillator and shaper blocks still work, but they're computed per harmonic and rarely do what you expect. The Inspector warns when `phase` is used in spectral mode.
- A negative level flips that harmonic's phase by 180°.
- **FM layers have no effect** in spectral mode (the Inspector and status line say so), and the Layers view offers spectral shapes instead of waves.
- The effect blocks (`lpf` and so on) scale the harmonic levels instead of filtering a wave.
- Phases come from drawn nodes ([section 21](#21-drawing-harmonics-and-phases)); otherwise every harmonic starts at 0°.

Switching mode keeps the formula as it is; it only changes what the formula means. To go back, switch modes again or press Ctrl+Z.

## 21. Drawing harmonics and phases

A `drawn` node is a set of harmonic levels and phases, for harmonics 1 to 512, that you draw by hand. It's part of the formula like any other variable, so you can fold it, layer it, morph it or mutate it.

![Drawing in spectral mode with the Draw your own template](images/71_spectral_drawn.png)

**Three ways to get a drawn node:**

1. Click the Harmonics strip while no drawn node is selected, and choose **Draw New** or **Copy Harmonics** ([section 9](#starting-a-drawing)).
2. Drag **drawn** from the palette's **Variables** group into the tree.
3. Use **Menu > New from template > Spectral > Draw your own (spectral)**, or **+ Layer**, then **Choose source > Drawn harmonics** in the Layers tab.

**Drawing:** select the drawn node, so the strips show **drawn (this node)**, then drag in the Harmonics strip for levels or the Phase strip for phases. Each stroke is one undo step. Right-click for the harmonic editor commands ([section 9](#the-harmonic-editor-menu)).

**What a drawing means:**

- In **waveform mode**, a drawn node is the wave made by adding those harmonics: harmonic h at its level and its phase.
- In **spectral mode**, it's the levels themselves, so `drawn * falloff(0.5)` tilts your drawing darker. Its phases are used when the spectrum becomes a wave; where several drawn nodes play the same harmonic, the loudest one's phase wins.

**Each drawn node is independent.** `morph(drawn, drawn)` holds two separate drawings and morphs from the first (at frame 0) to the second (at the last frame). Copies made by Ctrl+C and Ctrl+V, Ctrl-drag, Copy to new sketch or Mutate start with the same drawing and change independently afterwards. Formula text from elsewhere doesn't carry a drawing.

**A drawing is the same at every frame.** To make drawn harmonics change across the wavetable, use `morph(drawn, drawn)`, `mix(drawn, drawn, sweep())`, or put the drawn node in a layer with a curve ([section 27](#27-layers-across-the-wavetable)).

## 22. Making the sound move across the wavetable

A static wave is one sound. A wavetable that **changes across its frames** can evolve while a note plays. Anything that depends on `frame` changes across the wavetable.

### The Motion blocks

| Block | Shape across the wavetable | Example |
| --- | --- | --- |
| `sweep(from, to, skew)` | From `from` to `to`. A skew below 0.5 surges early; above 0.5 it surges late. | `fold(saw(), sweep(0, 1))` |
| `peak(base, apex, center, width)` | Rises to `apex` around `center` and back down. Swap base and apex for a dip. | `lpf(saw(), peak(0.2, 0.7, 0.5, 0.2))` |
| `fade(from, to, start, end)` | Holds `from`, moves to `to` between `start` and `end`, then holds. Changes only part of the wavetable. | `mix(saw(), square(), fade(0, 1, 0.6, 0.8))` |
| `wobble(center, depth, speed)` | Swings up and down `speed` times across the wavetable. | `square(_, _, wobble(0.5, 0.3, 3))` |
| `morph(a, b)` | `a` at the first frame, `b` at the last. | `morph(sine(), fold(saw(), 0.8))` |

You can also use `frame` directly: `sine(phase, 1 + frame * 7)`, `saw() * (1 - frame)`, `if(frame < 0.5, saw(), square())`.

A **curve** node is a hand-drawn motion: `fold(saw(), curve)` folds as much as your drawing says at each frame. The quickest way to make one is to right-click a number in the tree and choose **Automate**; draw it in the Layers tab ([section 27](#automation-drawing-any-input-across-the-wavetable)).

### Checking the motion

- Drag the **frame slider** and listen.
- Click **3D** to see every frame at once.
- With **Waves** on in the tree, every row's thumbnail follows the frame slider.
- The Harmonics strip shows the harmonics at the frame you're on.

When frames first differ, the **Frame-dependent formula** tip appears, suggesting the frame slider and the ENV and LFO chips.

## 23. Modulation: per-note movement

The frame slider sets one position for every note. To make **each note** move through the wavetable on its own, add modulation to the frame position. Each voice works out its own frame position like this:

> **frame position** = slider + Env × *mod envelope* + LFO × *LFO* ÷ 2 + Vel × *velocity* + Note × (*note* − 60) ÷ 48 + Wheel × *mod wheel*, limited to 0..1

The Env, LFO, Vel, Note and Wheel amounts are the five **Frame mod** knobs on the Synth tab, each from -100% to +100%.

**The quick way:** drag a chip onto the frame slider.

![Dragging ENV onto the frame slider: the slider lights up](images/79_frame_slider_drop.png)

| Chip | Source | Typical use |
| --- | --- | --- |
| **ENV** (Mod envelope group) | The mod envelope, 0 to 1 per note | Notes that evolve as they're held. |
| **LFO** (LFO group) | The LFO, -1 to 1 (it moves the frame by half the amount either way) | Wobbling, vibrato-like timbre movement. |
| **VEL** (Frame mod group) | Velocity, 0 to 1 | Harder notes reach further into the table. |
| **NOTE** | Distance from middle C; four octaves up adds the full amount | Higher notes use different frames (keytracking). |
| **WHEEL** | The mod wheel, 0 to 1 (shared by all notes) | Morph through the table by hand while playing. |

Dropping a chip sets that source's amount to +50% if it was at 0, and the status line confirms it, e.g. *Mod envelope assigned to frame*. Fine-tune it, or turn it negative, with its **Frame mod** knob. Set the knob back to 0% to remove it.

**Watching it:** while notes play, an amber triangle on the frame slider and the **FRAME** label show the newest note's frame position. The harmonics, the wave view, the Layers ruler and the Mutate tiles all follow it too.

The mod envelope's **Attack**, **Decay**, **Sustain** and **Release** set how a note travels through the wavetable. A slow attack with sustain at 100% sweeps once and stays at the end; a short attack, decay and low sustain gives a pluck that falls back.

> **Why not modulate parameters per note?** Parameters reshape the one wavetable that all notes share, so a per-note envelope can't move a parameter for one note alone. Per-note sources move the frame position instead. Global sources (the mod wheel and DAW automation) can move parameters ([section 25](#25-parameters-knobs-automation-and-the-mod-wheel)). Live variables are the third option ([section 24](#24-live-variables-and-mono-mode)).

## 24. Live variables and Mono mode

Five variables bring what you're playing straight into the formula: **`note`**, **`velocity`**, **`env`** (the mod envelope), **`lfo`** and **`wheel`**. For example:

- `fold(saw(), velocity)`: harder notes fold more.
- `lpf(saw(), 0.3 + env * 0.5)`: a filter envelope inside the wavetable.
- `sine(phase, 1 + round(lfo * 3 + 3))`: the LFO steps through harmonics.
- `saw() * (1 - (note - 36) / 72)`: lower notes are louder.

**The catch: one wavetable for every note.** FD2 renders one table that all notes share, so live variables follow **one lead voice**:

- In **Mono** mode (Voice tab: **Mono Leg** or **Mono Ret**), that's exactly the note you hear. Everything is precise.
- In **Poly** mode, it's the **newest note**, and every note that's held shares it. Play a chord and all its notes take the last note's velocity and envelope.

FD2 reminds you of this in several places: the **Live variables** tip (with a **Switch to Mono** button in Poly), a yellow note in the Inspector, and the **live readout** in the wave view:

![The live readout in Mono mode](images/81_live_readout.png)

*`live: vel 0.80 (mono)`: the formula uses velocity, the note that's playing has 0.80, and FD2 is in Mono mode.*

The table re-renders as the values change (FD2 checks every few milliseconds and re-renders at most about every 15 ms, crossfading smoothly). That uses some CPU while notes play. `wheel` is shared by all notes anyway, and the `lfo` follows the lead voice only when **Retrig** is on; otherwise it's one free-running LFO.

**For per-note movement in Poly mode**, build the change along `frame` (e.g. `fold(saw(), frame)`) and route ENV or VEL to the frame position ([section 23](#23-modulation-per-note-movement)). Every voice has its own frame position.

## 25. Parameters, knobs, automation and the mod wheel

### Making a parameter

| Way | Result |
| --- | --- |
| Right-click a number in the tree > **Make parameter** (or the Inspector's **Make parameter**) | The number becomes a parameter named `p1`, `p2`, ..., with the same value and a sensible range around it. |
| Type a new name in a formula, e.g. `fold(saw(), drive)` | `drive` becomes a parameter with range 0 to 1, at 0.5. |
| **+ New** in the Parameters panel (or **+ new** in the palette's Parameters group) | A parameter `p1`... with range 0 to 1, at 0.5, ready to drag into the formula. |
| Mutate's **Blend with knob**, or the tree's **Blend (knob)** drop | A parameter `blend1`... at 0.5. |

The range that **Make parameter** chooses:

| The number is | Range |
| --- | --- |
| between 0 and 1 | 0 to 1 |
| above 1 | 0 to about twice the number, rounded to a tidy value |
| between -1 and 0 | -1 to 1 |
| below -1 | symmetric around 0, about twice its size |

Change it with right-click > **Set range...**.

### Parameters in your DAW

FD2 has a fixed pool of **16 host parameters**, **Param 1** to **Param 16**. Your named parameters are bound to them in the order they're created: the knob's tooltip says which slot each one uses. DAWs expect a fixed parameter list, so your DAW shows "Param 3" while FD2 shows "drive". Automating Param 3 moves `drive`, from its minimum (automation at 0) to its maximum (automation at 1).

When all 16 are in use, FD2 says **All 16 parameter slots in use**, and a newly typed name plays as 0 (the tree shows *(no free slot: 0)*). Remove unused parameters to free slots; faint names in the panel are unused.

Each parameter change re-renders the wavetable. Moving a knob or automation re-renders up to about 30 times a second, so very fast sweeps can sound slightly stepped.

### The mod wheel

The mod wheel can move parameters, because it's shared by all notes:

- Drop the **WHEEL** chip (Synth tab, Frame mod group) onto a parameter knob: the wheel moves it by +50% of its range.
- Or right-click the knob > **Mod wheel** > Off, +25%, +50%, +100%, -50% or -100%.

A knob the wheel moves has a **blue dot**. Dropping ENV, LFO, VEL or NOTE on a knob is refused (*Parameters accept the mod wheel only*), for the reason given at the end of [section 23](#23-modulation-per-note-movement).

### Removing a parameter

Right-click > **Remove** replaces it with a plain number at its current value everywhere it's used, then frees its slot.

### Automating a parameter across the wavetable

Right-click a parameter in the tree > **Automate** to replace that use of it with a curve drawn across the wavetable. The curve's range is the knob's range and starts flat at the knob's value. This is not DAW automation: it changes how the frames differ from each other, not how a knob moves over time ([section 27](#automation-drawing-any-input-across-the-wavetable)).

## 26. Sketches: a second formula to build in

A **sketch** is an extra formula below your main one that **you don't hear**. Use it to build or mutate a second sound next to your first, then combine the two.

![A sketch below the formula; selecting it shows it in the views and the formula bar](images/41_sketches.png)

### Making a sketch

- Drag a palette block, or a node from the tree, onto the dashed **+ New sketch** area or the empty space below the tree. The bubble says **Start a new sketch** or **Copy into a new sketch**.
- Right-click a node > **Copy to new sketch**.
- Click **+ New sketch** (or the blank space below it), then press **Ctrl+V**, or right-click > **Paste**, to start a sketch from what you copied.
- In Mutate, **Keep as sketch** saves the chosen variation as a sketch.

![Dropping a block below the tree starts a new sketch](images/43_new_sketch_drop.png)

Clicking **+ New sketch** de-selects the node in the tree only. The node you had selected still plays and plots. Click any node, or press **Up**, to go back.

![With New sketch selected, right-click offers Paste](images/43b_new_sketch_paste.png)

### Working with sketches

- Sketches appear under headers **SKETCH 1**, **SKETCH 2**, ... (marked *muted*), below **FORMULA** (*output*).
- Selecting anything inside a sketch shows it in the wave view and harmonics, and the formula bar switches to that sketch (labelled **SKETCH n** in blue).
- **Hear selection** lets you hear a sketch (or part of one).
- **Mutate** works on whichever tree holds the selection, so you can mutate a sketch without touching your sound.
- Sketches are saved with the sound (in patches and projects) and are part of undo.
- A sketch that becomes completely empty is removed.

### Combining a sketch with the formula

Drag the sketch's top row (or its header) onto the formula's top row for the node-drop menu: **Morph**, **Blend (knob)**, **Add**, **Multiply (ring)**, **Swap** or **Replace with copy**. Or right-click the sketch's top row:

![A sketch's right-click menu](images/42_sketch_menu.png)

| Item | Result |
| --- | --- |
| **Morph formula to sketch** | `morph(formula, sketch)`: your sound at the first frame, the sketch at the last. |
| **Blend formula with sketch** | `mix(formula, sketch, blend1)` with a new knob. |
| **Swap with formula** | The sketch becomes what you hear; your old formula becomes the sketch. |
| **Delete sketch** | Removes it (undoable). |

Combining uses a copy of the sketch, so the sketch stays available for more experiments.

## 27. Layers across the wavetable

**Layers** put something on your sound only where you want it across the wavetable, with a strength you **draw as a curve**. Typical uses:

- "The 2nd harmonic at the start, the 5th in the middle, the 7th at the end."
- "Add the 4th harmonic at the start and the end but not in the middle."
- "Fold the sound, but only from here on" (a dry/wet curve).

Layers are ordinary formula blocks: `layer_add(base, wave, strength)` adds `wave` to `base` as strongly as `strength` says at each frame. The strength is usually a `curve`. So undo, the tree, the formula text, Mutate, sketches, the 3D view, spectral mode and saving all work with layers, and layers combine with every other block. Open the **Layers** tab to edit them as lanes.

![The Layers tab with the Harmonic layers template](images/53_layers.png)

### The Layers view

![The Layers panel](images/54_layers_panel.png)

From top to bottom:

- **+ Layer** (adds a blank layer; right-click it for **New layers start**), **Snap** and **Smooth** buttons, beside a **ruler** from *first frame* to *last frame*. An amber marker shows the current frame (or the newest note's). **Click or drag the ruler** to move the frame slider.
- **BASE**: the sound under every layer. It says *base, under all layers*, or *full wavetable* when there are no layers yet. Click it to select the base. **Make layer** turns the base itself into a layer with its own curve (see below). While the base or the outermost layer is selected, the BASE row also has **Base only** and **Base + layers** buttons.
- **One lane per layer**, in the order they're applied: the first one is applied to the base, the next one on top of that, and so on.
- **AUTO lanes** below the layers, one for each [automated input](#automation-drawing-any-input-across-the-wavetable).

**Base only and Base + layers** choose what the wave view, harmonics and Inspector show (and what you hear with Hear selection on): the base alone, or the base with every layer applied. The lit one is the current choice.

![The BASE row with Base only lit, beside Base + layers and Make layer](images/54b_layers_base_buttons.png)

Each lane has:

| Part | What it is | Gestures |
| --- | --- | --- |
| **Mode chip** (Add, Subtract, Blend, Multiply, FM), coloured by mode | How the layer is applied. | Click for the blend mode menu. |
| **Source button** ("harmonic 5", "fold of your sound", "drawn harmonics"; **Choose source** while blank) | What the layer plays (its *source*). | Click for the source menu. Drop any block or tree node on it to make that the source. |
| **here: N%** | The strength at the current frame, plus *(muted)* when muted. A curve with its own range shows the value instead of a percentage. A non-curve strength shows its formula. | — |
| **Expand** (two small arrows) | Make the lane tall, or back to normal. | Click. |
| **M** | Mute (bypass) the layer. Lit yellow when muted. | Click. |
| **▲** / **▼** | Apply earlier or later. Order matters for Multiply and FM. | Click. |
| **✕** | Remove the layer; the sound under it stays. | Click. |
| **Curve area** | The strength across the wavetable: high is strong, low is off. The vertical line is the current frame. | Paint, drag dots, and so on (below). |

**Clicking a lane** selects its layer, so the Inspector explains it, the formula bar shows it, and **Delete** removes it. With Hear selection on, you then hear the sound up to and including that layer.

**Which layers are shown?** The view shows the stack of layers that holds the selection; if the selection isn't in one, it shows the first stack in the formula. The tab's label counts them: **Layers 3**.

### Adding layers: + Layer and the source menu

**+ Layer** adds a **blank layer** on top of the stack and selects it. A blank layer is an Add layer with an empty source, muted so it stays silent: its lane shows a dashed **Choose source** button and a **Drop source here** target. Give it a source in either of two ways:

- **Click Choose source** for the source menu below.
- **Drop anything on the lane**: any palette block (an oscillator, an operator, a number, a parameter...) or a node dragged from the tree (a copy; the original stays). Layers and their curves work on any formula, not just harmonics.

Either way the layer is unmuted, and its curve is kept.

![A blank layer, waiting for its source](images/90_layers_blank.png)

![The source menu](images/55_layers_add_menu.png)

| Item | What it plays |
| --- | --- |
| **Drawn harmonics** | A `drawn` source, selected straight away so you can draw it in the Harmonics strip. To type the harmonics instead, right-click the strip > **Enter Harmonics...** and type `9`, `2 5 7` or `1-6`. |
| **Wave** ▸ | Waveform mode: Saw, Square, Triangle, Saw an octave up, Random steps, Noise. Spectral mode: bright slope, dark slope, odd harmonics, a formant around harmonic 8, airy top. |
| **Effect (dry/wet)** ▸ | Waveform mode only. Fold (metallic), Saturate (warm), Clip (harsh), Bend thinner, Bend fatter, Bitcrush, Rectify. Each is a **Blend** layer of an effect on `dry`, so its curve is a dry/wet amount across the wavetable. |
| **Sketch** ▸ | One of your sketches, as a layer. |
| **Selection: ...** | A copy of the selected part of the formula (when the selection isn't a layer). |

FM and Multiply are blend modes, not sources: choose them on the layer's mode chip (below).

**New layers start** (right-click **+ Layer**, or the lane menu) sets where a new layer's curve starts: **Everywhere** (full, the default), **Around current frame** (a bump at the frame slider) or **Nowhere** (off, so you paint it in). This setting is remembered.

**Tip:** to put a harmonic exactly *here*, choose **New layers start > Around current frame**, move the frame slider, then add the layer.

The tree's right-click **Add layer** adds a blank layer around the node you clicked instead of on top of the stack.

**Drawing a layer's harmonics.** While a layer whose source is drawn harmonics is selected, the harmonic strips show and edit that drawing; there's no need to select the `drawn` node inside it. With the base selected instead (the **BASE** row, or **Base + layers**), drawing something new from the strips adds a new drawn-harmonics layer on top of the stack ([section 9](#starting-a-drawing)).

### Blend modes

![The blend mode menu](images/56_layers_mode_menu.png)

| Mode | Block | Math | What it does |
| --- | --- | --- | --- |
| **Add** (amber) | `layer_add` | base + wave × strength | Adds the layer where the curve is high. |
| **Subtract** (red) | `layer_sub` | base − wave × strength | Takes the layer away. Subtracting a harmonic your sound already has cancels it there. |
| **Blend** (blue) | `layer_mix` | base + (wave − base) × strength | Crossfades from your sound to the layer. With an effect on `dry`, it's a dry/wet control. |
| **Multiply** (pink) | `layer_ring` | base × (1 + (wave − 1) × strength) | Ring modulation, faded in by the strength. At strength 0 your sound is untouched. |
| **FM** (teal) | `layer_fm` | base played at phase + strength × depth × wave | Frequency modulation: bright, bell-like or growling sidebands. Has an extra **depth** input (default 0.2). Waveform mode only. |

Switching mode keeps the source and the curve. Dragging a layer block (`layer_ring` and so on) from the palette onto a lane's header also switches its mode.

**`dry` inside a layer** is the sound under that layer. `layer_mix(saw(), fold(dry, 0.7), curve)` crossfades from the saw to a folded saw as the curve rises. In an FM layer, `dry` as the modulator gives self-FM. Outside a layer's wave input, `dry` is 0 and the Inspector warns you.

![Every blend mode: a muted Add layer, two more Add layers, a Blend effect and an FM layer](images/58_layers_modes.png)

### Drawing a curve

| Gesture | Effect |
| --- | --- |
| **Drag** in the curve area | Paint freehand. Only the part you paint changes; the rest of the curve is kept. Values within 3% of the top or bottom snap to full or off. |
| **Shift**-drag | Draw a straight line from where you pressed. |
| Drag a **dot** | Move it (it can't pass its neighbours). |
| **Double-click** empty space | Add a dot. |
| **Double-click** a dot | Remove it. |
| **Ctrl**-drag (Cmd on a Mac) | **Erase**: every dot the stroke sweeps across goes, whatever its height. You don't need to trace the line. |
| **Ctrl**-click | Erase the dots under the eraser band. |
| Hold **Ctrl** while hovering | Shows the eraser band in red and turns the dots it would remove red. |
| **Delete** or **Backspace** with the mouse over a dot | Remove that dot (it's highlighted). Pressing again without moving the mouse does nothing, so a double tap can't delete the layer. |
| **Alt**-drag | Does the opposite of the Snap setting for this one stroke. |
| Drag the lane's **bottom edge** | Make it taller (up to 480 px). **Double-click** the edge to reset. A tall lane shows a scale: 0% to 100%, or the curve's own values. |

While you paint, draw a line or drag a dot, a readout beside the mouse gives the frame and the value, e.g. *frame 0.50 · 62%*.

The last dot of a curve always stays: a curve with no dots is full everywhere. Each stroke is one undo step, and a click that changes nothing leaves no undo step.

![The eraser: hold Ctrl over a lane; the band and the doomed dots turn red](images/62_layers_eraser.png)

### Snap and Smooth

**Snap** (the button reads **Snap off** or **Snap 8x4**) puts dots on a grid:

![The Snap menu](images/60_layers_snap_menu.png)

- **Snap to grid** turns it on or off. Picking a number of columns or steps turns it on too.
- **Columns**: 4, 8, 16 or 32 across the wavetable.
- **Value steps**: 2, 4, 5, 8 or 10 levels of strength (50%, 25%, 20%, 12%, 10%).
- With snap on, the grid is drawn in every lane; dragged dots, Shift lines and double-click dots land on it; and painting sets one dot per column edge that the stroke passes.
- Snapped dots are still joined by the curve's interpolation, so set the interpolation to **Steps** for staircase shapes.

![Snap 8x4 and a taller lane](images/59_layers_snap_tall.png)

**Smooth** (the button reads **Smooth off/low/med/high**) irons the wobble out of freehand strokes **as you paint**: Off, Low, Medium or High (a blur about 2, 5 or 12 frames wide on a 256-frame table). Smoothed strokes also need fewer dots. Snapped painting and Shift lines aren't smoothed.

![The Smooth menu](images/61_layers_smooth_menu.png)

Snap, Smooth and New layers start are remembered with your layout, not with sounds.

### The lane's right-click menu

![The lane menu](images/57_layers_lane_menu.png)

| Item | What it does |
| --- | --- |
| **Remove point (Del)** | Only when you right-click a dot: removes it. |
| **Interpolation** ▸ | How dots are joined, one choice per curve: **Steps** (hold until the next point), **Linear** (straight segments), **Smooth** (S-curve ease in/out), **Exponential** (slow rise, fast fall: fades sound even), **Logarithmic** (fast rise, slow fall). |
| **Smooth** ▸ | Low, Medium or High: smooths the curve as it is now and refits it with fewer dots. Repeat to smooth more. A Steps curve becomes Linear. |
| **Ready-made shapes** ▸ | **Full (everywhere)**, **Off (nowhere)**, **Fade in**, **Fade out**, **Start and end, not the middle**, **Middle only**, and four anchored at the frame slider: **Around here**, **Everywhere except here**, **From here on**, **Up to here** (the menu shows which frame "here" is). |
| **Invert** | Turn the curve upside down. |
| **Reverse** | Play the curve backwards across the wavetable. |
| **Range...** | Type the curve's **Min** and **Max**: what the bottom and top of the lane stand for ([below](#ranges-and-whole-numbers)). |
| **Whole numbers** (ticked when on) | Make the curve step between whole values. |
| **Copy curve** / **Paste curve** | Copy a curve between lanes, and between FD2 instances while your DAW (or the Standalone app) is running. The pasted shape takes the range of the lane you paste into. |
| **Apply to all layers** | Give every other layer this curve. Each keeps its own range. |
| **Blend mode** ▸ | The five modes. |
| **Change source** ▸ | The source menu. The curve stays. |
| **Convert to curve** | Only for a formula strength (below). |
| **Mute** / **Unmute**, **Apply earlier**, **Apply later**, **Select in tree** | The same as the lane's buttons. |
| **Select source in tree** | Select what the layer plays. |
| **Expand lane** | Taller lane (ticked when tall). |
| **New layers start** ▸ | Where new layers' curves start (see above). |
| **Copy layer (Ctrl+C)** / **Cut layer (Ctrl+X)** | Copy the layer (or copy it, then remove it): its blend mode, source and curve, with its own copy of any drawn harmonics. Not the sound under it. |
| **Paste layer (Ctrl+V)** | Paste a copied layer right after this one. A copied tree node pastes as a new Add layer playing it. |
| **Remove layer (Del)** | Remove it; the sound under it stays. |

An AUTO lane's menu has the same curve commands (without **Apply to all layers**), then **Select in tree**, **Expand lane** and **Remove automation (Del)**.

Right-clicking **BASE** offers **Select the base**, **Convert to layer** and **Paste layer** (the pasted layer is applied first, straight onto the base).

### Copying and pasting layers

Click a lane to select its layer, then press **Ctrl+C** to copy it, **Ctrl+X** to cut it, and **Ctrl+V** to paste (Cmd on a Mac), or use the lane's right-click menu. A copy keeps the blend mode, the source, the curve and the mute state, and its drawn harmonics are a copy of their own: drawing on the pasted layer doesn't change the original. A pasted layer goes right after the selected layer, or on top of the stack when none is selected.

The clipboard is shared with the formula tree. A copied layer pastes over the selected tree node (**Paste over**, Ctrl+V), so that node becomes the sound under it; a node copied in the tree pastes into the Layers view as a new Add layer playing it.

### Making the base a layer

**Make layer** on the BASE row (or right-click > **Convert to layer**) turns the base into a layer added onto silence, with its own curve: `layer_add(_, base, curve)`. Use it to choose where in the wavetable the original sound itself is heard, for example the fundamental only at the start.

### A strength that isn't a curve

A layer's strength can be any formula: a number, `sweep()`, a parameter, `velocity`. Such a lane shows the strength's shape as a **dashed line**, labelled *formula - click to convert to curve*. Click it, or use **Convert to curve**, to turn it into an editable curve with the same shape.

![A formula strength, shown dashed](images/63_layers_formula_strength.png)

### Automation: drawing any input across the wavetable

A `curve` can drive any input, not just a layer's strength: how far a wave folds, a filter's cutoff, the number of cycles. FD2 calls this **automation**. It changes how the frames of the wavetable differ, so you hear it by moving through the frames (the frame slider, or ENV, LFO and the rest routed to the frame position).

**To automate an input,** right-click a number, a parameter or an empty number input in the tree and choose **Automate**. FD2 puts a `curve` there, held flat at the old value, and opens the Layers tab. Nothing changes in the sound until you draw. You can also drop `curve` onto an input yourself.

![Three AUTO lanes below the base: sync ratio, cycles in whole steps, and lowpass cutoff, with the readout shown while a dot is dragged](images/64b_layers_automation.png)

*The **Automation lanes** template while a dot is dragged: the readout gives the frame and the value.*

Each automated input has its own lane below the layers, marked **AUTO** and named for what it drives, e.g. *sine › cycles*. An AUTO lane has:

| Part | What it does |
| --- | --- |
| The two **limits** beside the curve's top and bottom | The values the top and bottom of the lane stand for. |
| **here:** | The value at the current frame. |
| Expand arrows | Make the lane taller, as for a layer. |
| **✕** | **Remove automation**: put a number back (the value at the current frame). **Delete** does the same while the lane is selected and the mouse isn't over a dot. |
| The curve | Drawn with the same gestures as a layer's ([above](#drawing-a-curve)). Snap, Smooth and the right-click menu work too. |

![An AUTO lane's right-click menu](images/64c_layers_automation_menu.png)

A curve that drives the strength of a layer in some other stack also gets a lane while it is selected, without the **✕**.

### Ranges and whole numbers

A curve's **range** is what the bottom and top of its lane stand for. A layer's strength starts at 0% to 100%. **Automate** picks a range with room either side of the value:

| What you automate | Starting range |
| --- | --- |
| A number between 0 and 1 | 0 to 1 |
| A number above 1 | 0 to about twice the number, rounded up to a tidy value |
| A number between -1 and 0 | -1 to 1 |
| A number below -1 | Symmetric around 0, about twice its size |
| A parameter | The knob's range |
| A **cycles**, **count** or **bits** input | Whole numbers, from 1 to at least 8 |

Any curve can be given a range, a layer's strength included. A lane shows the limits when it is an AUTO lane or its range isn't 0% to 100%.

| To change a range | Do this |
| --- | --- |
| Drag a limit up or down | A 100-pixel drag moves it by the width of the range; hold **Shift** for a tenth of that. Whole-number limits move at least one step every 8 pixels (**Shift**: 20). It stops before the other limit. One undo step. |
| Double-click a limit | Type a new **Min** or **Max**. Typed past the other limit, the two swap. |
| Right-click > **Range...** | Type both. |

Changing a range keeps the values you drew; only values outside the new range are clipped to it. Something that isn't a number, or two equal limits, is refused with **Invalid range**.

With **Whole numbers** on (right-click the lane), the value steps from one whole number to the next, dots snap to whole numbers, and the lane draws a line at each one when there's room. It is on to begin with for **cycles**, **count** and **bits**.

In the tree, every curve shows a small picture of itself, and its right-click menu has **Add layer** and **Edit curve**, plus **Remove automation** when it isn't a layer's strength:

![Curves in the tree](images/68_tree_curves.png)

![A curve's right-click menu in the tree](images/69_tree_curve_menu.png)

A curve driving `fold`'s amount, as made by typing `fold(saw(), curve)`:

![A curve driving fold's amount gets an AUTO lane](images/64_layers_loose_curve.png)

### Dragging blocks and nodes into the Layers view

You can drag palette blocks, and nodes from the tree, straight into the Layers view. An amber line or outline shows where it will go, and a bubble says what will happen. A tree node is always copied; the original stays where it is. A **blank layer** takes any of them as its source, wherever you drop it on its lane (a layer block still changes its mode).

| You drag | Between lanes, or below the last | Onto a lane's header | Onto a lane's curve | Onto BASE |
| --- | --- | --- | --- | --- |
| An oscillator (waveform mode), `drawn`, `rand`, or a saved block without `_` | New **Add** layer | Replace its source | Replace its source | Replace the base |
| A shaper (waveform mode: fold, clip, ...), or a saved block with `_` | New **Blend** layer of it on `dry` (dry/wet) | Wrap its source | Wrap its source | Wrap the base |
| A spectral shape (spectral mode) | New **Add** layer (`falloff`, `formant`) or **Multiply** layer (`lowpass`, `highpass`, `hollow`) | Replace its source | Replace its source | Replace the base |
| A layer block (`layer_add`, ...) | New layer of that mode (harmonic 2) | Change its mode | Change its mode | New layer above the base |
| A motion block, `frame`, a parameter, or a live value (not `note`) | New **Add** layer playing it | Replace its source | **Drive its strength** with it | — |
| `curve` | — | Replace its source | Convert a formula strength to a curve | — |
| Any other block (an operator, a number, a math function...) or a tree node | New **Add** layer playing it | Replace its source | Replace its source | — |

Blocks for the other mode (an oscillator in spectral mode, a spectral shape in waveform mode) and `note` can't be dropped here.

![Dropping fold between two lanes adds a Blend layer there](images/65_layers_drop_between.png)

![Dropping sweep on a curve makes it drive the strength](images/66_layers_drop_strength.png)

Lane heights are kept while the FD2 window stays open, but not in the project.

## 28. Effects and the frame position

The frame position can drive effects in two ways: **effect blocks inside the formula**, which move per note, and **frame routes to the effects chain**, which are shared by all notes.

### Effect blocks in the formula

The **Effects** palette group holds six blocks that process each frame of the wavetable through its harmonics:

| Block | Inputs (defaults) | What it does |
| --- | --- | --- |
| `lpf` | input (`saw()`), cutoff (0.5), resonance (0.2) | Lowpass filter, 24 dB: darker below the cutoff. |
| `hpf` | input, cutoff, resonance | Highpass filter, 24 dB: thinner, brighter. |
| `bpf` | input, cutoff, resonance | Bandpass: a band around the cutoff, nasal and telephone-like. More resonance narrows it. |
| `notch` | input, cutoff, resonance | Cuts a narrow gap at the cutoff. |
| `phaser` | input, center (0.5), feedback (0.5), wet (1) | A few notches around the center, frozen in place. |
| `flanger` | input, time (0.5), feedback (0.5), wet (1) | A comb of evenly spaced notches. At time 1 it removes the odd harmonics (an octave up). |

**Cutoffs count harmonics.** A cutoff or center of 0 is the 1st harmonic, 0.5 is the 32nd and 1 is the 1024th; every 0.1 is one octave. Because the filters count harmonics, **they follow the pitch**, like a keytracked filter: `lpf(saw(), 0.5)` keeps 32 harmonics of every note.

**Plug `frame` in** and the effect sweeps across the wavetable: `lpf(saw(), frame)`, `phaser(saw(), frame)`, `flanger(saw(), frame)`. Route ENV to the frame position and **every note gets its own filter sweep**, because every voice has its own frame position. There's no extra audio cost: the sweep is baked into the wavetable.

![lpf(saw(), frame, 0.3) at frame 0.45: the harmonics above about the 22nd are gone](images/72_effect_blocks.png)

Notes:

- A control input such as cutoff is read once per frame, as its average over the cycle. Plugging `phase` into a cutoff therefore acts like 0.5.
- In spectral mode, the effects scale the harmonic levels.
- Chorus, delay and reverb have no block, because they need time to pass between cycles. They live in the effects chain and can be moved by frame routes instead.
- The distortion modes already exist as shaper blocks (`softclip`, `clip`, `fold`, `crush`, `rectify`), except the asymmetric Tube.

### Frame routes to the effects chain and filter

A **frame route** lets the frame position turn a knob on the FX tab, or the filter's Cutoff or Reso on the Voice tab. There are **4 routes**.

**To add one:** drag the blue **FRAME** chip onto an FX knob (from the **Frame →** group on the FX tab) or onto Cutoff or Reso (using the **FRAME** chip in the Voice tab's Filter group). Or **right-click a knob** and pick an amount:

![Right-clicking an FX knob: frame route amounts](images/77_knob_frame_menu.png)

The knob then moves by **amount × frame position**, starting from where the knob is set. At frame 0 you hear exactly the knob's setting; at frame 1 it has moved by the full amount (-100% to +100% of the knob's range).

![The FX tab with two routes: Rev Mix +60% and Chorus Depth -40%](images/76_fx_frame_routes.png)

- A routed knob shows an **inner blue ring** (how far frame 1 takes it) and a **dot** (where it is right now).
- The **Frame →** group lists every route: drag a route's bar left or right to set its amount (hold **Shift** for fine steps), **double-click** the bar for +50%, **right-click** it for preset amounts or **Remove**, and click **×** to remove the route.
- Routing the same knob again changes its amount; a fifth route is refused (*All 4 frame routes in use*).
- Routes work on every continuous FX knob, the master **Width**, and the filter's **Cutoff** and **Reso**.
- **The effects are shared by all notes**, so FX routes follow the **lead note's** frame position (the newest note), glide smoothly and hold their position after the notes stop so tails don't jump. Before any note has played, they follow the frame slider. The status line says *(lead note)*.
- **The filter is per voice**, so filter routes follow **each note's own** frame position. The status line says *(per note)*.

![A filter route on Cutoff (Voice tab)](images/78_voice_filter_route.png)

Routes are host parameters (**Frame Route 1 Target**, **Frame Route 1 Amount**, ...), so they're saved in patches and projects.

## 29. Importing audio as a wavetable

Any recording can become a wavetable: a synth one-shot, a sung note, a drum loop. FD2 cuts the audio into single cycles, one per frame, and puts them in the formula as a `sample()` block. From there it is a formula like any other: fold it, filter it, layer on top of it, mutate it, move through it with the frame slider and modulation.

FD2 reads WAV, AIFF, FLAC, Ogg Vorbis and MP3 files.

### Dragging a file onto the window

Drag an audio file from Explorer (or your DAW's file browser) onto the FD2 window. While you drag, a panel titled **Import** *file name* appears with one row per import mode:

| Row | Detail shown | Drop targets |
| --- | --- | --- |
| **Pitch average** | Constant pitch | one |
| **Pitch follow** | Varying pitch | one |
| **Zero snap** | Varying pitch, simple waves | one |
| **Frequency estimate** | Harmonics only | one |
| **Fixed** | Samples per cycle | **2048** and **Custom...** |
| **FFT** | Spectral, by window size | **256**, **512**, **1024** and **2048** |
| **Single cycle** | Whole file = one cycle | one |

![The import panel while a file is dragged over the window](images/88_import_overlay.png)

*Dragging a WAV file over FD2. The pointer is over **Pitch average**'s **Formula** area, so dropping here makes the recording your formula; the **Sketch** strip under it would put it in a new sketch.*

Every drop target has two parts. Drop on its main area (labelled **Formula**, or with its size) to make the import **your formula**: it replaces the formula and switches to waveform mode. Drop on the thin **Sketch** strip under it to put the import in a **new sketch** instead, leaving your formula alone (see [section 26](#26-sketches-a-second-formula-to-build-in)). Drag away from the window, or drop outside the targets, to cancel.

Either way it is **one undo step**, and the status line confirms what was made, e.g. **Imported vox.wav · 146 frames · pitch avg · 300.5 smp**: the number of frames, the mode, and for the pitch modes the average cycle length in samples of the original file.

Dragging **several files** at once shows a single row, **Single cycles** (One frame per file): each file becomes one frame, in file-name order (so `cycle 2` comes before `cycle 10`).

**Menu > Import audio** does the same with a file browser: pick the mode first, then the file. **Menu > Import audio > To sketch** imports into a new sketch.

### The import modes

| Mode | Best for | What it does |
| --- | --- | --- |
| **Pitch average** | Sounds with a steady pitch, such as a synth or instrument one-shot. Try it first. | Measures the pitch across the whole file and takes the typical (median) cycle length. Every frame is one cycle of exactly that length, back to back. |
| **Pitch follow** | Sounds whose pitch moves (vibrato, glides), and complex sounds with chorus, resonance or noise. | Builds a pitch map of the file. Each frame is one cycle as long as the pitch at that point says, so the cycles stay whole as the pitch moves. |
| **Zero snap** | Simple waves whose pitch moves, such as a plain saw with a pitch bend. | Like Pitch follow, but every cycle starts and ends exactly on an upward zero crossing (where the wave rises through zero). Very clean on simple sounds; on complex sounds, which cross zero many times per cycle, expect glitches. |
| **Frequency estimate** | Pitched sounds where you want only the tone: leads, basses, sustained vocals, plucks, FM sounds. | Follows the pitch, then measures each harmonic of the pitch over two cycles and rebuilds the cycle from those harmonics alone. Noise and anything between the harmonics drops out, and every cycle loops perfectly. |
| **Fixed 2048** | Audio rendered at exactly 2048 samples per cycle (about 21.5 Hz at 44.1 kHz). | Cuts the file into 2048-sample cycles and uses them unchanged: no pitch detection, no resampling. |
| **Fixed**, **Custom...** | Audio whose cycle length you know. | After the drop, asks for the **Fixed cycle length**: a number of samples (16 to 16384), or a note name such as `C2`, `F#1` or `Bb3` (middle C is `C3`), turned into samples at the file's own sample rate. Each cycle is stretched to the table's 2048 samples. |
| **FFT 256**, **512**, **1024**, **2048** | Anything, pitched or not: drum loops, speech, noise, textures. The flavour of a sound rather than its tone. | A spectral import. The file is cut into windows of that many samples, and each frame is the spectrum of one window: the window's *k*-th frequency becomes the frame's *k*-th harmonic. Larger windows give finer frequency detail; smaller ones follow fast changes and give more frames. Every harmonic has the same phase in every frame, so neighbouring frames blend smoothly. |
| **Single cycle** | A file that holds exactly one cycle (a single-cycle waveform). | The whole file is stretched to one 2048-sample cycle: a one-frame table. |

The pitch modes need something pitched to lock on to. On unpitched audio (noise, most drum loops) they stop with **No pitch detected**; use an FFT mode instead.

### What every import does

- **Stereo becomes mono**: the channels are mixed together.
- **Silence is skipped**: audio quieter than -40 dB below the file's peak at its start and end is ignored. (Fixed and FFT keep the file's own cycle grid, so they start on a whole cycle or window.) **Single cycle** uses the whole file.
- **Up to 120 seconds** of a file are read.
- **Up to 512 frames.** If the file has more cycles (or windows) than that, 512 of them are kept, evenly spaced from the start of the file to the end, so the whole sound is still there, in bigger steps.
- **Clicks at the loop point are smoothed** in Pitch average and Pitch follow: the end of each cycle is crossfaded (over its last 1/32) into the audio just before its start, so each frame loops without a click.
- **Levels**: each frame's DC offset is removed and the whole table is normalized to full scale, so louder and quieter parts of the file keep their difference.
- **The frame count goes up if needed.** If the table has more frames than the wavetable's frame count, the frame count rises to the next choice that holds them all (an import of 300 frames sets it to 512). It never goes down: with fewer imported frames than the frame count, neighbouring imported frames blend smoothly into each other across the wavetable.

### The `sample()` block

An import appears in the tree as `sample()`, with two inputs:

- **phase** (default `phase`): where in the cycle to read. Plug phase tools in here as you would into an oscillator: `sample(sync(phase, 2))`, `sample(warp(phase))`, `sample(fm(phase, sine(), 0.1))`.
- **position** (default `frame`): where in the imported table to read, from 0 (its first frame) to 1 (its last). By default it follows the frame position, so the frame slider and frame modulation move through the recording. Put a number in to freeze one moment (`sample(phase, 0.3)`), or a motion block to travel through it differently (`sample(phase, wobble())`, `sample(phase, sweep(1, 0))` to play it backwards).

Everything else in FD2 works on it: `lpf(sample(), frame)`, `fold(sample(), 0.4)`, layers on top of it, **Morph across the frames** with another sound, Mutate. In **spectral mode** a `sample()` gives the imported frames' **harmonic levels** (their phases are dropped), so you can multiply it with spectral blocks such as `lowpass()` or `formant()`.

Each `sample()` keeps its own audio. Copies of it (copy and paste, sketches, Mutate, undo) share the same audio. Retyping the formula keeps each `sample()`'s audio, matched in order as with drawings. A `sample()` typed in by hand has no audio and is silent; the Inspector says **No audio**. `sample` isn't in the palette: importing is the way to make one.

### The Inspector and Re-import

With a `sample()` selected, the [Inspector](#13-the-inspector) shows the file name, then its frames, mode and (for the pitch modes) samples per cycle, e.g. *220 frames · Pitch average · 400.4 smp/cycle*, above its inputs.

![An imported sample() selected in the tree, with the Inspector](images/89_imported_sample.png)

*The import as the formula: one `sample()` row whose inputs play their defaults, `phase` and `frame`. The Inspector names the file and how it was imported, and offers **Re-import**.*

**Re-import** opens the list of modes (the current one is ticked) and imports the same audio again in the mode you pick, keeping the block's inputs and its place in the formula. It is one undo step. Re-import needs the original audio, which FD2 keeps in memory from the import until you close it; after reopening a project or patch the button is greyed out (*Original audio not loaded*), so drop the file again instead.

### Saving

The imported wavetable is saved inside your project and inside patches, so they open anywhere without the original file. The original audio itself isn't saved. Each imported table is stored once, however many copies of its `sample()` there are, at 16-bit resolution: a 512-frame table adds about 2.8 MB.

---

## 30. Mutate

**Mutate** suggests eight variations of your sound, or of the selected part, to audition while you play. It's the quickest way out of a creative rut, and the quickest way to start from nothing.

Open it with **Mutate** in the top bar, **Ctrl+M**, **Mutate selection** above the tree, or right-click > **Mutate...**. The overlay covers the views and the tree:

![Mutate](images/47_mutate.png)

### What is mutated

- With the formula's top selected, the **whole formula** is mutated.
- With a part selected, **only that part** changes. The title says *Your formula (selection)*.
- With something in a sketch selected, the sketch is mutated (*Sketch 2*).
- The line under the title says what the faint wave in each tile is: *faint: your sound*.

### Start from, Vary, and Where in the wavetable

| Row | Choices | Meaning |
| --- | --- | --- |
| **START FROM** | **Your sound** | Change what you have. |
| | **Something new** | Replace it (or the selected part) with freshly built sounds: a starter wave plus one or two enhancers (a shaper, a phase trick, an extra harmonic, self-FM, a window, ring or a layer), plus motion if Vary allows. New sounds are always harmonically rich. An empty formula or slot can only start this way. |
| **VARY** | **Wave shape** | Static changes to the wave. |
| | **Across the wavetable** | Every variation changes as the frame moves, and the first frame stays close to your sound. These morph into a variation, sweep or wobble numbers, add shapers with sweeping amounts, sweep FM, sync, warp or quantize, sweep spectral shapes, add sweeping filters, phasers or flangers, or change existing sweeps. |
| | **Anything** | Both kinds. |
| **WHERE IN THE WAVETABLE** | **Mixed** | Each variation picks its own placement. |
| | **Start → End** / **End → Start** | Your sound at one end of the wavetable, the variation at the other. |
| | **Around here** / **Except here** | Only the frames near the frame slider change (or all except those). |
| | **From here on** / **Up to here** | Your sound until the frame slider, then the variation (or the other way round). |

The **Where** choice applies to **every tile at once**, and new batches keep it. Each button's icon draws its shape: low means your sound, high means the variation. Text beside the row explains the current choice, e.g. *Only around 0.70*. "Here" is the frame slider at the moment you click; a yellow triangle marks it on the overlay's frame slider. It doesn't move if you scrub the slider afterwards, so you can listen before and after; click the button again to re-anchor.

![Around here, at frame 0.70: every tile changes only near 0.70](images/49_mutate_around_here.png)

### Reading a tile

Each tile shows:

- **Its number** (also its keyboard key, 1 to 8).
- **A kind label**: NEW, SHAPER, PHASE, LAYER, MOTION, TWEAK, SWAP, WINDOW or SIMPLER.
- **How it moves**, top right: *START → END*, *AROUND 0.70*, *EXCEPT 0.70*, *FROM 0.70*, *UP TO 0.70*, *MOVES*, or *SAME ON ALL FRAMES*.
- **The wave** at the current frame, over a faint copy of what it was made from.
- **A change strip**: how different the variation is at each point of the wavetable, with a line at the current frame. **Hover** the strip to preview that frame in the tile; **click** it to move the frame slider there.
- **A description** of what changed.

The chosen tile is outlined in yellow, and its wave is yellow.

### Auditioning and keeping

| Action | Keys | What happens |
| --- | --- | --- |
| Click a tile | **1** to **8** | Audition it: you hear it immediately, and the wave view shows *variation (auditioning)*. Keep playing. |
| **Keep** | **Enter**, or double-click the chosen tile | Replace your sound (or the selected part) with it. One undo step. |
| **Keep as sketch** | — | Save it as a new sketch next to your sound. |
| **Morph to it** | — | `morph(your sound, variation)`: your sound at the first frame, the variation at the last. |
| **Blend with knob** | — | `mix(your sound, variation, blend1)` with a new knob. |
| **Mutate this one** | **B** | Breed: a new batch made from the chosen tile. |
| The **trail** (Start › #3 › #5), top right | **Backspace** | Go back a generation. |
| **Try again** | — | A new batch with the same settings. |
| **Cancel** | **Escape** | Close Mutate; your sound is untouched. |

The overlay has its own **frame slider** (bottom left) so you can hear the variations move.

![Tile 3 chosen: outlined in yellow, its description in the status line, and the footer buttons ready](images/48_mutate_chosen.png)

![Breeding: variations of #2, with the trail Start › #2](images/50_mutate_bred.png)

### The tile's right-click menu

![A tile's right-click menu](images/51_mutate_tile_menu.png)

- **Where in the wavetable**: the same seven choices as the row of buttons (applied to every tile).
- **Width** ▸ (for Around here and Except here): **Narrow**, **Focused**, **Medium**, **Broad**.
- **Pace** ▸ (for Start → End and End → Start): **Changes early**, **A little early**, **Even**, **A little late**, **Changes late**.
- **Keep**, **Keep as sketch**, **Morph to it**, **Blend with knob**, **Mutate this one**.

![Something new: freshly built sounds](images/52_mutate_something_new.png)

### Good to know

- Mutate rejects variations that do nothing: silence, flat or DC-only output, and near-duplicates. Each batch is varied, with at most two variations of the same kind of change.
- Your drawings and layer curves survive mutation. Mutate can swap a layer's blend mode, but it doesn't reshape curves.
- If you change the formula outside the overlay while it's open (with an undo, for example), Mutate closes, so it can't overwrite your edit.
- **Space** (the Drone), **Escape** and **Ctrl+Z** still work while the overlay is open.
- Every batch is different. If one doesn't inspire you, press **Try again**.

## 31. Saving: patches, the init patch, projects and your own blocks

| What | Saved where | Contains | When |
| --- | --- | --- | --- |
| **Your DAW project** | Inside the project | The whole sound **and** your saved blocks (My blocks). | When you save the project. Reopening restores the sound exactly. |
| **A patch** (`.fd2patch`) | Wherever you choose; default `Documents\FunctionDesigner2\Patches` | The sound: formula, sketches, drawings, curves, mode, frame count, Safe output, parameter slots and every host parameter. | **Menu > Save patch...** / **Save patch as...** |
| **The init patch** | `%APPDATA%\FunctionDesigner2\Init.fd2patch` | The sound that **New**, new plugin instances and Standalone launches start from. | **Menu > Init patch > Save as init patch**. Delete it with **Reset init patch**. |
| **Your layout** | `%APPDATA%\FunctionDesigner2\UI.settings` | Window size, splitters, folded panels, the open tab, harmonics grid, Snap/Smooth/New layers start, theme, colours, UI size. | When the FD2 window closes (theme, colours and UI size also as soon as you change them). |
| **Tips seen** | `%APPDATA%\FunctionDesigner2\FunctionDesigner2.tips` | Which tips you've seen, and whether tips are on. | Immediately. |

**The Standalone app** starts from your init patch on every launch instead of restoring the last sound, but it keeps your saved blocks. Save patches to keep your sounds.

**Loading a patch** doesn't ask for confirmation, because the formula part is one undo step: **Ctrl+Z** returns to your previous formula. The synth knobs aren't undone, though; they stay as loaded. A file that isn't a patch is refused with *Not a FunctionDesigner2 patch*, and nothing changes.

**Patches are readable XML.** The formula is stored as text, so you can read a patch in any text editor.

---

# Part 4: Recipes

## 32. Recipes and use cases

Each recipe is a complete, tested route to a sound. Formulas can be pasted into the formula bar: double-click it, paste and press Enter. Start each one from **Menu > New** unless it says otherwise.

### 32.1 An evolving pad that blooms as you hold it

1. Type `morph(saw(), fold(sine(), 0.9))` into the formula bar.
2. Drag **ENV** onto the frame slider. On the Synth tab, set Mod envelope **Attack** to about 3 s and **Sustain** to 100%.
3. Amp envelope: **Attack** 600 ms, **Release** 2 s.
4. Voice tab: Unison **Voices** 5, mode **Super**, **Detune** 25 ct.
5. FX tab: Chorus **Mix** 30%, Reverb **Mix** 35%, **Size** 80%.

Each note starts as a soft saw and slowly folds into a bright, glassy tone. Check the 3D view to see the journey.

### 32.2 Classic PWM, moved by the LFO

1. **Menu > New from template > Starting points > Square (PWM)**. The pulse width already sweeps from 0.5 to 0.95 across the frames.
2. Drag **LFO** onto the frame slider and set the frame slider to 0.5, so the LFO swings both ways.
3. LFO **Rate** about 0.4 Hz.

### 32.3 A punchy mono bass that reacts to velocity

1. Formula: `softclip(saw(), velocity)`.
2. Voice tab: voice mode **Mono Leg**, **Glide** about 60 ms, **Oct** -1.
3. Filter: **LP 24**, **Cutoff** about 1.2 kHz, **Env** +40%. Mod envelope: Attack 0, Decay 300 ms, Sustain 0.

Mono mode makes `velocity` exact for the note you hear: soft notes are round, hard notes are driven. Watch the live readout in the wave view (`live: vel ...`).

### 32.4 A plucked FM bell, using a negative amount

1. Formula: `sine(fm(phase, sine(_, 3.5), sweep(0.8, 0)))`. The FM is bright at frame 0 and gone by the last frame.
2. Set the frame slider to **1**.
3. Frame mod **Env** to **-100%**. Mod envelope: Attack 0, Decay 700 ms, Sustain 0.
4. Amp envelope: Attack 0, Decay 1.5 s, Sustain 0, Release 1 s.

When a note starts, the envelope jumps to 1, pulling the frame to 0 (bright FM). As it decays, the note returns to frame 1: a pure sine.

### 32.5 Put harmonics exactly where you want them

1. Start from **Menu > New from template > Starting points > Sine**.
2. Open the **Layers** tab. Click **+ Layer**, then **Choose source > Drawn harmonics**. Right-click the harmonics strip > **Enter Harmonics...**, type `2` and press Enter. Click the lane, then press **Ctrl+C** and **Ctrl+V** twice: you get three lanes, all full. Click lane 2, right-click the harmonics strip > **Enter Harmonics...** and type `5`; do the same for lane 3 with `7`.
3. Right-click lane 1 > **Ready-made shapes > Fade out (start to end)**.
4. Move the frame slider to 0.5. Right-click lane 2 > **Ready-made shapes > Around here**.
5. Right-click lane 3 > **Ready-made shapes > Fade in (start to end)**.

Sweep the frame slider: harmonic 2 at the start, 5 in the middle, 7 at the end. Compare with the **Harmonic layers** template.

### 32.6 The 4th harmonic at the start and end, but not the middle

1. Formula: `saw()`.
2. Layers tab: **+ Layer**, then **Choose source > Drawn harmonics**. Right-click the harmonics strip > **Enter Harmonics...** and type `4`.
3. Right-click its lane > **Ready-made shapes > Start and end, not the middle**.
4. Optional: change the lane's mode to **Subtract**. Now the saw's own 4th harmonic is cancelled at the start and end instead.

### 32.7 Fold your sound, but only from here on (dry/wet across the wavetable)

1. Any sound in the formula.
2. Move the frame slider to where the fold should begin, e.g. 0.6.
3. Layers tab: **+ Layer**, then **Choose source > Effect (dry/wet) > Fold (metallic)**.
4. Right-click its lane > **Ready-made shapes > From here on**. For a gentle fade-in, set **Interpolation > Exponential**.

The lane is a **Blend** layer of `fold(dry, 0.7)`: below the curve you hear your sound dry, above it the folded copy.

### 32.8 A filter sweep that every note plays on its own

1. Formula: `lpf(saw(), frame, 0.4)`.
2. Drag **ENV** onto the frame slider and set **Env** to +100%. Mod envelope: Attack 0, Decay 500 ms, Sustain 20%.
3. Play a chord in **Poly** mode.

Every voice has its own frame position, so every note gets its own filter envelope, even in Poly mode, and the filter costs nothing extra. Try `phaser(saw(), frame)` or `flanger(saw(), frame)` too.

### 32.9 Two drawn spectra that morph into each other

1. Click **Spectral** in the top bar. Formula: `morph(drawn, drawn)`.
2. In the tree, select the first `drawn` and draw a bright spectrum (right-click > **Generate Saw**, then thin it out).
3. Select the second `drawn` and draw something hollow: right-click > **Draw Odd Harmonics Only**, then draw.
4. Route **WHEEL** to the frame slider and morph with the mod wheel while you play.

### 32.10 Start from nothing with Mutate

1. **Menu > New** (an empty formula).
2. Press **Ctrl+M**. **START FROM** is already **Something new**, because the formula is empty.
3. Choose **VARY > Across the wavetable** so every result moves.
4. Audition with **1** to **8**. When one is close, press **B** to breed from it. Press **Backspace** to go back a generation.
5. Press **Enter** to keep it, or **Keep as sketch** to keep it next to what you have.

### 32.11 Morph from your sound to a mutation of it

1. Build a sound you like.
2. **Ctrl+M**, keep **Your sound** and **Wave shape**.
3. Choose the tile you like and click **Morph to it**. The formula becomes `morph(your sound, variation)`: your sound at the first frame, the variation at the last.
4. Route **ENV** or **WHEEL** to the frame slider.

To change only part of the wavetable, pick **WHERE IN THE WAVETABLE > From here on** with the frame slider at 0.5 before clicking **Keep**.

### 32.12 Build a second sound in a sketch, then combine

1. Right-click the formula's top node > **Copy to new sketch**.
2. Select something inside **SKETCH 1** and change it: drop shapers on it, or Mutate it. You still hear only your formula. Turn on **Hear selection** to hear the sketch.
3. Right-click the sketch's top node > **Blend formula with sketch**. A knob, **blend1**, now crossfades the two. Automate it from your DAW (it's on one of the Param slots).

### 32.13 A performance knob on the mod wheel

1. Formula: `fold(saw(), 0.3)`. Right-click `0.3` > **Make parameter**. Rename it `fold_amt` (double-click its name).
2. Right-click the knob > **Mod wheel > +100%**. A blue dot appears.
3. Now the wheel adds up to the knob's whole range to the fold amount. Combine with **WHEEL** on the frame slider for even more movement from one control.

### 32.14 Reverb that blooms as the note travels

1. Any moving formula, e.g. `morph(sine(), saw())`, with **ENV** routed to the frame slider.
2. FX tab: Reverb **Mix** 10%. Drag the **FRAME** chip onto Reverb **Mix**, and set the route to +60% in the **Frame →** list.

Each note starts dry and gets wetter as its envelope pushes it through the wavetable. FX routes follow the newest note (the lead note).

### 32.15 Learn how a block works

1. Formula: `fold(saw(), 0.6)`. Select `fold` and read the Inspector.
2. Press **Ctrl+E** (Open block). The formula becomes `sin(saw() * (1 + 0.6 * 7) * pi / 2)` and sounds the same.
3. Click the inner parts one by one with **Waves** on in the tree, to see each step of the math.
4. Change `7` to `3` and hear a gentler fold. **Ctrl+Z** brings the block back.

### 32.16 A self-FM growl that fades in

1. Formula: `saw()`.
2. Layers tab: **+ Layer**. Open the palette's **Layers** group, drag `dry` onto the blank lane, then click the lane's mode chip and choose **FM**.
3. Right-click the lane > **Ready-made shapes > Fade in (start to end)**, and route **ENV** to the frame slider.
4. Select the layer in the tree and set its `depth` input to 0.5 for more growl.

### 32.17 Save your favourite starting point

When you have a setup you start every sound from (say, unison on, reverb at 15% and a saw), choose **Menu > Init patch > Save as init patch**. From then on, **New**, every new FD2 instance and the Standalone app start from it. **Reset init patch** goes back to the empty one.

### 32.18 A harmonic that climbs in steps

1. Type `sine(phase, 1)` into the formula bar.
2. In the tree, right-click the `1` beside **cycles** > **Automate**. The Layers tab opens with an AUTO lane, *sine › cycles*, with limits 1 and 8 and whole numbers on.
3. **Shift**-drag from the bottom-left corner of the curve to the top-right.
4. Sweep the frame slider: the tone climbs the harmonic series from 1 to 8 in clean steps. Route **LFO** or **ENV** to the frame position to play the steps for you.

---

# Part 5: Reference

## 33. Block reference

Every block, with its inputs and defaults. An empty input plays its default. "Inside" is the block's math, which is what **Open block** reveals.

### Oscillators

| Block | Inputs (default) | Inside | Sound |
| --- | --- | --- | --- |
| `sine` | phase (`phase`), cycles (1) | `sin(tau * phase * cycles)` | The purest tone: one harmonic. Cycles 2 is an octave up, 3 an octave and a fifth. |
| `saw` | phase, cycles (1) | `2 * frac(phase * cycles) - 1` | Bright and buzzy: every harmonic. |
| `square` | phase, cycles (1), width (0.5) | `if(frac(phase * cycles) < width, 1, -1)` | Hollow and reedy; odd harmonics at width 0.5. Other widths are thinner and more nasal. |
| `triangle` | phase, cycles (1) | `1 - 4 * abs(frac(phase * cycles + 0.25) - 0.5)` | Soft and flute-like. |
| `steps` | phase, count (16) | `noise(phase * count)` | A fixed pattern of random steps: gritty texture. |
| `sample` | phase (`phase`), position (`frame`) | (imported audio) | An imported wavetable, read at `phase` and blended between its frames at `position` (0 = its first frame, 1 = its last). Made by importing audio, not offered in the palette. See [section 29](#29-importing-audio-as-a-wavetable). |

### Shapers

| Block | Inputs (default) | Inside | Sound |
| --- | --- | --- | --- |
| `fold` | input (`sine()`), amount (0.5) | `sin(input * (1 + amount * 7) * pi / 2)` | Wavefolder: bright, metallic harmonics. |
| `softclip` | input, drive (0.5) | `tanh(input * (1 + drive * 9))` | Warm saturation, towards a square. |
| `clip` | input, drive (0.5) | `clamp(input * (1 + drive * 9), -1, 1)` | Hard clipping: harsher and buzzier. |
| `bend` | input, amount (0.5) | `sign(input) * abs(input) ^ (4 ^ (1 - 2 * amount))` | 0.5 leaves it alone; lower is thin and peaky, higher is fat and boxy. |
| `crush` | input, bits (4) | `round(input * 2 ^ bits) / 2 ^ bits` | Bitcrusher: lo-fi steps. |
| `rectify` | input | `abs(input) * 2 - 1` | Flips the bottom half up: even harmonics, often an octave up. |

### Combine

| Block | Inputs (default) | Inside | Sound |
| --- | --- | --- | --- |
| `mix` | a (`sine()`), b (`saw()`), amount (0.5) | `a + (b - a) * amount` | Blend two waves. |
| `ring` | a (`sine()`), b (`sine(phase, 3)`) | `a * b` | Ring modulation: bell-like or metallic. |
| `morph` | a (`sine()`), b (`saw()`) | `a + (b - a) * frame` | From a at the first frame to b at the last. |

### Motion

| Block | Inputs (default) | Inside | Shape across the wavetable |
| --- | --- | --- | --- |
| `sweep` | from (0), to (1), skew (0.5) | `from + (to - from) * frame ^ (4 ^ (2 * skew - 1))` | From → to. A skew below 0.5 surges early, above 0.5 late. |
| `peak` | base (0), apex (1), center (0.5), width (0.25) | `base + (apex - base) * exp(-((frame - center) / max(abs(width), 0.01)) ^ 2)` | A bump around center. Swap base and apex for a dip. |
| `fade` | from (0), to (1), start (0.5), end (1) | `from + (to - from) * clamp((frame - start) / max(end - start, 0.001), 0, 1)` | Holds, changes between start and end, then holds. |
| `wobble` | center (0.5), depth (0.25), speed (2) | `center + depth * sin(tau * frame * speed)` | Swings up and down. |

### Phase

Plug these into an oscillator's **phase** input.

| Block | Inputs (default) | Inside | Effect |
| --- | --- | --- | --- |
| `fm` | phase (`phase`), mod (`sine()`), amount (0.2) | `phase + amount * mod` | Phase modulation (FM). |
| `sync` | phase, ratio (2) | `frac(phase * ratio)` | Hard sync. Sweep the ratio for the classic sound. |
| `quantize` | phase, count (16) | `floor(phase * count) / count` | Plays the wave in coarse steps, like a low sample rate. |
| `warp` | phase, amount (0.5) | `phase ^ (4 ^ (2 * amount - 1))` | Phase distortion: rushes through part of the cycle and lingers in another. |

### Spectral (for spectral mode)

| Block | Inputs (default) | Inside | Shape |
| --- | --- | --- | --- |
| `falloff` | power (1) | `1 / harmonic ^ power` | 1 is saw-like, 2 soft and dark, 0.5 very bright. |
| `lowpass` | cutoff (16), slope (2) | `1 / (1 + (harmonic / cutoff) ^ (2 * slope))` | Keeps harmonics below the cutoff. |
| `highpass` | cutoff (8), slope (2) | `1 - 1 / (1 + (harmonic / cutoff) ^ (2 * slope))` | Removes harmonics below the cutoff. |
| `formant` | center (8), width (3) | `exp(-((harmonic - center) / width) ^ 2)` | A resonant bump: vowels and bodies. |
| `hollow` | amount (1) | `1 - amount * even(harmonic)` | Removes even harmonics. |

### Effects

These have no plain-math inside, so they can't be opened. See [section 28](#28-effects-and-the-frame-position).

| Block | Inputs (default) |
| --- | --- |
| `lpf`, `hpf`, `bpf`, `notch` | input (`saw()`), cutoff (0.5), resonance (0.2) |
| `phaser` | input (`saw()`), center (0.5), feedback (0.5), wet (1) |
| `flanger` | input (`saw()`), time (0.5), feedback (0.5), wet (1) |

Cutoff, center and time run from 0 to 1 (0 is the 1st harmonic, 0.5 the 32nd, 1 the 1024th). Feedback runs from -1 to 1; wet from 0 to 1.

### Layers

From the palette, a layer's **strength** starts as a full `curve`. See [section 27](#27-layers-across-the-wavetable).

| Block | Inputs (default) | Inside |
| --- | --- | --- |
| `layer_add` | base (0), wave (`sine(phase, 2)`), strength (1) | `base + wave * strength` |
| `layer_sub` | base (0), wave, strength | `base - wave * strength` |
| `layer_mix` | base (0), wave, strength | `base + (wave - base) * strength` |
| `layer_ring` | base (`sine()`), wave, strength | `base * (1 + (wave - 1) * strength)` |
| `layer_fm` | base (`sine()`), mod (`sine(phase, 2)`), strength (1), depth (0.2) | (no plain math) base played at `phase + strength * depth * mod` |

### Variables, live values and numbers

| Palette group | Entries |
| --- | --- |
| **Variables** | `phase`, `frame`, `harmonic`, `drawn`, `rand` |
| **Layers** (variables) | `curve`, `dry` |
| **Playing** | `note`, `velocity`, `env`, `lfo`, `wheel` |
| **Numbers** | `pi`, `tau`, `e`, `1`, `0.5`, `2`, `0.25` |

A `curve` plays 0 to 1 unless you set its [range](#ranges-and-whole-numbers). See [section 19](#variables-and-constants) for what each variable means.

### Operators

| Palette label | Typed as | Name | Inputs (default) | Meaning |
| --- | --- | --- | --- | --- |
| `+` | `a + b` | add | a (0), b (0) | Layers two waves. |
| `−` | `a - b` | subtract | a (0), b (0) | A with an upside-down B on top. |
| `×` | `a * b` | multiply | a (1), b (1) | Scales a level, or multiplies two waves. |
| `÷` | `a / b` | divide | a (1), b (1) | Dividing by zero gives 0. |
| `%` | `a % b` | wrap | a (`phase`), b (1) | Wraps A into 0 to B, so a rising value repeats. |
| `^` | `a ^ b` | power | base (`phase`), exponent (2) | Bends curves. |
| `−x` | `-x` | negate | x (0) | Flips the wave upside down. |

### Functions

| Function | Default input(s) | Meaning |
| --- | --- | --- |
| `sin`, `cos`, `tan` | `tau * phase` | Trigonometry, in radians. `sin(tau * phase)` is one cycle. |
| `asin`, `acos` | `phase` | Inverse sine and cosine (input clamped to -1..1). |
| `atan` | `phase` | Squashes any value into -1.57..1.57. |
| `sinh`, `cosh` | `phase` | Hyperbolic sine and cosine. |
| `tanh` | `phase` | Squashes any value into -1..1: soft saturation. |
| `abs` | `phase` | Makes negative values positive. |
| `sign` | `phase` | -1, 0 or 1: turns any wave into a square. |
| `floor`, `ceil`, `round` | `phase` | Round down, up, or to nearest. |
| `frac` | `phase` | The part after the decimal point: a repeating ramp. |
| `sqrt` | `phase` | Square root (0 for negative input). |
| `exp` | `phase` | e to the power x. |
| `ln`, `log2`, `log10` | `phase` | Logarithms (0 for input ≤ 0). |
| `noise` | `phase * 16` | A random value for each whole number of the input. |
| `pow` | x (`phase`), y (2) | x to the power y. |
| `min`, `max` | a (`phase`), b (0.5) | The smaller or larger of two values. |
| `atan2` | y (`phase`), x (1) | The angle of the point (x, y). |
| `clamp` | x (`phase`), lo (-1), hi (1) | Keeps x between lo and hi. |
| `lerp` | a (0), b (1), t (0.5) | Moves from a (t = 0) to b (t = 1). |
| `smoothstep` | edge0 (0), edge1 (1), x (`phase`) | A smooth S-shaped step from 0 to 1. |

### Logic

| Entry | Default input(s) | Meaning |
| --- | --- | --- |
| `if(condition, then, else)` | `phase < 0.5`, 1, -1 | `then` where the condition isn't 0, `else` where it is. |
| `odd(x)`, `even(x)` | `harmonic` | 1 if the rounded input is odd (even), else 0. `odd(harmonic)` keeps odd harmonics. |
| `or`, `and`, `not` | — | `a \|\| b`, `a && b`, `!x`. |
| `<`, `>`, `≤`, `≥`, `=`, `≠` | `phase`, 0.5 | Comparisons, typed `<`, `>`, `<=`, `>=`, `==`, `!=`. They give 1 or 0. |

## 34. Keyboard and mouse reference

Shortcuts work while the FD2 window has keyboard focus. Click inside it first if your DAW has focus.

### Anywhere

| Keys | Action |
| --- | --- |
| **Ctrl+Z** | Undo |
| **Ctrl+Y** or **Ctrl+Shift+Z** | Redo |
| **Ctrl+M** | Open Mutate |
| **Space** | Drone on/off in standalone mode (not while typing in a text field; passed through to the DAW in plugin mode) |
| **Escape** | Close a tip; cancel Mutate |
| Drag audio files onto the window | Import them as a wavetable: drop on a mode (main area: the formula; **Sketch** strip: a new sketch) |

### Formula tree (when focused)

| Keys / gesture | Action |
| --- | --- |
| **Up** / **Down** | Move the selection through rows and chips |
| **Left** | Fold the row, or select its parent |
| **Right** | Unfold the row, or select its first input |
| **Enter** or **F2**, or double-click | Edit in place |
| **Delete** / **Backspace** | Empty the selected slot |
| **Ctrl+B** | Bypass / turn back on |
| **Ctrl+E** | Open block |
| **Ctrl+C** / **Ctrl+X** / **Ctrl+V** | Copy / cut / paste over |
| Type any character (not Space) | Start quick insert |
| Click | Select |
| Click the arrow | Fold / unfold |
| Right-click | Context menu |
| Drag a number up / down (**Shift** for 0.01 steps) | Change it (the selection stays as it was) |
| Drag a node onto a node | Combine menu |
| Drag a node onto an empty slot | Move |
| **Ctrl**-drag a node | Copy here |
| Drag onto the area below the tree | Start a new sketch |
| Click **+ New sketch** or below it | Select it (the node keeps playing) |
| With it selected: **Ctrl+V**, or right-click > **Paste** | Paste into a new sketch |
| With it selected: **Up** | Back into the tree |
| Double-click a `curve` | Open it in the Layers tab |

### Quick insert box

| Keys | Action |
| --- | --- |
| **Down** / **Tab** / **Up** | Move through suggestions |
| **Enter** | Apply the highlighted suggestion, or the typed formula |
| **Escape** | Clear and return to the tree |

### Editing text (formula bar, in-place edits, prompts)

| Keys | Action |
| --- | --- |
| **Enter** | Apply / OK |
| **Escape** | Cancel |
| Click elsewhere | Formula bar and tree: apply if valid. Prompts: cancel. |

### Palette

| Gesture | Action |
| --- | --- |
| Click a tile | Open / close a group |
| Click a block | Apply to the selection (functions wrap) |
| **Alt**+click a block | Apply so that a function replaces |
| Drag a block | Drop into the tree, a new sketch, or the Layers view |
| Hover a block | Preview card |
| Search, then **Enter** | Apply the first match |
| Search, then **Escape** | Clear the search |
| Right-click a saved block | Delete it |

### Dropping blocks on the tree

| Modifier | Effect |
| --- | --- |
| none | Functions wrap; values replace; empty slots are filled |
| **Alt** | Functions replace instead of wrapping |

### Harmonics and Phase strips

| Gesture | Action |
| --- | --- |
| Click, with no drawn node selected | **Copy Harmonics** / **Draw New** |
| Drag | Draw levels or phases into the selected drawn node (or the selected layer's) |
| Right-click | Harmonic editor menu |
| Hover | Read a bar's harmonic number and value |
| Mouse wheel | Scroll through the harmonics |
| **Ctrl** + wheel, or **−** / **+** | Finer / coarser grid |
| Click the grid multiplier | **Grid** menu |
| Click **Phase** title / folded bar | Fold / unfold the Phase strip |

### Wave view and 3D view

| Gesture | Action |
| --- | --- |
| Hover (Wave) | Crosshair with x and y |
| Right-click in the view | Switch Wave ↔ 3D |
| Drag (3D) | Rotate |
| Mouse wheel (3D) | Zoom |
| Double-click (3D) | Reset the camera |
| Drag a mod chip onto the frame slider | Route that source to the frame position |

### Layers view

| Keys / gesture | Action |
| --- | --- |
| Drag in a lane | Paint the curve |
| **Shift**-drag | Straight line |
| Drag a dot | Move it |
| Double-click | Add a dot / remove the dot under the mouse |
| **Ctrl**-drag / **Ctrl**-click | Erase dots |
| **Alt**-drag | Invert the Snap setting for this stroke |
| **Delete** / **Backspace** | Remove the dot under the mouse, otherwise the selected AUTO lane's automation or the selected layer |
| **Ctrl+C** / **Ctrl+X** / **Ctrl+V** | Copy / cut the selected layer; paste after it (or on top of the stack) |
| Drag a lane's bottom edge | Resize the lane; double-click the edge to reset |
| Drag a range limit (**Shift** for fine) | Change the curve's minimum or maximum |
| Double-click a range limit | Type it |
| Click **Base only** / **Base + layers** | Preview the base alone, or with every layer |
| Click / drag the ruler | Move the frame slider |
| Click a mode chip | Blend mode menu |
| Click a lane's source button | Change its source |
| Drop a block or tree node on a lane's header (or a blank lane) | Make it the layer's source |
| Right-click **+ Layer** | Where new layers' curves start |
| Right-click a lane | Lane menu |

### Mutate

| Keys / gesture | Action |
| --- | --- |
| **1**–**8** or click | Audition a tile |
| **Enter** or double-click the chosen tile | Keep |
| **B** | Mutate this one (breed) |
| **Backspace** | Back a generation |
| **Escape** | Cancel |
| Hover / click a change strip | Preview / jump to that frame |
| Right-click a tile | Where, Width, Pace and keep options |

### Knobs and sliders

| Gesture | Action |
| --- | --- |
| Drag up/down or left/right | Turn |
| **Ctrl** or **Alt** + drag | Speed-sensitive (fine) dragging |
| Mouse wheel | Nudge |
| Click the value (synth knobs) | Type a value |
| Double-click a parameter's name | Rename |
| Right-click a parameter knob | Parameter menu |
| Right-click an FX or filter knob | Frame route menu |
| Drag a frame route's bar (**Shift** for fine), double-click (+50%), right-click (presets) | Set the route amount |

### Splitters and folding

| Gesture | Action |
| --- | --- |
| Drag a **···** splitter | Resize |
| Double-click a splitter | Reset |
| Click a panel's left strip, or its folded bar | Fold / unfold the synth controls or keyboard |
| Click the formula bar's arrow | Fold / unfold the formula bar |

## 35. Host (DAW) parameters

These are the parameters your DAW sees, in order. Every one can be automated and is saved with projects and patches.

| Name in the DAW | Range | Default |
| --- | --- | --- |
| Frame | 0 to 1 | 0 |
| Amp Attack / Decay / Sustain / Release | 0–5 s / 0–5 s / 0–100% / 0–8 s | 5 ms / 250 ms / 80% / 300 ms |
| Mod Env Attack / Decay / Sustain / Release | 0–5 s / 0–5 s / 0–100% / 0–8 s | 800 ms / 1.00 s / 50% / 500 ms |
| LFO Rate | 0.02–20 Hz | 1 Hz |
| LFO Shape | Sine, Triangle, Saw Up, Square, Saw Down, S&H | Sine |
| LFO Retrigger | on/off | on |
| Mod Env > Frame, LFO > Frame, Velocity > Frame, Note > Frame, Mod Wheel > Frame | -100% to +100% | 0% |
| Unison Voices | 1–8 | 1 |
| Unison Detune | 0–100 cents | 20 ct |
| Unison Spread / Blend / Phase | 0–100% | 60% / 100% / 100% |
| Unison Mode | Linear, Super, Octave, Fifth | Linear |
| Voice Mode | Poly, Mono Legato, Mono Retrig | Poly |
| Max Voices | 1–16 | 16 |
| Glide | 0–2 s | 0 |
| Octave | -3 to +3 | 0 |
| Fine Tune | -100 to +100 cents | 0 |
| Pitch Bend Range | 1–24 semitones | 2 |
| Velocity > Amp | 0–100% | 75% |
| Sub Level | 0–100% | 0% |
| Sub Octave | -2, -1, 0 Oct | -1 Oct |
| Sub Shape | Sine, Triangle, Saw, Square | Sine |
| Filter Type | Off, LP 12, LP 24, HP 12, BP 12, Notch | Off |
| Filter Cutoff | 20 Hz–20 kHz | 18 kHz |
| Filter Resonance | 0–95% | 10% |
| Filter Drive | 0–100% | 0% |
| Mod Env > Cutoff, LFO > Cutoff | -100% to +100% | 0% |
| Key > Cutoff | 0–100% | 0% |
| Distortion Mode | Off, Soft Clip, Hard Clip, Tube, Wavefold, Bitcrush, Rectify | Off |
| Distortion Drive / Tone / Mix | 0–100% | 40% / 70% / 50% |
| Chorus Mix / Rate / Depth / Feedback / Delay | 0–100% / 0.05–8 Hz / 0–100% / 0–75% / 2–25 ms | 0% / 0.6 Hz / 50% / 20% / 8 ms |
| Phaser Mix / Rate / Depth / Feedback / Frequency | 0–100% / 0.05–8 Hz / 0–100% / ±85% / 100–4000 Hz | 0% / 0.5 Hz / 60% / +40% / 800 Hz |
| Delay Mix / Time / Feedback / Tone | 0–100% / 10–1500 ms / 0–90% / 0–100% | 0% / 350 ms / 40% / 65% |
| Delay Ping-Pong | on/off | off |
| Reverb Mix / Size / Damping / Width | 0–100% | 0% / 55% / 45% / 100% |
| Gain | -48 to +6 dB | -9 dB |
| Stereo Width | 0–200% | 100% |
| Param 1 … Param 16 | 0 to 1 (mapped to each parameter's own range) | 0.5 |
| Frame Route 1–4 Target | None, or an FX knob, Width, Cutoff, Reso | None |
| Frame Route 1–4 Amount | -100% to +100% | 0% |

In FD2's own knobs, some names are shortened (Distortion modes appear as Soft, Hard, Tube, Fold, Crush, Rectify; Voice modes as Poly, Mono Leg, Mono Ret).

## 36. Limits, files and folders

### Limits

| Thing | Limit |
| --- | --- |
| Voices | 16 (set lower with **Poly** on the Voice tab) |
| Unison voices per note | 8 |
| Frames per wavetable | 16, 32, 64, 128, 256 or 512 (default 256) |
| Imported audio | up to 120 seconds per file (the rest is ignored); up to 512 frames per imported table |
| Samples per frame | 2048 |
| Harmonics worked out in spectral mode | 512 |
| Harmonics shown in the strips | 64 bars at a time, scrolling up to harmonic 512 |
| Harmonics grid | 8x to 1/32x |
| Harmonics per drawn node | 512 whole harmonics, plus in-between ones in steps of 1/32 (levels and phases) |
| Named parameters | 16 (Param 1–16) |
| Frame routes | 4 |
| Harmonics typed into **Enter Harmonics...** | each 1 to 512 |
| Layer lane height | up to 480 px |
| UI size | 75% to 200% (default 110%) |
| Undo history | 200 steps |
| Window | at least 1100 × 760 |
| Mutate | 8 variations per batch |
| 3D view | about 96 slices drawn; a parameter sweep shows 32 |

### Files and folders

| File | Location |
| --- | --- |
| Patches (default folder) | `Documents\FunctionDesigner2\Patches\*.fd2patch` |
| Your init patch | `%APPDATA%\FunctionDesigner2\Init.fd2patch` |
| Your window layout | `%APPDATA%\FunctionDesigner2\UI.settings` |
| Tips seen | `%APPDATA%\FunctionDesigner2\FunctionDesigner2.tips` |
| The installed VST3 | `C:\Program Files\Common Files\VST3\FunctionDesigner2.vst3` |

`%APPDATA%` is usually `C:\Users\<you>\AppData\Roaming`. Deleting `UI.settings` resets the layout; deleting the `.tips` file brings the tips back (or use **? > Reset tips**).

---

# Part 6: Help

## 37. Frequently asked questions

### Getting started

**Do I need to know maths to use FD2?**
No. You can make every sound in this guide by dragging blocks, drawing harmonics and curves, and using Mutate. Each block describes itself in sound terms ("bright and buzzy", "hollow and reedy"). The maths is there when you're curious: **Open block** shows what's inside any block, and the Inspector explains each part.

**Why is there no sound when I open FD2?**
FD2 starts from the init patch, which is an empty formula unless you've saved your own. The top bar says **silent**. Choose **Menu > New from template**, drop an oscillator into the tree, or press **Ctrl+M** for Mutate's **Something new**. Then play a note or press **Space** for the Drone. If you still hear nothing, see [Troubleshooting](#38-troubleshooting).

**Can I play notes with my computer keyboard?**
No. Typing in the tree goes to quick insert, so the computer keyboard doesn't play notes. Use a MIDI keyboard, click the on-screen keys, or use the **Drone** (Space), which holds the last note you played.

**Why does middle C say C3?**
FD2 names notes as Ableton does: MIDI note 60 is C3. Some other software calls it C4.

**What's the difference between the plugin and the Standalone app?**
They're identical, except that the Standalone app has an **Options** button for audio and MIDI settings, and always starts from your init patch instead of the last sound. In a DAW, each project remembers its own sound.

**Can I change the colours, or make the text bigger?**
Yes: **Menu > Theme** and **Menu > UI size** ([section 7](#themes-colours-and-ui-size)). A new theme appears the next time the FD2 window opens; colours and size change at once.

**I loaded a template and my envelopes and effects changed. Why?**
Most templates are whole sounds, which set up the synth too. The **Starting points**, four of the **Spectral** templates and **Harmonic layers** leave your synth settings alone ([the templates](#the-templates)). **Ctrl+Z** brings back the formula but not the knobs.

### The formula

**What does "wrap" mean, and why did my block go *around* the node?**
Dropping a **function** on a node makes the node the function's first input: `saw()` becomes `fold(saw())`. That's usually what you want: add an effect to what's there. To **replace** the node instead, hold **Alt** while dropping or clicking. Dropping a **value** (a number, a variable) always replaces.

**I deleted something but the sound didn't stop. Why?**
Deleting leaves an **empty slot**, and empty slots play their default (shown as `uses ...`). That keeps your formula playable. To silence part of a sum, delete the whole `+` branch, or replace the part with `0`.

**What do `_` and `~` mean in the formula text?**
`_` is an empty slot (it plays its input's default). `~` marks a bypassed block or operator, which passes its first input through.

**I typed a name and a knob appeared. What happened?**
Any name that isn't a block, function or variable becomes a **parameter**, with a knob in the Parameters panel. That's a quick way to add knobs: `fold(saw(), drive)`. If you mistyped a block name, you'll see an unexpected knob; check the spelling. Unused parameters are shown faint, and can be removed by right-clicking them.

**How do I copy a part of the formula, drawing and all?**
**Ctrl+C** and **Ctrl+V** (or **Ctrl-drag** it onto another slot, or right-click > **Copy to new sketch**). FD2 keeps what you copied, so a pasted `drawn` node has its own copy of the drawing and a pasted `curve` its curve. Only text from elsewhere (or edited after copying) pastes without them.

**Can I edit a saved block (My blocks) and have every use update?**
No. A saved block is inserted as a copy of its formula. Changing it later doesn't change places where it was already used. Save a new version and delete the old one.

**Why is "Open block" missing for lpf, phaser or layer_fm?**
Those blocks have no plain-math inside: the effects work on the harmonics, and `layer_fm` changes the phase of everything below it. Their Inspector entries still explain what they do.

### Hearing and seeing

**I selected a node and the wave view changed, but the sound didn't. Is that a bug?**
No. Selecting changes what you **see** (highlighted in the formula bar); the sound stays the whole formula. Turn on **Hear selection** to hear only the selected part — the **hearing** label in the top-left of the wave view always shows what is audible.

**What's the faint grey wave behind the amber one?**
The whole formula's output, drawn behind the selected part so you can see how the part contributes.

**What are the faint cycles on the left and right of the wave view?**
Half of the previous cycle and half of the next, behind dashed lines. They show how the wave joins up when it repeats. A big jump at a dashed line is a sharp edge, heard as buzz.

**The wave view says "peak 2.00 (scaled)". Is it clipping?**
No. The view scaled the wave to fit. What you hear depends on Safe output: when it's on (the default), the whole table is normalised. The readout in the top bar shows the gain it applied.

**What does Safe output do, and when should I turn it off?**
It normalises the level across the whole wavetable, removes DC offset and soft-limits the output. Leave it on while designing. Turn it off when you want a sound's raw level, for example to keep a deliberately quiet layer quiet relative to other FD2 instances. Even with it off, FD2 hard-clips at full scale.

**In Spectral mode, `0.5 / harmonic` and `1 / harmonic` show the same bars. Why don't the bars follow my numbers?**
Formula bars are measured against the loudest bar in the whole wavetable, so scaling the whole formula doesn't change the picture. Bar *h* is still exactly your formula's value at `harmonic` = *h*, in proportion to the others; see [Formula bars in Spectral mode](#formula-bars-in-spectral-mode). Drawn bars are different: their height is the level itself.

**I clicked the harmonics strip and got a menu instead of drawing. Why?**
There's nothing to draw into until a `drawn` node (or a layer playing one) is selected. Choose **Draw New** for an empty one, or **Copy Harmonics** to start from what you see.

**I used Copy Harmonics and the sound got louder or different. Why?**
The copy is added to the formula with `+ drawn`, so it plays together with the original. Delete or replace the original part to hear the copy alone.

**Why do the harmonic bars move when I play, even though I don't touch the frame slider?**
The strips follow the newest playing note's frame position. If ENV, LFO, VEL, NOTE or WHEEL is routed to the frame position, notes move through the table, and the strips (and the wave view, 3D highlight, Layers ruler and Mutate tiles) follow.

### Movement and modulation

**My sound doesn't change when I move the frame slider. Why?**
Your formula doesn't use `frame`. The wave view says **static (no 'frame')**. Add motion: a `sweep`, `morph`, `fade`, `peak` or `wobble`, a `curve`, a layer, or `frame` itself.

**How do I make each note evolve on its own?**
Build the change along `frame`, then drag **ENV** (or VEL, NOTE, LFO) onto the frame slider. Every voice has its own frame position, so chords stay independent. See [section 23](#23-modulation-per-note-movement).

**How do I remove a modulation I dropped on the frame slider?**
Turn its knob in the Synth tab's **Frame mod** group back to 0%.

**Why can't I drop ENV or LFO on a parameter knob?**
Parameters reshape the one wavetable all notes share, so a per-note source can't move one for a single note. Route the per-note source to the frame position instead, use a live variable (`env`, `lfo`) in the formula (best in Mono mode), or let the mod wheel move the parameter.

**In Poly mode, velocity in my formula affects every note at once. Why?**
Live variables (`note`, `velocity`, `env`, `lfo`, `wheel`) follow the **newest** note, shared by every held note, because there's one wavetable for all voices. Switch to **Mono Leg** or **Mono Ret** for exact per-note values, or route **VEL** to the frame position for per-note movement in Poly.

**Why do fast mod-wheel moves on a parameter sound slightly stepped?**
Each parameter change re-renders the wavetable, up to about 30 times a second. For perfectly smooth sweeps, route **WHEEL** to the frame position and build the change along `frame`.

### Layers

**Do I need layers? I could just add blocks together.**
You can, and layers *are* blocks (`layer_add` and friends). The Layers view makes one common job much easier: drawing **where in the wavetable** each ingredient is heard, with a curve per lane.

**What does "Make layer" on the BASE row do?**
It turns the base itself into a layer with its own curve, added onto silence. Use it to decide where in the wavetable the original sound is heard. The same command is in the BASE row's right-click menu (**Convert to layer**).

**My lane shows a dashed line and "formula - click to convert to curve". What is that?**
That layer's strength is a formula (a number, `sweep()`, a parameter...) rather than a drawn curve. Click it to turn it into an editable curve with the same shape.

**How do I remove many dots at once?**
Hold **Ctrl** and drag across them: every dot the stroke passes is erased, whatever its height. Or right-click the lane > **Smooth** > **High**, which smooths the curve and refits it with far fewer dots.

**Delete removed my layer when I meant to remove a dot!**
Delete removes the dot **under the mouse** (it's highlighted) first; if there's none, it removes the selected layer. Press **Ctrl+Z** to bring the layer back.

**Why didn't the FM layer change anything?**
FM layers work only in **Waveform** mode. In Spectral mode they have no effect, and the Inspector says so.

**Is Automate the same as automation in my DAW?**
No. **Automate** draws a value across the **wavetable** (first frame to last), so it's heard by moving through the frames. DAW automation moves a knob over time.

**How do I get rid of an AUTO lane?**
Click its **✕**, or right-click the curve in the tree > **Remove automation**. A number takes its place: the curve's value at the current frame.

### Mutate

**Mutate gave me nothing useful. Now what?**
Press **Try again** for a new batch. Change **VARY** (Wave shape, Across the wavetable, Anything) or **START FROM** (Something new). Select just one part of the formula to mutate only that part. When a tile is close, press **B** to breed from it.

**Can I keep my sound and the variation?**
Yes. **Morph to it** puts your sound at the first frame and the variation at the last. **Blend with knob** gives you a crossfade knob. **Keep as sketch** saves the variation next to your sound.

**Why did Mutate close by itself?**
The formula changed while it was open (for example, you pressed Ctrl+Z). Mutate closes so it can't overwrite that change. Open it again.

**Why does Mutate say "No distinct variations found"?**
It couldn't find eight different, audible variations of what you selected. This can happen with a very small part, such as a single number. Select a larger part, or try **Something new**.

### Saving and sharing

**Where are my patches?**
`Documents\FunctionDesigner2\Patches` by default; you can save anywhere. Patches are XML files with the `.fd2patch` extension.

**Does a patch include my saved blocks or my layout?**
No. A patch is only the sound. Saved blocks travel with your DAW project; the layout is your personal preference.

**Can I undo loading a patch?**
The formula part, yes: **Ctrl+Z**. The synth knobs stay as the patch set them.

**How do I make FD2 start with my own sound?**
**Menu > Init patch > Save as init patch**. **Reset init patch** undoes that.

**Why doesn't Ctrl+S save?**
Inside a DAW, Ctrl+S belongs to the host (it saves your project, including FD2's sound). Use **Menu > Save patch...** to save a patch file.

**My DAW shows "Param 3" instead of my knob's name. Can I rename it?**
DAWs can't rename parameters while a plugin is loaded, so the names live in FD2. Hover a knob to see its slot ("Param 3"), then automate that slot in your DAW.

### Performance

**Does a complicated formula cost CPU while I play?**
Only while it re-renders. A static wavetable renders once, in a few milliseconds, then plays back like any wavetable. Re-rendering happens when you edit, move a parameter, or while **live variables** change (as notes play). Fewer frames (the frame count box) render faster.

**Do the formula's filter blocks cost CPU per voice?**
No. `lpf`, `phaser` and the other effect blocks are baked into the wavetable when it renders. The per-voice filter on the Voice tab and the FX chain cost CPU as they run, like any synth.

## 38. Troubleshooting

| Problem | What to check |
| --- | --- |
| **No sound at all** | Is the formula empty (top bar says **silent**)? Is a note playing (press **Space** for the Drone)? Is **Gain** very low? In the Standalone app, check **Options** > audio output device. Is Hear selection on with an empty or silent part selected? |
| **The sound is silent only at some frames** | A layer curve or a motion block may be at 0 there. Look at the 3D view and the Layers lanes. |
| **The plugin doesn't appear in my DAW** | The VST3 must be in `C:\Program Files\Common Files\VST3`. Rescan plugins. If `build.bat` said the copy failed, close the DAW and run it again. |
| **build.bat says the Standalone app is open** | Close `FunctionDesigner2.exe` and run it again: Windows locks a running program's file. |
| **A drop did something unexpected** | Read the bubble before dropping: Wrap / Replace / Fill / Move. Hold **Alt** to replace instead of wrap. **Ctrl+Z** undoes any drop. |
| **"Can't move into own branch"** | You dropped a node onto its own child or parent. Drop it somewhere else, or Ctrl-drag to copy. |
| **"Put inside" is greyed out** | The dragged node has no empty input to take the target. Empty one of its inputs first, or use Morph, Blend, Add or Multiply. |
| **"All 16 parameter slots in use"** | Remove unused parameters (faint names) with right-click > **Remove**. |
| **"All 4 frame routes in use"** | Remove a route with **×** in the FX tab's **Frame →** list. |
| **Dragging on a harmonics strip doesn't draw** | Select a `drawn` node, or a layer playing one. Otherwise a click offers **Copy Harmonics** / **Draw New**. Phases alone make no sound: draw some levels too. |
| **"Invalid range"** | A curve's limits must be two different numbers. |
| **A typed formula is rejected** | Read the red message under the formula bar or in the status line. The usual culprits are a missing `)`, a single `=` (use `==`), or too many inputs. |
| **Keyboard shortcuts don't work in my DAW** | Click inside the FD2 window first, so it has keyboard focus. Some hosts keep certain keys for themselves. |
| **Tips keep appearing / never appear** | **? > Tips on** turns them on or off; **? > Reset tips** shows them all again. |
| **The layout is cramped or panels are missing** | Lower **Menu > UI size**. **Menu > Show** brings back hidden panels. Double-click a splitter to reset it. Delete `%APPDATA%\FunctionDesigner2\UI.settings` to reset the whole layout. |
| **A curve or drawing vanished after pasting** | The pasted text wasn't what FD2 copied last (copied from elsewhere, or edited), so it pasted as plain formula. Copy the node in FD2 again, or use Ctrl-drag or Copy to new sketch. |

## 39. Glossary

| Term | Meaning |
| --- | --- |
| **Automation** | A curve drawn into an input so its value changes across the wavetable. Shown as an AUTO lane in the Layers view. Not the same as DAW automation. |
| **Base** | In a layer, the sound the layer is applied to (its first input). In the Layers view, the sound under every layer. |
| **Blend mode** | How a layer is applied: Add, Subtract, Blend, Multiply or FM. |
| **Block** | A named building block with labelled inputs, such as `fold` or `sweep`. Sound blocks are made of plain math you can reveal with Open block. |
| **Bypass** | Switching a block off temporarily, so it passes its first input through. Shown as `~`. |
| **Curve** | A drawn shape across the wavetable, held by a `curve` node. It runs from 0 to 1 unless it has its own range. |
| **DC offset** | A wave sitting above or below zero on average. Safe output removes it. |
| **Drawn node** | A `drawn` variable holding its own hand-drawn levels and phases for harmonics 1 to 512. |
| **Drone** | A latch that holds the last note played. |
| **Dry** | Inside a layer's wave input, the sound under the layer. |
| **Empty slot** | An unfilled input (`_`), which plays its default. |
| **Frame** | One single-cycle waveform in the wavetable. Also the variable `frame`, from 0 at the first frame to 1 at the last. |
| **Frame position** | Which frame plays: the frame slider plus any modulation. Each voice has its own. |
| **Frame route** | A link that lets the frame position turn an FX or filter knob. |
| **Harmonic** | One sine-wave ingredient of a sound: harmonic 1 is the fundamental, 2 an octave up, 3 an octave and a fifth up, and so on. Also the variable `harmonic` in spectral mode. |
| **Interpolation** | How a curve's dots are joined: Steps, Linear, Smooth, Exponential, Logarithmic. |
| **Lead voice** | The note the live variables and FX routes follow: the newest note in Poly, the only note in Mono. |
| **Live variable** | `note`, `velocity`, `env`, `lfo` or `wheel`: values from what you're playing, used in the formula. |
| **Mutate** | FD2's variation generator. |
| **Node** | One part of the formula tree: a block, operator, number, variable, parameter or empty slot. |
| **Parameter** | A named value with a knob, bound to a host slot (Param 1–16). |
| **Patch** | A saved sound (`.fd2patch`). |
| **Init patch** | The sound New and new instances start from. |
| **Phase** | Position within one cycle (the variable `phase`, 0 to 1). Also a harmonic's starting angle (0° to 360°), shown in the Phase strip. |
| **Range** | The values the bottom and top of a curve's lane stand for. |
| **Sketch** | An extra formula you don't hear, for building and combining. |
| **Spectral mode** | The mode where the formula gives each harmonic's level. |
| **Theme** | One of FD2's seven looks. |
| **Waveform mode** | The mode where the formula gives the wave's shape. |
| **Whole sound** | A template that sets up the synth as well as the formula. |
| **Wavetable** | A stack of frames that a note can move through. |
| **Wrap** | Dropping a function on a node so the node becomes the function's input. |

---

_This guide is maintained alongside the code. If something here doesn't match what you see in FD2, the guide is out of date: please report it. Maintainers: see [MAINTAINING_THE_USER_GUIDE.md](MAINTAINING_THE_USER_GUIDE.md)._
