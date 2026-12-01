# Visual Function Composer - Comprehensive Product Requirements Document

## 1. Executive Summary
The Visual Function Composer is a high-performance, interactive mathematical visualization tool. It allows users to build complex, multi-dimensional functions using a hierarchical tree structure, a natural language formula parser, and real-time parameter controls. The application is designed for audio-visual synthesis, mathematical exploration, and procedural content generation.

---

## 2. User Interface Architecture

### 2.1 General Layout & Visual Theme
The application follows a "Dark IDE" aesthetic, using a palette of deep grays and blacks with vibrant accent colors for different node types.
- **Accent Colors**:
    - **Constants**: Blue/Cyan (`#3b82f6`)
    - **Operators**: Zinc/Gray (`#71717a`)
    - **Functions** (includes Periodic, Unary, Special, Built-in, Filters): Purple/Pink (`#a855f7`)
    - **Parameters**: Green (`#22c55e`)
    - **User Functions**: Orange/Gold (`#f59e0b`)
- **Layout Zones**:
    - **Header**: Fixed height. Displays the app title and a mobile menu button.
    - **Preview Panel**: Occupies the top 40-45% of the viewport. Contains the Canvas, Playback Controls, and Formula Bar.
    - **Editor Workspace**: Occupies the remaining bottom 55-60%. Split into a Sidebar (Palette) and a Main Area (Tree).

### 2.2 Component Breakdown
- **PreviewPanel**:
    - **FFT Histogram**: A small, real-time visualization displayed at the top of the panel. It plots the frequency bins (FFT) of the currently selected waveform. It updates automatically on frame changes or node selection.
    - **Canvas**: 512x256 resolution, rendering the function output.
    - **Playback Controls**: Play/Pause, Speed Slider, Frame Scrubber.
    - **Formula Bar**: A syntax-highlighted input field that reflects the selected node's formula. Includes a "Copy" button to quickly export the formula text.
- **NodePalette**:
    - **Vertical Tabs**: Icons for Constants, Operators, Periodic, Unary, Special, Parameters, Built-in, Filters, User, and Sliders.
    - **Mobile View**: On small screens, categories are accessed via a horizontal scrolling chip list or a dropdown menu.
    - **Grid View**: Displays draggable cards for each node type in the selected category.
- **FunctionTree**:
    - **NodeCard**: A recursive component representing a single node.
    - **Indentation**: Visual nesting using left-border lines to denote hierarchy.
    - **Controls**: Collapse/Expand toggle, Delete button, Copy/Cut buttons, and inline value editing for constants.
- **Parameter Sliders**:
    - A dedicated view for managing active sliders, including Min/Max bounds and current value.
- **Requirements Modal**:
    - A built-in viewer for this document, accessible via a "Book" icon in the sidebar.

---

## 3. Data Model (Node System)

### 3.1 Node Types
The application represents mathematical expressions as a directed tree of "Nodes".
- **`constant`**: Leaf nodes representing static values or global variables.
    - **Variables**:
        - `w`: Normalized horizontal position [0, 1].
        - `x`: Bipolar horizontal position [-1, 1].
        - `y`: Normalized vertical position [0, 1].
        - `z`: Bipolar vertical position [-1, 1].
        - `pi`, `e`: Mathematical constants.
        - `t`: Current time in seconds, incremented by the playback engine.
        - `rand`: A pre-calculated random value per X-coordinate, consistent across frames.
- **`binary_op`**: Operations requiring at least two children.
    - Operators: `+`, `-`, `*`, `/`, `%`, `^`, `&&`, `||`, `<=`, `>=`, `!=`, `==`, `>`, `<`.
    - Note: While mathematically binary, the engine supports n-ary expansion for commutative operators like `+` and `*`.
- **`unary_func`**: Functions requiring exactly one child.
    - Functions: `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh`, `abs`, `floor`, `ceil`, `sqrt`, `exp`, `ln`, `log`, `log2`, `sign`, `rint`, `-` (negation).
