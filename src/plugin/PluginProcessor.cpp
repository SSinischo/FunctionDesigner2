#include "PluginProcessor.h"

#include "core/Library.h"
#include "core/Parser.h"
#include "core/Printer.h"
#include "ui/PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

namespace fd2
{

namespace
{
    double niceCeiling (double v)
    {
        if (v <= 0.0)
            return 1.0;

        const double magnitude = std::pow (10.0, std::floor (std::log10 (v)));
        for (double step : { 1.0, 2.0, 5.0, 10.0 })
            if (v <= step * magnitude)
                return step * magnitude;

        return 10.0 * magnitude;
    }

    /** Each drawn node's levels (or phases), in pre-order: values joined by ',', nodes by ';', '-' for none. */
    juce::String drawingsToString (const Node& root, std::vector<float> Node::* channel = &Node::levels)
    {
        juce::StringArray nodes;
        for (auto* n : drawnNodes (root))
        {
            if ((n->*channel).empty())
            {
                nodes.add ("-");
                continue;
            }

            // Up to the last nonzero value: the rest of the (mostly empty) kDrawnHarmonics are 0.
            const auto& all = n->*channel;
            size_t end = all.size();
            while (end > 1 && all[end - 1] == 0.0f)
                --end;

            juce::StringArray values;
            for (size_t i = 0; i < end; ++i)
                values.add (juce::String (all[i], 4));
            nodes.add (values.joinIntoString (","));
        }
        return nodes.joinIntoString (";");
    }

    std::vector<float> levelsFromString (const juce::String& text)
    {
        std::vector<float> levels;
        auto values = juce::StringArray::fromTokens (text, ",", "");
        for (int i = 0; i < std::min (values.size(), kDrawnHarmonics); ++i)
            levels.push_back (juce::jlimit (0.0f, 1.0f, values[i].getFloatValue()));
        bool any = false;
        for (auto v : levels)
            any = any || v != 0.0f;
        if (any)
            levels.resize ((size_t) kDrawnHarmonics, 0.0f); // saved up to the last nonzero value
        return any ? levels : std::vector<float> {};
    }

    void drawingsFromString (Node& root, const juce::String& text, std::vector<float> Node::* channel = &Node::levels)
    {
        auto nodes = drawnNodes (root);
        auto parts = juce::StringArray::fromTokens (text, ";", "");
        for (size_t i = 0; i < nodes.size() && (int) i < parts.size(); ++i)
            nodes[i]->*channel = parts[(int) i].trim() == "-" ? std::vector<float> {} : levelsFromString (parts[(int) i]);
    }

    /** Each drawn node's in-between harmonics (levels or phases), in pre-order: "tick:value" joined by ',',
        nodes by ';', '-' for none. */
    juce::String partialsToString (const Node& root, std::map<int, float> Node::* channel = &Node::partialLevels)
    {
        juce::StringArray nodes;
        bool any = false;
        for (auto* n : drawnNodes (root))
        {
            if ((n->*channel).empty())
            {
                nodes.add ("-");
                continue;
            }

            juce::StringArray values;
            for (auto [tick, v] : n->*channel)
                values.add (juce::String (tick) + ":" + juce::String (v, 4));
            nodes.add (values.joinIntoString (","));
            any = true;
        }
        return any ? nodes.joinIntoString (";") : juce::String();
    }

    void partialsFromString (Node& root, const juce::String& text, std::map<int, float> Node::* channel = &Node::partialLevels)
    {
        auto nodes = drawnNodes (root);
        auto parts = juce::StringArray::fromTokens (text, ";", "");
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            auto& m = nodes[i]->*channel;
            m.clear();
            if ((int) i >= parts.size())
                continue;

            for (auto& entry : juce::StringArray::fromTokens (parts[(int) i], ",", ""))
            {
                const int tick = entry.upToFirstOccurrenceOf (":", false, false).getIntValue();
                const float v = juce::jlimit (0.0f, 1.0f, entry.fromFirstOccurrenceOf (":", false, false).getFloatValue());
                if (tick > 0 && tick < kMaxHarmonicTick && tick % kHarmonicTicks != 0 && v != 0.0f)
                    m[tick] = v;
            }
        }
    }

    void appendDrawings (std::ostringstream& key, const Node& root)
    {
        for (auto* n : drawnNodes (root))
        {
            for (auto v : n->levels)
                key << v << ',';
            key << '/';
            for (auto v : n->phases)
                key << v << ',';
            key << '/';
            for (auto [tick, v] : n->partialLevels)
                key << tick << ':' << v << ',';
            key << '/';
            for (auto [tick, v] : n->partialPhases)
                key << tick << ':' << v << ',';
            key << ';';
        }

        // Curves and imported audio change the sound without changing the text, so they are part of the key too.
        key << curvesToString (root) << ';';
        for (auto* n : sampleNodes (root))
            key << 's' << (n->sample != nullptr ? n->sample->serial : 0) << ';';
    }

    /** Each sample() node's table as an index into `tables` (adding new ones), in pre-order: "0,1,-" ('-' = none). */
    juce::String sampleIndexList (const Node& root, std::vector<SampleTablePtr>& tables)
    {
        juce::StringArray parts;
        for (auto* n : sampleNodes (root))
        {
            if (n->sample == nullptr)
            {
                parts.add ("-");
                continue;
            }

            auto it = std::find (tables.begin(), tables.end(), n->sample);
            if (it == tables.end())
            {
                tables.push_back (n->sample);
                it = tables.end() - 1;
            }
            parts.add (juce::String ((int) (it - tables.begin())));
        }
        return parts.joinIntoString (",");
    }

    void samplesFromIndexList (Node& root, const juce::String& text, const std::vector<SampleTablePtr>& tables)
    {
        auto nodes = sampleNodes (root);
        auto parts = juce::StringArray::fromTokens (text, ",", "");
        for (size_t i = 0; i < nodes.size() && (int) i < parts.size(); ++i)
        {
            const auto part = parts[(int) i].trim();
            const int index = part.getIntValue();
            if (part != "-" && index >= 0 && index < (int) tables.size())
                nodes[i]->sample = tables[(size_t) index];
        }
    }

    /** The smallest frame count on offer that holds `frames` frames (the largest if none does). */
    int frameCountFor (int frames)
    {
        for (int c : kFrameCountChoices)
            if (c >= frames)
                return c;
        return kMaxFrames;
    }

    juce::AudioFormatManager& audioFormats()
    {
        static juce::AudioFormatManager manager;
        static const bool registered = [] { manager.registerBasicFormats(); return true; }();
        juce::ignoreUnused (registered);
        return manager;
    }

    std::string importSummary (const SampleTable& t)
    {
        std::string s = std::to_string (t.numFrames) + (t.numFrames == 1 ? " frame · " : " frames · ") + importModeShortName (t.mode);
        if (t.mode == ImportMode::Fixed)
            s += " " + std::to_string (t.fixedSize);
        if (t.samplesPerCycle > 0.0 && t.mode != ImportMode::Fixed && ! isFftMode (t.mode))
            s += " · " + juce::String (t.samplesPerCycle, 1).toStdString() + " smp";
        return s;
    }

    void replaceParamWithNumber (NodePtr& slot, const std::string& name, double value)
    {
        if (! slot)
            return;

        if (slot->kind == NodeKind::Param && slot->name == name)
        {
            slot = makeNumber (value);
            return;
        }

        for (auto& c : slot->children)
            replaceParamWithNumber (c, name, value);
    }

    void setHostValue (juce::AudioProcessorValueTreeState& state, const juce::String& id, float value)
    {
        if (auto* p = state.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    }
} // namespace

//==============================================================================
FD2Processor::FD2Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout()),
      renderService (engine.tables(), [this] { return engine.liveValues(); })
{
    cache.init (apvts);

    loadUiSettings();

    std::string err;
    doc.setFormulaText ("saw()", err);
    doc.state.mode = Mode::Waveform;
    if (startsWithInitPatch())
        loadInitPatch();
    doc.clearHistory();

    statusText = "Ready";

    {
        const juce::ScopedLock sl (stateLock);
        cachedDocument = documentToTree();
    }

    requestRender();
    startTimerHz (30);
}

FD2Processor::~FD2Processor()
{
    stopTimer();
}

//==============================================================================
void FD2Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    droneActive = false;
    keysDown.reset();
    droneScratch.ensureSize (2048);
}

void FD2Processor::releaseResources() {}

bool FD2Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void FD2Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    keyboard.processNextMidiBuffer (midi, 0, numSamples, true);

    processDrone (midi);

    engine.process (buffer, midi, cache.read (safeForAudio.load()));
    midi.clear();
}

void FD2Processor::processDrone (juce::MidiBuffer& midi)
{
    // The drone is a latch on the last note played:
    //  - turning it on holds the last note played (with its velocity);
    //  - while it is on, a new key moves the drone there, and that key keeps sounding after release;
    //  - turning it off releases the held note.
    droneScratch.clear();
    const bool wantDrone = droneWanted.load();

    if (wantDrone && ! droneActive.load())
    {
        const int note = lastNotePlayed.load();
        heldDroneNote = note;
        if (! keysDown[(size_t) note]) // a held key is already sounding
            droneScratch.addEvent (juce::MidiMessage::noteOn (lastChannel, note, lastVelocity), 0);
        droneActive = true;
    }
    else if (! wantDrone && droneActive.load())
    {
        const int note = heldDroneNote.load();
        if (! keysDown[(size_t) note]) // a held key releases when the key goes up
            droneScratch.addEvent (juce::MidiMessage::noteOff (lastChannel, note), 0);
        droneActive = false;
    }

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();

        if (m.isNoteOn())
        {
            const int note = m.getNoteNumber();
            keysDown.set ((size_t) note);
            lastNotePlayed = note;
            lastVelocity = m.getVelocity();
            lastChannel = m.getChannel();

            if (droneActive.load())
            {
                const int old = heldDroneNote.load();
                if (note == old)
                    continue; // already sounding
                if (! keysDown[(size_t) old])
                    droneScratch.addEvent (juce::MidiMessage::noteOff (m.getChannel(), old), meta.samplePosition);
                heldDroneNote = note;
            }
        }
        else if (m.isNoteOff())
        {
            const int note = m.getNoteNumber();
            keysDown.reset ((size_t) note);
            if (droneActive.load() && note == heldDroneNote.load())
                continue; // the drone keeps it
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            keysDown.reset();
        }

        droneScratch.addEvent (m, meta.samplePosition);
    }

    midi.swapWith (droneScratch);
}

