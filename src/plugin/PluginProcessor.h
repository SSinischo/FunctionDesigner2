#pragma once

#include <bitset>

#include "core/Document.h"
#include "core/HarmonicOps.h"
#include "core/Layers.h"
#include "core/Renderer.h"
#include "core/Sample.h"
#include "core/Templates.h"
#include "engine/SynthEngine.h"
#include "plugin/Parameters.h"
#include "plugin/RenderService.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>
#include <map>
#include <optional>

namespace fd2
{

/** Converts between std::string (UTF-8, used by the core) and juce::String. */
inline juce::String toJuce (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
inline std::string toStd (const juce::String& s) { return s.toStdString(); }

class FD2Processor : public juce::AudioProcessor,
                     private juce::Timer
{
public:
    FD2Processor();
    ~FD2Processor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void documentChanged() {}
        virtual void renderUpdated() {}
        virtual void statusChanged() {}
        /** Something happened that a first-time user may want explained (see ui/Tips). */
        virtual void tipEvent (const juce::String& /*tipId*/) {}
    };

    void addListener (Listener* l) { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

    juce::AudioProcessorValueTreeState& parameters() noexcept { return apvts; }
    const Document& document() const noexcept { return doc; }
    std::shared_ptr<const RenderResult> latestRender() const noexcept { return latest; }
    juce::MidiKeyboardState& keyboardState() noexcept { return keyboard; }
    const SynthEngine& synth() const noexcept { return engine; }
    bool isMonoMode() const noexcept { return cache.voiceMode != nullptr && cache.voiceMode->load() > 0.5f; }

    //==============================================================================
    // Editing API (message thread). Every call is one undoable step.

    /** Runs an edit. If it reports no change, nothing is recorded and its message is shown. Returns true if changed. */
    bool edit (const std::function<EditResult (Document&)>& fn);

    void select (uint64_t id);
    void toggleCollapsed (uint64_t id); // view state only: not undoable, no re-render
    void undo();
    void redo();

    /** Replaces the whole formula. Returns an error message, or an empty string on success. */
    juce::String setFormulaText (const juce::String& text);

    void applyItem (uint64_t targetId, const InsertItem& item, bool invert);
    /** Loads a template as one undo step. A whole sound (see Template) also resets the synth and applies its settings. */
    void loadTemplate (const Template& t);
    void setMode (Mode m);
    void setSafeOutput (bool on);
    void setHearSelection (bool on);
    void setFrameCount (int frames);
    void openBox (uint64_t id);
    void set3DAxis (const std::string& axis);

    void makeParameter (uint64_t numberNodeId);
    int createParameter (const std::string& baseName); // returns slot or -1
    void renameParameter (int slot, const juce::String& newName);
    void setParameterRange (int slot, double minValue, double maxValue);
    void setParameterWheelDepth (int slot, double depth);
    void removeParameter (int slot);

    /** Current value of a slot in formula units (minValue..maxValue). */
    double parameterValue (int slot) const;
    juce::RangedAudioParameter* slotParameter (int slot) const;

    void saveSelectionAsBlock (const juce::String& name);
    void deleteUserBlock (size_t index);

    // Harmonic drawing: begin (one undo step), set values while dragging, end.
    // Each 'drawn' node has its own drawing (levels and phases), and drawing edits the selected one. With no drawn
    // node selected, the first levels stroke adds a new one (see addDrawnNode) and selects it; phases can only be
    // drawn on a selected drawn node.
    void beginDrawing (HarmonicChannel channel = HarmonicChannel::Levels);
    void setDrawn (int harmonicIndex, float value);
    /** Sets the value at a grid position: 1/kHarmonicTicks of a harmonic, so in-between harmonics too. */
    void setDrawnAt (int tick, float value);
    void endDrawing();
    void clearDrawn();
    /** A right-click operation on the selected drawn node's levels or phases (one undo step). `tick` is the
        clicked grid position (1/kHarmonicTicks of a harmonic); `count` is how many harmonics the whole-spectrum
        operations fill (the ones the view shows). With no drawn node selected, level operations that make
        something (generate, randomize) add a new drawn node, as drawing does. */
    void applyHarmonicOperation (HarmonicChannel channel, HarmonicOp op, int tick, uint32_t seed, int count = kDrawnHarmonics);
    /** Adds a new drawn node with these levels and phases (both may be empty) and selects it (one undo step):
        '+ drawn' in the tree that holds the selection, or a new layer when the Layers view shows with its base
        selected (see addDrawnNode). */
    void addDrawnNodeWith (std::vector<float> levels, std::vector<float> phases);
    /** Sets the selected drawn node's levels to these whole harmonics at full level, every other harmonic off
        (one undo step). With no drawn node selected, adds one with them, as addDrawnNodeWith does. */
    void setDrawnHarmonics (const std::vector<int>& harmonics);
    /** The drawing the harmonic editor edits: the selected node when it is a 'drawn' node, or the selected layer's
        source when that is one (see drawnNodeToEdit); else nullptr. */
    const Node* selectedDrawnNode() const;
    /** True when the Layers view is showing and its base lane holds the selection (not a layer or a curve):
        then a new drawn node goes on as a new layer (see addDrawnNode). */
    bool newDrawingIsALayer() const;

    // ---- Layers across the wavetable (see core/Layers.h) ------------------------------
    /** The layer stack the Layers view shows, in the tree that holds the selection. */
    LayerStack currentLayerStack() const;
    /** The root of the tree that holds the selection (the formula or a sketch). */
    const Node* selectedTreeRoot() const;

    /** One new layer to add: what it applies and how. */
    struct NewLayer
    {
        BlendMode mode = BlendMode::Add;
        NodePtr wave;
        std::string label; // for the status line, e.g. "harmonic 4"
    };

    /** Adds layers (one undo step), each on top of the last. With targetId 0 they go on top of the shown
        stack (or around the whole formula when it has none); otherwise around that node. The first new
        layer is selected, or its wave when that is a drawn node (so you can draw it straight away). */
    void addLayers (const std::vector<NewLayer>& layers, uint64_t targetId = 0);
    /** Adds one blank layer (one undo step), placed as addLayers places them, and selects it. Its wave is
        empty and it starts muted, so it is silent until its source is chosen (setLayerWave unmutes it). */
    void addBlankLayer (uint64_t targetId = 0);
    /** Pastes a copy of a layer (see copyOfLayer; drawings included), placed as addLayers places them, and selects it. */
    void pasteLayer (const Node& layer, uint64_t targetId = 0);
    void setLayerBlendMode (uint64_t layerId, BlendMode mode);
    /** Replaces a layer's wave (its source). A blank layer (see addBlankLayer) is unmuted too. */
    void setLayerWave (uint64_t layerId, const NewLayer& wave);
    void removeLayer (uint64_t layerId);
    void moveLayer (uint64_t layerId, int direction);
    void toggleLayerMute (uint64_t layerId);
    void layerTheBase (uint64_t baseId);
    /** Replaces a layer's strength (when it isn't a curve) with a curve that follows it, so it can be drawn. */
    void makeStrengthACurve (uint64_t layerId, const Curve& following);
    /** Replaces a layer's strength input with a formula/modulator node (e.g. sweep(), lfo, a parameter). */
    void setLayerStrength (uint64_t layerId, NodePtr strength, const std::string& label);

    /** How a new layer's curve starts: everywhere, around the frame slider, or nowhere (paint it in). */
    enum class NewLayerStart { Everywhere = 0, AroundHere, Nowhere };
    std::atomic<int> uiNewLayerStart { 0 };
    Curve newLayerCurve() const;

    // Curve painting: begin (one undo step), update while dragging, end. Only that curve node changes.
    void beginCurveEdit (uint64_t curveNodeId);
    void updateCurveEdit (const Curve& curve);
    void endCurveEdit();
    // Number dragging (scrubbing a number in the tree): begin (one undo step), set while dragging, end.
    // An empty slot whose default is a number can be dragged too: it becomes that number when the drag
    // begins, and goes back to empty if the drag ends on the default.
    /** The value a drag on this node starts from: a number's own, or an empty slot's numeric default. */
    std::optional<double> draggableNumber (uint64_t id) const;
    void beginNumberDrag (uint64_t numberNodeId);
    void updateNumberDrag (double value);
    void endNumberDrag();

    /** A one-step change to a curve (a ready-made shape, smoothing, invert, ...). */
    void setCurve (uint64_t curveNodeId, const Curve& curve, const juce::String& message);
    /** Sets a curve's range (one undo step). The drawn values stay where they are, clamped to the new range. */
    void setCurveRange (uint64_t curveNodeId, const CurveRange& range);

    // Automation (see core/Layers.h): a curve in an input, drawn in the Layers view.
    /** The value automating this node would start from: a number's, a parameter's, or an empty input's numeric default. */
    std::optional<double> automatableValue (uint64_t id) const;
    /** Replaces a number, parameter or empty number input with a curve held at its value (one undo step) and
        selects it. The range holds the value with room either side (a parameter's own range); inputs that count
        (cycles, steps, bits) get whole numbers. */
    void automate (uint64_t id);
    /** Puts a number back in an automation curve's place: its value at the current frame (one undo step). */
    void removeAutomation (uint64_t curveNodeId);

    /** The frame position notes play from (the frame slider), 0..1. */
    float frameSliderPosition() const;
    /** Where the views show the wavetable: the newest playing note's frame, else the frame slider. */
    float displayFramePosition() const;
    void setFrameSliderPosition (float position);

    // ---- Frame routes: the frame position moving FX and filter knobs -----------------
    /** Routes the frame position to a parameter (re-using its route, else a free one). False if it can't be routed or all are in use. */
    bool routeFrameTo (const juce::String& paramId, float amount);
    void setFrameRouteAmount (int route, float amount);
    void clearFrameRoute (int route);
    /** The route that moves this parameter, or -1. */
    int frameRouteFor (const juce::String& paramId) const;
    FrameTarget frameRouteTarget (int route) const;
    float frameRouteAmount (int route) const;

    // ---- Trees: the output formula plus sketches ----------------------------------
    /** Runs an edit on whichever tree (output or sketch) contains `anyId`. */
    bool editTree (uint64_t anyId, const std::function<EditResult (NodePtr& root)>& fn);
    /** Node-onto-node drop (swap, copy, put inside, morph, blend, add, multiply). */
    void dropNodeOnto (uint64_t source, uint64_t target, NodeDropAction action);
    void newSketch (NodePtr tree, const std::string& message);
    void copyToNewSketch (uint64_t id);
    void deleteSketch (int index);
    void useSketchAsOutput (int index);
    /** Replaces the text of the tree whose root is `treeRootId` (the formula bar, for sketches). */
    juce::String setTreeText (uint64_t treeRootId, const juce::String& text);

    // ---- Imported audio: wavetables made from audio files (sample() nodes) -----------
    /** Longest audio an import reads, in seconds (the rest of the file is ignored). */
    static constexpr double kMaxImportSeconds = 120.0;
    /** Whether a file looks like audio the import can read (by its extension). */
    static bool isAudioFile (const juce::String& path);
    /** Decodes an audio file to mono. Null, with `error` set, if it can't. */
    static SampleSourcePtr loadAudioFile (const juce::File& file, juce::String& error);
    /** Imports audio files as a wavetable (one undo step): one file in `settings.mode`, several as one cycle
        each (in file-name order). Replaces the formula (in waveform mode) or adds a sketch, and raises the
        frame count to hold every imported frame. Returns an error, or empty. */
    juce::String importAudioFiles (const juce::StringArray& paths, const ImportSettings& settings, bool asSketch);
    /** Imports already decoded audio (as importAudioFiles does for one file). */
    juce::String importAudio (SampleSourcePtr source, const ImportSettings& settings, bool asSketch);
    /** Re-imports a sample() node's audio in another mode (one undo step). Needs the audio still in memory. */
    juce::String reimportSample (uint64_t nodeId, const ImportSettings& settings);

    // ---- Mutate: audition a candidate without committing it ----------------------
    enum class AuditionUse { Replace, NewSketch, Morph, Blend };
    /** treeIndex: -1 = the output formula, otherwise the sketch being mutated. */
    void setAudition (NodePtr root, int treeIndex = -1);
    void clearAudition();
    bool isAuditioning() const noexcept { return audition != nullptr; }
    void commitAudition (AuditionUse use = AuditionUse::Replace);

    // The editor layout below is the user's, not the project's: every instance (standalone or plugin)
    // starts with the layout last used, and closing an editor saves it (see uiSettingsFile()).

    /** Editor panel sizes chosen with the splitters (-1 = automatic). */
    std::atomic<int> uiPreviewHeight { -1 }, uiHarmonicsHeight { -1 }, uiPhaseHeight { -1 };
    /** Whether the phase strip under the harmonics is folded away. */
    std::atomic<bool> uiPhaseCollapsed { false };
    /** The harmonics and phase strips' grid, shared by both: the step between bars and the first bar's position
        (both in 1/kHarmonicTicks of a harmonic), and the harmonic last drawn or clicked, which zooming keeps in place. */
    std::atomic<int> uiHarmonicStep { kHarmonicTicks }, uiHarmonicStart { kHarmonicTicks }, uiHarmonicAnchor { kHarmonicTicks };
    /** Which view the middle panel shows: 0 = the formula tree, 1 = the Layers view. */
    std::atomic<int> uiCentreTab { 0 };
    /** The formula bar folded to one line, or hidden; the synth controls and the keyboard folded away. */
    std::atomic<bool> uiFormulaFolded { false }, uiFormulaHidden { false }, uiSynthFolded { false }, uiKeyboardFolded { false };
    /** Snapping in the Layers lanes: on or off, and the grid (columns across the wavetable, rows of strength). */
    std::atomic<bool> uiCurveSnap { false };
    std::atomic<int> uiCurveGridColumns { 8 }, uiCurveGridRows { 4 };
    /** Smoothing of freehand strokes in the Layers lanes: 0 = off, 1 = low, 2 = medium, 3 = high. */
    std::atomic<int> uiCurveSmooth { 0 };
    /** The editor window's size (-1 = the default: 80% of the screen's height). */
    std::atomic<int> uiEditorWidth { -1 }, uiEditorHeight { -1 };
    /** The UI theme's id (see theme::apply). Applied when an editor opens. Message thread only. */
    juce::String uiTheme { "nocturne" };
    /** The picked main and second colours for themes that allow it (transparent: the theme's own). Message thread only. */
    juce::Colour uiMainColour, uiSecondColour;
    /** UI scale factor for fonts, buttons and chrome (leaves waveform/harmonics views and knobs unscaled). */
    std::atomic<float> uiScale { 1.10f };

    /** Reads / writes the layout above from / to the user's UI settings file. */
    void loadUiSettings();
    void saveUiSettings() const;
    /** Where the UI settings are kept. Tests point it somewhere else. */
    static juce::File& uiSettingsFileOverride();
    static juce::File uiSettingsFile();
    /** New instances start from the init patch (true), or from saw() (tests). */
    static bool& startsWithInitPatch();
    /** Heights of the Layers lanes the user made taller, by layer (or curve) node id. Message thread only. */
    std::map<uint64_t, int> uiLaneHeights;

    // ---- Patches: the sound (formula, sketches, knobs and synth settings) as a file -------
    static constexpr const char* kPatchExtension = ".fd2patch";
    /** The current sound as a patch: the host parameters plus the document (without the user's saved blocks). */
    juce::ValueTree patchToTree() const;
    /** Loads a patch. The formula change is one undo step; the synth settings change too. Returns an error, or empty. */
    juce::String loadPatch (const juce::ValueTree& patch, const juce::String& name);
    juce::String loadPatchFile (const juce::File& file);
    juce::String savePatchFile (const juce::File& file);
    /** The file last loaded or saved (empty after a template or the init patch). */
    juce::File currentPatchFile() const { return patchFile; }
    static juce::File defaultPatchFolder();

    /** The init patch: an empty formula with every setting at its default, unless the user saved their own. */
    void loadInitPatch();
    /** Saves the current sound as the init patch. Returns an error, or empty. */
    juce::String saveAsInitPatch();
    /** Goes back to the empty init patch (deletes the user's). */
    void resetInitPatch();
    static bool hasCustomInitPatch() { return initPatchFile().existsAsFile(); }
    /** Where the user's init patch is kept. Tests point it somewhere else. */
    static juce::File& initPatchFileOverride();
    static juce::File initPatchFile();

    /** True when running as the standalone app (false when hosted as a plugin in a DAW). */
    bool isStandalone() const noexcept { return wrapperType == wrapperType_Standalone; }

    /** Drone holds the last note played (C3 until one is played). While it is on, playing a
        key moves the drone to that key, so the drone is always the last note played. */
    void setDrone (bool on) { droneWanted = on; }
    bool isDroneOn() const noexcept { return droneWanted.load(); }
    /** The note the drone holds (or would hold if turned on now). */
    int droneNote() const noexcept { return droneActive.load() ? heldDroneNote.load() : lastNotePlayed.load(); }
    /** e.g. "C3", numbered like the on-screen keyboard and Ableton (middle C = C3). */
    static juce::String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, 3); }