- **`periodic_func`**: A sub-type of unary functions specifically for trigonometric operations.
- **`ternary_op`**: Conditional logic requiring exactly three children.
    - Example: `if(condition, then, else)`.
- **`special_func`**: Functions that can take one or more children.
    - Functions: `min`, `max`, `sum`, `avg`.
- **`user_func`**: Reusable sub-trees defined by the user. The number of children matches the number of parameters in the original sub-tree.
- **`param`**: Named slots that act as variables or arguments.
    - **Structure**: A `param` node must have exactly one child to be considered fully valid.
    - **Static Values**: If a parameter represents a static numeric value (e.g., from a slider), that value is contained within a child `constant` node.
    - **Dynamic Expressions**: If a parameter is assigned a formula, that formula's root node becomes the parameter's child.

### 3.2 Node Properties
- **`id`**: A unique string identifier.
- **`type`**: One of the `NodeType` values.
- **`name`**: The display name or symbol (e.g., `sin`, `+`).
- **`value`**: An optional numeric value (primarily for constants and parameters).
- **`children`**: An array of child nodes.
- **`isValid`**: A boolean indicating if the node and its entire sub-tree are mathematically complete.
- **`isParamMissing`**: A boolean indicating if the node is invalid *only* because a parameter slot is empty.
- **`isLocked`**: If true, the node cannot be deleted or structurally changed (used for internal slots in complex nodes).
- **`isCollapsed`**: UI state for hiding children.
- **`tag`**: A descriptive tooltip or label for the node.
- **`color`**: A custom accent color for the node instance.
- **`errorType`**: Indicates if an error is in the node itself (`self`) or a child (`child`).

### 3.3 Validity Rules
A node is considered **Valid** if it meets the following criteria:
1.  **Constants**: Must have 0 children. Name must be a valid number or a known constant string.
2.  **Parameters**: Must have exactly 1 child. If the parameter is "empty" (no child), it is flagged with `isParamMissing: true` and is considered invalid.
3.  **Binary Operators**: Must have at least 2 children.
4.  **Ternary Operators (`if`)**: Must have exactly 3 children.
5.  **Unary/Periodic Functions**: Must have exactly 1 child.
6.  **Special Functions**: Must have at least 1 child.
7.  **User Functions**: Must have a number of children equal to the number of parameters defined in the function's root.
8.  **Sub-tree Validity**: A node is only fully valid if all its children are also valid.

---

## 4. Mathematical Engine

### 4.1 Evaluation Context
- **Resolution**: 512 (X) x 256 (Y).
- **Variables**:
    - `w`: Normalized horizontal position [0, 1].
    - `x`: Bipolar horizontal position [-1, 1].
    - `y`: Normalized vertical position [0, 1].
    - `z`: Bipolar vertical position [-1, 1].
    - `rand`: A pre-calculated random value per X-coordinate, consistent across frames.

### 4.2 Truthiness & Logic
- **Conditionals**: For the `if(condition, then, else)` operator, the condition is evaluated as:
    - **True**: Any value not equal to `0`.
    - **False**: Exactly `0`.
- **Logical Operators**: `&&` and `||` follow the same truthiness rules, returning `1` for true and `0` for false.

### 4.3 Evaluation Error Handling
- **Division by Zero**: Returns `0`.
- **Modulo by Zero**: Returns `0`.
- **Invalid Math (e.g., sqrt(-1))**: Returns the result of the underlying JavaScript `Math` function (usually `NaN`), which the renderer treats as `0` or a transparent pixel.
- **Missing Parameters**: If a node is invalid due to missing parameters, the engine returns `0` for that sub-tree.

---

## 5. Formula System

### 5.1 Compiler (Tree to Text)
- Converts the tree into a human-readable string.
- **Precedence**: Uses a priority system (0 to 10) to determine when to wrap expressions in parentheses.
- **Parameter Syntax**:
    - **Static**: If a parameter's child is a simple `constant` node, it compiles as `name:value` (e.g., `freq:440`).
    - **Dynamic**: If a parameter's child is any other node type, it compiles as `name:(child_formula)` (e.g., `freq:(sin(t))`).