//==============================================================================
juce::AudioProcessorEditor* FD2Processor::createEditor()
{
    // The theme and UI scale are applied before anything is built: components read them as they are made.
    theme::apply (uiTheme);
    theme::setCustomColours (uiMainColour, uiSecondColour);
    theme::setUiScale (uiScale.load());
    return new FD2Editor (*this);
}

//==============================================================================
void FD2Processor::timerCallback()
{
    juce::ValueTree pendingDoc;
    {
        const juce::ScopedLock sl (stateLock);
        pendingDoc = std::exchange (pendingDocument, juce::ValueTree());
    }

    if (pendingDoc.isValid())
        documentFromTree (pendingDoc);

    // New tables go straight from the render thread to the synth; here we only update the UI.
    if (auto r = renderService.takeResult())
    {
        latest = r;
        if (r->usesFrame)
            fireTip ("frame");
        listeners.call ([] (Listener& l) { l.renderUpdated(); });
    }

    engine.tables().collectGarbage();

    const auto params = effectiveParameterValues();
    const float frame = cache.frame->load();
    const bool sweeping = doc.axis3D != "frame";

    if (renderPending || params != lastRequestedParams || (sweeping && std::abs (frame - lastRequestedFrame) > 1.0e-4f))
        requestRender();
}

ParamValues FD2Processor::effectiveParameterValues() const
{
    ParamValues values;
    const float w = engine.modWheel();

    for (int i = 0; i < kNumParamSlots; ++i)
    {
        const auto& s = doc.state.slots[(size_t) i];
        if (! s.inUse())
            continue;

        const double norm = juce::jlimit (0.0, 1.0, (double) cache.slotValue (i) + w * s.wheelDepth);
        values[s.name] = s.toValue (norm);
    }

    return values;
}

void FD2Processor::requestRender()
{
    RenderRequest rq;
    const bool auditionOutput = audition != nullptr && auditionTree < 0;
    rq.root = cloneTree (auditionOutput ? *audition : *doc.state.root, false);
    rq.liveMask = liveVariablesUsed (*rq.root);

    for (size_t i = 0; i < doc.state.sketches.size(); ++i)
    {
        const bool auditionThis = audition != nullptr && auditionTree == (int) i;
        rq.extraRoots.push_back (cloneTree (auditionThis ? *audition : *doc.state.sketches[i], false));
        rq.liveMask |= liveVariablesUsed (*rq.extraRoots.back());
    }

    if (audition != nullptr)
    {
        // Auditioning a variation of the output: view and hear the output. Of a sketch: view and hear that sketch.
        rq.viewNodeId = auditionTree < 0 ? 0 : audition->id;
        rq.audioNodeId = auditionTree < 0 ? 0 : audition->id;
    }
    else
    {
        rq.viewNodeId = doc.state.selectedId;
        rq.audioNodeId = doc.hearSelection ? doc.state.selectedId : 0;
    }

    rq.mode = doc.state.mode;
    rq.numFrames = doc.state.frameCount;
    rq.params = effectiveParameterValues();
    rq.safeOutput = doc.state.safeOutput;
    rq.serial = ++renderSerial;

    const float frame = cache.frame->load();

    if (doc.axis3D != "frame")
    {
        const int slot = doc.slotIndex (doc.axis3D);
        if (slot >= 0)
        {
            rq.sweepParam = doc.axis3D;
            rq.sweepMin = doc.state.slots[(size_t) slot].minValue;
            rq.sweepMax = doc.state.slots[(size_t) slot].maxValue;
            rq.sweepFrame = frame;
        }
    }

    std::ostringstream key;
    key << toText (*rq.root) << '|' << (int) rq.mode << '|' << rq.numFrames << '|' << rq.safeOutput << '|' << rq.audioNodeId << '|';
    if (rq.audioNodeId != 0)
        for (auto& sk : rq.extraRoots)
            key << toText (*sk) << '|';
    for (auto& [name, value] : rq.params)
        key << name << '=' << value << ';';
    appendDrawings (key, *rq.root);
    if (rq.audioNodeId != 0)
        for (auto& sk : rq.extraRoots)
            appendDrawings (key, *sk);

    lastRequestedParams = rq.params;
    lastRequestedFrame = frame;
    renderPending = false;

    renderService.request (std::move (rq), key.str());
}

void FD2Processor::fireTip (const char* id)
{
    const juce::String tipId (id);
    listeners.call ([&tipId] (Listener& l) { l.tipEvent (tipId); });
}

void FD2Processor::documentChanged()
{
    safeForAudio = doc.state.safeOutput;

    unsigned live = liveVariablesUsed (*doc.state.root);
    for (auto& sk : doc.state.sketches)
        live |= liveVariablesUsed (*sk);
    if (live != 0)
        fireTip ("live-variables");

    {
        const juce::ScopedLock sl (stateLock);
        cachedDocument = documentToTree();
    }

    requestRender();
    listeners.call ([] (Listener& l) { l.documentChanged(); });
}

void FD2Processor::setStatus (const juce::String& message)
{
    statusText = message;
    listeners.call ([] (Listener& l) { l.statusChanged(); });
}

//==============================================================================
bool FD2Processor::edit (const std::function<EditResult (Document&)>& fn)
{
    audition = nullptr;
    auditionTree = -1;

    doc.pushUndo();
    const auto result = fn (doc);

    if (! result.changed)
    {
        doc.discardLastUndo();
        if (! result.message.empty())
            setStatus (toJuce (result.message));
        return false;
    }

    initialiseNewSlots (doc.applied (result));

    if (! result.message.empty())
        setStatus (toJuce (result.message));

    documentChanged();
    return true;
}

void FD2Processor::toggleCollapsed (uint64_t id)
{
    if (auto* n = doc.findAnywhere (id))
    {
        n->collapsed = ! n->collapsed;
        listeners.call ([] (Listener& l) { l.documentChanged(); });
    }
}

void FD2Processor::select (uint64_t id)
{
    if (id == doc.state.selectedId)
        return;

    doc.select (id);
    documentChanged();
}

void FD2Processor::undo()
{
    clearAudition();

    if (doc.undo())
    {
        setStatus ("Undone.");
        documentChanged();
    }
    else
    {
        setStatus ("Nothing to undo");
    }
}

void FD2Processor::redo()
{
    if (doc.redo())
    {
        setStatus ("Redone.");
        documentChanged();
    }
    else
    {
        setStatus ("Nothing to redo");
    }
}

juce::String FD2Processor::setFormulaText (const juce::String& text)
{
    auto parsed = parseFormula (toStd (text));
    if (! parsed.ok())
        return toJuce (parsed.error);

    edit ([&] (Document& d)
    {
        if (d.state.root)
            transferDrawings (*d.state.root, *parsed.root); // retyping keeps each drawn node's drawing
        d.state.root = parsed.root;
        return EditResult::done (parsed.root->id, "Formula updated.");
    });

    return {};
}

void FD2Processor::applyItem (uint64_t targetId, const InsertItem& item, bool invert)
{
    edit ([&] (Document& d)
    {
        const auto id = targetId != 0 ? targetId : d.selectedOrRoot();
        auto* root = d.treeRootFor (id);
        if (root == nullptr)
            return EditResult::none ("Nothing selected");
        return applyInsert (*root, id, item, invert);
    });
}

void FD2Processor::loadTemplate (const Template& t)
{
    auto parsed = parseFormula (t.formula);
    if (! parsed.ok())
        return;

    // Your sketches stay unless the template brings its own, and so do the knobs they use: same slots, ranges,
    // mod wheel depths and values. (The template's knobs come first if the slots run out.)
    std::vector<int> kept;
    if (t.sketches.empty())
    {
        std::set<std::string> inSketches;
        for (auto& sketch : doc.state.sketches)
            visitTree (*sketch, [&inSketches] (const Node& n, const Node*, int)
            {
                if (n.kind == NodeKind::Param)
                    inSketches.insert (n.name);
            });
        for (auto& k : t.knobs)
            inSketches.erase (k.name); // the template's own definition replaces yours

        for (int i = 0; i < kNumParamSlots; ++i)
            if (inSketches.count (doc.state.slots[(size_t) i].name) > 0)
                kept.push_back (i);
        while (! kept.empty() && kept.size() + t.knobs.size() > (size_t) kNumParamSlots)
            kept.pop_back();
    }
    const auto isKept = [&kept] (int slot) { return std::find (kept.begin(), kept.end(), slot) != kept.end(); };

    // A whole sound starts from every synth knob at its default (the knob slots are set below).
    if (t.isWholeSound())
    {
        std::set<const juce::AudioProcessorParameter*> keptKnobs;
        for (int slot : kept)
            keptKnobs.insert (slotParameter (slot));

        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && keptKnobs.count (rp) == 0)
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (rp->getDefaultValue());
                rp->endChangeGesture();
            }

        for (auto& s : t.synth)
            setHostValue (apvts, toJuce (s.id), s.value);

        for (size_t i = 0; i < t.routes.size() && i < (size_t) kNumFrameRoutes; ++i)
        {
            setHostValue (apvts, ids::frameRouteTarget ((int) i), (float) (int) frameTargetForParam (toJuce (t.routes[i].target)));
            setHostValue (apvts, ids::frameRouteAmount ((int) i), t.routes[i].amount);
        }
    }

    edit ([&] (Document& d)
    {
        d.state.root = parsed.root;
        d.state.mode = t.mode;

        if (! t.drawn.empty())
            setAllDrawings (*d.state.root, t.drawn);
        auto drawn = drawnNodes (*d.state.root);
        for (size_t i = 0; i < drawn.size() && i < t.drawings.size(); ++i)
            drawn[i]->levels = t.drawings[i];

        auto curves = curveNodes (*d.state.root);
        for (size_t i = 0; i < curves.size(); ++i)
            curves[i]->curve = i < t.curves.size() ? t.curves[i] : Curve::full();

        // Its sketches replace yours; a template without any leaves yours alone.
        if (! t.sketches.empty())
        {
            d.state.sketches.clear();
            for (auto& text : t.sketches)
                if (auto sketch = parseFormula (text); sketch.ok())
                    d.state.sketches.push_back (sketch.root);
        }

        // A template is a fresh start apart from the kept knobs: its own take the first free slots, and any
        // other name it uses gets one as it binds.
        for (int i = 0; i < kNumParamSlots; ++i)
            if (! isKept (i))
                d.state.slots[(size_t) i] = ParamSlot {};
        for (auto& k : t.knobs)
            if (const int slot = d.firstFreeSlot(); slot >= 0)
                d.state.slots[(size_t) slot] = { k.name, k.minValue, k.maxValue, k.wheelDepth };
        d.axis3D = t.axis3D;

        // A whole sound's levels were set with Safe output on.
        if (t.isWholeSound())
            d.state.safeOutput = true;

        return EditResult::done (parsed.root->id, "Loaded '" + t.name + "': " + t.note);
    });

    for (auto& k : t.knobs)
        if (const int slot = doc.slotIndex (k.name); slot >= 0)
            setSlotNormalized (slot, doc.state.slots[(size_t) slot].toNormalized (k.value));
}