    void setStatus (const juce::String& message);
    /** Shows a show-once tip (see ui/Tips) if the user hasn't seen it. */
    void showTip (const char* id) { fireTip (id); }
    juce::String getStatus() const { return statusText; }

    ParamValues effectiveParameterValues() const;

private:
    juce::AudioProcessorEditor* createEditor() override;
    void timerCallback() override;

    void documentChanged();
    void fireTip (const char* id);
    void requestRender();
    void initialiseNewSlots (const std::vector<int>& slots, double normalized = 0.5);
    void setSlotNormalized (int slot, double normalized);
    /** Reserves a slot for a new "blend" knob; returns the slot (or -1) and fills `name`. */
    int reserveBlendParameter (std::string& name);
    juce::ValueTree documentToTree() const;
    /** Puts an imported table into the document (one undo step): see importAudioFiles. */
    juce::String addImportedTable (const SampleTablePtr& table, bool asSketch);
    /** Saved text of each imported table, by serial (encoding one takes a moment, and tables never change). */
    mutable std::map<uint64_t, juce::String> sampleTextCache;
    /** Loads a saved document. As an edit (a patch), it is one undo step and keeps the user's blocks;
        otherwise (a project) it replaces everything and clears the history. */
    void documentFromTree (const juce::ValueTree& tree, bool asEdit = false);
    juce::File patchFile;