- **Opaque Markers**: Uses zero-width space markers (`\u200B`) to wrap complex nodes, allowing the parser to identify them as single units.

### 5.2 Parser (Text to Tree)
- **Tokenization**: Uses regex to split input into numbers, identifiers, operators, and parentheses.
- **Assignment Syntax**: Recognizes the `name:expression` or `name:(expression)` syntax to assign values or sub-trees to parameters.
- **Implicit Multiplication**: Automatically inserts `*` between:
    - A number and an identifier (e.g., `2x` -> `2*x`).
    - An identifier and a parenthesis (e.g., `x(y+1)` -> `x*(y+1)`), **unless** the identifier is a recognized function name (e.g., `sin(x)` remains a function call).
    - A number and a parenthesis (e.g., `2(x+1)` -> `2*(x+1)`).
- **Operator Ambiguity Resolution**:
    - **Negation vs. Subtraction**: The character `-` is parsed as a `unary_func` (negation) if it appears at the start of an expression or immediately after an operator or opening parenthesis. Otherwise, it is parsed as a `binary_op` (subtraction).
- **Error Handling**:
    - If the parser encounters an unknown token or a syntax error, it returns `null`.
    - If the parser finishes but has remaining tokens (unbalanced parentheses), it returns `null`.
    - The UI preserves the previous valid tree if parsing fails.

---

## 6. Built-in Function Definitions
The application provides a rich library of pre-defined functions to simplify complex math. These are implemented as `UserFunction` templates with pre-defined formulas and parameter slots.

### 6.1 Utility & Logic
- **`clamp(v, lo, hi)`**: Clamps `v` between `lo` and `hi`.
- **`lerp(a, b, t)`**: Linear interpolation between `a` and `b` by factor `t`.
- **`inv_lerp(a, b, v)`**: Inverse linear interpolation (returns `t`).
- **`remap(v, i0, i1, o0, o1)`**: Maps `v` from input range `[i0, i1]` to output range `[o0, o1]`.
- **`smoothstep(v, e0, e1)`**: Smooth interpolation between edges.
- **`saturate(v)`**: Clamps `v` between `0` and `1`.
- **`rect(v, c, w)`**: Rectangular pulse centered at `c` with width `w`.
- **`pulse(v, s, e, f)`**: Smooth pulse with fade-in/out.
- **`mirror(v, c)`**: Reflects `v` around `c`.
- **`quantize(v, s)`**: Reduces resolution to `s` steps.
- **`step(v, edge)`**: Returns `1` if `v >= edge`, else `0`.
- **`sigmoid(v)`**: Standard logistic function.
- **`gaussian(v, m, s)`**: Normal distribution curve.
- **`dist_2d(x1, y1, x2, y2)`**: Euclidean distance between two points.
- **`soft_clip(v, t)`**: Soft saturation/clipping above threshold `t`.
- **`bias(v, b)`**: Schlick bias function.
- **`gain(v, g)`**: Schlick gain function.
- **`wrap(v, s)`**: Wraps `v` within range `[0, s]`.
- **`bend(v, amt)`**: Non-linear curve bending.

### 6.2 Waveforms & Oscillators
- **`tri_wave(v, f)`**: Triangle waveform.
- **`sq_wave(v, f)`**: Square waveform.
- **`sync(v, f)`**: Hard sync sawtooth oscillator.
- **`bit_crush(v, bits)`**: Digital resolution reduction.

### 6.3 Signal Processing (Filters)
- **`low_pass(x, cutoff)`**: Hard low-pass filter.
- **`high_pass(x, cutoff)`**: Hard high-pass filter.
- **`band_pass(x, center, width)`**: Hard band-pass filter.
- **`notch(x, center, width)`**: Hard notch (band-stop) filter.
- **`smooth_bp(x, center, width)`**: Smooth cosine band-pass filter.
- **`comb(x, teeth)`**: Comb filter effect.
- **`window(x, offset, width)`**: Windowing function.

---

## 7. Interaction Mechanics