void FD2Processor::setMode (Mode m)
{
    if (doc.state.mode == m)
        return;

    if (m == Mode::Spectral)
        fireTip ("spectral");

    edit ([&] (Document& d)
    {
        d.state.mode = m;
        return EditResult::done (0, m == Mode::Spectral
            ? "Spectral mode"
            : "Waveform mode");
    });
}

void FD2Processor::setSafeOutput (bool on)
{
    if (doc.state.safeOutput == on)
        return;

    if (! on)
        fireTip ("safe-off");

    edit ([&] (Document& d)
    {
        d.state.safeOutput = on;
        return EditResult::done (0, on ? "Safe output on" : "Safe output off (hard clip at 0 dBFS)");
    });
}

void FD2Processor::setHearSelection (bool on)
{
    doc.hearSelection = on;
    setStatus (on ? "Hear selection on" : "Hear selection off");
    if (on)
        fireTip ("hear-selection");
    documentChanged();
}

void FD2Processor::setFrameCount (int frames)
{
    frames = clampFrameCount (frames);
    if (frames == doc.state.frameCount)
        return;

    edit ([frames] (Document& d)
    {
        d.state.frameCount = frames;
        return EditResult::done (0, std::to_string (frames) + " frames");
    });
}

void FD2Processor::openBox (uint64_t id)
{
    if (editTree (id, [id] (NodePtr& root) { return expandBlock (root, id); }))
        fireTip ("open-box");
}

void FD2Processor::set3DAxis (const std::string& axis)
{
    doc.axis3D = axis;
    documentChanged();
}

//==============================================================================
void FD2Processor::setSlotNormalized (int slot, double normalized)
{
    if (auto* p = slotParameter (slot))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost ((float) juce::jlimit (0.0, 1.0, normalized));
        p->endChangeGesture();
    }
}

void FD2Processor::initialiseNewSlots (const std::vector<int>& slots, double normalized)
{
    for (auto s : slots)
        setSlotNormalized (s, normalized);
}

juce::RangedAudioParameter* FD2Processor::slotParameter (int slot) const
{
    if (slot < 0 || slot >= kNumParamSlots)
        return nullptr;

    return apvts.getParameter (ids::slot (slot));
}

double FD2Processor::parameterValue (int slot) const
{
    if (slot < 0 || slot >= kNumParamSlots)
        return 0.0;

    return doc.state.slots[(size_t) slot].toValue (cache.slotValue (slot));
}

void FD2Processor::makeParameter (uint64_t numberNodeId)
{
    auto* n = doc.findAnywhere (numberNodeId);
    if (n == nullptr || n->kind != NodeKind::Number)
    {
        setStatus ("Select a number first");
        return;
    }

    const int slot = doc.firstFreeSlot();
    if (slot < 0)
    {
        setStatus ("All 16 parameter slots in use");
        return;
    }

    const double v = n->number;
    double lo = 0.0, hi = 1.0;

    if (v > 1.0)                { lo = 0.0; hi = niceCeiling (v * 2.0); }
    else if (v < 0.0 && v >= -1.0) { lo = -1.0; hi = 1.0; }
    else if (v < -1.0)          { hi = niceCeiling (-v * 2.0); lo = -hi; }

    const auto name = doc.uniqueParamName ("p");

    edit ([&] (Document& d)
    {
        auto* root = d.treeRootFor (numberNodeId);
        auto r = root != nullptr ? numberToParam (*root, numberNodeId, name) : EditResult::none();
        if (r.changed)
        {
            auto& s = d.state.slots[(size_t) slot];
            s = ParamSlot {};
            s.name = name;
            s.minValue = lo;
            s.maxValue = hi;
        }
        return r;
    });

    setSlotNormalized (slot, (v - lo) / (hi - lo));
    fireTip ("parameter");
}

int FD2Processor::createParameter (const std::string& baseName)
{
    const int slot = doc.firstFreeSlot();
    if (slot < 0)
    {
        setStatus ("All 16 parameter slots in use");
        return -1;
    }

    const auto name = doc.uniqueParamName (baseName);

    edit ([&] (Document& d)
    {
        auto& s = d.state.slots[(size_t) slot];
        s = ParamSlot {};
        s.name = name;
        return EditResult::done (0, "Created parameter '" + name + "'");
    });

    setSlotNormalized (slot, 0.5);
    fireTip ("parameter");
    return slot;
}

void FD2Processor::renameParameter (int slot, const juce::String& newName)
{
    edit ([&] (Document& d)
    {
        std::string err;
        const auto oldName = d.state.slots[(size_t) slot].name;
        if (! d.renameParam (slot, toStd (newName.trim()), err))
            return EditResult::none (err);
        if (oldName == toStd (newName.trim()))
            return EditResult::none();
        if (d.axis3D == oldName)
            d.axis3D = toStd (newName.trim());
        return EditResult::done (0, "Renamed '" + oldName + "' to '" + toStd (newName.trim()) + "'");
    });
}

void FD2Processor::setParameterRange (int slot, double minValue, double maxValue)
{
    if (slot < 0 || slot >= kNumParamSlots || minValue == maxValue)
    {
        setStatus ("Min and max must differ");
        return;
    }

    const double current = parameterValue (slot);

    edit ([&] (Document& d)
    {
        auto& s = d.state.slots[(size_t) slot];
        s.minValue = minValue;
        s.maxValue = maxValue;
        return EditResult::done (0, "'" + s.name + "' range: " + formatNumber (minValue) + " to " + formatNumber (maxValue));
    });

    setSlotNormalized (slot, (current - minValue) / (maxValue - minValue));
}

void FD2Processor::setParameterWheelDepth (int slot, double depth)
{
    edit ([&] (Document& d)
    {
        auto& s = d.state.slots[(size_t) slot];
        s.wheelDepth = depth;
        return EditResult::done (0, depth == 0.0 ? "Mod wheel no longer moves '" + s.name + "'."
                                                 : "The mod wheel now moves '" + s.name + "'.");
    });
}

void FD2Processor::removeParameter (int slot)
{
    if (slot < 0 || slot >= kNumParamSlots)
        return;

    const double value = parameterValue (slot);

    edit ([&] (Document& d)
    {
        auto& s = d.state.slots[(size_t) slot];
        if (! s.inUse())
            return EditResult::none();

        const auto name = s.name;
        replaceParamWithNumber (d.state.root, name, value);
        for (auto& sk : d.state.sketches)
            replaceParamWithNumber (sk, name, value);
        if (d.axis3D == name)
            d.axis3D = "frame";
        s = ParamSlot {};
        return EditResult::done (0, "Removed '" + name + "' (replaced with " + formatNumber (value) + ")");
    });
}

//==============================================================================
void FD2Processor::saveSelectionAsBlock (const juce::String& name)
{
    auto* n = doc.selectedNode();
    const auto trimmed = name.trim();

    if (n == nullptr || trimmed.isEmpty())
        return;

    doc.userBlocks.push_back ({ toStd (trimmed), toText (*n) });
    setStatus ("Saved '" + trimmed + "' to My blocks");
    documentChanged();
}

void FD2Processor::deleteUserBlock (size_t index)
{
    if (index >= doc.userBlocks.size())
        return;

    doc.userBlocks.erase (doc.userBlocks.begin() + (std::ptrdiff_t) index);
    documentChanged();
}

//==============================================================================
const Node* FD2Processor::selectedDrawnNode() const
{
    const auto* n = doc.selectedNode();
    return n != nullptr ? drawnNodeToEdit (*n) : nullptr;
}

void FD2Processor::beginDrawing (HarmonicChannel channel)
{
    clearAudition();
    doc.pushUndo();
    const auto* target = selectedDrawnNode();
    drawTargetId = target != nullptr ? target->id : 0;
    drawingAddedNode = drawingAddedLayer = false;
    drawChannel = channel;
}

bool FD2Processor::newDrawingIsALayer() const
{
    if (uiCentreTab.load() != 1)
        return false;

    // The base lane shows the selection: the whole stack, or anything in the base other than an automation curve.
    const auto stack = currentLayerStack();
    const auto selected = doc.state.selectedId;
    const auto* n = doc.selectedNode();
    if (n == nullptr || selected == stack.topId)
        return true;

    const auto* base = doc.findAnywhere (stack.baseId);
    return base != nullptr && containsId (*base, selected) && ! n->isCurve();
}

juce::String FD2Processor::addedDrawnMessage (bool asLayer, bool copied)
{
    if (asLayer)
        return copied ? "Harmonics copied to a new layer" : "Added drawn-harmonics layer";
    return copied ? "Harmonics copied" : "Added drawn node";
}

