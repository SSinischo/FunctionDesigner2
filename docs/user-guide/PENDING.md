# Changes not yet in the user guide

One line per user-visible change, added as features land. The next guide pass documents them and empties this list.

- Tree right-click: Automate turns a number, parameter or empty number input into a curve drawn across the wavetable (Remove automation turns it back).
- Layers view: each automation curve gets its own AUTO lane below the layers, named for what it drives (e.g. "sine › cycles"), with a remove button.
- Layers view: curve lanes can have any range; its limits show at the right of the lane's header, beside the curve's top and bottom: drag one up/down (Shift: fine) or double-click it to type a value (or right-click > Range... for both). The header's buttons sit to their left.
- Layers view, curve right-click: Whole numbers makes a curve step between whole values (on by default for cycles, count and bits).
- Layers view: the curve's value shows beside the mouse while drawing; "here:" and the tall-lane scale show real values for ranged curves.
- Inspector: a curve shows its value at the current frame in its own units, and its range.
- Layers view, BASE lane: while the base (or the outermost layer) is selected, Base only / Base + layers buttons pick whether the preview shows the base alone or everything mixed.
- Harmonic bars: with a layer selected whose source is drawn harmonics, the bars edit that drawing directly (no Copy / Draw New prompt).
- Layers view: the drawing readout shows the frame as well as the value ("frame 0.50 · 4").
- Layers view: lanes no longer show as expanded at normal height (the expand button and its scale labels were wrongly lit at larger UI sizes).
- Tree: a curve shown as a chip (e.g. the innermost layer's strength, or an automated input) draws the curve instead of the word "curve".
- Harmonic bars: in the Layers view with the base selected, Copy Harmonics / Draw New (and generating right-click operations) add a new drawn-harmonics layer on top of the stack instead of "+ drawn" in the tree.
- Dials (all themes except Slate): the lit track is a gradient, lighter toward the value, and a bit brighter overall.
- Tree: click "New sketch" (or below it) to de-select the node and paste (Ctrl+V or right-click > Paste) into a new sketch; the previous node still plays and plots.
- Nocturne (default theme): new sunrise colours (amber main, rose second) on black panels with a faint amber shine from the top of each card; knobs, parameter dials and the frame slider use the second colour; fine scale ticks on knobs and ruler ticks along the wave view's edges.