### 7.1 Drag and Drop Mechanics
- **Precedence**: Node-specific interactions (dragging a node, clicking a button) always take precedence over workspace-level interactions (marquee selection).
- **Replace**: Dropping a node onto a target's header replaces the target node and its sub-tree.
- **Set Parameter**: Dropping a node onto a `param` node sets it as the parameter's child.
- **Insert Parent (Wrap)**: Dropping a node onto a specific "Wrap" zone (usually the top/bottom edge of a node) makes the dragged node the new parent of the target.
- **Rearrange**: Dragging a node among its siblings changes their horizontal/vertical order. Visual indicators (insertion lines) must appear to show the drop location.
- **Stamp Mode**: Holding `Alt` while clicking a node in the palette "stamps" it into the currently selected node's position (or as a child if it's a parameter).
- **Edge Cases**:
    - **Self-Nesting**: The system prevents dropping a node into its own descendant (circularity check).
    - **Collapsed Targets**: Dropping a node onto a collapsed parent node automatically expands it to show the new child.
    - **Locked Nodes**: Dragging a locked node is permitted (to move it), but dropping another node *onto* it to replace it is forbidden.

### 7.2 Parameter & Slider Behavior
- **Global Synchronization**: Any `param` node can be toggled as a "Slider". Moving a slider updates the `value` property of all parameters with the same name across the project.
- **Scoping & Shadowing**:
    - **Local Priority**: When evaluating a User Function, parameters passed as arguments take precedence over global sliders of the same name.
    - **Global Fallback**: If a parameter name is not provided as an argument to a User Function, the engine falls back to the global slider value or the node's default value.
- **Paste Behavior**: Pasting a `param` node generates a new unique `id` for the node instance, but preserves the `name`. This ensures the new node automatically binds to any existing global slider or function argument with that name.

### 7.3 Hierarchy Constraints
- **Flat Parameter Namespace**: To prevent recursive or circular parameter definitions, the system forbids adding a `param` node as a descendant (at any depth) of another `param` node during tree construction.
- **User Function Boundary**: User Functions provide a scoping boundary. While a User Function may contain internal parameters, it is treated as a single "opaque" node when placed inside a parameter slot, satisfying the hierarchy constraints while allowing complex nested logic.

### 7.4 Multi-Select & Bulk Actions
- **Selection Marquee**:
    - **Trigger**: Dragging on the workspace background creates a selection box.
    - **Interference Prevention**: To prevent accidental marquee triggers while attempting to rearrange nodes, the marquee **MUST** require the `Ctrl` (or `Cmd`) key to be held if the drag starts within 20px of any node boundary.
    - **Background Drag**: If the drag starts on a clearly empty area of the workspace, no modifier is required.
    - **Selection Logic**: Any node whose header or main body intersects the marquee rectangle is added to the selection group.
- **Modifier Keys**:
    - **Shift + Click**: Toggles the selection state of an individual node without deselecting others.
    - **Ctrl/Cmd + A**: Selects all nodes in the current tree.
- **Bulk Operations**:
    - **Delete**: Removes all selected nodes (and their sub-trees). If a selected node is a child of another selected node, the parent's deletion takes precedence.
    - **Copy/Cut**: Copies all selected nodes to the clipboard as a collection, preserving their relative hierarchical relationships.
    - **Drag**: Moving one selected node moves the entire selection group, maintaining their relative positions if they are siblings.
    - **Collapse/Expand**: Toggling the state of one selected node applies the same state to all other selected nodes.
- **Visual Feedback**: Selected nodes are rendered with a vibrant accent border and a "Selected" badge in the header.

---

## 8. User Functions
User Functions are the primary mechanism for modularity and reuse within the application.