Node* FD2Processor::addDrawnNode (bool* asLayer)
{
    auto node = makeVariable ("drawn");

    // In the Layers view with the base selected: a new layer on top of the stack, as addLayers adds one.
    if (newDrawingIsALayer())
    {
        const auto stack = currentLayerStack();
        if (auto* root = doc.treeRootFor (stack.topId); root != nullptr
            && wrapInLayer (*root, stack.topId, BlendMode::Add, node, newLayerCurve(), "drawn harmonics").changed)
        {
            doc.select (node->id);
            fireTip ("layers");
            if (asLayer != nullptr)
                *asLayer = true;
            return node.get();
        }
    }

    auto* root = doc.treeRootFor (doc.selectedOrRoot());
    if (root == nullptr)
        root = &doc.state.root;

    *root = (*root == nullptr || (*root)->kind == NodeKind::Empty) ? node : makeOperator ("+", { *root, node });
    doc.select (node->id);
    if (asLayer != nullptr)
        *asLayer = false;
    return node.get();
}

void FD2Processor::setDrawn (int harmonicIndex, float value)
{
    if (harmonicIndex >= 0 && harmonicIndex < kDrawnHarmonics)
        setDrawnAt ((harmonicIndex + 1) * kHarmonicTicks, value);
}

void FD2Processor::setDrawnAt (int tick, float value)
{
    if (tick <= 0 || tick > kMaxHarmonicTick)
        return;

    value = juce::jlimit (0.0f, 1.0f, value);

    if (drawTargetId == 0)
    {
        // No drawn node selected: start a new one in the tree that holds the selection.
        // Phases alone make no sound, so only drawing levels starts one.
        if (value <= 0.0f || drawChannel == HarmonicChannel::Phases)
            return;

        drawTargetId = addDrawnNode (&drawingAddedLayer)->id;
        drawingAddedNode = true;
    }

    auto* n = doc.findAnywhere (drawTargetId);
    if (n == nullptr || ! n->isDrawn())
        return;

    setDrawnValueAt (*n, drawChannel, tick, value);
    documentChanged();
}

void FD2Processor::endDrawing()
{
    if (drawTargetId == 0)
    {
        // Nothing was drawn (e.g. a click at the very bottom with no drawn node selected).
        doc.discardLastUndo();
        if (drawChannel == HarmonicChannel::Phases)
            setStatus ("No drawn node selected");
        return;
    }

    if (drawingAddedNode)
    {
        setStatus (addedDrawnMessage (drawingAddedLayer));
        fireTip ("drawn");
    }
    else if (drawChannel == HarmonicChannel::Phases)
    {
        setStatus ("Phases updated");
    }
    else
    {
        setStatus ("Drawing updated");
    }

    drawTargetId = 0;
    drawingAddedNode = drawingAddedLayer = false;
    doc.ensureValidSelection();
    documentChanged();
}

void FD2Processor::applyHarmonicOperation (HarmonicChannel channel, HarmonicOp op, int tick, uint32_t seed, int count)
{
    const bool phases = channel == HarmonicChannel::Phases;

    edit ([&] (Document& d)
    {
        auto* n = d.selectedNode() != nullptr ? drawnNodeToEdit (*d.selectedNode()) : nullptr;
        const auto keep = d.state.selectedId; // a layer stays selected when its drawing changes
        bool added = false, asLayer = false;

        if (n == nullptr)
        {
            if (phases)
                return EditResult::none ("No drawn node selected");
            if (! harmonicOpGenerates (op))
                return EditResult::none ("No drawn node selected");

            n = addDrawnNode (&asLayer);
            added = true;
        }

        if (! applyHarmonicOp (*n, op, channel, tick, seed, count))
            return EditResult::none (phases ? "The phases didn't change." : "The drawing didn't change.");

        if (added)
            fireTip ("drawn");

        return EditResult::done (added ? n->id : keep, added ? toStd (addedDrawnMessage (asLayer))
                                                             : phases ? "Phases updated"
                                                                      : "Drawing updated");
    });
}

void FD2Processor::addDrawnNodeWith (std::vector<float> levels, std::vector<float> phases)
{
    edit ([&] (Document&)
    {
        const bool copied = ! levels.empty();
        bool asLayer = false;
        auto* n = addDrawnNode (&asLayer);
        n->levels = std::move (levels);
        n->phases = std::move (phases);
        fireTip ("drawn");
        return EditResult::done (n->id, toStd (addedDrawnMessage (asLayer, copied)));
    });
}

void FD2Processor::setDrawnHarmonics (const std::vector<int>& harmonics)
{
    std::vector<float> levels ((size_t) kDrawnHarmonics, 0.0f);
    for (int h : harmonics)
        if (h >= 1 && h <= kDrawnHarmonics)
            levels[(size_t) h - 1] = 1.0f;

    if (selectedDrawnNode() == nullptr)
    {
        addDrawnNodeWith (std::move (levels), {});
        return;
    }

    edit ([&] (Document& d)
    {
        auto* n = drawnNodeToEdit (*d.selectedNode());
        n->levels = std::move (levels);
        n->partialLevels.clear();
        return EditResult::done (d.state.selectedId, "Harmonics set");
    });
}

void FD2Processor::clearDrawn()
{
    edit ([] (Document& d)
    {
        auto* n = d.selectedNode() != nullptr ? drawnNodeToEdit (*d.selectedNode()) : nullptr;
        if (n == nullptr)
            return EditResult::none ("No drawn node selected");
        if (! hasDrawnLevels (*n))
            return EditResult::none ("Nothing drawn");

        n->levels.clear();
        n->partialLevels.clear();
        return EditResult::done (d.state.selectedId, "Drawing cleared");
    });
}

//==============================================================================
const Node* FD2Processor::selectedTreeRoot() const
{
    if (auto* root = doc.treeRootFor (doc.selectedOrRoot()))
        return root->get();
    return doc.state.root.get();
}

LayerStack FD2Processor::currentLayerStack() const
{
    if (auto* root = selectedTreeRoot())
        return findLayerStack (*root, doc.state.selectedId);
    return {};
}

float FD2Processor::frameSliderPosition() const
{
    return cache.frame != nullptr ? cache.frame->load() : 0.0f;
}

float FD2Processor::displayFramePosition() const
{
    const float live = engine.liveFramePosition();
    return live >= 0.0f ? live : frameSliderPosition();
}

void FD2Processor::setFrameSliderPosition (float position)
{
    if (auto* p = apvts.getParameter (ids::frame))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.0f, 1.0f, position)));
        p->endChangeGesture();
    }
}

namespace
{
    juce::String percent (float amount)
    {
        const int p = juce::roundToInt (amount * 100.0f);
        return (p > 0 ? "+" : "") + juce::String (p) + "%";
    }
} // namespace

FrameTarget FD2Processor::frameRouteTarget (int route) const
{
    if (route < 0 || route >= kNumFrameRoutes)
        return FrameTarget::None;
    const int t = (int) cache.routeTarget[(size_t) route]->load();
    return t > 0 && t < (int) FrameTarget::Count ? (FrameTarget) t : FrameTarget::None;
}

float FD2Processor::frameRouteAmount (int route) const
{
    return route >= 0 && route < kNumFrameRoutes ? cache.routeAmount[(size_t) route]->load() : 0.0f;
}

int FD2Processor::frameRouteFor (const juce::String& paramId) const
{
    const auto target = frameTargetForParam (paramId);
    if (target == FrameTarget::None)
        return -1;
    for (int i = 0; i < kNumFrameRoutes; ++i)
        if (frameRouteTarget (i) == target)
            return i;
    return -1;
}

bool FD2Processor::routeFrameTo (const juce::String& paramId, float amount)
{
    const auto target = frameTargetForParam (paramId);
    if (target == FrameTarget::None)
    {
        setStatus ("Frame routes to FX and filter knobs only");
        return false;
    }

    int route = frameRouteFor (paramId);
    for (int i = 0; i < kNumFrameRoutes && route < 0; ++i)
        if (frameRouteTarget (i) == FrameTarget::None)
            route = i;

    if (route < 0)
    {
        setStatus ("All " + juce::String (kNumFrameRoutes) + " frame routes in use");
        return false;
    }

    setHostValue (apvts, ids::frameRouteTarget (route), (float) (int) target);
    setHostValue (apvts, ids::frameRouteAmount (route), juce::jlimit (-1.0f, 1.0f, amount));
    setStatus ("Frame > " + frameTargetName (target) + " " + percent (amount)
               + (target == FrameTarget::FilterCutoff || target == FrameTarget::FilterReso ? " (per note)" : " (lead note)"));
    return true;
}

void FD2Processor::setFrameRouteAmount (int route, float amount)
{
    if (route >= 0 && route < kNumFrameRoutes)
        setHostValue (apvts, ids::frameRouteAmount (route), juce::jlimit (-1.0f, 1.0f, amount));
}

void FD2Processor::clearFrameRoute (int route)
{
    if (route < 0 || route >= kNumFrameRoutes)
        return;
    const auto target = frameRouteTarget (route);
    setHostValue (apvts, ids::frameRouteTarget (route), 0.0f);
    setHostValue (apvts, ids::frameRouteAmount (route), 0.0f);
    if (target != FrameTarget::None)
        setStatus ("Removed Frame > " + frameTargetName (target));
}

Curve FD2Processor::newLayerCurve() const
{
    switch ((NewLayerStart) uiNewLayerStart.load())
    {
        case NewLayerStart::AroundHere: return curvePreset (CurvePreset::AroundHere, frameSliderPosition(), CurveShape::Smooth);
        case NewLayerStart::Nowhere:    return curvePreset (CurvePreset::Off, 0.0, CurveShape::Smooth);
        case NewLayerStart::Everywhere: break;
    }
    return Curve::full();
}