    juce::AudioProcessorValueTreeState apvts;
    ParameterCache cache;
    Document doc;
    SynthEngine engine;
    RenderService renderService;
    juce::MidiKeyboardState keyboard;
    juce::ListenerList<Listener> listeners;

    std::shared_ptr<const RenderResult> latest;
    NodePtr audition;
    int auditionTree = -1;
    uint64_t renderSerial = 0;

    uint64_t drawTargetId = 0;      // the drawn node the current stroke edits (0 = not created yet)
    bool drawingAddedNode = false;  // the current stroke added a new drawn node
    bool drawingAddedLayer = false; // ... as a new layer (see addDrawnNode)
    HarmonicChannel drawChannel = HarmonicChannel::Levels; // what the current stroke draws

    /** Adds a new drawn node and selects it (for drawing with none selected): a new layer on top of the stack
        when the Layers view shows with its base selected (see newDrawingIsALayer; `asLayer` says so), else
        '+ drawn' around the tree holding the selection. */
    Node* addDrawnNode (bool* asLayer = nullptr);
    /** The status message for a drawn node addDrawnNode added. */
    static juce::String addedDrawnMessage (bool asLayer, bool copied = false);

    uint64_t curveEditId = 0;  // the curve node being painted (0 = none)
    Curve curveEditBefore;     // its curve when the stroke began

    uint64_t numberDragId = 0; // the number node being dragged (0 = none)
    double numberDragBefore = 0.0;
    bool numberDragWasEmpty = false; // the dragged number was an empty slot when the drag began

    ParamValues lastRequestedParams;
    float lastRequestedFrame = -1.0f;
    bool renderPending = true;

    std::atomic<bool> safeForAudio { true };
    /** Applies the drone to this block's MIDI (audio thread). */
    void processDrone (juce::MidiBuffer& midi);

    std::atomic<bool> droneWanted { false }, droneActive { false };
    std::atomic<int> lastNotePlayed { kDefaultDroneNote }, heldDroneNote { kDefaultDroneNote };
    juce::uint8 lastVelocity = 100;
    int lastChannel = 1;
    std::bitset<128> keysDown;   // keys physically held (host MIDI and on-screen keyboard)
    juce::MidiBuffer droneScratch;
    static constexpr int kDefaultDroneNote = 60; // C3 (middle C)

    juce::String statusText;

    juce::CriticalSection stateLock;
    juce::ValueTree cachedDocument;   // for getStateInformation from any thread
    juce::ValueTree pendingDocument;  // set from a non-message thread, applied on the timer

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FD2Processor)
};

} // namespace fd2