### 8.1 Lifecycle & Definition
- **Creation**: Users can select any sub-tree and click "Save as Function". This prompts for a name and a custom accent color.
- **Parameter Extraction**: The system recursively scans the sub-tree for `param` nodes. Each unique parameter name becomes an input slot for the User Function instance.
- **Default Values**: Built-in functions can specify default values or formulas for their parameters, which are automatically populated when the function is first placed.
- **Parameter Tags**: Parameters can have descriptive tags (e.g., "Cutoff frequency") that appear as tooltips in the UI.
- **Encapsulation**: The internal logic of the User Function is hidden from the main tree view (opaque node) to reduce visual complexity.
- **Instance Synchronization**: Updating the definition of a User Function in the palette immediately propagates changes to all instances of that function across the project.
- **Editing**: Clicking "Edit" on a User Function in the palette opens its definition in a dedicated "Definition Mode". In this mode, the main tree area is replaced by the function's root, allowing structural changes.

### 8.2 Scoping & Evaluation
- **Local Scope**: Parameters inside a User Function are scoped to that instance.
- **Argument Passing**: When a User Function is used, its input slots (parameters) can be filled with other nodes. These nodes are evaluated and their results are passed into the function's internal logic.
- **Global Fallback**: If an internal parameter name matches a global slider name and no argument is provided, the global slider value is used.

---

## 9. Context Menu
A right-click context menu provides quick access to node-specific actions.

### 9.1 General Actions
- **Copy/Cut/Paste**: Standard clipboard operations.
- **Delete**: Removes the node.
- **Duplicate**: Creates an immediate copy of the node and its sub-tree.

### 9.2 Mathematical Transformations
- **Invert (Negate)**: Wraps the node in a `-` (negation) unary function.
- **Scale (x2)**: Wraps the node in a `*` operator with a constant `2`.
- **Add Constant**: Quickly adds a `0` constant as a child (useful for parameters).

### 9.3 UI Actions
- **Collapse/Expand All**: Toggles the visibility of all descendants.
- **Rename/Edit**: Triggers the inline editing mode for the node's name or value.
- **Set Tag**: Opens a modal to add a descriptive label to the node.

---

## 10. Persistence & History
- **Undo/Redo**: Every structural change is pushed to a history stack.
- **Clipboard**: Supports Copy/Cut/Paste of sub-trees.
    - **Portability**: When a `user_func` is copied, its entire underlying definition (the root node and parameter names) is bundled. This allows the function to be pasted into different projects or sessions even if the target project doesn't have the function in its palette.
    - **ID Generation**: Pasting a node generates new unique IDs for the entire sub-tree to avoid collisions.
- **Project Files**: The entire state (trees, user functions, sliders) can be exported as a JSON file.

---

## 11. Keyboard Shortcuts
To enhance the "IDE" experience, the application supports several keyboard shortcuts:
- **`Ctrl/Cmd + Z`**: Undo the last action.
- **`Ctrl/Cmd + Y`**: Redo the last undone action.
- **`Ctrl/Cmd + C`**: Copy the selected node and its sub-tree to the internal clipboard.
- **`Ctrl/Cmd + X`**: Cut the selected node (copy and then delete).
- **`Ctrl/Cmd + V`**: Paste the clipboard content as a child of the selected node (if valid).
- **`Delete / Backspace`**: Delete the selected node (unless it is locked).
- **`Escape`**: Deselect the current node or cancel an active drag operation.

---

## 12. Web Audio Engine
The application includes a high-fidelity audio synthesis engine that maps mathematical functions to sound in real-time.

### 12.1 Audio Mapping & Synthesis
- **Sample Rate**: The root node of the function tree is evaluated at the audio sample rate (typically 44.1kHz or 48kHz).
- **Periodic Wave Synthesis**: The engine converts the evaluated frame data into a `PeriodicWave` object. This allows for alias-free synthesis of complex waveforms.
- **Frame Crossfading**: To prevent audible clicks when the function changes between frames (e.g., due to a slider movement), the engine implements a 50ms linear crossfade between the previous and current waveform.
- **Range Mapping**: Values are typically expected in the `[-1, 1]` range for bipolar signals. Unipolar signals `[0, 1]` are automatically centered if used as a primary audio source.

### 12.2 Controls & Safety
- **Master Gain**: A global volume control with a logarithmic scale (0% to 100%).
- **Hard Limiter**: An internal safety mechanism that clips signals exceeding `0dBFS` to prevent digital distortion and protect hardware.
- **Audio Toggle**: A global switch to enable/disable the Web Audio context. Disabling the context stops all evaluation and frees system resources.