void FD2Processor::addLayers (const std::vector<NewLayer>& layers, uint64_t targetId)
{
    if (layers.empty())
        return;

    const auto curve = newLayerCurve();
    bool drawnAdded = false;

    const bool changed = edit ([&] (Document& d)
    {
        // Where the layers go: around the given node, else on top of the stack the Layers view shows,
        // else around the whole tree that holds the selection.
        uint64_t target = targetId;
        if (target == 0)
        {
            const auto stack = currentLayerStack();
            target = stack.topId != 0 ? stack.topId : d.state.root->id;
        }

        auto* root = d.treeRootFor (target);
        if (root == nullptr)
            return EditResult::none ("Nothing selected");

        EditResult first;
        juce::StringArray labels;
        for (auto& l : layers)
        {
            auto wave = l.wave ? cloneTree (*l.wave, true) : makeEmpty();
            const bool drawn = wave->isDrawn();
            const auto waveId = wave->id;
            auto r = wrapInLayer (*root, target, l.mode, std::move (wave), curve, l.label);
            if (! r.changed)
                return r;
            if (! first.changed)
            {
                first = r;
                if (drawn)
                {
                    first.selection = waveId;
                    drawnAdded = true;
                }
            }
            target = r.selection; // the next layer goes on top of this one
            labels.add (toJuce (l.label));
        }

        if (layers.size() == 1)
            return first;

        return EditResult::done (first.selection, "Added " + std::to_string (layers.size()) + " layers: "
                                                  + toStd (labels.joinIntoString (", ")));
    });

    if (! changed)
        return;

    fireTip ("layers");
    if (drawnAdded)
    {
        setStatus ("Added drawn-harmonics layer");
        fireTip ("drawn");
    }
}

void FD2Processor::addBlankLayer (uint64_t targetId)
{
    const auto curve = newLayerCurve();

    const bool changed = edit ([&] (Document& d)
    {
        // Placed as addLayers places them.
        uint64_t target = targetId;
        if (target == 0)
        {
            const auto stack = currentLayerStack();
            target = stack.topId != 0 ? stack.topId : d.state.root->id;
        }

        auto* root = d.treeRootFor (target);
        if (root == nullptr)
            return EditResult::none ("Nothing selected");

        auto r = wrapInLayer (*root, target, BlendMode::Add, makeEmpty(), curve, "blank");
        if (! r.changed)
            return r;

        // Muted while blank: an empty wave would play its default (harmonic 2).
        if (auto* layer = findNode (*root, r.selection))
            layer->bypassed = true;
        r.message = "Blank layer added";
        return r;
    });

    if (changed)
        fireTip ("layers");
}

void FD2Processor::pasteLayer (const Node& layer, uint64_t targetId)
{
    const bool changed = edit ([&] (Document& d)
    {
        // Placed as addLayers places them.
        uint64_t target = targetId;
        if (target == 0)
        {
            const auto stack = currentLayerStack();
            target = stack.topId != 0 ? stack.topId : d.state.root->id;
        }

        auto* root = d.treeRootFor (target);
        if (root == nullptr)
            return EditResult::none ("Nothing selected");

        return fd2::pasteLayer (*root, target, layer);
    });

    if (changed)
        fireTip ("layers");
}

void FD2Processor::setLayerBlendMode (uint64_t layerId, BlendMode mode)
{
    editTree (layerId, [=] (NodePtr& root) { return fd2::setBlendMode (root, layerId, mode); });
    if (mode == BlendMode::FM && doc.state.mode == Mode::Spectral)
        setStatus ("FM has no effect in spectral mode");
}

void FD2Processor::setLayerWave (uint64_t layerId, const NewLayer& wave)
{
    editTree (layerId, [&] (NodePtr& root)
    {
        auto* n = findNode (root, layerId);
        if (n == nullptr || ! isLayer (*n) || n->children.size() < 2)
            return EditResult::none ("No layer selected");

        const bool wasBlank = isBlankLayer (*n);
        auto fresh = wave.wave ? cloneTree (*wave.wave, true) : makeEmpty();
        const auto id = fresh->id;
        n->children[1] = fresh;

        // A blank layer starts muted (see addBlankLayer): it sounds once it has a source.
        if (wasBlank && fresh->kind != NodeKind::Empty)
        {
            n->bypassed = false;
            return EditResult::done (fresh->isDrawn() ? id : layerId, "Layer source: " + wave.label);
        }
        return EditResult::done (fresh->isDrawn() ? id : layerId, "The layer now plays " + wave.label + ". Its curve is unchanged.");
    });
}

void FD2Processor::removeLayer (uint64_t layerId)
{
    editTree (layerId, [=] (NodePtr& root) { return fd2::removeLayer (root, layerId); });
}

void FD2Processor::moveLayer (uint64_t layerId, int direction)
{
    editTree (layerId, [=] (NodePtr& root) { return fd2::moveLayer (root, layerId, direction); });
}

void FD2Processor::toggleLayerMute (uint64_t layerId)
{
    editTree (layerId, [=] (NodePtr& root)
    {
        auto* n = findNode (root, layerId);
        if (n == nullptr || ! isLayer (*n))
            return EditResult::none();
        n->bypassed = ! n->bypassed;
        return EditResult::done (layerId, n->bypassed ? "Layer muted" : "Layer unmuted");
    });
}

void FD2Processor::layerTheBase (uint64_t baseId)
{
    const auto curve = newLayerCurve();
    editTree (baseId, [&] (NodePtr& root) { return fd2::layerTheBase (root, baseId, curve); });
}

void FD2Processor::makeStrengthACurve (uint64_t layerId, const Curve& following)
{
    editTree (layerId, [&] (NodePtr& root)
    {
        auto* n = findNode (root, layerId);
        if (n == nullptr || ! isLayer (*n) || n->children.size() < 3)
            return EditResult::none();
        if (strengthCurveNode (*n) != nullptr)
            return EditResult::none ("Already a curve");

        n->children[2] = makeCurveNode (following);
        return EditResult::done (layerId, "Converted to curve");
    });
}

void FD2Processor::setLayerStrength (uint64_t layerId, NodePtr strength, const std::string& label)
{
    editTree (layerId, [&] (NodePtr& root)
    {
        auto* n = findNode (root, layerId);
        if (n == nullptr || ! isLayer (*n) || n->children.size() < 3)
            return EditResult::none ("No layer selected");

        auto fresh = strength ? cloneTree (*strength, true) : makeEmpty();
        const auto id = fresh->id;
        n->children[2] = std::move (fresh);
        return EditResult::done (id, "Layer strength: " + label);
    });
}

void FD2Processor::beginCurveEdit (uint64_t curveNodeId)
{
    auto* n = doc.findAnywhere (curveNodeId);
    if (n == nullptr || ! n->isCurve())
        return;

    clearAudition();
    doc.pushUndo();
    curveEditId = curveNodeId;
    curveEditBefore = n->curve;
}

void FD2Processor::updateCurveEdit (const Curve& curve)
{
    auto* n = curveEditId != 0 ? doc.findAnywhere (curveEditId) : nullptr;
    if (n == nullptr || ! n->isCurve() || n->curve == curve)
        return;

    n->curve = curve;
    documentChanged();
}

void FD2Processor::endCurveEdit()
{
    if (curveEditId == 0)
        return;

    auto* n = doc.findAnywhere (curveEditId);
    if (n == nullptr || n->curve == curveEditBefore)
        doc.discardLastUndo(); // a click that changed nothing leaves no undo step
    else
        setStatus ("Curve updated");

    curveEditId = 0;
    documentChanged();
}

void FD2Processor::setCurveRange (uint64_t curveNodeId, const CurveRange& range)
{
    auto* n = doc.findAnywhere (curveNodeId);
    if (n == nullptr || ! n->isCurve())
        return;

    const bool wholeChanged = range.whole != n->curve.range.whole;
    const bool limitsChanged = range.low != n->curve.range.low || range.high != n->curve.range.high;
    const auto message = limitsChanged
        ? juce::String ("Range ") + toJuce (curveValueText (range, range.low)) + " to " + toJuce (curveValueText (range, range.high))
        : juce::String (range.whole ? "Whole numbers on" : "Whole numbers off");
    setCurve (curveNodeId, withRange (n->curve, range), wholeChanged || limitsChanged ? message : juce::String());
}

std::optional<double> FD2Processor::automatableValue (uint64_t id) const
{
    auto* n = doc.findAnywhere (id);
    if (n == nullptr)
        return std::nullopt;

    if (n->kind == NodeKind::Param)
    {
        const int slot = doc.slotIndex (n->name);
        return slot >= 0 ? std::optional<double> (parameterValue (slot)) : std::nullopt;
    }

    return draggableNumber (id);
}

void FD2Processor::automate (uint64_t id)
{
    const auto value = automatableValue (id);
    auto* n = doc.findAnywhere (id);
    if (! value || n == nullptr)
    {
        setStatus ("Select a number first");
        return;
    }

    size_t index = 0;
    const auto* parent = doc.parentAnywhere (id, &index);
    const auto* spec = parent != nullptr ? Library::instance().argSpecFor (*parent, index) : nullptr;
    const bool whole = spec != nullptr && inputWantsWholeNumbers (spec->name);

    auto range = automationRange (*value, whole);
    if (n->kind == NodeKind::Param)
    {
        // A parameter's automation spans its knob's range.
        const auto& s = doc.state.slots[(size_t) doc.slotIndex (n->name)];
        range = makeCurveRange (s.minValue, s.maxValue, whole).value_or (range);
    }

    editTree (id, [&] (NodePtr& root) { return automateNode (root, id, flatCurve (*value, range)); });
}

void FD2Processor::removeAutomation (uint64_t curveNodeId)
{
    auto* n = doc.findAnywhere (curveNodeId);
    if (n == nullptr || ! n->isCurve())
        return;

    const double value = curveOutput (n->curve, displayFramePosition());
    editTree (curveNodeId, [&] (NodePtr& root) { return fd2::removeAutomation (root, curveNodeId, value); });
}

std::optional<double> FD2Processor::draggableNumber (uint64_t id) const
{
    auto* n = doc.findAnywhere (id);
    if (n == nullptr)
        return std::nullopt;

    if (n->kind == NodeKind::Number)
        return n->number;

    if (n->kind != NodeKind::Empty)
        return std::nullopt;

    // An empty input plays its default: draggable when that default is a plain number.
    size_t index = 0;
    auto* parent = doc.parentAnywhere (id, &index);
    if (parent == nullptr)
        return std::nullopt;

    const auto* spec = Library::instance().argSpecFor (*parent, index);
    if (spec == nullptr)
        return 0.0; // the tree shows these as "uses 0"

    if (spec->defaultTree != nullptr && spec->defaultTree->kind == NodeKind::Number)
        return spec->defaultTree->number;

    return std::nullopt;
}

