export const REQUIREMENTS_MD = `# Visual Function Composer - Product Requirements Document

## 1. Executive Summary
The Visual Function Composer is an interactive mathematical visualization tool. It allows users to build complex, multi-dimensional functions using a hierarchical tree structure, a natural language formula parser, and real-time parameter controls. The application is designed for audio-visual synthesis, mathematical exploration, and procedural content generation.

## 2. User Interface Architecture

### 2.1 Visual Identity & Layout
- **Theme**: High-contrast "Dark IDE" aesthetic.
- **Layout Zones**:
    - **Header**: Displays the application title and project-level actions (Export/Import/Requirements).
    - **Preview Panel**: Top section containing the visualization canvas, playback controls, and the formula bar.
    - **Editor Workspace**: Bottom section split into a Sidebar (Palette) and a Main Area (Function Tree).

### 2.2 Component Breakdown
- **Visualization Canvas**: A real-time display of the function's output.
- **Playback Controls**:
    - **Play/Pause**: Toggles the animation.
    - **Speed Slider**: Adjusts the rate of time progression.
    - **Frame Scrubber/Slider**: Allows users to manually navigate through the animation timeline.
- **Formula Bar**: 
    - A bi-directional text input that reflects the currently selected part of the function.
    - Provides immediate feedback on syntax validity.
- **Node Palette**: 
    - Categorized list of building blocks (Constants, Operators, Functions, etc.).
    - Supports vertical tabs for quick navigation.
- **Function Tree**: 
    - A recursive visual representation of the function hierarchy.
    - Uses indentation and visual connectors to show nesting.
    - Provides controls for collapsing branches, deleting nodes, and copying/pasting.

## 3. Building Blocks (Node System)

### 3.1 Constants & Variables
- **Static Values**: Fixed numbers that can be edited inline.
- **Spatial Variables**:
    - \`w\`: Normalized horizontal position [0, 1].
    - \`x\`: Bipolar horizontal position [-1, 1].
    - \`y\`: Normalized vertical position [0, 1].
    - \`z\`: Bipolar vertical position [-1, 1].
- **Mathematical Constants**: \`pi\` (3.1415...) and \`e\` (2.7182...).
- **Randomness**: \`rand\` provides a consistent random value per coordinate.

### 3.2 Operators & Functions
- **Binary Operators**: Standard arithmetic (\`+\`, \`-\`, \`*\`, \`/\`, \`%\`, \`^\`), logical (\`&&\`, \`||\`), and comparison (\`<=\`, \`>=\`, \`!=\`, \`==\`, \`>\`, \`<\`).
- **Unary Functions**: Single-input operations like \`sin\`, \`cos\`, \`abs\`, \`sqrt\`, \`log\`, etc.
- **Special Functions**: Operations that can take multiple inputs, such as \`min\`, \`max\`, \`sum\`, and \`avg\`.
- **Conditionals**: \`if(condition, then, else)\` logic for branching expressions.

### 3.3 Parameters
- **Behavior**: Parameters act as named slots that can hold either a static value or a dynamic sub-expression.
- **Global Synchronization**: Multiple parameters with the same name are linked. Updating one (e.g., via a slider) updates all instances across the project.
- **Slider Promotion**: Any parameter can be toggled to appear as a global slider in the UI for real-time manipulation.

### 3.4 User-Defined Functions
- **Creation**: Users can select any sub-tree and save it as a reusable function.
- **Reusability**: Saved functions appear in the "User" category of the palette.
- **Arguments**: When a user function is placed in a tree, it automatically generates input slots (parameters) based on the parameters defined in the original sub-tree.

## 4. Mathematical Engine & Formula System

### 4.1 Evaluation Logic
- **Truthiness**: Any non-zero value is treated as "True"; zero is "False".
- **Error Handling**: 
    - Division or modulo by zero returns \`0\`.
    - Invalid operations (like \`sqrt(-1)\`) are handled gracefully, typically returning \`0\` to prevent visualization artifacts.
    - Incomplete branches (missing inputs) return \`0\` for that sub-tree.

### 4.2 Formula Parsing
- **Implicit Multiplication**: Automatically interprets \`2x\` as \`2 * x\` and \`x(y)\` as \`x * (y)\`.
- **Syncing**: Changes in the tree update the formula bar, and valid formulas typed into the bar update the tree.
- **Parameter Assignment**: Typing \`name:expression\` in the formula bar assigns the expression to the parameter named \`name\`.

## 5. Predefined Function Library
- **Utility**: \`clamp(val, min, max)\`, \`lerp(a, b, t)\`, \`mirror(val, center)\`, \`gate(val, threshold)\`, \`bipolar(val)\`.
- **Signal Processing**: \`low_pass\`, \`high_pass\`, \`band_pass\`, \`notch\`, \`smooth_bp\`, \`comb\`, \`window\`.

## 6. Interaction Mechanics
- **Drag and Drop**:
    - **Replace**: Dropping a node onto another replaces it.
    - **Wrap**: Dropping a node onto a "Wrap" zone makes it the parent of the target.
    - **Rearrange**: Change the order of inputs for multi-input operators.
- **Constraints**: Circular references (dragging a node into its own descendant) are forbidden.
- **Keyboard Shortcuts**: Standard \`Ctrl+Z/Y\` (Undo/Redo), \`Ctrl+C/X/V\` (Copy/Cut/Paste), and \`Delete\`.

## 7. Persistence & Performance
- **History**: Full undo/redo stack for all structural changes.
- **Export/Import**: Projects can be saved to and loaded from JSON files.
- **Responsiveness**: The visualization updates in real-time at 60fps, decoupled from the UI rendering to ensure a fluid experience even with complex functions.
`;