---

## 13. FFT Visualization
The application includes a real-time FFT (Fast Fourier Transform) analyzer to visualize the spectral content of the generated waveforms.

### 13.1 Histogram Display
- **Passive Visualization**: The FFT is a passive display element and does not require specific nodes in the function tree.
- **Automatic Updates**: The histogram updates its data automatically whenever:
    - The playback engine moves to a new frame (`t` or `y/z` changes).
    - A different node in the tree is selected (changing the "active" waveform being analyzed).
- **Visual Style**: Rendered as a series of vertical bars (bins). The X-axis represents frequency (logarithmic or linear), and the Y-axis represents amplitude (dB or normalized).
- **Placement**: Displayed as a compact strip above the main Canvas in the Preview Panel.

### 13.2 Analysis Parameters
- **Windowing**: Uses a standard windowing function (e.g., Hann or Blackman) to reduce spectral leakage.
- **FFT Size**: Fixed at a power of two (e.g., 1024 or 2048 bins) to balance resolution and performance.

---

## 14. 3D Surface Plotting
The application supports rendering functions as dynamic 3D surfaces, providing a different perspective on mathematical relationships.

### 14.1 Rendering Engine & Geometry
- **Technology**: Uses Three.js for hardware-accelerated 3D rendering.
- **Vertex Displacement**: A high-density plane geometry (e.g., 256x256 vertices) is used. The height (Y-axis) of each vertex is calculated by evaluating the function at the vertex's X and Z coordinates.
- **Resolution Scaling**: Users can adjust the mesh density to balance visual quality and performance.

### 14.2 Interaction & Visuals
- **Orbit Controls**: Full 3D navigation (Rotate, Zoom, Pan).
- **Color Mapping**:
    - **Height Map**: Surface color is determined by the vertex height (e.g., a gradient from blue at the bottom to white at the top).
    - **Secondary Function**: A separate function tree can be used to determine the surface color, allowing for complex multi-dimensional visualizations (e.g., height represents amplitude, color represents phase).
- **Lighting & Shading**:
    - **Directional Light**: Casts shadows to emphasize the surface topology.
    - **Wireframe Mode**: Toggles the visibility of the underlying triangular mesh.

---

## 15. Performance Considerations
The application is designed to remain responsive even with deeply nested trees and complex user functions.
- **Canvas Rendering**: Uses a dedicated `requestAnimationFrame` loop. The mathematical evaluation is decoupled from the React render cycle to ensure smooth 60fps visuals.
- **Memoization**: The evaluation engine uses a "dirty" flag or structural comparison to avoid re-evaluating sub-trees that haven't changed.
- **Worker Potential**: While currently running on the main thread, the engine is architected to be easily moved to a Web Worker if extremely high-resolution evaluation is required in the future.
- **React Optimization**: Uses `useMemo` and `useCallback` extensively to prevent unnecessary re-renders of the large tree structure.

---

## 16. Error Conditions & Behavior Summary

| Condition | System Behavior | UI Feedback |
| :--- | :--- | :--- |
| **Invalid Formula Syntax** | Parser returns `null`. | Input field may show red border or preserve previous text. |
| **Missing Child Node** | Node marked `isValid: false`, `isParamMissing: true`. | Node card shows a dashed border or "empty slot" indicator. |
| **Circular Reference** | Drag and drop prevents this at the interaction level. | Drag target becomes "invalid" (red highlight). |
| **Division by Zero** | Engine returns `0`. | Preview shows `0` value (usually black/flat). |
| **Parameter Name Collision** | System synchronizes all parameters with the same name. | All instances update simultaneously. |

---

## 17. User Stories

### 17.1 The Sound Designer (FM Synthesis)
**Goal**: Create a rich, evolving drone sound using Frequency Modulation.
- **Action**: The user starts with a `sin` function.
    - **Formula**: `sin(x)`