void FD2Processor::beginNumberDrag (uint64_t numberNodeId)
{
    const auto start = draggableNumber (numberNodeId);
    auto* n = doc.findAnywhere (numberNodeId);
    if (n == nullptr || ! start.has_value())
        return;

    clearAudition();
    doc.pushUndo();
    numberDragId = numberNodeId;
    numberDragBefore = *start;
    numberDragWasEmpty = n->kind == NodeKind::Empty;

    // An empty slot becomes its default (same id, so it stays selected).
    if (numberDragWasEmpty)
    {
        n->kind = NodeKind::Number;
        n->number = *start;
        documentChanged();
    }
}

void FD2Processor::updateNumberDrag (double value)
{
    auto* n = numberDragId != 0 ? doc.findAnywhere (numberDragId) : nullptr;
    if (n == nullptr || n->kind != NodeKind::Number || n->number == value)
        return;

    n->number = value;
    documentChanged();
}

void FD2Processor::endNumberDrag()
{
    if (numberDragId == 0)
        return;

    auto* n = doc.findAnywhere (numberDragId);
    if (n == nullptr || n->number == numberDragBefore)
    {
        // A drag that ended where it began leaves no undo step (and an empty slot stays empty).
        if (n != nullptr && numberDragWasEmpty)
            n->kind = NodeKind::Empty;
        doc.discardLastUndo();
    }

    numberDragId = 0;
    numberDragWasEmpty = false;
    documentChanged();
}

void FD2Processor::setCurve (uint64_t curveNodeId, const Curve& curve, const juce::String& message)
{
    editTree (curveNodeId, [&] (NodePtr& root)
    {
        auto* n = findNode (root, curveNodeId);
        if (n == nullptr || ! n->isCurve())
            return EditResult::none();
        if (n->curve == curve)
            return EditResult::none (toStd (message));

        n->curve = curve;
        return EditResult::done (0, toStd (message));
    });
}

//==============================================================================
void FD2Processor::setAudition (NodePtr root, int treeIndex)
{
    audition = std::move (root);
    auditionTree = treeIndex;
    requestRender();
}

void FD2Processor::clearAudition()
{
    if (audition == nullptr)
        return;

    audition = nullptr;
    auditionTree = -1;
    requestRender();
}

int FD2Processor::reserveBlendParameter (std::string& name)
{
    const int slot = doc.firstFreeSlot();
    if (slot < 0)
    {
        setStatus ("All 16 parameter slots in use");
        return -1;
    }

    name = doc.uniqueParamName ("blend");
    return slot;
}

void FD2Processor::commitAudition (AuditionUse use)
{
    if (audition == nullptr)
        return;

    NodePtr chosen = audition;
    const int tree = auditionTree;
    audition = nullptr;
    auditionTree = -1;

    std::string blendName;
    int blendSlot = -1;
    if (use == AuditionUse::Blend && (blendSlot = reserveBlendParameter (blendName)) < 0)
    {
        requestRender();
        return;
    }

    const bool changed = edit ([&] (Document& d)
    {
        if (tree >= (int) d.state.sketches.size())
            return EditResult::none();

        NodePtr& target = tree < 0 ? d.state.root : d.state.sketches[(size_t) tree];

        switch (use)
        {
            case AuditionUse::Replace:
                target = chosen;
                return EditResult::done (chosen->id, "Variation kept");

            case AuditionUse::NewSketch:
            {
                auto copy = cloneTree (*chosen, true);
                d.state.sketches.push_back (copy);
                return EditResult::done (copy->id, "Variation saved as sketch");
            }

            case AuditionUse::Morph:
            {
                target = makeCall ("morph", { target, cloneTree (*chosen, true) });
                return EditResult::done (target->id, "Morphed to variation");
            }

            case AuditionUse::Blend:
            {
                auto& s = d.state.slots[(size_t) blendSlot];
                s = ParamSlot {};
                s.name = blendName;
                target = makeCall ("mix", { target, cloneTree (*chosen, true), makeParam (blendName) });
                return EditResult::done (target->id, "Blend knob: '" + blendName + "'");
            }
        }

        return EditResult::none();
    });

    if (! changed)
        return;

    if (use == AuditionUse::Blend)
    {
        setSlotNormalized (blendSlot, 0.5);
        fireTip ("parameter");
    }

    if (use == AuditionUse::NewSketch)
        fireTip ("sketches");
}

//==============================================================================
bool FD2Processor::editTree (uint64_t anyId, const std::function<EditResult (NodePtr& root)>& fn)
{
    return edit ([&] (Document& d)
    {
        auto* root = d.treeRootFor (anyId);
        if (root == nullptr)
            return EditResult::none();

        auto r = fn (*root);
        d.dropEmptySketches();
        return r;
    });
}

void FD2Processor::dropNodeOnto (uint64_t source, uint64_t target, NodeDropAction action)
{
    std::string blendName;
    int blendSlot = -1;
    if (action == NodeDropAction::Blend && (blendSlot = reserveBlendParameter (blendName)) < 0)
        return;

    const bool changed = edit ([&] (Document& d)
    {
        auto r = fd2::dropNode (d, source, target, action, blendName);
        if (r.changed && action == NodeDropAction::Blend)
        {
            auto& s = d.state.slots[(size_t) blendSlot];
            s = ParamSlot {};
            s.name = blendName;
        }
        return r;
    });

    if (changed && action == NodeDropAction::Blend)
    {
        setSlotNormalized (blendSlot, 0.5);
        fireTip ("parameter");
    }
}

void FD2Processor::newSketch (NodePtr tree, const std::string& message)
{
    if (tree == nullptr)
        return;

    if (edit ([&] (Document& d)
    {
        d.state.sketches.push_back (tree);
        return EditResult::done (tree->id, message);
    }))
        fireTip ("sketches");
}

void FD2Processor::copyToNewSketch (uint64_t id)
{
    if (auto* n = doc.findAnywhere (id))
        newSketch (cloneTree (*n, true), "Copied to new sketch");
}

void FD2Processor::deleteSketch (int index)
{
    edit ([index] (Document& d)
    {
        if (index < 0 || index >= (int) d.state.sketches.size())
            return EditResult::none();

        d.state.sketches.erase (d.state.sketches.begin() + index);
        return EditResult::done (d.state.root->id, "Deleted the sketch.");
    });
}

void FD2Processor::useSketchAsOutput (int index)
{
    edit ([index] (Document& d)
    {
        if (index < 0 || index >= (int) d.state.sketches.size())
            return EditResult::none();

        std::swap (d.state.root, d.state.sketches[(size_t) index]);
        return EditResult::done (d.state.root->id, "Swapped sketch and formula");
    });
}

juce::String FD2Processor::setTreeText (uint64_t treeRootId, const juce::String& text)
{
    if (doc.treeIndexOf (treeRootId) == -1)
        return setFormulaText (text);

    auto parsed = parseFormula (toStd (text));
    if (! parsed.ok())
        return toJuce (parsed.error);

    edit ([&] (Document& d)
    {
        auto* root = d.treeRootFor (treeRootId);
        if (root == nullptr)
            return EditResult::none();
        if (*root)
            transferDrawings (**root, *parsed.root);
        *root = parsed.root;
        return EditResult::done (parsed.root->id, "Sketch updated.");
    });

    return {};
}

//==============================================================================
bool FD2Processor::isAudioFile (const juce::String& path)
{
    return juce::File (path).hasFileExtension ("wav;wave;aif;aiff;flac;ogg;mp3");
}

SampleSourcePtr FD2Processor::loadAudioFile (const juce::File& file, juce::String& error)
{
    std::unique_ptr<juce::AudioFormatReader> reader (audioFormats().createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Can't read " + file.getFileName();
        return nullptr;
    }

    const double rate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
    const auto length = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (rate * kMaxImportSeconds));
    const int channels = (int) juce::jmax (1u, reader->numChannels);
    if (length <= 0)
    {
        error = file.getFileName() + " is empty";
        return nullptr;
    }

    juce::AudioBuffer<float> buffer (channels, length);
    if (! reader->read (&buffer, 0, length, 0, true, channels > 1))
    {
        error = "Can't read " + file.getFileName();
        return nullptr;
    }

    // Stereo (or more) is mixed to mono.
    auto source = std::make_shared<SampleSource>();
    source->audio.assign ((size_t) length, 0.0f);
    for (int c = 0; c < channels; ++c)
    {
        const float* in = buffer.getReadPointer (c);
        for (int i = 0; i < length; ++i)
            source->audio[(size_t) i] += in[i] / (float) channels;
    }
    source->sampleRate = rate;
    source->name = toStd (file.getFileName());
    return source;
}

juce::String FD2Processor::importAudioFiles (const juce::StringArray& paths, const ImportSettings& settings, bool asSketch)
{
    juce::Array<juce::File> files;
    for (auto& p : paths)
        if (isAudioFile (p))
            files.add (juce::File (p));

    if (files.isEmpty())
        return "Not an audio file";

    if (files.size() == 1)
    {
        juce::String error;
        auto source = loadAudioFile (files[0], error);
        return source != nullptr ? importAudio (source, settings, asSketch) : error;
    }

    // Several files: one cycle each, in file-name order.
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileName().compareNatural (b.getFileName()) < 0;
    });

    std::vector<SampleSourcePtr> sources;
    juce::String error;
    for (auto& f : files)
        if (auto s = loadAudioFile (f, error))
            sources.push_back (s);

    if (sources.empty())
        return error;

    const auto r = importSingleCycles (sources, std::to_string (sources.size()) + " files");
    return r.ok() ? addImportedTable (r.table, asSketch) : toJuce (r.error);
}

juce::String FD2Processor::importAudio (SampleSourcePtr source, const ImportSettings& settings, bool asSketch)
{
    const auto name = source != nullptr ? toJuce (source->name) : juce::String();
    const auto r = importSample (std::move (source), settings);
    if (! r.ok())
        return name + ": " + toJuce (r.error);
    return addImportedTable (r.table, asSketch);
}

juce::String FD2Processor::addImportedTable (const SampleTablePtr& table, bool asSketch)
{
    if (table == nullptr)
        return "Nothing imported";

    edit ([&] (Document& d)
    {
        auto node = makeSampleNode (table);
        if (d.state.frameCount < table->numFrames)
            d.state.frameCount = frameCountFor (table->numFrames);

        if (asSketch)
        {
            d.state.sketches.push_back (node);
        }
        else
        {
            d.state.root = node;
            d.state.mode = Mode::Waveform;
        }

        return EditResult::done (node->id, "Imported " + table->name + " · " + importSummary (*table));
    });

    if (asSketch)
        fireTip ("sketches");
    return {};
}

juce::String FD2Processor::reimportSample (uint64_t nodeId, const ImportSettings& settings)
{
    auto* node = doc.findAnywhere (nodeId);
    if (node == nullptr || ! node->isSample() || node->sample == nullptr)
        return "No sample selected";
    if (node->sample->source == nullptr)
        return "Original audio not loaded";

    const auto r = importSample (node->sample->source, settings);
    if (! r.ok())
        return toJuce (r.error);

    edit ([&] (Document& d)
    {
        auto* n = d.findAnywhere (nodeId);
        if (n == nullptr)
            return EditResult::none();
        n->sample = r.table;
        if (d.state.frameCount < r.table->numFrames)
            d.state.frameCount = frameCountFor (r.table->numFrames);
        return EditResult::done (nodeId, "Re-imported · " + importSummary (*r.table));
    });
    return {};
}

//==============================================================================
juce::ValueTree FD2Processor::documentToTree() const
{
    juce::ValueTree t ("Document");
    t.setProperty ("version", 1, nullptr);
    t.setProperty ("formula", toJuce (doc.formulaText()), nullptr);
    t.setProperty ("mode", doc.state.mode == Mode::Spectral ? "spectral" : "waveform", nullptr);
    t.setProperty ("safe", doc.state.safeOutput, nullptr);
    t.setProperty ("frames", doc.state.frameCount, nullptr);
    t.setProperty ("axis3D", toJuce (doc.axis3D), nullptr);

    t.setProperty ("drawings", drawingsToString (*doc.state.root), nullptr);
    t.setProperty ("phases", drawingsToString (*doc.state.root, &Node::phases), nullptr);
    if (const auto s = partialsToString (*doc.state.root); s.isNotEmpty())
        t.setProperty ("partials", s, nullptr);
    if (const auto s = partialsToString (*doc.state.root, &Node::partialPhases); s.isNotEmpty())
        t.setProperty ("partialPhases", s, nullptr);
    t.setProperty ("curves", toJuce (curvesToString (*doc.state.root)), nullptr);

    // Imported wavetables: each one once (a "Sample" child), referred to by index from each tree's sample() nodes.
    std::vector<SampleTablePtr> tables;
    if (const auto list = sampleIndexList (*doc.state.root, tables); list.isNotEmpty())
        t.setProperty ("samples", list, nullptr);

    for (int i = 0; i < kNumParamSlots; ++i)
    {
        const auto& s = doc.state.slots[(size_t) i];
        if (! s.inUse())
            continue;

        juce::ValueTree st ("Slot");
        st.setProperty ("index", i, nullptr);
        st.setProperty ("name", toJuce (s.name), nullptr);
        st.setProperty ("min", s.minValue, nullptr);
        st.setProperty ("max", s.maxValue, nullptr);
        st.setProperty ("wheel", s.wheelDepth, nullptr);
        t.appendChild (st, nullptr);
    }

    for (auto& sk : doc.state.sketches)
    {
        juce::ValueTree st ("Sketch");
        st.setProperty ("formula", toJuce (toText (*sk)), nullptr);
        st.setProperty ("drawings", drawingsToString (*sk), nullptr);
        st.setProperty ("phases", drawingsToString (*sk, &Node::phases), nullptr);
        if (const auto s = partialsToString (*sk); s.isNotEmpty())
            st.setProperty ("partials", s, nullptr);
        if (const auto s = partialsToString (*sk, &Node::partialPhases); s.isNotEmpty())
            st.setProperty ("partialPhases", s, nullptr);
        st.setProperty ("curves", toJuce (curvesToString (*sk)), nullptr);
        if (const auto list = sampleIndexList (*sk, tables); list.isNotEmpty())
            st.setProperty ("samples", list, nullptr);
        t.appendChild (st, nullptr);
    }

    std::map<uint64_t, juce::String> stillUsed;
    for (size_t i = 0; i < tables.size(); ++i)
    {
        auto& text = sampleTextCache[tables[i]->serial];
        if (text.isEmpty())
            text = toJuce (sampleTableToString (*tables[i]));
        stillUsed[tables[i]->serial] = text;

        juce::ValueTree st ("Sample");
        st.setProperty ("index", (int) i, nullptr);
        st.setProperty ("data", text, nullptr);
        t.appendChild (st, nullptr);
    }
    sampleTextCache = std::move (stillUsed);

    for (auto& b : doc.userBlocks)
    {
        juce::ValueTree bt ("UserBlock");
        bt.setProperty ("name", toJuce (b.name), nullptr);
        bt.setProperty ("formula", toJuce (b.formula), nullptr);
        t.appendChild (bt, nullptr);
    }

    return t;
}

void FD2Processor::documentFromTree (const juce::ValueTree& t, bool asEdit)
{
    audition = nullptr;
    auditionTree = -1;
    if (asEdit)
        doc.pushUndo();
    doc.state.sketches.clear();

    auto parsed = parseFormula (toStd (t.getProperty ("formula").toString()));
    if (parsed.ok())
        doc.state.root = parsed.root;

    // Imported wavetables first: the formula and the sketches refer to them by index.
    std::vector<SampleTablePtr> tables;
    for (auto child : t)
    {
        if (! child.hasType ("Sample"))
            continue;
        const int index = child.getProperty ("index", -1);
        if (index < 0 || index >= 4096)
            continue;
        if ((int) tables.size() <= index)
            tables.resize ((size_t) index + 1);
        const auto data = child.getProperty ("data").toString();
        tables[(size_t) index] = sampleTableFromString (toStd (data));
        if (tables[(size_t) index] != nullptr)
            sampleTextCache[tables[(size_t) index]->serial] = data;
    }
    samplesFromIndexList (*doc.state.root, t.getProperty ("samples").toString(), tables);

    doc.state.mode = t.getProperty ("mode").toString() == "spectral" ? Mode::Spectral : Mode::Waveform;
    doc.state.safeOutput = (bool) t.getProperty ("safe", true);
    doc.state.frameCount = clampFrameCount ((int) t.getProperty ("frames", kDefaultFrames));
    doc.axis3D = toStd (t.getProperty ("axis3D", "frame").toString());

    // Each drawn node keeps its own drawing. Older projects had one drawing shared by every drawn node.
    const bool legacyDrawing = ! t.hasProperty ("drawings");
    const auto legacyLevels = levelsFromString (t.getProperty ("drawn").toString());
    if (legacyDrawing)
        setAllDrawings (*doc.state.root, legacyLevels);
    else
        drawingsFromString (*doc.state.root, t.getProperty ("drawings").toString());
    drawingsFromString (*doc.state.root, t.getProperty ("phases").toString(), &Node::phases);
    partialsFromString (*doc.state.root, t.getProperty ("partials").toString());
    partialsFromString (*doc.state.root, t.getProperty ("partialPhases").toString(), &Node::partialPhases);
    for (auto* n : curveNodes (*doc.state.root))
        n->curve = Curve::full();
    curvesFromString (*doc.state.root, toStd (t.getProperty ("curves").toString()));

    for (auto& s : doc.state.slots)
        s = ParamSlot {};

    if (! asEdit)
        doc.userBlocks.clear();

    for (auto child : t)
    {
        if (child.hasType ("Slot"))
        {
            const int i = child.getProperty ("index");
            if (i < 0 || i >= kNumParamSlots)
                continue;

            auto& s = doc.state.slots[(size_t) i];
            s.name = toStd (child.getProperty ("name").toString());
            s.minValue = child.getProperty ("min", 0.0);
            s.maxValue = child.getProperty ("max", 1.0);
            s.wheelDepth = child.getProperty ("wheel", 0.0);
        }
        else if (child.hasType ("Sketch"))
        {
            auto sketch = parseFormula (toStd (child.getProperty ("formula").toString()));
            if (sketch.ok())
            {
                if (legacyDrawing)
                    setAllDrawings (*sketch.root, legacyLevels);
                else
                    drawingsFromString (*sketch.root, child.getProperty ("drawings").toString());
                drawingsFromString (*sketch.root, child.getProperty ("phases").toString(), &Node::phases);
                partialsFromString (*sketch.root, child.getProperty ("partials").toString());
                partialsFromString (*sketch.root, child.getProperty ("partialPhases").toString(), &Node::partialPhases);
                for (auto* n : curveNodes (*sketch.root))
                    n->curve = Curve::full();
                curvesFromString (*sketch.root, toStd (child.getProperty ("curves").toString()));
                samplesFromIndexList (*sketch.root, child.getProperty ("samples").toString(), tables);
                doc.state.sketches.push_back (sketch.root);
            }
        }
        else if (child.hasType ("UserBlock") && ! asEdit)
        {
            doc.userBlocks.push_back ({ toStd (child.getProperty ("name").toString()),
                                        toStd (child.getProperty ("formula").toString()) });
        }
    }

    doc.state.selectedId = doc.state.root->id;
    doc.hearSelection = false;
    doc.bindParams();
    if (! asEdit)
        doc.clearHistory();
    documentChanged();
}

//==============================================================================
juce::ValueTree FD2Processor::patchToTree() const
{
    juce::ValueTree patch ("FD2Patch");
    patch.setProperty ("version", 1, nullptr);
    patch.appendChild (const_cast<juce::AudioProcessorValueTreeState&> (apvts).copyState(), nullptr);

    // The user's saved blocks are their library, not part of the sound.
    auto document = documentToTree();
    for (int i = document.getNumChildren(); --i >= 0;)
        if (document.getChild (i).hasType ("UserBlock"))
            document.removeChild (i, nullptr);
    patch.appendChild (document, nullptr);
    return patch;
}