- **Action**: They add a `param` named `freq` to the `sin` node.
    - **Formula**: `sin(freq:x)`
- **Action**: Instead of a constant, they plug another `sin` function into the `freq` parameter.
    - **Formula**: `sin(freq:(sin(x * 10)))`
- **Action**: They add a `param` named `mod_amt` to control the depth of modulation.
    - **Formula**: `sin(freq:(sin(x * 10) * mod_amt:0.5))`
- **Outcome**: By adjusting the `mod_amt` slider, the user hears (and sees) the signal transform from a pure tone into a complex, harmonic-rich timbre. The FFT Histogram visually shows the sidebands appearing around the carrier frequency.

### 17.2 The Generative Artist (Procedural Textures)
**Goal**: Create a "living" organic texture that never repeats exactly.
- **Action**: The user combines `sin(x * 5 + t)` and `cos(y * 5 - t)`.
    - **Formula**: `sin(x * 5 + t) + cos(y * 5 - t)`
- **Action**: They multiply the result by the `rand` variable to add "grain".
    - **Formula**: `(sin(x * 5 + t) + cos(y * 5 - t)) * rand`
- **Action**: They wrap the entire expression in a `mirror` function to create symmetry.
    - **Formula**: `mirror((sin(x * 5 + t) + cos(y * 5 - t)) * rand, 0)`
- **Outcome**: The canvas displays a kaleidoscopic, shimmering pattern that evolves smoothly over time.

### 17.3 The Math Educator (Visualizing Filters)
**Goal**: Demonstrate how a low-pass filter affects a square wave.
- **Action**: The user creates a `sq_wave(x, 10)`.
    - **Formula**: `sq_wave(x, 10)`
- **Action**: They drop a `low_pass` node onto the square wave.
    - **Formula**: `low_pass(sq_wave(x, 10), cutoff:0.5)`
- **Action**: They connect a slider to the `cutoff` parameter.
    - **Formula**: `low_pass(sq_wave(x, 10), cutoff:0.8)`
- **Outcome**: As the user moves the slider, students see the sharp edges of the square wave round off. The FFT Histogram clearly shows the high-frequency harmonics being attenuated in real-time.

---

## 18. Complex Use Cases

### 18.1 Nested User Functions (The "Vibrato" Pattern)
A user defines a function `vibrato(val, rate, depth)` which returns `val + sin(t * rate) * depth`.
They then define a `lead_synth` function that uses `vibrato` on its main frequency parameter.
**Requirement Alignment**: This demonstrates the "User Function Boundary" (7.4) and "Scoping & Shadowing" (7.2), where `t` is global but `rate` and `depth` are local to the instance.

### 18.2 Conditional Masking (Split-Screen)
Using the `if` operator: `if(x < 0, sin(y * 10), cos(x * 10))`.
- **Behavior**: The left half of the screen renders a horizontal sine wave, while the right half renders a vertical cosine wave.
- **Requirement Alignment**: Demonstrates "Truthiness & Logic" (4.2) and "Ternary Operators" (3.1).

---

## 19. Example Formulas & Tree Structures

### 19.1 Rhythmic Pulse Generator
**Formula**: `gate(sin(t * bpm / 60 * pi), 0.5) * sin(x * 100)`
- **Tree Structure**:
    - `*` (Binary Op)
        - `gate` (Built-in)
            - `sin` (Unary Func)
                - `*` (Binary Op)
                    - `t` (Constant)
                    - `/` (Binary Op) ... and so on.
        - `sin` (Unary Func)
            - `*` (Binary Op)
                - `x` (Constant)
                - `100` (Constant)

### 19.2 Audio-Reactive Plasma
**Formula**: `smoothstep(dist_2d(x, y, 0, 0), 0, 0.5) * sin(t + dist_2d(x, y, sin(t), cos(t)))`
- **Behavior**: A glowing orb at the center pulses in size, while a plasma-like wave swirls around it.
- **Requirement Alignment**: Uses "Built-in Functions" (6.1). The FFT Histogram above the canvas provides real-time spectral feedback of this complex signal.