juce::String FD2Processor::loadPatch (const juce::ValueTree& patch, const juce::String& name)
{
    if (! patch.hasType ("FD2Patch"))
        return "Not a FunctionDesigner2 patch";

    const auto document = patch.getChildWithName ("Document");
    if (! document.isValid())
        return "Patch has no formula";

    auto parsed = parseFormula (toStd (document.getProperty ("formula").toString()));
    if (! parsed.ok())
        return "Invalid formula: " + toJuce (parsed.error);

    if (auto params = patch.getChildWithName (apvts.state.getType()); params.isValid())
        apvts.replaceState (params.createCopy());

    documentFromTree (document, true);
    setStatus ("Loaded '" + name + "'");
    return {};
}

juce::String FD2Processor::loadPatchFile (const juce::File& file)
{
    auto xml = juce::parseXML (file);
    if (xml == nullptr)
        return "Couldn't read " + file.getFileName() + ".";

    const auto error = loadPatch (juce::ValueTree::fromXml (*xml), file.getFileNameWithoutExtension());
    if (error.isEmpty())
        patchFile = file;
    return error;
}

juce::String FD2Processor::savePatchFile (const juce::File& file)
{
    auto xml = patchToTree().createXml();
    file.getParentDirectory().createDirectory();
    if (xml == nullptr || ! xml->writeTo (file))
        return "Couldn't write " + file.getFullPathName();

    patchFile = file;
    setStatus ("Saved '" + file.getFileNameWithoutExtension() + "'");
    return {};
}

juce::File FD2Processor::defaultPatchFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("FunctionDesigner2").getChildFile ("Patches");
}

juce::File& FD2Processor::initPatchFileOverride()
{
    static juce::File file;
    return file;
}

juce::File FD2Processor::initPatchFile()
{
    if (initPatchFileOverride() != juce::File())
        return initPatchFileOverride();

    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("FunctionDesigner2").getChildFile (juce::String ("Init") + kPatchExtension);
}

void FD2Processor::loadInitPatch()
{
    if (const auto file = initPatchFile(); file.existsAsFile())
    {
        const auto error = loadPatchFile (file);
        patchFile = juce::File();
        if (error.isEmpty())
        {
            setStatus ("Init patch (custom)");
            return;
        }
        // An unreadable init patch falls back to the empty one.
    }

    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->getDefaultValue());
            rp->endChangeGesture();
        }

    edit ([] (Document& d)
    {
        d.state.root = makeEmpty();
        d.state.sketches.clear();
        d.state.mode = Mode::Waveform;
        d.state.frameCount = kDefaultFrames;
        d.state.safeOutput = true;
        for (auto& s : d.state.slots)
            s = ParamSlot {};
        d.axis3D = "frame";
        return EditResult::done (d.state.root->id, "Init patch");
    });
    patchFile = juce::File();
}

juce::String FD2Processor::saveAsInitPatch()
{
    const auto file = initPatchFile();
    auto xml = patchToTree().createXml();
    file.getParentDirectory().createDirectory();
    if (xml == nullptr || ! xml->writeTo (file))
        return "Couldn't write init patch to " + file.getFullPathName();

    setStatus ("Saved as init patch");
    return {};
}

void FD2Processor::resetInitPatch()
{
    initPatchFile().deleteFile();
    setStatus ("Init patch reset");
}

juce::File& FD2Processor::uiSettingsFileOverride()
{
    static juce::File file;
    return file;
}

juce::File FD2Processor::uiSettingsFile()
{
    if (uiSettingsFileOverride() != juce::File())
        return uiSettingsFileOverride();

    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("FunctionDesigner2").getChildFile ("UI.settings");
}

bool& FD2Processor::startsWithInitPatch()
{
    static bool startsWithInit = true;
    return startsWithInit;
}

void FD2Processor::loadUiSettings()
{
    auto xml = juce::parseXML (uiSettingsFile());
    if (xml == nullptr)
        return;

    const auto ui = juce::ValueTree::fromXml (*xml);
    if (! ui.hasType ("FD2UI"))
        return;

    uiPreviewHeight = (int) ui.getProperty ("previewHeight", -1);
    uiHarmonicsHeight = (int) ui.getProperty ("harmonicsHeight", -1);
    uiPhaseHeight = (int) ui.getProperty ("phaseHeight", -1);
    uiPhaseCollapsed = (bool) ui.getProperty ("phaseCollapsed", false);
    uiHarmonicStep = juce::jlimit (1, 8 * kHarmonicTicks, (int) ui.getProperty ("harmonicStep", kHarmonicTicks));
    uiHarmonicStart = juce::jlimit (0, kMaxHarmonicTick, (int) ui.getProperty ("harmonicStart", kHarmonicTicks));
    uiHarmonicAnchor = juce::jlimit (0, kMaxHarmonicTick, (int) ui.getProperty ("harmonicAnchor", kHarmonicTicks));
    uiCentreTab = juce::jlimit (0, 1, (int) ui.getProperty ("centreTab", 0));
    uiNewLayerStart = juce::jlimit (0, 2, (int) ui.getProperty ("newLayerStart", 0));
    uiFormulaFolded = (bool) ui.getProperty ("formulaFolded", false);
    uiFormulaHidden = (bool) ui.getProperty ("formulaHidden", false);
    uiSynthFolded = (bool) ui.getProperty ("synthFolded", false);
    uiKeyboardFolded = (bool) ui.getProperty ("keyboardFolded", false);
    uiCurveSnap = (bool) ui.getProperty ("curveSnap", false);
    uiCurveGridColumns = juce::jlimit (2, 32, (int) ui.getProperty ("curveGridColumns", 8));
    uiCurveGridRows = juce::jlimit (2, 16, (int) ui.getProperty ("curveGridRows", 4));
    uiCurveSmooth = juce::jlimit (0, 3, (int) ui.getProperty ("curveSmooth", 0));
    uiEditorWidth = (int) ui.getProperty ("editorWidth", -1);
    uiEditorHeight = (int) ui.getProperty ("editorHeight", -1);
    uiTheme = theme::themeId (theme::themeIndex (ui.getProperty ("theme", theme::defaultThemeId()).toString()));
    auto colourProperty = [&ui] (const char* name)
    {
        const auto text = ui.getProperty (name, "").toString();
        return text.isEmpty() ? juce::Colour() : juce::Colour::fromString (text);
    };
    uiMainColour = colourProperty ("mainColour");
    uiSecondColour = colourProperty ("secondColour");
    uiScale = juce::jlimit (theme::kMinUiScale, theme::kMaxUiScale,
                            (float) (double) ui.getProperty ("uiScale", (double) theme::kDefaultUiScale));
}

void FD2Processor::saveUiSettings() const
{
    juce::ValueTree ui ("FD2UI");
    ui.setProperty ("previewHeight", uiPreviewHeight.load(), nullptr);
    ui.setProperty ("harmonicsHeight", uiHarmonicsHeight.load(), nullptr);
    ui.setProperty ("phaseHeight", uiPhaseHeight.load(), nullptr);
    ui.setProperty ("phaseCollapsed", uiPhaseCollapsed.load(), nullptr);
    ui.setProperty ("harmonicStep", uiHarmonicStep.load(), nullptr);
    ui.setProperty ("harmonicStart", uiHarmonicStart.load(), nullptr);
    ui.setProperty ("harmonicAnchor", uiHarmonicAnchor.load(), nullptr);
    ui.setProperty ("centreTab", uiCentreTab.load(), nullptr);
    ui.setProperty ("newLayerStart", uiNewLayerStart.load(), nullptr);
    ui.setProperty ("formulaFolded", uiFormulaFolded.load(), nullptr);
    ui.setProperty ("formulaHidden", uiFormulaHidden.load(), nullptr);
    ui.setProperty ("synthFolded", uiSynthFolded.load(), nullptr);
    ui.setProperty ("keyboardFolded", uiKeyboardFolded.load(), nullptr);
    ui.setProperty ("curveSnap", uiCurveSnap.load(), nullptr);
    ui.setProperty ("curveGridColumns", uiCurveGridColumns.load(), nullptr);
    ui.setProperty ("curveGridRows", uiCurveGridRows.load(), nullptr);
    ui.setProperty ("curveSmooth", uiCurveSmooth.load(), nullptr);
    ui.setProperty ("editorWidth", uiEditorWidth.load(), nullptr);
    ui.setProperty ("editorHeight", uiEditorHeight.load(), nullptr);
    ui.setProperty ("theme", uiTheme, nullptr);
    ui.setProperty ("mainColour", uiMainColour.isTransparent() ? juce::String() : uiMainColour.toString(), nullptr);
    ui.setProperty ("secondColour", uiSecondColour.isTransparent() ? juce::String() : uiSecondColour.toString(), nullptr);
    ui.setProperty ("uiScale", (double) uiScale.load(), nullptr);

    const auto file = uiSettingsFile();
    file.getParentDirectory().createDirectory();
    if (auto xml = ui.createXml())
        xml->writeTo (file);
}

void FD2Processor::getStateInformation (juce::MemoryBlock& destData)
{
    // The editor layout is kept in the user's UI settings, not here (see saveUiSettings()).
    juce::ValueTree root ("FD2State");
    root.appendChild (apvts.copyState(), nullptr);

    {
        const juce::ScopedLock sl (stateLock);
        root.appendChild (cachedDocument.createCopy(), nullptr);
    }

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void FD2Processor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType ("FD2State"))
        return;

    auto document = tree.getChildWithName ("Document");
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();

    // The standalone app restores its last state on launch: it starts from the init patch instead,
    // keeping only the user's saved blocks. (A plugin host restoring a project gets the whole sound.)
    if (wrapperType == wrapperType_Standalone)
    {
        if (document.isValid() && mm != nullptr && mm->isThisTheMessageThread())
        {
            doc.userBlocks.clear();
            for (auto child : document)
                if (child.hasType ("UserBlock"))
                    doc.userBlocks.push_back ({ toStd (child.getProperty ("name").toString()),
                                                toStd (child.getProperty ("formula").toString()) });
            documentChanged();
        }
        return;
    }

    auto params = tree.getChildWithName (apvts.state.getType());
    if (params.isValid())
        apvts.replaceState (params);

    if (! document.isValid())
        return;

    if (mm != nullptr && mm->isThisTheMessageThread())
    {
        documentFromTree (document);
    }
    else
    {
        const juce::ScopedLock sl (stateLock);
        pendingDocument = document.createCopy();
    }
}

} // namespace fd2

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new fd2::FD2Processor();
}
