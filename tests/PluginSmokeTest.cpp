// Headless smoke test of the real plugin code: renders audio from MIDI, exercises edits, undo,
// parameters and state save/load, and builds the editor offscreen, saving PNG snapshots of it.

#include "core/Parser.h"
#include "core/Printer.h"
#include "plugin/PluginProcessor.h"
#include "ui/ImportOverlay.h"
#include "ui/MutateOverlay.h"
#include "ui/Palette.h"
#include "ui/PluginEditor.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <cstdio>

using namespace fd2;

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static void pump (int ms)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
}

/** Waits until a render newer than the one current when called has arrived. */
static std::shared_ptr<const RenderResult> waitForRender (FD2Processor& p, int timeoutMs = 4000)
{
    const auto before = p.latestRender();
    const auto start = juce::Time::getMillisecondCounter();

    while ((int) (juce::Time::getMillisecondCounter() - start) < timeoutMs)
    {
        pump (15);
        auto r = p.latestRender();
        if (r != nullptr && r != before)
        {
            pump (60); // let a possibly newer coalesced request land too
            return p.latestRender();
        }
    }

    return p.latestRender();
}

struct AudioStats
{
    float peak = 0.0f;
    double rms = 0.0;
    bool finite = true;
};

static AudioStats runAudio (FD2Processor& p, int blocks, juce::MidiBuffer firstBlockMidi = {})
{
    AudioStats s;
    juce::AudioBuffer<float> buffer (2, 512);
    double sum = 0.0;
    long count = 0;

    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            midi = firstBlockMidi;

        p.processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* d = buffer.getReadPointer (ch);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                if (! std::isfinite (d[i]))
                    s.finite = false;
                s.peak = juce::jmax (s.peak, std::abs (d[i]));
                sum += (double) d[i] * d[i];
                ++count;
            }
        }
    }

    s.rms = std::sqrt (sum / juce::jmax (1L, count));
    return s;
}

static juce::Button* findButton (juce::Component& c, const juce::String& text)
{
    if (auto* b = dynamic_cast<juce::Button*> (&c))
        if (b->getButtonText() == text)
            return b;

    for (auto* child : c.getChildren())
        if (auto* found = findButton (*child, text))
            return found;

    return nullptr;
}

template <typename T>
static T* findChild (juce::Component& c)
{
    if (auto* t = dynamic_cast<T*> (&c))
        return t;

    for (auto* child : c.getChildren())
        if (auto* found = findChild<T> (*child))
            return found;

    return nullptr;
}

static void click (juce::Component& root, const juce::String& text)
{
    if (auto* b = findButton (root, text))
    {
        b->triggerClick();
        pump (80);
    }
    else
    {
        std::printf ("  (button '%s' not found)\n", text.toRawUTF8());
        ++failures;
    }
}

/** A left-button (or Shift) mouse event on `c`, as if the button went down at `down`. */
static juce::MouseEvent mouseAt (juce::Component& c, juce::Point<int> pos, juce::Point<int> down, bool shift = false, int clicks = 1)
{
    const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | (shift ? juce::ModifierKeys::shiftModifier : 0));
    const auto now = juce::Time::getCurrentTime();
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos.toFloat(), mods,
                             juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now,
                             down.toFloat(), now, clicks, pos != down);
}

/** A left-button mouse event with any modifier keys (e.g. Alt). */
static juce::MouseEvent mouseWith (juce::Component& c, juce::Point<int> pos, juce::Point<int> down, int modifierFlags, int clicks = 1)
{
    const auto mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | modifierFlags);
    const auto now = juce::Time::getCurrentTime();
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos.toFloat(), mods,
                             juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now,
                             down.toFloat(), now, clicks, pos != down);
}

static juce::File outputDir()
{
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
}

static void snapshot (juce::Component& c, const juce::String& name)
{
    pump (250);
    auto image = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    auto file = outputDir().getChildFile (name + ".png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat png;
    CHECK (png.writeImageToStream (image, out));
    std::printf ("  snapshot: %s\n", file.getFullPathName().toRawUTF8());
}

static const Template& templateNamed (const std::string& name)
{
    for (auto& t : templates())
        if (t.name == name)
            return t;
    return templates().front();
}

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0); // unbuffered, so a crash still shows how far the test got
    juce::ScopedJuceInitialiser_GUI juce;

    // Keep tip state in a throwaway file so the test never touches the user's own settings.
    auto tipFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fd2_smoke_test.tips");
    tipFile.deleteFile();
    TipStore::overrideFile() = tipFile;
    // Likewise the init patch.
    FD2Processor::initPatchFileOverride() = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fd2_smoke_test_init.fd2patch");
    FD2Processor::initPatchFileOverride().deleteFile();
    // And the UI settings (the editor layout every instance starts with).
    FD2Processor::uiSettingsFileOverride() = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fd2_smoke_test_ui.settings");
    FD2Processor::uiSettingsFileOverride().deleteFile();

    // A new instance starts from the init patch (empty), not the last sound.
    {
        FD2Processor fresh;
        CHECK (fresh.document().state.root->kind == NodeKind::Empty);
        CHECK (fresh.document().canUndo() == false);
    }
    // The rest of the test starts each processor from saw().
    FD2Processor::startsWithInitPatch() = false;

    // ---- Frame count, mono mode and live variables -------------------------------
    {
        FD2Processor p;
        p.setPlayConfigDetails (0, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        auto r = waitForRender (p);
        CHECK (r != nullptr && r->numFrames == kDefaultFrames && r->table != nullptr && r->table->numFrames == kDefaultFrames);

        p.setFrameCount (64);
        r = waitForRender (p);
        CHECK (r != nullptr && r->numFrames == 64);
        p.undo();
        r = waitForRender (p);
        CHECK (r != nullptr && r->numFrames == kDefaultFrames);

        // Mono mode: the live variable 'velocity' follows the note being played.
        p.parameters().getParameter (ids::voiceMode)->setValueNotifyingHost (1.0f);
        CHECK (p.setFormulaText ("fold(sine(), velocity)").isEmpty());
        waitForRender (p);
        CHECK (p.isMonoMode());

        auto playAndRead = [&p] (float velocity, int note)
        {
            juce::MidiBuffer on;
            on.addEvent (juce::MidiMessage::noteOn (1, note, velocity), 0);
            runAudio (p, 4, on);
            for (int i = 0; i < 40; ++i)
            {
                runAudio (p, 1);
                pump (10);
            }
            return p.latestRender();
        };

        r = playAndRead (0.25f, 64);
        std::printf ("live (mono): note %.0f velocity %.2f, render %.1f ms\n", r->live.note, r->live.velocity, r->renderMilliseconds);
        CHECK (std::abs (r->live.velocity - 0.25) < 0.01 && (int) r->live.note == 64);
        CHECK ((r->liveMask & LiveVelocity) != 0);

        r = playAndRead (1.0f, 67); // legato: still one voice, new velocity and note
        CHECK (std::abs (r->live.velocity - 1.0) < 0.01 && (int) r->live.note == 67);
        CHECK (p.synth().activeVoiceCount() == 1);

        auto s = runAudio (p, 10);
        CHECK (s.finite && s.peak > 0.05f && s.peak <= 1.0f);

        // Live variables in a 256-frame formula: how long does a live re-render take?
        CHECK (p.setFormulaText ("fold(saw(), sweep(0.2, 1) * env)").isEmpty());
        r = waitForRender (p);
        std::printf ("render 256 frames, frame + env:   %6.1f ms\n", r->renderMilliseconds);
    }

    // ---- Audio ------------------------------------------------------------------
    {
        FD2Processor p;
        p.setPlayConfigDetails (0, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        auto r = waitForRender (p);
        CHECK (r != nullptr && r->table != nullptr);

        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
        auto s = runAudio (p, 40, on);
        std::printf ("note on:   peak %.3f rms %.3f\n", s.peak, s.rms);
        CHECK (s.finite);
        CHECK (s.peak > 0.05f);
        CHECK (s.peak <= 1.0f);

        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        runAudio (p, 60, off); // default release is 0.3 s (~28 blocks)
        s = runAudio (p, 20);
        std::printf ("released:  peak %.5f\n", s.peak);
        CHECK (s.peak < 1.0e-3f);

        // Drone plays without MIDI
        p.setDrone (true);
        s = runAudio (p, 30);
        CHECK (s.peak > 0.05f);
        p.setDrone (false);
        runAudio (p, 200);

        // Drone holds the last note played, and moves to each new key while it is on
        {
            juce::MidiBuffer tap;
            tap.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 90), 0);
            tap.addEvent (juce::MidiMessage::noteOff (1, 67), 64);
            runAudio (p, 1, tap);
            runAudio (p, 200);
            CHECK (p.droneNote() == 67);

            p.setDrone (true);
            s = runAudio (p, 30);
            CHECK (s.peak > 0.05f);
            CHECK (p.synth().activeVoiceCount() >= 1);
            CHECK ((int) p.synth().liveValues().note == 67);

            juce::MidiBuffer move;
            move.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 90), 0);
            move.addEvent (juce::MidiMessage::noteOff (1, 72), 64);
            runAudio (p, 1, move);
            s = runAudio (p, 60); // well past the release: only the drone can still sound
            CHECK (p.droneNote() == 72);
            CHECK (s.peak > 0.05f);
            CHECK ((int) p.synth().liveValues().note == 72);
            CHECK (p.synth().activeVoiceCount() == 1); // the old drone note was released

            p.setDrone (false);
            runAudio (p, 200);
            s = runAudio (p, 5);
            CHECK (s.peak < 1.0e-3f);
        }

        // Unison + chords stay finite and within range
        p.parameters().getParameter (ids::uniVoices)->setValueNotifyingHost (1.0f);
        juce::MidiBuffer chord;
        for (int n : { 48, 52, 55, 60, 64, 67, 72 })
            chord.addEvent (juce::MidiMessage::noteOn (1, n, 1.0f), 0);
        s = runAudio (p, 40, chord);
        std::printf ("chord x8:  peak %.3f rms %.3f\n", s.peak, s.rms);
        CHECK (s.finite && s.peak <= 1.0f && s.peak > 0.05f);

        // Changing the formula while notes play swaps the table without NaNs
        p.setFormulaText ("fold(saw(), 0.9)");
        waitForRender (p);
        s = runAudio (p, 20);
        CHECK (s.finite && s.peak > 0.05f);

        // A template keeps the knobs your sketches use: range, mod wheel depth and value, whatever it resets.
        {
            p.setFormulaText ("fold(saw(), mine)");
            p.copyToNewSketch (p.document().state.root->id);
            const int slot = p.document().slotIndex ("mine");
            p.setParameterRange (slot, 2.0, 6.0);
            p.setParameterWheelDepth (slot, 0.5);
            p.parameters().getParameter (fd2::ids::slot (slot))->setValueNotifyingHost (0.25f);
            for (const char* name : { "Saw", "Sync screamer" }) // formula only, then a whole sound with a knob
            {
                p.loadTemplate (templateNamed (name));
                const int now = p.document().slotIndex ("mine");
                CHECK (now == slot);
                if (now >= 0)
                {
                    const auto& knobSlot = p.document().state.slots[(size_t) now];
                    CHECK (knobSlot.minValue == 2.0 && knobSlot.maxValue == 6.0 && knobSlot.wheelDepth == 0.5);
                    CHECK (std::abs (p.parameterValue (now) - 3.0) < 1.0e-3);
                }
            }
            CHECK (p.document().slotIndex ("drive") >= 0 && p.document().slotIndex ("drive") != slot);
            CHECK (std::abs (p.parameterValue (p.document().slotIndex ("drive")) - 0.25) < 1.0e-3);
            p.deleteSketch (0);
        }

        // Each template: render timing (how responsive knob turns will feel), its settings, and a note through them
        for (auto& t : templates())
        {
            for (auto& setting : t.synth)
            {
                const bool known = p.parameters().getParameter (juce::String (setting.id)) != nullptr;
                CHECK (known);
                if (! known)
                    std::printf ("  template '%s': no parameter '%s'\n", t.name.c_str(), setting.id.c_str());
            }
            for (auto& route : t.routes)
                CHECK (frameTargetForParam (juce::String (route.target)) != FrameTarget::None);

            p.loadTemplate (t);
            auto res = waitForRender (p);
            std::printf ("render %-26s %6.1f ms%s\n", t.name.c_str(), res != nullptr ? res->renderMilliseconds : -1.0,
                         res != nullptr && res->silent ? "  SILENT" : "");
            CHECK (res != nullptr && ! res->silent);

            // Its knobs take the first slots, at their values; its settings are applied.
            for (size_t i = 0; i < t.knobs.size(); ++i)
            {
                CHECK (p.document().state.slots[i].name == t.knobs[i].name);
                CHECK (std::abs (p.parameterValue ((int) i) - t.knobs[i].value) < 1.0e-3);
            }
            CHECK (! t.isWholeSound() || p.document().state.safeOutput);
            for (auto& setting : t.synth)
                if (auto* param = p.parameters().getParameter (juce::String (setting.id)))
                    CHECK (std::abs (param->convertFrom0to1 (param->getValue()) - setting.value)
                           < 1.0e-3f * juce::jmax (1.0f, std::abs (setting.value)));

            // A fresh note: no tails from the template before (a release or a reverb would add to it).
            p.prepareToPlay (48000.0, 512);
            juce::MidiBuffer noteOn;
            noteOn.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);
            const auto note = runAudio (p, 40, noteOn);
            p.prepareToPlay (48000.0, 512);
            std::printf ("  note: peak %.3f rms %.3f\n", note.peak, note.rms);
            CHECK (note.finite && note.peak <= 1.0f && note.peak > 0.01f);
        }
    }

    // ---- Edits, parameters and state ----------------------------------------------
    {
        FD2Processor p;
        waitForRender (p);
        CHECK (p.document().formulaText() == "saw()");

        p.applyItem (0, InsertItem::function ("fold"), false);
        CHECK (p.document().formulaText() == "fold(saw())");
        p.undo();
        CHECK (p.document().formulaText() == "saw()");
        p.redo();
        CHECK (p.document().formulaText() == "fold(saw())");

        CHECK (p.setFormulaText ("fold(saw(), bite)").isEmpty());
        CHECK (p.setFormulaText ("fold(saw(), ").isNotEmpty());
        const int slot = p.document().slotIndex ("bite");
        CHECK (slot == 0);
        pump (50);
        CHECK (std::abs (p.parameterValue (slot) - 0.5) < 0.01);

        // Make parameter from a number keeps its value
        CHECK (p.setFormulaText ("sine(phase, 3)").isEmpty());
        auto* three = p.document().state.root->children[1].get();
        p.makeParameter (three->id);
        const int s2 = p.document().slotIndex ("p1");
        CHECK (s2 >= 0);
        pump (50);
        CHECK (s2 >= 0 && std::abs (p.parameterValue (s2) - 3.0) < 0.05);
        CHECK (p.document().formulaText() == "sine(phase, p1)");

        p.renameParameter (s2, "harm");
        CHECK (p.document().formulaText() == "sine(phase, harm)");

        // Removing a parameter turns its uses back into numbers
        p.removeParameter (s2);
        CHECK (p.document().formulaText() == "sine(phase, 3)");

        // State round trip
        p.setFormulaText ("~fold(saw(), knob) + _");
        p.setMode (Mode::Spectral);
        p.saveSelectionAsBlock ("mine");
        juce::MemoryBlock state;
        p.getStateInformation (state);

        FD2Processor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        pump (100);
        CHECK (q.document().formulaText() == p.document().formulaText());
        CHECK (q.document().state.mode == Mode::Spectral);
        CHECK (q.document().slotIndex ("knob") >= 0);
        CHECK (q.document().userBlocks.size() == 1);
    }

    // ---- Drawn nodes: each has its own drawing ------------------------------------
    {
        FD2Processor p;
        waitForRender (p);
        CHECK (p.setFormulaText ("saw()").isEmpty());

        // Drawing with no drawn node selected adds one and selects it.
        p.beginDrawing();
        p.setDrawn (0, 0.8f);
        p.endDrawing();
        CHECK (p.document().formulaText() == "saw() + drawn");
        CHECK (p.selectedDrawnNode() != nullptr);
        const auto firstId = p.selectedDrawnNode()->id;

        // Drawing again with no drawn node selected adds a second, independent one.
        p.select (p.document().state.root->id);
        CHECK (p.selectedDrawnNode() == nullptr);
        p.beginDrawing();
        p.setDrawn (2, 0.5f);
        p.endDrawing();
        CHECK (p.document().formulaText() == "saw() + drawn + drawn");
        const auto secondId = p.selectedDrawnNode()->id;
        CHECK (secondId != firstId);

        // Drawing on the second leaves the first alone.
        p.beginDrawing();
        p.setDrawn (0, 0.1f);
        p.endDrawing();
        const auto* first = p.document().findAnywhere (firstId);
        const auto* second = p.document().findAnywhere (secondId);
        CHECK (first != nullptr && first->levels.size() == (size_t) kDrawnHarmonics && first->levels[0] == 0.8f && first->levels[2] == 0.0f);
        CHECK (second != nullptr && second->levels[0] == 0.1f && second->levels[2] == 0.5f);

        // Clearing clears only the selected drawing; undo brings it back.
        p.clearDrawn();
        CHECK (p.document().findAnywhere (secondId)->levels.empty());
        CHECK (p.document().findAnywhere (firstId)->levels[0] == 0.8f);
        p.undo();
        CHECK (p.document().findAnywhere (secondId)->levels[2] == 0.5f);

        // Retyping the formula keeps the drawings; saving and loading keeps them per node.
        CHECK (p.setFormulaText ("fold(saw()) + drawn + drawn").isEmpty());
        auto nodes = drawnNodes (*p.document().state.root);
        CHECK (nodes.size() == 2 && nodes[0]->levels[0] == 0.8f && nodes[1]->levels[2] == 0.5f);

        juce::MemoryBlock state;
        p.getStateInformation (state);
        FD2Processor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        pump (100);
        auto loaded = drawnNodes (*q.document().state.root);
        CHECK (loaded.size() == 2);
        CHECK (loaded.size() == 2 && std::abs (loaded[0]->levels[0] - 0.8f) < 1e-3f && loaded[0]->levels[2] == 0.0f);
        CHECK (loaded.size() == 2 && std::abs (loaded[1]->levels[0] - 0.1f) < 1e-3f && std::abs (loaded[1]->levels[2] - 0.5f) < 1e-3f);
    }

    // ---- New drawn harmonics in the Layers view with the base selected: a new layer -----
    {
        FD2Processor p;
        waitForRender (p);
        CHECK (p.setFormulaText ("saw()").isEmpty());
        const auto sawId = p.document().state.root->id;
        p.select (sawId);

        // The tree view: '+ drawn', as before.
        p.addDrawnNodeWith ({}, {});
        CHECK (p.document().formulaText() == "saw() + drawn");
        p.undo();

        // The Layers view with the base (no layers yet) selected: a copy goes on as a layer, its drawing selected.
        p.uiCentreTab = 1;
        p.select (sawId);
        CHECK (p.newDrawingIsALayer());
        std::vector<float> levels ((size_t) kDrawnHarmonics, 0.0f);
        levels[2] = 0.7f;
        p.addDrawnNodeWith (levels, {});
        CHECK (p.document().formulaText() == "layer_add(saw(), drawn, curve)");
        auto stack = p.currentLayerStack();
        CHECK (stack.layerIds.size() == 1 && stack.baseId == sawId);
        CHECK (p.selectedDrawnNode() != nullptr && p.selectedDrawnNode()->levels[2] == 0.7f);

        // With layers there and the base selected, "Draw New" goes on top of the stack.
        p.select (sawId);
        p.addDrawnNodeWith ({}, {});
        CHECK (p.document().formulaText() == "layer_add(layer_add(saw(), drawn, curve), drawn, curve)");
        CHECK (p.currentLayerStack().layerIds.size() == 2);

        // A generating right-click operation on the base does the same.
        p.select (sawId);
        p.applyHarmonicOperation (HarmonicChannel::Levels, HarmonicOp::GenerateSaw, kHarmonicTicks, 1);
        CHECK (p.currentLayerStack().layerIds.size() == 3);
        CHECK (p.selectedDrawnNode() != nullptr && hasDrawnLevels (*p.selectedDrawnNode()));
        p.undo();
        CHECK (p.currentLayerStack().layerIds.size() == 2);
    }

    // ---- Drawn phases and the harmonic editor's right-click operations -------------
    {
        FD2Processor p;
        waitForRender (p);
        CHECK (p.setFormulaText ("saw()").isEmpty());

        // Phases can't start a new drawn node: they need one selected.
        p.beginDrawing (HarmonicChannel::Phases);
        p.setDrawn (0, 0.5f);
        p.endDrawing();
        CHECK (p.document().formulaText() == "saw()");
        p.applyHarmonicOperation (HarmonicChannel::Phases, HarmonicOp::RandomizeAll, kHarmonicTicks, 1);
        CHECK (p.document().formulaText() == "saw()");

        // A level operation that makes something adds a drawn node, as drawing does; one that changes a drawing doesn't.
        p.applyHarmonicOperation (HarmonicChannel::Levels, HarmonicOp::OctaveUp, kHarmonicTicks, 1);
        CHECK (p.document().formulaText() == "saw()");
        p.applyHarmonicOperation (HarmonicChannel::Levels, HarmonicOp::GenerateSaw, kHarmonicTicks, 1);
        CHECK (p.document().formulaText() == "saw() + drawn");
        const auto* drawn = p.selectedDrawnNode();
        CHECK (drawn != nullptr && drawn->levels.size() == (size_t) kDrawnHarmonics && std::abs (drawn->levels[1] - 0.5f) < 1e-6f);

        // Draw the selected node's phases; the levels stay as they were.
        p.beginDrawing (HarmonicChannel::Phases);
        p.setDrawn (1, 0.25f);
        p.endDrawing();
        drawn = p.selectedDrawnNode();
        CHECK (drawn != nullptr && drawn->phases.size() == (size_t) kDrawnHarmonics && drawn->phases[1] == 0.25f);
        CHECK (drawn != nullptr && std::abs (drawn->levels[1] - 0.5f) < 1e-6f);

        p.applyHarmonicOperation (HarmonicChannel::Phases, HarmonicOp::RandomizeLow, 4 * kHarmonicTicks, 99);
        drawn = p.selectedDrawnNode();
        CHECK (drawn != nullptr && drawn->phases[1] != 0.25f && drawn->phases[10] == 0.0f);
        p.undo();
        CHECK (p.selectedDrawnNode() != nullptr && p.selectedDrawnNode()->phases[1] == 0.25f);

        // Phases are saved with the project; the phase strip's state with the user's UI settings.
        p.uiPhaseCollapsed = true;
        p.uiPhaseHeight = 77;
        p.saveUiSettings();
        juce::MemoryBlock state;
        p.getStateInformation (state);
        FD2Processor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        pump (100);
        auto loaded = drawnNodes (*q.document().state.root);
        CHECK (loaded.size() == 1 && loaded[0]->phases.size() == (size_t) kDrawnHarmonics && std::abs (loaded[0]->phases[1] - 0.25f) < 1e-3f);
        CHECK (q.uiPhaseCollapsed.load() && q.uiPhaseHeight.load() == 77);
        FD2Processor::uiSettingsFile().deleteFile();

        // What you hear follows the phases: harmonic 2 at 90 degrees.
        p.select (drawnNodes (*p.document().state.root)[0]->id);
        auto r = waitForRender (p);
        CHECK (r != nullptr && std::abs (r->viewPhases[1] - 0.25f) < 0.01f);

        // An in-between harmonic (1.25) is drawn at its grid position and saved with the project too.
        p.beginDrawing (HarmonicChannel::Levels);
        p.setDrawnAt (40, 0.75f);
        p.endDrawing();
        CHECK (p.selectedDrawnNode() != nullptr && p.selectedDrawnNode()->partialLevels.count (40) == 1);
        p.getStateInformation (state);
        FD2Processor withPartial;
        withPartial.setStateInformation (state.getData(), (int) state.getSize());
        pump (100);
        loaded = drawnNodes (*withPartial.document().state.root);
        CHECK (loaded.size() == 1 && std::abs (drawnValueAt (*loaded[0], HarmonicChannel::Levels, 40) - 0.75f) < 1e-3f);
    }

    // ---- Layers across the wavetable ----------------------------------------------
    {
        FD2Processor p;
        waitForRender (p);
        CHECK (p.setFormulaText ("saw()").isEmpty());
        const auto sawId = p.document().state.root->id;

        // Several harmonics at once: one layer each, on top of the formula, in one undo step.
        p.addLayers ({ { BlendMode::Add, harmonicWave (2, Mode::Waveform), "harmonic 2" },
                       { BlendMode::Add, harmonicWave (5, Mode::Waveform), "harmonic 5" } });
        auto stack = p.currentLayerStack();
        CHECK (stack.layerIds.size() == 2 && stack.baseId == sawId);
        CHECK (p.document().formulaText() == "layer_add(layer_add(saw(), sine(phase, 2), curve), sine(phase, 5), curve)");
        p.undo();
        CHECK (p.document().formulaText() == "saw()");
        p.redo();
        stack = p.currentLayerStack();
        CHECK (stack.layerIds.size() == 2);

        // Paint the first layer's curve: on at the start and the end, off in the middle.
        const auto curveId = strengthCurveNode (*p.document().findAnywhere (stack.layerIds[0]))->id;
        p.beginCurveEdit (curveId);
        p.updateCurveEdit (curvePreset (CurvePreset::Edges, 0.5, CurveShape::Smooth));
        p.endCurveEdit();
        CHECK (curveValue (p.document().findAnywhere (curveId)->curve, 0.5) < 0.01);

        // What you hear follows the curve: harmonic 2 is strong at frame 0, back to the saw's own in the middle.
        p.select (stack.layerIds[0]);
        auto r = waitForRender (p);
        CHECK (r != nullptr && r->usesFrame);
        if (r != nullptr && r->viewHarmonics.size() >= (size_t) r->numFrames * kViewHarmonics)
        {
            const float start = r->viewHarmonics[1];
            const float middle = r->viewHarmonics[(size_t) r->frameIndex (0.5f) * kViewHarmonics + 1];
            CHECK (start > 1.5f * middle);
        }

        // A click that changes nothing leaves no undo step; undo puts the old curve back.
        p.beginCurveEdit (curveId);
        p.endCurveEdit();
        p.undo();
        CHECK (curveValue (p.document().findAnywhere (curveId)->curve, 0.5) > 0.99);
        p.redo();
        CHECK (curveValue (p.document().findAnywhere (curveId)->curve, 0.5) < 0.01);

        // Blend mode, mute and order.
        p.setLayerBlendMode (stack.layerIds[1], BlendMode::FM);
        CHECK (p.document().state.root->name == "layer_fm");
        p.toggleLayerMute (stack.layerIds[1]);
        CHECK (p.document().state.root->bypassed);
        p.toggleLayerMute (stack.layerIds[1]);
        CHECK (! p.document().state.root->bypassed);
        p.moveLayer (stack.layerIds[1], -1);
        CHECK (p.currentLayerStack().layerIds.size() == 2 && p.currentLayerStack().layerIds[0] == stack.layerIds[1]);
        p.undo();
        CHECK (p.currentLayerStack().layerIds[0] == stack.layerIds[0]);

        // Saving and loading keeps every curve; the UI settings keep which tab the middle panel shows.
        p.uiCentreTab = 1;
        p.saveUiSettings();
        juce::MemoryBlock state;
        p.getStateInformation (state);
        {
            FD2Processor q;
            q.setStateInformation (state.getData(), (int) state.getSize());
            pump (100);
            auto loaded = curveNodes (*q.document().state.root);
            CHECK (loaded.size() == 2);
            CHECK (loaded.size() == 2 && curveValue (loaded[0]->curve, 0.5) < 0.01 && curveValue (loaded[0]->curve, 0.0) > 0.99);
            CHECK (loaded.size() == 2 && curveValue (loaded[1]->curve, 0.5) > 0.99);
            CHECK (q.uiCentreTab.load() == 1);
        }
        FD2Processor::uiSettingsFile().deleteFile();

        // New layers can start around the frame slider.
        p.setFrameSliderPosition (0.8f);
        p.uiNewLayerStart = (int) FD2Processor::NewLayerStart::AroundHere;
        p.addLayers ({ { BlendMode::Add, harmonicWave (7, Mode::Waveform), "harmonic 7" } });
        if (auto* top = strengthCurveNode (*p.document().state.root))
        {
            CHECK (curveValue (top->curve, 0.8) > 0.99);
            CHECK (curveValue (top->curve, 0.1) < 0.01);
        }
        else
        {
            CHECK (false);
        }
        p.uiNewLayerStart = 0;

        // Drawn harmonics as a layer: its drawn node is selected, ready to draw.
        p.addLayers ({ { BlendMode::Add, makeVariable ("drawn"), "drawn harmonics" } });
        CHECK (p.selectedDrawnNode() != nullptr);
        CHECK (p.currentLayerStack().layerIds.size() == 4);

        // A strength that isn't a curve can become one.
        CHECK (p.setFormulaText ("layer_add(saw(), sine(phase, 3), sweep(0, 1))").isEmpty());
        CHECK (strengthCurveNode (*p.document().state.root) == nullptr);
        std::vector<float> ramp;
        for (int i = 0; i < 64; ++i)
            ramp.push_back ((float) i / 63.0f);
        p.makeStrengthACurve (p.document().state.root->id, curveFromSamples (ramp, CurveShape::Smooth));
        CHECK (strengthCurveNode (*p.document().state.root) != nullptr);

        // Layers around a chosen node (the tree's "Add a layer on this").
        CHECK (p.setFormulaText ("fold(saw(), 0.5)").isEmpty());
        const auto sawNode = p.document().state.root->children[0]->id;
        p.addLayers ({ { BlendMode::Subtract, harmonicWave (1, Mode::Waveform), "harmonic 1" } }, sawNode);
        CHECK (p.document().formulaText() == "fold(layer_sub(saw(), sine(phase, 1), curve), 0.5)");

        // The "Harmonic layers" template brings its curves.
        p.loadTemplate (templateNamed ("Harmonic layers"));
        auto curves = curveNodes (*p.document().state.root);
        CHECK (curves.size() == 3);
        CHECK (curves.size() == 3 && curveValue (curves[0]->curve, 0.0) > 0.99 && curveValue (curves[2]->curve, 0.0) < 0.01);
    }

    // ---- Dragging a number in the tree -----------------------------------------
    {
        FD2Processor p;
        waitForRender (p);
        CHECK (p.setFormulaText ("fold(saw(), 1)").isEmpty());
        const auto numberId = p.document().state.root->children[1]->id;

        // A whole drag is one undo step.
        p.beginNumberDrag (numberId);
        p.updateNumberDrag (2.0);
        p.updateNumberDrag (3.25);
        p.endNumberDrag();
        CHECK (p.document().formulaText() == "fold(saw(), 3.25)");
        p.undo();
        CHECK (p.document().formulaText() == "fold(saw(), 1)");
        p.redo();
        CHECK (p.document().formulaText() == "fold(saw(), 3.25)");

        // A drag that ends where it began leaves no undo step.
        p.beginNumberDrag (numberId);
        p.updateNumberDrag (4.0);
        p.updateNumberDrag (3.25);
        p.endNumberDrag();
        p.undo();
        CHECK (p.document().formulaText() == "fold(saw(), 1)");

        // An empty slot with a numeric default (sine's cycles, 1) drags from that default...
        CHECK (p.setFormulaText ("sine()").isEmpty());
        const auto emptyText = p.document().formulaText();
        CHECK (p.document().state.root->children.size() == 2);
        if (p.document().state.root->children.size() == 2)
        {
            const auto phaseId = p.document().state.root->children[0]->id;
            const auto cyclesId = p.document().state.root->children[1]->id;
            CHECK (! p.draggableNumber (phaseId).has_value()); // its default is 'phase', not a number
            CHECK (p.draggableNumber (cyclesId) == 1.0);

            p.beginNumberDrag (cyclesId);
            p.updateNumberDrag (3.0);
            p.endNumberDrag();
            CHECK (p.document().formulaText() == "sine(_, 3)");
            CHECK (p.document().findAnywhere (cyclesId) != nullptr); // same node, still selectable
            p.undo();
            CHECK (p.document().formulaText() == emptyText);
            CHECK (p.document().state.root->children[1]->kind == NodeKind::Empty);

            // ...and stays empty if the drag ends on the default, leaving no undo step.
            p.redo();
            p.undo();
            const auto emptyId = p.document().state.root->children[1]->id;
            p.beginNumberDrag (emptyId);
            p.updateNumberDrag (2.0);
            p.updateNumberDrag (1.0);
            p.endNumberDrag();
            CHECK (p.document().state.root->children[1]->kind == NodeKind::Empty);
            CHECK (p.document().formulaText() == emptyText);
            p.undo();
            CHECK (p.document().formulaText() == "fold(saw(), 1)");
        }
    }

    // ---- Morph / blend between a wave and a mutated variation -------------------
    {
        FD2Processor p;
        waitForRender (p);
        CHECK (p.setFormulaText ("fold(saw(), 0.4)").isEmpty());

        MutateOptions opt;
        opt.seed = 3;
        auto vars = mutate (*p.document().state.root, opt);
        CHECK (! vars.empty());

        // Mutate > Morph to it
        p.setAudition (vars[0].root, -1);
        p.commitAudition (FD2Processor::AuditionUse::Morph);
        CHECK (p.document().formulaText().rfind ("morph(fold(saw(), 0.4), ", 0) == 0);
        p.undo();
        CHECK (p.document().formulaText() == "fold(saw(), 0.4)");

        // Mutate > Keep as sketch, then drag the sketch onto the formula > Blend with a knob
        p.setAudition (vars[0].root, -1);
        p.commitAudition (FD2Processor::AuditionUse::NewSketch);
        CHECK (p.document().state.sketches.size() == 1);
        CHECK (p.document().formulaText() == "fold(saw(), 0.4)");

        p.dropNodeOnto (p.document().state.sketches[0]->id, p.document().state.root->id, NodeDropAction::Blend);
        CHECK (p.document().formulaText().rfind ("mix(fold(saw(), 0.4), ", 0) == 0);
        const int blendSlot = p.document().slotIndex ("blend1");
        CHECK (blendSlot >= 0);
        pump (30);
        CHECK (blendSlot >= 0 && std::abs (p.parameterValue (blendSlot) - 0.5) < 0.01);
        CHECK (p.document().state.sketches.size() == 1); // combining keeps the sketch

        // A sketch can be heard on its own with Hear selection
        p.select (p.document().state.sketches[0]->id);
        p.setHearSelection (true);
        auto r = waitForRender (p);
        CHECK (r != nullptr && r->viewNodeId == p.document().state.sketches[0]->id);
        p.setHearSelection (false);

        // Sketches are saved with the project
        juce::MemoryBlock state;
        p.getStateInformation (state);
        FD2Processor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        pump (50);
        CHECK (q.document().state.sketches.size() == 1);
        CHECK (q.document().formulaText() == p.document().formulaText());
    }

    // ---- Patches and the init patch -------------------------------------------
    {
        auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fd2_smoke_patches");
        tempDir.deleteRecursively();
        tempDir.createDirectory();

        FD2Processor p;
        auto* attack = p.parameters().getParameter (ids::ampA);

        // Save a patch, change the sound, load it back: the formula and the synth settings return.
        CHECK (p.setFormulaText ("fold(saw(), 0.4)").isEmpty());
        attack->setValueNotifyingHost (0.7f);
        const auto patchFile = tempDir.getChildFile ("Test sound.fd2patch");
        CHECK (p.savePatchFile (patchFile).isEmpty());
        CHECK (patchFile.existsAsFile());
        CHECK (p.currentPatchFile() == patchFile);

        CHECK (p.setFormulaText ("sine()").isEmpty());
        attack->setValueNotifyingHost (0.1f);
        CHECK (p.loadPatchFile (patchFile).isEmpty());
        CHECK (p.document().formulaText() == "fold(saw(), 0.4)");
        CHECK (std::abs (attack->getValue() - 0.7f) < 0.01f);
        p.undo(); // loading a patch is one undo step for the formula
        CHECK (p.document().formulaText() == "sine()");
        p.redo();
        CHECK (p.document().formulaText() == "fold(saw(), 0.4)");

        // Not a patch: an error, and nothing changes.
        const auto notAPatch = tempDir.getChildFile ("nope.fd2patch");
        notAPatch.replaceWithText ("<Something/>");
        CHECK (p.loadPatchFile (notAPatch).isNotEmpty());
        CHECK (p.document().formulaText() == "fold(saw(), 0.4)");

        // The empty init patch: an empty formula and every setting at its default.
        CHECK (! FD2Processor::hasCustomInitPatch());
        p.loadInitPatch();
        CHECK (p.document().state.root->kind == NodeKind::Empty);
        CHECK (std::abs (attack->getValue() - attack->getDefaultValue()) < 0.001f);
        CHECK (p.currentPatchFile() == juce::File());
        p.undo();
        CHECK (p.document().formulaText() == "fold(saw(), 0.4)");

        // Save your own init patch; New starts from it; Reset goes back to the empty one.
        attack->setValueNotifyingHost (0.3f);
        CHECK (p.saveAsInitPatch().isEmpty());
        CHECK (FD2Processor::hasCustomInitPatch());
        CHECK (p.setFormulaText ("square()").isEmpty());
        attack->setValueNotifyingHost (0.9f);
        p.loadInitPatch();
        CHECK (p.document().formulaText() == "fold(saw(), 0.4)");
        CHECK (std::abs (attack->getValue() - 0.3f) < 0.01f);
        p.resetInitPatch();
        CHECK (! FD2Processor::hasCustomInitPatch());
        p.loadInitPatch();
        CHECK (p.document().state.root->kind == NodeKind::Empty);

        // Typed harmonic numbers for "Enter Harmonics...", and the drawing they make.
        CHECK (HarmonicsView::parseHarmonicList ("2 5 7") == std::vector<int> ({ 2, 5, 7 }));
        CHECK (HarmonicsView::parseHarmonicList ("1-4, 9 3") == std::vector<int> ({ 1, 2, 3, 4, 9 }));
        CHECK (HarmonicsView::parseHarmonicList ("0 x 600 -3").empty());
        CHECK (HarmonicsView::parseHarmonicList ("1-100").size() == 100);
        CHECK (HarmonicsView::harmonicListText ({ 1, 1, 1, 1, 0, 0.5f, 0, 1, 1 }) == "1-4 6 8 9");
        CHECK (p.setFormulaText ("drawn").isEmpty());
        p.select (p.document().state.root->id);
        p.setDrawnHarmonics ({ 1, 3, 5 });
        CHECK (HarmonicsView::harmonicListText (p.document().state.root->levels) == "1 3 5");

        // The panel settings are the user's, kept in the UI settings rather than the project.
        p.uiFormulaFolded = true;
        p.uiSynthFolded = true;
        p.uiCurveSnap = true;
        p.uiCurveGridColumns = 16;
        p.uiCurveSmooth = 2;
        juce::MemoryBlock state;
        p.getStateInformation (state);
        {
            FD2Processor q;
            q.setStateInformation (state.getData(), (int) state.getSize());
            CHECK (! q.uiFormulaFolded.load() && ! q.uiSynthFolded.load() && ! q.uiCurveSnap.load());
        }
        p.saveUiSettings();
        {
            FD2Processor q;
            CHECK (q.uiFormulaFolded.load() && q.uiSynthFolded.load() && ! q.uiKeyboardFolded.load() && ! q.uiFormulaHidden.load());
            CHECK (q.uiCurveSnap.load() && q.uiCurveGridColumns.load() == 16 && q.uiCurveSmooth.load() == 2);
        }
        p.uiCurveSmooth = 0;
        FD2Processor::uiSettingsFile().deleteFile();

        // The standalone app restores its last state on launch, but starts from the init patch
        // (keeping the user's saved blocks).
        {
            FD2Processor src;
            CHECK (src.setFormulaText ("fold(saw(), 0.7)").isEmpty());
            src.saveSelectionAsBlock ("kept block");
            src.getStateInformation (state);
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Standalone);
            FD2Processor q;
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
            CHECK (q.wrapperType == juce::AudioProcessor::wrapperType_Standalone);
            CHECK (q.setFormulaText ("sine()").isEmpty());
            q.setStateInformation (state.getData(), (int) state.getSize());
            pump (50);
            CHECK (q.document().formulaText() == "sine()");
            CHECK (q.document().userBlocks.size() == 1 && q.document().userBlocks[0].name == "kept block");

            // Space toggles the drone in standalone mode only (plugin mode leaves Space for the DAW).
            std::unique_ptr<juce::AudioProcessorEditor> standaloneEd (q.createEditorAndMakeActive());
            CHECK (standaloneEd != nullptr);
            CHECK (standaloneEd->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
            CHECK (q.isDroneOn());
            CHECK (standaloneEd->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
            CHECK (! q.isDroneOn());

            std::unique_ptr<juce::AudioProcessorEditor> pluginEd (src.createEditorAndMakeActive());
            CHECK (pluginEd != nullptr);
            CHECK (! pluginEd->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
            CHECK (! src.isDroneOn());
        }

        FD2Processor::initPatchFile().deleteFile();
        tempDir.deleteRecursively();
    }

    // ---- Editor snapshots -------------------------------------------------------
    {
        FD2Processor p;
        p.setPlayConfigDetails (0, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        waitForRender (p);

        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditorAndMakeActive());
        CHECK (editor != nullptr);
        editor->setSize (1360, 900);
        pump (200);
        snapshot (*editor, "ui_1_default");

        // The palette: one group open, hover previews, then a search across all groups.
        if (auto* palette = findChild<Palette> (*editor))
        {
            palette->showGroup ("Shapers");
            snapshot (*editor, "ui_8a_palette_group");

            if (auto* gotIt = findButton (*editor, "Got it"))
                gotIt->triggerClick();

            CHECK (palette->previewEntry ("fold"));
            snapshot (*editor, "ui_8d_palette_hover_fold");

            palette->showGroup ("Spectral");
            CHECK (palette->previewEntry ("formant"));
            snapshot (*editor, "ui_8e_palette_hover_formant");

            palette->showGroup ("Combine");
            CHECK (palette->previewEntry ("morph"));
            snapshot (*editor, "ui_8f_palette_hover_morph");

            palette->showGroup ("Playing");
            CHECK (palette->previewEntry ("velocity"));
            snapshot (*editor, "ui_8g_palette_hover_velocity");
            CHECK (palette->previewEntry ("note"));
            snapshot (*editor, "ui_8h_palette_hover_note");
            palette->previewEntry ({});

            if (auto* searchBox = findChild<juce::TextEditor> (*palette))
            {
                searchBox->setText ("bright", true);
                snapshot (*editor, "ui_8b_palette_search");
                searchBox->setText ({}, true);
            }

            palette->showGroup ({});
        }
        else
        {
            std::printf ("  (palette not found)\n");
            ++failures;
        }

        p.loadTemplate (templateNamed ("FM growl"));
        waitForRender (p);
        // Select the inner sine (the modulator) so the views show a part of the formula.
        auto* fm = p.document().state.root->children[0].get();
        p.select (fm->children[1]->id);
        click (*editor, "Waves");
        p.makeParameter (fm->children[1]->children[1]->id);
        waitForRender (p);
        snapshot (*editor, "ui_2_selection_thumbnails");

        p.loadTemplate (templateNamed ("Vowel (spectral)"));
        waitForRender (p);
        click (*editor, "3D");
        waitForRender (p);
        snapshot (*editor, "ui_3_spectral_3d");

        // Rotated 3D view, taller preview, narrower harmonics (the splitters' sizes)
        if (auto* ed = dynamic_cast<FD2Editor*> (editor.get()))
        {
            p.uiPreviewHeight = 400;
            p.uiHarmonicsHeight = 140;
            ed->resized();
            ed->previewPanel().setCamera (-0.6f, 1.0f, 1.1f);
            p.parameters().getParameter (ids::frame)->setValueNotifyingHost (0.75f); // the harmonics follow the frame
            snapshot (*editor, "ui_3b_rotated_resized");
            p.parameters().getParameter (ids::frame)->setValueNotifyingHost (0.0f);
            ed->previewPanel().setCamera (0.42f, 0.55f, 1.0f);
            p.uiPreviewHeight = -1;
            p.uiHarmonicsHeight = -1;
            ed->resized();

            // Right-clicking on the waveform switches between 3D and Wave views.
            auto& preview = ed->previewPanel();
            auto makeMouseEvent = [&preview] (juce::Point<float> pos, juce::ModifierKeys mods)
            {
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                return juce::MouseEvent (source, pos, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         &preview, &preview, juce::Time::getCurrentTime(), pos,
                                         juce::Time::getCurrentTime(), 1, false);
            };
            const auto centre = preview.getLocalBounds().getCentre().toFloat();
            const auto rightMods = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
            const auto leftMods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);

            CHECK (preview.isShowing3D());
            preview.mouseDown (makeMouseEvent (centre, rightMods));
            CHECK (! preview.isShowing3D());
            CHECK (findButton (preview, "Wave")->getToggleState());
            CHECK (! findButton (preview, "3D")->getToggleState());

            // Left-click and right-click outside the waveform area do not switch views.
            preview.mouseDown (makeMouseEvent (centre, leftMods));
            CHECK (! preview.isShowing3D());
            preview.mouseDown (makeMouseEvent ({ 2.0f, 2.0f }, rightMods));
            CHECK (! preview.isShowing3D());

            // Right-click in Wave view switches back to 3D view.
            preview.mouseDown (makeMouseEvent (centre, rightMods));
            CHECK (preview.isShowing3D());
            CHECK (! findButton (preview, "Wave")->getToggleState());
            CHECK (findButton (preview, "3D")->getToggleState());
        }

        click (*editor, "Wave");
        p.loadTemplate (templateNamed ("Folded sine"));
        waitForRender (p);
        p.select (p.document().state.root->id);
        click (*editor, "Mutate");
        waitForRender (p);
        snapshot (*editor, "ui_4_mutate");

        click (*editor, "Across the wavetable");
        p.parameters().getParameter (ids::frame)->setValueNotifyingHost (0.7f);
        snapshot (*editor, "ui_4b_mutate_motion");

        // Where in the wavetable: one choice reshapes every tile, anchored at the frame you're on.
        if (auto* overlay = findChild<MutateOverlay> (*editor))
        {
            if (auto* gotIt = findButton (*editor, "Got it"); gotIt != nullptr && gotIt->isShowing())
            {
                gotIt->triggerClick();
                pump (30);
            }

            click (*editor, "Wave shape");
            CHECK (overlay->shownVariations().size() >= 6);
            click (*editor, "Around here");
            for (auto& v : overlay->shownVariations())
            {
                CHECK (v.hasSweep);
                CHECK (v.sweepProfile.shape == SweepShape::Peak);
                CHECK (std::abs (v.sweepProfile.center - 0.7) < 0.011);
            }

            // A new batch keeps the choice.
            click (*editor, "Try again");
            CHECK (! overlay->shownVariations().empty());
            for (auto& v : overlay->shownVariations())
                CHECK (v.hasSweep && v.sweepProfile.shape == SweepShape::Peak);

            overlay->choose (2);
            CHECK (p.isAuditioning());
            snapshot (*editor, "ui_4c_mutate_around_here");

            // Breed from the chosen tile, then step back.
            overlay->breedFromChosen();
            CHECK (overlay->generationCount() == 2);
            CHECK (! overlay->shownVariations().empty());
            snapshot (*editor, "ui_4d_mutate_bred");
            CHECK (findButton (*editor, "Start") != nullptr);

            click (*editor, "Mixed");
            click (*editor, "Something new");
            CHECK (! overlay->shownVariations().empty());
            for (auto& v : overlay->shownVariations())
                CHECK (v.category == "NEW");
            snapshot (*editor, "ui_4e_mutate_new_sound");

            overlay->choose (0);
            overlay->breedFromChosen();
            CHECK (overlay->generationCount() == 3);
            click (*editor, "Your sound");
            click (*editor, "Start");
            pump (50);
            CHECK (overlay->generationCount() == 1);
        }
        else
        {
            CHECK (false);
        }

        p.parameters().getParameter (ids::frame)->setValueNotifyingHost (0.0f);

        click (*editor, "Cancel");

        // A sketch below the formula
        p.copyToNewSketch (p.document().state.root->id);
        p.select (p.document().state.sketches[0]->children[0]->id);
        waitForRender (p);
        snapshot (*editor, "ui_6_sketch");

        // Drawn harmonics: green bars from the formula, orange only with a drawn node selected.
        p.setFormulaText ("saw() + drawn * 0.5");
        p.select (drawnNodes (*p.document().state.root)[0]->id);
        p.beginDrawing();
        for (int h = 0; h < 24; ++h)
            p.setDrawn (h, h % 3 == 0 ? 0.9f - h * 0.03f : 0.0f);
        p.endDrawing();
        p.beginDrawing (HarmonicChannel::Phases);
        for (int h = 0; h < 24; ++h)
            p.setDrawn (h, (float) (h % 4) * 0.25f);
        p.endDrawing();
        waitForRender (p);
        snapshot (*editor, "ui_7a_drawn_selected");
        p.select (p.document().state.root->id);
        waitForRender (p);
        snapshot (*editor, "ui_7b_formula_selected");

        // The phase strip folded away, then opened again.
        p.uiPhaseCollapsed = true;
        editor->resized();
        snapshot (*editor, "ui_7c_phase_collapsed");
        p.uiPhaseCollapsed = false;
        editor->resized();

        // The Layers view: a lane per layer across the wavetable.
        if (auto* panel = findChild<TreePanel> (*editor))
        {
            p.loadTemplate (templateNamed ("Harmonic layers"));
            panel->showTab (1);
            p.setFrameSliderPosition (0.5f);
            p.select (p.currentLayerStack().layerIds[1]);
            waitForRender (p);
            auto dismissTips = [&editor]
            {
                pump (300);
                for (int i = 0; i < 6; ++i) // so the lanes show
                    if (auto* gotIt = findButton (*editor, "Got it"); gotIt != nullptr && gotIt->isShowing())
                    {
                        gotIt->triggerClick();
                        pump (60);
                    }
            };
            dismissTips();
            snapshot (*editor, "ui_9a_layers");

            // More blend modes: an effect with a dry/wet curve, and FM.
            p.addLayers ({ { BlendMode::Blend, parseFormula ("fold(dry, 0.7)").root, "folded (dry/wet)" } });
            p.setCurve (strengthCurveNode (*p.document().state.root)->id,
                        curvePreset (CurvePreset::FromHere, 0.6, CurveShape::Exponential), "test");
            p.addLayers ({ { BlendMode::FM, harmonicWave (3, Mode::Waveform), "FM by harmonic 3" } });
            p.setCurve (strengthCurveNode (*p.document().state.root)->id,
                        curvePreset (CurvePreset::Middle, 0.5, CurveShape::Steps), "test");
            p.toggleLayerMute (p.currentLayerStack().layerIds[0]);
            p.uiPreviewHeight = 300; // a taller middle row, to see every lane
            editor->resized();
            waitForRender (p);
            dismissTips();
            snapshot (*editor, "ui_9b_layers_modes");
            p.uiPreviewHeight = -1;
            editor->resized();
            panel->setSize (820, 430); // the panel alone, tall enough for every lane
            snapshot (*panel, "ui_9e_layers_panel");
            editor->resized();

            // A curve that drives an input (not a layer) gets its own lane when selected.
            CHECK (p.setFormulaText ("fold(saw(), curve)").isEmpty());
            p.select (curveNodes (*p.document().state.root)[0]->id);
            p.setCurve (p.document().state.selectedId, curvePreset (CurvePreset::FadeIn, 0.5, CurveShape::Smooth), "test");
            waitForRender (p);
            dismissTips();
            snapshot (*editor, "ui_9c_layers_loose_curve");

            // Painting a lane with the mouse.
            {
                p.loadTemplate (templateNamed ("Harmonic layers"));
                pump (50);
                auto& lv = panel->layersView();
                const auto curveId = strengthCurveNode (*p.document().findAnywhere (p.currentLayerStack().layerIds[0]))->id;
                p.setCurve (curveId, Curve::full(), "test");
                pump (50);
                const auto area = lv.layerCurveArea (0);
                CHECK (! area.isEmpty());
                auto at = [area] (float fx, float fy)
                {
                    return juce::Point<int> (area.getX() + juce::roundToInt (fx * (float) (area.getWidth() - 1)),
                                             area.getBottom() - 3 - juce::roundToInt (fy * (float) (area.getHeight() - 6)));
                };
                auto curve = [&p, curveId] { return p.document().findAnywhere (curveId)->curve; };

                // A freehand stroke along the bottom from 0.4 to 0.6 turns the layer off there, and only there.
                const auto down = at (0.4f, 0.0f);
                lv.mouseDown (mouseAt (lv, down, down));
                for (float fx = 0.4f; fx <= 0.601f; fx += 0.02f)
                    lv.mouseDrag (mouseAt (lv, at (fx, 0.0f), down));
                lv.mouseUp (mouseAt (lv, at (0.6f, 0.0f), down));
                CHECK (curveValue (curve(), 0.5) < 0.01);
                CHECK (curveValue (curve(), 0.1) > 0.99 && curveValue (curve(), 0.9) > 0.99);
                p.undo(); // the whole stroke is one undo step
                CHECK (curveValue (curve(), 0.5) > 0.99);
                p.redo();
                CHECK (curveValue (curve(), 0.5) < 0.01);

                // A click without moving changes nothing and leaves no undo step.
                lv.mouseDown (mouseAt (lv, at (0.2f, 0.5f), at (0.2f, 0.5f)));
                lv.mouseUp (mouseAt (lv, at (0.2f, 0.5f), at (0.2f, 0.5f)));
                CHECK (curveValue (curve(), 0.2) > 0.99);
                p.undo();
                CHECK (curveValue (curve(), 0.5) > 0.99); // that undo undid the stroke, not the click
                p.redo();

                // Shift-drag draws a straight line: from silent at the start to full at the end.
                const auto lineStart = at (0.0f, 0.0f);
                lv.mouseDown (mouseAt (lv, lineStart, lineStart, true));
                lv.mouseDrag (mouseAt (lv, at (0.5f, 0.5f), lineStart, true));
                lv.mouseDrag (mouseAt (lv, at (1.0f, 1.0f), lineStart, true));
                lv.mouseUp (mouseAt (lv, at (1.0f, 1.0f), lineStart, true));
                CHECK (curve().points.size() == 2);
                CHECK (std::abs (curveValue (curve(), 0.5) - 0.5) < 0.02);

                // Drag the end dot to 0.7: full from there on.
                const auto dot = at (1.0f, 1.0f);
                lv.mouseDown (mouseAt (lv, dot, dot));
                lv.mouseDrag (mouseAt (lv, at (0.85f, 1.0f), dot));
                lv.mouseDrag (mouseAt (lv, at (0.7f, 1.0f), dot));
                lv.mouseUp (mouseAt (lv, at (0.7f, 1.0f), dot));
                CHECK (curve().points.size() == 2 && std::abs (curve().points[1].x - 0.7f) < 0.01f);
                CHECK (curveValue (curve(), 0.85) > 0.99);

                // Double-click adds a dot where you click; double-clicking it again removes it.
                const auto spot = at (0.3f, 0.9f);
                lv.mouseDown (mouseAt (lv, spot, spot));
                lv.mouseDoubleClick (mouseAt (lv, spot, spot, false, 2));
                lv.mouseUp (mouseAt (lv, spot, spot, false, 2));
                CHECK (curve().points.size() == 3 && std::abs (curveValue (curve(), 0.3) - 0.9) < 0.02);
                lv.mouseDown (mouseAt (lv, spot, spot));
                lv.mouseDoubleClick (mouseAt (lv, spot, spot, false, 2));
                lv.mouseUp (mouseAt (lv, spot, spot, false, 2));
                CHECK (curve().points.size() == 2);

                // Ctrl-drag erases every dot it sweeps across (whatever their height), in one undo step.
                Curve zig;
                zig.shape = CurveShape::Linear;
                for (int i = 0; i <= 20; ++i)
                    zig.points.push_back ({ (float) i / 20.0f, i % 2 == 0 ? 0.2f : 0.8f });
                p.setCurve (curveId, zig, "test");
                pump (20);
                const int ctrl = juce::ModifierKeys::commandModifier;
                const auto eraseFrom = at (0.3f, 0.5f), eraseTo = at (0.6f, 0.1f);
                lv.mouseDown (mouseWith (lv, eraseFrom, eraseFrom, ctrl));
                lv.mouseDrag (mouseWith (lv, at (0.45f, 0.95f), eraseFrom, ctrl));
                lv.mouseDrag (mouseWith (lv, eraseTo, eraseFrom, ctrl));
                lv.mouseUp (mouseWith (lv, eraseTo, eraseFrom, ctrl));
                bool swept = true;
                for (auto& q : curve().points)
                    swept = swept && (q.x < 0.28f || q.x > 0.62f);
                CHECK (swept);
                CHECK (curve().points.size() == 21 - 7); // 0.30, 0.35 ... 0.60
                p.undo();
                CHECK (curve().points.size() == 21);
                pump (20);

                // A Ctrl-click (and a Ctrl double-click) takes just the dot under it, and adds none.
                const auto oneDot = at (0.5f, 0.2f);
                lv.mouseDown (mouseWith (lv, oneDot, oneDot, ctrl));
                lv.mouseUp (mouseWith (lv, oneDot, oneDot, ctrl));
                lv.mouseDown (mouseWith (lv, oneDot, oneDot, ctrl, 2));
                lv.mouseUp (mouseWith (lv, oneDot, oneDot, ctrl, 2));
                lv.mouseDoubleClick (mouseWith (lv, oneDot, oneDot, ctrl, 2));
                CHECK (curve().points.size() == 20);
                {
                    const auto after = curve(); // one copy: curve() returns by value, so begin and end must come from the same one
                    CHECK (std::none_of (after.points.begin(), after.points.end(), [] (const CurvePoint& q) { return std::abs (q.x - 0.5f) < 0.02f; }));
                }

                // Erasing everything keeps the dot nearest where the eraser ended.
                const auto left = at (0.0f, 0.5f), right = at (1.0f, 0.5f);
                lv.mouseDown (mouseWith (lv, left, left, ctrl));
                lv.mouseDrag (mouseWith (lv, right, left, ctrl));
                lv.mouseUp (mouseWith (lv, right, left, ctrl));
                CHECK (curve().points.size() == 1 && curve().points[0].x > 0.99f);
                p.undo();
                CHECK (curve().points.size() == 20);
                pump (20);

                // Delete takes the dot under the mouse, not the layer; pressing it again without moving does nothing.
                const auto layerCount = p.currentLayerStack().layerIds.size();
                lv.mouseMove (mouseWith (lv, at (0.25f, 0.8f), at (0.25f, 0.8f), 0));
                CHECK (lv.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
                CHECK (curve().points.size() == 19);
                CHECK (lv.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
                CHECK (curve().points.size() == 19 && p.currentLayerStack().layerIds.size() == layerCount);
                lv.mouseExit (mouseWith (lv, at (0.25f, 0.8f), at (0.25f, 0.8f), 0));

                // Stroke smoothing irons a shaky stroke flat; without it, the shake stays.
                auto shakyStroke = [&]
                {
                    p.setCurve (curveId, Curve::full (CurveShape::Linear), "test");
                    pump (20);
                    const auto start = at (0.2f, 0.5f);
                    lv.mouseDown (mouseAt (lv, start, start));
                    int i = 0;
                    for (float fx = 0.2f; fx <= 0.8f; fx += 0.02f, ++i) // fewer wobbles than the point cap
                        lv.mouseDrag (mouseAt (lv, at (fx, i % 2 == 0 ? 0.35f : 0.65f), start));
                    lv.mouseUp (mouseAt (lv, at (0.8f, 0.5f), start));
                    float worst = 0.0f;
                    for (double x = 0.35; x <= 0.65; x += 0.002)
                        worst = std::max (worst, (float) std::abs (curveValue (curve(), x) - 0.5));
                    return std::make_pair (worst, curve().points.size());
                };
                p.uiCurveSmooth = 0;
                const auto shaky = shakyStroke();
                p.uiCurveSmooth = 3;
                const auto smoothed = shakyStroke();
                p.uiCurveSmooth = 0;
                std::printf ("  shaky stroke: %.3f off, %d points; smoothed: %.3f off, %d points\n",
                             shaky.first, (int) shaky.second, smoothed.first, (int) smoothed.second);
                CHECK (shaky.first > 0.1f);
                CHECK (smoothed.first < 0.03f);
                CHECK (smoothed.second < shaky.second);
            }

            // Dragging palette items onto the Layers view.
            {
                auto& lv = panel->layersView();
                auto drop = [&lv] (const InsertItem& item, juce::Point<int> pos)
                {
                    juce::DragAndDropTarget::SourceDetails sd (encodeItem (item), &lv, pos);
                    if (! lv.isInterestedInDragSource (sd))
                        return false;
                    lv.itemDragEnter (sd);
                    lv.itemDragMove (sd);
                    lv.itemDropped (sd);
                    return true;
                };

                p.setMode (Mode::Waveform);
                CHECK (p.setFormulaText ("sine()").isEmpty());
                pump (20);

                // Blocks for the other mode, and 'note' (0..127), are ignored.
                const auto belowBase = juce::Point<int> (lv.baseLaneBounds().getCentreX(), lv.baseLaneBounds().getBottom() + 20);
                CHECK (! drop (InsertItem::function ("lowpass"), belowBase)); // spectral-only
                CHECK (! drop (InsertItem::variable ("note"), belowBase));
                CHECK (! p.currentLayerStack().hasLayers());

                // Drop oscillator below BASE -> Add layer.
                CHECK (drop (InsertItem::function ("saw"), belowBase));
                pump (20);
                CHECK (p.currentLayerStack().layerIds.size() == 1);
                CHECK (blendModeOf (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])) == BlendMode::Add);

                // Drop shaper below layers -> Blend dry/wet layer with dry.
                const auto belowLayers = juce::Point<int> (lv.layerHeaderBounds (0).getCentreX(), lv.layerHeaderBounds (0).getBottom() + 20);
                CHECK (drop (InsertItem::function ("fold"), belowLayers));
                pump (20);
                CHECK (p.currentLayerStack().layerIds.size() == 2);
                const auto* foldLayer = p.document().findAnywhere (p.currentLayerStack().layerIds[1]);
                CHECK (blendModeOf (*foldLayer) == BlendMode::Blend);
                CHECK (toText (*foldLayer->children[1]) == "fold(dry)");

                // Drop oscillator on layer 0 header -> replace wave.
                CHECK (drop (InsertItem::function ("square"), lv.layerHeaderBounds (0).getCentre()));
                pump (20);
                CHECK (toText (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])->children[1]) == "square()");

                // Drop shaper on layer 0 header -> wrap wave.
                CHECK (drop (InsertItem::function ("softclip"), lv.layerHeaderBounds (0).getCentre()));
                pump (20);
                CHECK (toText (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])->children[1]) == "softclip(square())");

                // Drop layer block on layer 0 header -> change blend mode.
                CHECK (drop (InsertItem::function ("layer_fm"), lv.layerHeaderBounds (0).getCentre()));
                pump (20);
                CHECK (blendModeOf (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])) == BlendMode::FM);

                // Drop strength modulator (lfo) on layer 0 curve -> formula strength; then drop curve -> back to curve.
                CHECK (! drop (InsertItem::variable ("note"), lv.layerCurveArea (0).getCentre())); // 0..127, not a strength
                CHECK (drop (InsertItem::variable ("lfo"), lv.layerCurveArea (0).getCentre()));
                pump (20);
                CHECK (strengthCurveNode (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])) == nullptr);
                CHECK (toText (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])->children[2]) == "lfo");
                CHECK (drop (InsertItem::variable ("curve"), lv.layerCurveArea (0).getCentre()));
                pump (20);
                CHECK (strengthCurveNode (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])) != nullptr);

                // Drop between layer 0 and layer 1 -> inserts at index 1.
                const int midY = (lv.layerHeaderBounds (0).getBottom() + lv.layerHeaderBounds (1).getY()) / 2;
                CHECK (drop (InsertItem::variable ("drawn"), { lv.layerHeaderBounds (0).getCentreX(), midY }));
                pump (20);
                CHECK (p.currentLayerStack().layerIds.size() == 3);
                CHECK (p.document().findAnywhere (p.currentLayerStack().layerIds[1])->children[1]->isDrawn());

                // Drop oscillator on BASE -> replaces base without losing layers; drop shaper on BASE -> wraps base.
                CHECK (drop (InsertItem::function ("triangle"), lv.baseLaneBounds().getCentre()));
                pump (20);
                CHECK (p.currentLayerStack().layerIds.size() == 3);
                CHECK (toText (*p.document().findAnywhere (p.currentLayerStack().baseId)) == "triangle()");
                CHECK (drop (InsertItem::function ("fold"), lv.baseLaneBounds().getCentre()));
                pump (20);
                CHECK (toText (*p.document().findAnywhere (p.currentLayerStack().baseId)) == "fold(triangle())");

                // "+ Layer" adds a blank, muted layer and selects it; anything dropped on it becomes its source and unmutes it.
                {
                    CHECK (p.setFormulaText ("saw()").isEmpty());
                    pump (20);
                    lv.addLayer();
                    pump (20);
                    CHECK (p.currentLayerStack().layerIds.size() == 1);
                    const auto layerId = p.currentLayerStack().layerIds[0];
                    auto layer = [&p, layerId] { return p.document().findAnywhere (layerId); };
                    CHECK (isBlankLayer (*layer()) && layer()->bypassed);
                    CHECK (p.document().state.selectedId == layerId);
                    snapshot (lv, "ui_9g_layers_blank");

                    // An operator dropped anywhere on the blank lane, even its curve, is its source.
                    CHECK (drop (InsertItem::op ("+"), lv.layerCurveArea (0).getCentre()));
                    pump (20);
                    CHECK (! isBlankLayer (*layer()) && ! layer()->bypassed);
                    CHECK (layer()->children[1]->kind == NodeKind::Operator);
                    CHECK (strengthCurveNode (*layer()) != nullptr); // its curve is untouched

                    // A tree node dropped on the header replaces the source with a copy; the node stays where it was.
                    const auto baseId = p.currentLayerStack().baseId;
                    juce::DragAndDropTarget::SourceDetails sd (encodeNodeDrag (baseId), &lv, lv.layerHeaderBounds (0).getCentre());
                    CHECK (lv.isInterestedInDragSource (sd));
                    lv.itemDragEnter (sd);
                    lv.itemDropped (sd);
                    pump (20);
                    CHECK (toText (*layer()->children[1]) == "saw()");
                    CHECK (layer()->children[1]->id != baseId);
                    CHECK (p.document().findAnywhere (baseId) != nullptr);

                    // A number dropped below the lanes adds a layer playing it.
                    const auto below = juce::Point<int> (lv.layerHeaderBounds (0).getCentreX(), lv.layerHeaderBounds (0).getBottom() + 20);
                    CHECK (drop (InsertItem::number (0.5), below));
                    pump (20);
                    CHECK (p.currentLayerStack().layerIds.size() == 2);
                    CHECK (toText (*p.document().findAnywhere (p.currentLayerStack().layerIds[1])->children[1]) == "0.5");

                    // A blank layer around a chosen node; undo takes it away in one step.
                    lv.addLayer (baseId);
                    pump (20);
                    CHECK (p.currentLayerStack().layerIds.size() == 3);
                    CHECK (isBlankLayer (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])));
                    p.undo();
                    pump (20);
                    CHECK (p.currentLayerStack().layerIds.size() == 2);
                }

                // Spectral mode: spectral filter drops as Multiply (layer_ring); waveform oscillator is rejected.
                p.setMode (Mode::Spectral);
                CHECK (p.setFormulaText ("falloff(1)").isEmpty());
                pump (20);
                const auto belowSpecBase = juce::Point<int> (lv.baseLaneBounds().getCentreX(), lv.baseLaneBounds().getBottom() + 20);
                CHECK (! drop (InsertItem::function ("saw"), belowSpecBase));
                CHECK (drop (InsertItem::function ("lowpass"), belowSpecBase));
                pump (20);
                CHECK (p.currentLayerStack().layerIds.size() == 1);
                CHECK (blendModeOf (*p.document().findAnywhere (p.currentLayerStack().layerIds[0])) == BlendMode::Multiply);
                p.setMode (Mode::Waveform);
            }

            // Delete removes the layer you clicked (its lane selects it); the sound under it stays.
            {
                p.loadTemplate (templateNamed ("Harmonic layers"));
                pump (50);
                auto& lv = panel->layersView();
                CHECK (p.currentLayerStack().layerIds.size() == 3);
                const auto second = p.currentLayerStack().layerIds[1];
                const auto area = lv.layerCurveArea (1);
                const auto spot = area.getCentre();
                lv.mouseDown (mouseAt (lv, spot, spot));
                lv.mouseUp (mouseAt (lv, spot, spot));
                CHECK (p.document().state.selectedId == second);
                CHECK (lv.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));
                pump (30);
                CHECK (p.currentLayerStack().layerIds.size() == 2);
                CHECK (p.document().findAnywhere (second) == nullptr);
                p.undo();
                CHECK (p.currentLayerStack().layerIds.size() == 3);
            }

            // Ctrl+C / Ctrl+V copy the selected layer, drawing and all, and paste it right after it; Ctrl+X cuts.
            // The tree's Paste over takes a copied layer too: it goes over the selected node.
            {
                CHECK (p.setFormulaText ("layer_add(saw(), drawn, curve)").isEmpty());
                pump (50);
                auto& lv = panel->layersView();
                const auto first = p.currentLayerStack().layerIds[0];
                p.select (p.document().findAnywhere (first)->children[1]->id);
                p.setDrawnHarmonics ({ 2 });
                pump (30);
                p.select (first);
                pump (30);
                const auto ctrl = juce::ModifierKeys::commandModifier;
                CHECK (lv.keyPressed (juce::KeyPress ('C', ctrl, 0)));
                CHECK (lv.keyPressed (juce::KeyPress ('V', ctrl, 0)));
                pump (30);
                auto stack = p.currentLayerStack();
                CHECK (stack.layerIds.size() == 2 && stack.layerIds[0] == first && p.document().state.selectedId == stack.layerIds[1]);
                auto* pastedDrawn = p.document().findAnywhere (stack.layerIds[1])->children[1].get();
                auto* firstDrawn = p.document().findAnywhere (first)->children[1].get();
                CHECK (pastedDrawn->isDrawn() && pastedDrawn->levels == firstDrawn->levels && pastedDrawn != firstDrawn);
                CHECK (lv.keyPressed (juce::KeyPress ('X', ctrl, 0)));
                pump (30);
                CHECK (p.currentLayerStack().layerIds.size() == 1);

                // Paste over in the tree: the selected saw() becomes the pasted layer's base.
                const auto sawId = p.document().findAnywhere (first)->children[0]->id;
                p.select (sawId);
                std::string error;
                auto node = nodeFromClipboard (toStd (juce::SystemClipboard::getTextFromClipboard()), error);
                CHECK (node != nullptr && isLayer (*node) && node->children[1]->levels == firstDrawn->levels);
                p.applyItem (0, InsertItem::fromSnippet (node), false);
                CHECK (p.document().formulaText() == "layer_add(layer_add(saw(), drawn, curve), drawn, curve)");
            }

            // Snapping: lines and dots land on the grid, painting sets one dot per column, Alt draws freely.
            {
                p.loadTemplate (templateNamed ("Harmonic layers"));
                pump (50);
                auto& lv = panel->layersView();
                const auto curveId = strengthCurveNode (*p.document().findAnywhere (p.currentLayerStack().layerIds[0]))->id;
                auto curve = [&p, curveId] { return p.document().findAnywhere (curveId)->curve; };
                const auto area = lv.layerCurveArea (0);
                auto at = [area] (float fx, float fy)
                {
                    return juce::Point<int> (area.getX() + juce::roundToInt (fx * (float) (area.getWidth() - 1)),
                                             area.getBottom() - 3 - juce::roundToInt (fy * (float) (area.getHeight() - 6)));
                };

                p.uiCurveSnap = true;
                p.uiCurveGridColumns = 4;
                p.uiCurveGridRows = 4;

                // A Shift line from near the start to near the end snaps to (0, 0.25) and (1, 0.75).
                const auto from = at (0.04f, 0.2f);
                lv.mouseDown (mouseAt (lv, from, from, true));
                lv.mouseDrag (mouseAt (lv, at (0.5f, 0.5f), from, true));
                lv.mouseDrag (mouseAt (lv, at (0.96f, 0.8f), from, true));
                lv.mouseUp (mouseAt (lv, at (0.96f, 0.8f), from, true));
                CHECK (curve().points.size() == 2);
                CHECK (std::abs (curve().points[0].x) < 0.001f && std::abs (curve().points[0].y - 0.25f) < 0.001f);
                CHECK (std::abs (curve().points[1].x - 1.0f) < 0.001f && std::abs (curve().points[1].y - 0.75f) < 0.001f);

                // Dragging the end dot snaps it too.
                const auto dot = at (1.0f, 0.75f);
                lv.mouseDown (mouseAt (lv, dot, dot));
                lv.mouseDrag (mouseAt (lv, at (0.8f, 0.9f), dot));
                lv.mouseDrag (mouseAt (lv, at (0.72f, 0.97f), dot));
                lv.mouseUp (mouseAt (lv, at (0.72f, 0.97f), dot));
                CHECK (std::abs (curve().points.back().x - 0.75f) < 0.001f && std::abs (curve().points.back().y - 1.0f) < 0.001f);

                // Painting with snap on: one dot per column edge, at a step of strength.
                p.setCurve (curveId, Curve::full(), "test");
                pump (20);
                const auto down = at (0.22f, 0.45f);
                lv.mouseDown (mouseAt (lv, down, down));
                for (float fx = 0.22f; fx <= 0.53f; fx += 0.03f)
                    lv.mouseDrag (mouseAt (lv, at (fx, 0.45f), down));
                lv.mouseUp (mouseAt (lv, at (0.53f, 0.45f), down));
                bool onGrid = true;
                for (auto& q : curve().points)
                    if (q.x > 0.1f && q.x < 0.65f)
                        onGrid = onGrid && (std::abs (q.x - 0.25f) < 0.001f || std::abs (q.x - 0.5f) < 0.001f) && std::abs (q.y - 0.5f) < 0.001f;
                CHECK (onGrid);
                CHECK (std::abs (curveValue (curve(), 0.25) - 0.5) < 0.001 && std::abs (curveValue (curve(), 0.5) - 0.5) < 0.001);
                CHECK (curveValue (curve(), 0.95) > 0.99); // the rest of the curve is kept

                // Alt does the opposite: a free dot.
                p.setCurve (curveId, Curve::full(), "test");
                pump (20);
                const auto free = at (0.37f, 0.62f);
                lv.mouseDown (mouseWith (lv, free, free, juce::ModifierKeys::altModifier));
                lv.mouseDoubleClick (mouseWith (lv, free, free, juce::ModifierKeys::altModifier, 2));
                lv.mouseUp (mouseWith (lv, free, free, juce::ModifierKeys::altModifier, 2));
                bool freeDot = false;
                for (auto& q : curve().points)
                    freeDot = freeDot || (std::abs (q.x - 0.37f) < 0.01f && std::abs (q.y - 0.62f) < 0.03f);
                CHECK (freeDot);

                // A taller lane: drag its bottom edge down; double-click the edge for its normal height.
                const int before = area.getHeight();
                const juce::Point<int> edge (area.getCentreX(), area.getBottom() + 4);
                lv.mouseDown (mouseAt (lv, edge, edge));
                lv.mouseDrag (mouseAt (lv, edge.translated (0, 60), edge));
                lv.mouseDrag (mouseAt (lv, edge.translated (0, 110), edge));
                lv.mouseUp (mouseAt (lv, edge.translated (0, 110), edge));
                CHECK (lv.layerCurveArea (0).getHeight() == before + 110);
                CHECK (lv.layerCurveArea (1).getY() > area.getBottom() + 100); // the lanes below moved down
                p.uiPreviewHeight = 250;
                p.uiCurveGridColumns = 8;
                editor->resized();
                p.select (p.currentLayerStack().layerIds[0]);
                waitForRender (p);
                dismissTips();
                snapshot (*editor, "ui_9f_layers_snap_tall");
                p.uiPreviewHeight = -1;
                editor->resized();

                const juce::Point<int> tallEdge (area.getCentreX(), lv.layerCurveArea (0).getBottom() + 4);
                lv.mouseDown (mouseAt (lv, tallEdge, tallEdge));
                lv.mouseDoubleClick (mouseAt (lv, tallEdge, tallEdge, false, 2));
                lv.mouseUp (mouseAt (lv, tallEdge, tallEdge, false, 2));
                CHECK (lv.layerCurveArea (0).getHeight() == before);

                p.uiCurveSnap = false;
            }

            // Automation: a number becomes a curve with a range, drawn in its own lane below the layers.
            {
                auto& lv = panel->layersView();
                CHECK (p.setFormulaText ("layer_add(saw(), sine(phase, 2), curve)").isEmpty());
                pump (20);
                CHECK (lv.automationCurveArea (0).isEmpty());
                auto* sine = p.document().state.root->children[1].get();
                const auto cyclesId = sine->children[1]->id;
                CHECK (p.automatableValue (cyclesId).has_value());
                p.automate (cyclesId);
                pump (20);
                const auto* curveNode = p.document().selectedNode();
                CHECK (curveNode != nullptr && curveNode->isCurve());
                const auto curveId = curveNode != nullptr ? curveNode->id : 0;
                auto curve = [&p, curveId] { return p.document().findAnywhere (curveId)->curve; };
                CHECK (curve().range.low == 1.0f && curve().range.high == 8.0f && curve().range.whole); // cycles: whole numbers
                CHECK (std::abs (curveOutput (curve(), 0.5) - 2.0) < 1e-6);                             // held at its value
                CHECK (automationCurves (*p.document().state.root).size() == 1);

                const auto area = lv.automationCurveArea (0);
                CHECK (! area.isEmpty() && ! lv.layerCurveArea (0).isEmpty());
                CHECK (area.getY() > lv.layerCurveArea (0).getY()); // below the layers
                CHECK (! lv.automationLimitBounds (0, true).isEmpty() && ! lv.automationLimitBounds (0, false).isEmpty());

                // The limits sit at the right of the header, beside the curve's top and bottom: drag one to change it.
                {
                    const auto hi = lv.automationLimitBounds (0, true), lo = lv.automationLimitBounds (0, false);
                    CHECK (hi.getRight() <= area.getX() && hi.getY() < lo.getY());
                    const auto from = hi.getCentre(), to = from.translated (0, -40);
                    lv.mouseDown (mouseAt (lv, from, from));
                    lv.mouseDrag (mouseAt (lv, to, from));
                    lv.mouseUp (mouseAt (lv, to, from));
                    CHECK (curve().range.high == 13.0f && curve().range.low == 1.0f && curve().range.whole); // 1 per 8 pixels
                    CHECK (std::abs (curveOutput (curve(), 0.5) - 2.0) < 1e-6);                            // the drawing keeps its values

                    // The bottom one can't pass the top one.
                    const auto lowFrom = lv.automationLimitBounds (0, false).getCentre(), lowTo = lowFrom.translated (0, -400);
                    lv.mouseDown (mouseAt (lv, lowFrom, lowFrom));
                    lv.mouseDrag (mouseAt (lv, lowTo, lowFrom));
                    lv.mouseUp (mouseAt (lv, lowTo, lowFrom));
                    CHECK (curve().range.low == 12.0f && curve().range.high == 13.0f);

                    p.undo();
                    p.undo();
                    CHECK (curve().range.low == 1.0f && curve().range.high == 8.0f);
                    pump (20);
                }
                auto at = [area] (float fx, float fy)
                {
                    return juce::Point<int> (area.getX() + juce::roundToInt (fx * (float) (area.getWidth() - 1)),
                                             area.getBottom() - 3 - juce::roundToInt (fy * (float) (area.getHeight() - 6)));
                };

                // 1 at the start, 4 in the middle, 2 at the end: a Shift line up, then another down.
                auto line = [&] (float x0, float v0, float x1, float v1)
                {
                    const auto from = at (x0, (v0 - 1.0f) / 7.0f), to = at (x1, (v1 - 1.0f) / 7.0f);
                    lv.mouseDown (mouseAt (lv, from, from, true));
                    lv.mouseDrag (mouseAt (lv, to, from, true));
                    lv.mouseUp (mouseAt (lv, to, from, true));
                };
                line (0.0f, 1.0f, 0.5f, 4.0f);
                line (0.5f, 4.0f, 1.0f, 2.0f);
                CHECK (std::abs (curveOutput (curve(), 0.0) - 1.0) < 1e-6);
                CHECK (std::abs (curveOutput (curve(), 0.5) - 4.0) < 1e-6);
                CHECK (std::abs (curveOutput (curve(), 1.0) - 2.0) < 1e-6);
                const double between = curveOutput (curve(), 0.3);
                CHECK (between == std::round (between)); // whole numbers only
                p.setFrameSliderPosition (0.5f);
                panel->setSize (820, 430);
                snapshot (*panel, "ui_9h_layers_automation");
                editor->resized();

                // A new range keeps what is drawn; it is one undo step.
                p.setCurveRange (curveId, *makeCurveRange (0.0, 16.0, true));
                CHECK (curve().range.high == 16.0f);
                CHECK (std::abs (curveOutput (curve(), 0.5) - 4.0) < 1e-5);
                p.undo();
                CHECK (curve().range.high == 8.0f);

                // Removing the automation puts back the value at the current frame.
                p.removeAutomation (curveId);
                pump (20);
                CHECK (p.document().state.root->children[1]->children[1]->kind == NodeKind::Number);
                CHECK (std::abs (p.document().state.root->children[1]->children[1]->number - 4.0) < 1e-6);
                CHECK (lv.automationCurveArea (0).isEmpty());
                p.setFrameSliderPosition (0.0f);
            }

            // A layer playing drawn harmonics: its drawing is edited with the layer selected. The base's preview
            // buttons pick the base alone or the whole stack; a lane's expand button makes it taller and back.
            {
                auto& lv = panel->layersView();
                CHECK (p.setFormulaText ("layer_add(saw(), drawn, curve)").isEmpty());
                pump (20);
                const auto layerId = p.document().state.root->id;
                const auto baseId = p.document().state.root->children[0]->id;
                const auto drawnId = p.document().state.root->children[1]->id;
                p.select (layerId);
                pump (20);
                CHECK (p.selectedDrawnNode() != nullptr && p.selectedDrawnNode()->id == drawnId);
                p.beginDrawing();
                p.setDrawn (2, 0.5f);
                p.endDrawing();
                CHECK (p.document().formulaText() == "layer_add(saw(), drawn, curve)"); // no new drawn node
                CHECK (p.document().state.selectedId == layerId);
                const auto* drawnNode = p.document().findAnywhere (drawnId);
                CHECK (drawnNode != nullptr && drawnNode->levels.size() > 2 && drawnNode->levels[2] == 0.5f);
                p.applyHarmonicOperation (HarmonicChannel::Levels, HarmonicOp::ClearAll, 0, 1);
                CHECK (p.document().state.selectedId == layerId && ! hasDrawnLevels (*p.document().findAnywhere (drawnId)));
                p.undo();

                // The whole stack is selected: both preview buttons show, Base + layers lit.
                auto click = [&lv] (juce::Rectangle<int> r)
                {
                    const auto c = r.getCentre();
                    lv.mouseDown (mouseAt (lv, c, c));
                    lv.mouseUp (mouseAt (lv, c, c));
                    pump (5);
                };
                CHECK (! lv.basePreviewButton (false).isEmpty() && ! lv.basePreviewButton (true).isEmpty());
                click (lv.basePreviewButton (false));
                CHECK (p.document().state.selectedId == baseId);
                CHECK (! lv.basePreviewButton (true).isEmpty());
                click (lv.basePreviewButton (true));
                CHECK (p.document().state.selectedId == layerId);
                p.select (p.document().state.root->children[2]->id); // the strength curve: no preview buttons
                pump (5);
                CHECK (lv.basePreviewButton (false).isEmpty());

                // A lane starts at its normal height; its expand button makes it taller, and again for normal.
                const int normal = lv.layerCurveArea (0).getHeight();
                CHECK (! lv.layerExpandButton (0).isEmpty());
                click (lv.layerExpandButton (0));
                CHECK (lv.layerCurveArea (0).getHeight() > normal + 50);
                click (lv.layerExpandButton (0));
                CHECK (lv.layerCurveArea (0).getHeight() == normal);
                p.select (baseId);
                pump (20);
                panel->setSize (820, 300);
                snapshot (*panel, "ui_9i_layers_base_preview");
                editor->resized();
            }

            // The tree shows each curve as a small picture.
            panel->showTab (0);
            p.loadTemplate (templateNamed ("Harmonic layers"));
            waitForRender (p);
            snapshot (*editor, "ui_9d_tree_curves");
        }
        else
        {
            CHECK (false);
        }

        // Folding the formula bar, the synth controls and the keyboard gives the views above more height.
        {
            auto* formulaBar = findChild<FormulaBar> (*editor);
            auto* synthPanel = findChild<SynthPanel> (*editor);
            auto* keyboard = findChild<juce::MidiKeyboardComponent> (*editor);
            auto* treePanel = findChild<TreePanel> (*editor);
            CHECK (formulaBar != nullptr && synthPanel != nullptr && keyboard != nullptr && treePanel != nullptr);
            CHECK (findButton (*editor, "Menu") != nullptr);
            CHECK (findButton (*editor, "Undo") == nullptr && findButton (*editor, "New from template") == nullptr);

            if (formulaBar != nullptr && synthPanel != nullptr && keyboard != nullptr && treePanel != nullptr)
            {
                CHECK (p.setFormulaText ("fold(morph(saw(), square()), sweep(0.1, 0.9)) + 0.25 * sine(phase, 3) * softclip(triangle(), 0.6) + 0.1 * crush(saw(phase, 2), 4) + 0.2 * fold(sine(phase, 5), sweep(0.2, 0.8)) + 0.15 * square(phase, 3)").isEmpty());
                editor->resized();
                const int formulaOpen = formulaBar->getHeight();
                const int treeOpen = treePanel->getHeight(), treeBottomOpen = treePanel->getBottom();
                std::printf ("  formula bar: %d px open (%d wide)\n", formulaOpen, formulaBar->getWidth());
                CHECK (formulaOpen > FormulaBar::foldedHeight() + 20); // the long formula takes several lines

                formulaBar->setFolded (true);
                CHECK (formulaBar->getHeight() == FormulaBar::foldedHeight());
                p.uiSynthFolded = true;
                p.uiKeyboardFolded = true;
                editor->resized();
                CHECK (! synthPanel->isVisible() && ! keyboard->isVisible());
                CHECK (treePanel->getBottom() > treeBottomOpen + 150); // the views above get the height
                CHECK (treePanel->getHeight() > treeOpen);
                snapshot (*editor, "ui_10a_panels_folded");

                p.uiKeyboardFolded = false;
                p.uiFormulaHidden = true;
                editor->resized();
                CHECK (! formulaBar->isVisible() && keyboard->isVisible() && ! synthPanel->isVisible());
                snapshot (*editor, "ui_10b_formula_hidden_keyboard_open");

                p.uiFormulaHidden = false;
                p.uiSynthFolded = false;
                formulaBar->setFolded (false);
                editor->resized();
                CHECK (formulaBar->isVisible() && synthPanel->isVisible() && formulaBar->getHeight() == formulaOpen);
                CHECK (treePanel->getHeight() == treeOpen);

                // UI size scaler: scales fonts, buttons and chrome, while keeping harmonic/waveform views and knobs fixed.
                auto* fd2Editor = dynamic_cast<FD2Editor*> (editor.get());
                auto* topBar = findChild<TopBar> (*editor);
                auto* harmonics = findChild<HarmonicsView> (*editor);
                auto* preview = findChild<PreviewPanel> (*editor);
                auto* palette = findChild<Palette> (*editor);
                CHECK (fd2Editor != nullptr && topBar != nullptr && harmonics != nullptr && preview != nullptr && palette != nullptr);
                if (fd2Editor != nullptr && topBar != nullptr && harmonics != nullptr && preview != nullptr && palette != nullptr)
                {
                    fd2Editor->applyUiScale (1.0f);
                    const float font100 = theme::font (13.0f).getHeight();
                    const int topBar100 = topBar->getHeight();
                    const int palette100 = palette->getWidth();
                    const int harmonics100 = harmonics->getHeight();
                    const int preview100 = preview->getHeight();
                    const int keyboard100 = keyboard->getHeight();

                    fd2Editor->applyUiScale (1.5f);
                    CHECK (std::abs (p.uiScale.load() - 1.5f) < 0.001f);
                    CHECK (theme::font (13.0f).getHeight() > font100 * 1.35f);
                    CHECK (topBar->getHeight() > topBar100 + 10);
                    CHECK (palette->getWidth() > palette100 + 40);
                    CHECK (harmonics->getHeight() <= harmonics100);
                    CHECK (preview->getHeight() <= preview100);
                    CHECK (keyboard->getHeight() == keyboard100);
                    snapshot (*editor, "ui_10c_scale_150");

                    // Clamping and UI settings round-trip.
                    fd2Editor->applyUiScale (5.0f);
                    CHECK (std::abs (p.uiScale.load() - theme::kMaxUiScale) < 0.001f);
                    fd2Editor->applyUiScale (0.1f);
                    CHECK (std::abs (p.uiScale.load() - theme::kMinUiScale) < 0.001f);

                    fd2Editor->applyUiScale (1.35f);
                    FD2Processor p2;
                    CHECK (std::abs (p2.uiScale.load() - 1.35f) < 0.001f);

                    fd2Editor->applyUiScale (theme::kDefaultUiScale);
                }
            }
        }

        editor->setSize (1100, 760);
        pump (100);
        snapshot (*editor, "ui_5_minimum_size");

        if (auto* sp = findChild<SynthPanel> (*editor))
        {
            editor->setSize (1360, 900);
            pump (60);
            sp->showTab (1);
            snapshot (*editor, "ui_11a_synth_voice_tab");
            sp->showTab (2);
            snapshot (*editor, "ui_11b_synth_fx_tab");
            sp->showTab (0);
        }

        if (auto* palette = findChild<Palette> (*editor))
        {
            palette->showGroup ("Functions");
            snapshot (*editor, "ui_8c_palette_group_minimum_size");
            palette->showGroup ({});
        }

        editor.reset();
        pump (50);
    }

    // ---- Synth FX, Filter, Sub Osc, Enhanced Unison & Voicing -------------------
    {
        FD2Processor p;
        p.setPlayConfigDetails (0, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        CHECK (p.setFormulaText ("saw()").isEmpty());
        waitForRender (p);

        auto setParam = [&p] (const char* id, float plainValue)
        {
            if (auto* param = p.parameters().getParameter (id))
                param->setValueNotifyingHost (param->convertTo0to1 (plainValue));
        };

        auto renderStereo = [&p] (int blocks, int note = 69, float vel = 0.8f, bool releaseAfterFirst = false)
        {
            juce::AudioBuffer<float> buf (2, 512);
            double sumSq = 0.0, diffSq = 0.0;
            float peak = 0.0f;
            bool finite = true;
            long count = 0;

            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, note, vel), 0);
                if (releaseAfterFirst && b == 1)
                    midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);

                p.processBlock (buf, midi);
                const float* l = buf.getReadPointer (0);
                const float* r = buf.getReadPointer (1);
                for (int i = 0; i < 512; ++i)
                {
                    if (! std::isfinite (l[i]) || ! std::isfinite (r[i]))
                        finite = false;
                    peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
                    sumSq += (double) l[i] * l[i] + (double) r[i] * r[i];
                    const double d = (double) l[i] - (double) r[i];
                    diffSq += d * d;
                    ++count;
                }
            }
            struct Res { float peak; double rms; double stereoDiff; bool finite; };
            return Res { peak, std::sqrt (sumSq / (2.0 * std::max (1L, count))), std::sqrt (diffSq / std::max (1L, count)), finite };
        };

        // Baseline dry saw
        const auto dry = renderStereo (10);
        CHECK (dry.finite && dry.peak > 0.05f && dry.stereoDiff < 1.0e-5);

        // Per-voice LP 24 filter at low cutoff attenuates a high sawtooth significantly
        setParam (ids::fltType, 2.0f); // LP 24
        setParam (ids::fltCutoff, 120.0f);
        setParam (ids::fltReso, 0.2f);
        setParam (ids::fltDrive, 0.3f);
        const auto filtered = renderStereo (10, 84);
        CHECK (filtered.finite && filtered.rms < dry.rms * 0.5);
        setParam (ids::fltType, 0.0f);

        // Distortion: all 6 active modes stay finite, bounded, and audible
        setParam (ids::distDrive, 0.7f);
        setParam (ids::distTone, 0.8f);
        setParam (ids::distMix, 1.0f);
        for (int mode = 1; mode <= 6; ++mode)
        {
            setParam (ids::distMode, (float) mode);
            const auto d = renderStereo (6);
            CHECK (d.finite && d.peak <= 1.0f && d.rms > 0.02);
        }
        setParam (ids::distMode, 0.0f);

        // Chorus produces stereo width from a mono source
        setParam (ids::chorusMix, 0.7f);
        setParam (ids::chorusRate, 1.2f);
        setParam (ids::chorusDepth, 0.8f);
        setParam (ids::chorusFeedback, 0.3f);
        const auto chor = renderStereo (12);
        CHECK (chor.finite && chor.peak <= 1.0f && chor.stereoDiff > 0.005);
        setParam (ids::chorusMix, 0.0f);

        // Phaser produces stereo difference from quadrature LFO
        setParam (ids::phaserMix, 0.8f);
        setParam (ids::phaserRate, 1.5f);
        setParam (ids::phaserDepth, 0.8f);
        setParam (ids::phaserFeedback, 0.5f);
        const auto phas = renderStereo (12);
        CHECK (phas.finite && phas.peak <= 1.0f && phas.stereoDiff > 0.002);
        setParam (ids::phaserMix, 0.0f);

        // Delay (ping-pong) leaves audible tail after a short note releases
        setParam (ids::ampR, 0.01f);
        setParam (ids::delayMix, 0.7f);
        setParam (ids::delayTime, 60.0f);
        setParam (ids::delayFeedback, 0.6f);
        setParam (ids::delayPingPong, 1.0f);
        const auto delStart = renderStereo (6, 69, 0.8f, true);
        CHECK (delStart.finite && delStart.peak > 0.02f);
        const auto delTail = runAudio (p, 16);
        CHECK (delTail.finite && delTail.peak > 0.005f);
        setParam (ids::delayMix, 0.0f);

        // Reverb leaves audible tail after note finishes
        setParam (ids::reverbMix, 0.7f);
        setParam (ids::reverbSize, 0.8f);
        const auto revStart = renderStereo (6, 69, 0.8f, true);
        CHECK (revStart.finite && revStart.peak > 0.02f);
        const auto revTail = runAudio (p, 16);
        CHECK (revTail.finite && revTail.peak > 0.002f);
        setParam (ids::reverbMix, 0.0f);

        // Sub oscillator adds audible energy even when unison/main is quiet
        setParam (ids::subLevel, 0.8f);
        setParam (ids::subShape, 2.0f); // Saw
        const auto subRes = renderStereo (8);
        CHECK (subRes.finite && subRes.peak > 0.05f);
        setParam (ids::subLevel, 0.0f);

        // Enhanced unison modes (Super, Octave, Fifth) + blend + phase
        setParam (ids::uniVoices, 5.0f);
        setParam (ids::uniDetune, 35.0f);
        setParam (ids::uniSpread, 0.8f);
        setParam (ids::uniBlend, 0.7f);
        setParam (ids::uniPhase, 0.5f);
        for (int uMode = 0; uMode <= 3; ++uMode)
        {
            setParam (ids::uniMode, (float) uMode);
            const auto u = renderStereo (6);
            CHECK (u.finite && u.peak <= 1.0f && u.stereoDiff > 0.005);
        }
        setParam (ids::uniVoices, 1.0f);

        // Max Voices polyphony cap
        p.prepareToPlay (48000.0, 512);
        setParam (ids::voiceMode, 0.0f); // Poly
        setParam (ids::maxVoices, 3.0f);
        setParam (ids::ampR, 1.0f);
        {
            juce::MidiBuffer chord;
            for (int n = 60; n < 66; ++n)
                chord.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
            runAudio (p, 4, chord);
            CHECK (p.synth().activeVoiceCount() == 3);
        }

        // Frame routes: the frame position moves FX knobs (following the lead note) and filter knobs (per note).
        {
            p.prepareToPlay (48000.0, 512);
            setParam (ids::maxVoices, 16.0f);
            setParam (ids::ampR, 0.05f);

            CHECK (p.frameRouteFor (ids::reverbMix) == -1);
            CHECK (! p.routeFrameTo (ids::ampA, 0.5f)); // only FX and filter knobs
            CHECK (p.routeFrameTo (ids::reverbMix, 0.6f));
            CHECK (p.frameRouteFor (ids::reverbMix) == 0 && p.frameRouteTarget (0) == FrameTarget::ReverbMix);
            CHECK (p.routeFrameTo (ids::reverbMix, 0.8f)); // the same route, a new amount
            CHECK (p.frameRouteFor (ids::reverbMix) == 0 && std::abs (p.frameRouteAmount (0) - 0.8f) < 0.01f);
            CHECK (p.routeFrameTo (ids::fltCutoff, 1.0f) && p.frameRouteFor (ids::fltCutoff) == 1);
            CHECK (p.routeFrameTo (ids::delayMix, 0.5f) && p.routeFrameTo (ids::chorusMix, 0.5f));
            CHECK (! p.routeFrameTo (ids::phaserMix, 0.5f)); // all four in use
            p.clearFrameRoute (2);
            p.clearFrameRoute (3);
            CHECK (p.frameRouteTarget (2) == FrameTarget::None && p.frameRouteAmount (3) == 0.0f);

            // Reverb mix is 0 on its knob: no tail at frame 0, a tail at frame 1 (held after the note ends).
            setParam (ids::reverbMix, 0.0f);
            setParam (ids::reverbSize, 0.8f);
            setParam (ids::frame, 0.0f);
            renderStereo (8, 69, 0.8f, true);
            const auto tail0 = runAudio (p, 12);
            p.prepareToPlay (48000.0, 512);
            setParam (ids::frame, 1.0f);
            renderStereo (8, 69, 0.8f, true);
            CHECK (p.synth().fxFramePosition() > 0.95f);
            const auto tail1 = runAudio (p, 12);
            std::printf ("  frame > reverb mix: tail %g at frame 0, %g at frame 1\n", tail0.peak, tail1.peak);
            CHECK (tail0.finite && tail1.finite && tail0.peak < 1.0e-4f && tail1.peak > 0.002f);

            // A dark LP 24: frame 1 opens the cutoff (each voice follows its own frame).
            p.prepareToPlay (48000.0, 512);
            setParam (ids::fltType, 2.0f);
            setParam (ids::fltCutoff, 150.0f);
            setParam (ids::frame, 0.0f);
            const auto closed = renderStereo (8, 84);
            p.prepareToPlay (48000.0, 512);
            setParam (ids::frame, 1.0f);
            const auto open = renderStereo (8, 84);
            std::printf ("  frame > cutoff: rms %g at frame 0, %g at frame 1\n", closed.rms, open.rms);
            CHECK (closed.finite && open.finite && open.rms > 2.0 * closed.rms);

            // The routes show in the FX tab and on the knobs.
            p.prepareToPlay (48000.0, 512);
            setParam (ids::frame, 0.6f);
            renderStereo (4, 60);
            std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditorAndMakeActive());
            editor->setSize (1360, 900);
            pump (100);
            if (auto* sp = findChild<SynthPanel> (*editor))
            {
                sp->showTab (2);
                pump (120);
                snapshot (*editor, "ui_11c_synth_fx_frame_routes");
                sp->showTab (1);
                pump (120);
                snapshot (*editor, "ui_11d_synth_voice_frame_route");
                sp->showTab (0);
            }
            else
            {
                CHECK (false);
            }

            // Effects in the tree: a lowpass whose cutoff follows the frame.
            CHECK (p.setFormulaText ("lpf(saw(), frame, 0.3)").isEmpty());
            const auto fxRender = waitForRender (p);
            CHECK (fxRender != nullptr && fxRender->usesFrame && ! fxRender->silent);
            if (auto* palette = findChild<Palette> (*editor))
            {
                palette->showGroup ("Effects");
                pump (120);
                snapshot (*editor, "ui_11e_effects_palette");
                palette->showGroup ({});
            }
            else
            {
                CHECK (false);
            }
            editor.reset();
            pump (50);

            for (int i = 0; i < kNumFrameRoutes; ++i)
                p.clearFrameRoute (i);
            setParam (ids::fltType, 0.0f);
            setParam (ids::frame, 0.0f);
        }
    }

    // ---- Importing audio as a wavetable, and 512 frames ---------------------------
    {
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fd2_smoke_import");
        dir.deleteRecursively();
        dir.createDirectory();

        // A band-limited saw (20 harmonics) with the given period, as a 16-bit stereo WAV.
        auto writeSaw = [&dir] (const juce::String& name, double period, int length)
        {
            auto file = dir.getChildFile (name);
            juce::AudioBuffer<float> buffer (2, length);
            for (int i = 0; i < length; ++i)
            {
                double v = 0.0;
                for (int h = 1; h <= 20; ++h)
                    v += std::sin (juce::MathConstants<double>::twoPi * h * i / period) / h;
                buffer.setSample (0, i, (float) (0.4 * v));
                buffer.setSample (1, i, (float) (0.4 * v));
            }
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
            auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (44100.0)
                                                                                        .withNumChannels (2)
                                                                                        .withBitsPerSample (16));
            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer (buffer, 0, length);
            return file;
        };

        const auto steady = writeSaw ("steady.wav", 300.5, 44100);   // ~146 cycles
        const auto busy = writeSaw ("busy.wav", 50.0, 88200);        // 1764 cycles: more than fit
        const auto cycleA = writeSaw ("cycle 1.wav", 600.0, 600);
        const auto cycleB = writeSaw ("cycle 2.wav", 300.0, 300);
        CHECK (steady.getSize() > 1000 && busy.getSize() > 1000);

        FD2Processor p;
        p.setPlayConfigDetails (0, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        waitForRender (p);
        const auto formulaBefore = p.document().formulaText();

        CHECK (FD2Processor::isAudioFile (steady.getFullPathName()));
        CHECK (! FD2Processor::isAudioFile ("notes.txt"));
        CHECK (p.importAudioFiles ({ dir.getChildFile ("notes.txt").getFullPathName() }, {}, false).isNotEmpty());

        ImportSettings average;
        average.mode = ImportMode::PitchAverage;
        CHECK (p.importAudioFiles ({ steady.getFullPathName() }, average, false).isEmpty());
        const auto* root = p.document().state.root.get();
        CHECK (root->isSample() && root->sample != nullptr);
        if (root->sample != nullptr)
        {
            std::printf ("import: %d frames, %.1f samples per cycle\n", root->sample->numFrames, root->sample->samplesPerCycle);
            CHECK (std::abs (root->sample->numFrames - 146) <= 2);
            CHECK (std::abs (root->sample->samplesPerCycle - 300.5) < 0.5);
            CHECK (root->sample->source != nullptr && root->sample->name == "steady.wav");
        }
        CHECK (p.document().state.frameCount == kDefaultFrames); // 146 frames fit in 256
        CHECK (p.getStatus().startsWith ("Imported steady.wav"));
        auto r = waitForRender (p);
        CHECK (r != nullptr && ! r->silent && r->usesFrame);
        {
            juce::MidiBuffer on;
            on.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0);
            const auto stats = runAudio (p, 30, on);
            CHECK (stats.finite && stats.peak > 0.05f);
        }

        // Re-import in another mode (one undo step), then undo it.
        const auto sampleId = root->id;
        ImportSettings fft;
        fft.mode = ImportMode::Fft1024;
        CHECK (p.reimportSample (sampleId, fft).isEmpty());
        CHECK (p.document().state.root->sample->mode == ImportMode::Fft1024);
        p.undo();
        CHECK (p.document().state.root->sample->mode == ImportMode::PitchAverage);

        // More cycles than 256: the table keeps 512 and the frame count goes up to hold them.
        CHECK (p.importAudioFiles ({ busy.getFullPathName() }, average, false).isEmpty());
        CHECK (p.document().state.root->sample != nullptr && p.document().state.root->sample->numFrames == kMaxFrames);
        CHECK (p.document().state.frameCount == 512);
        r = waitForRender (p);
        CHECK (r != nullptr && r->numFrames == 512 && r->table != nullptr && r->table->numFrames == 512);
        if (r != nullptr)
            std::printf ("512-frame sample render: %.1f ms\n", r->renderMilliseconds);
        {
            juce::MidiBuffer on;
            on.addEvent (juce::MidiMessage::noteOn (1, 45, 0.8f), 0);
            p.parameters().getParameter (ids::frame)->setValueNotifyingHost (0.7f);
            const auto stats = runAudio (p, 30, on);
            CHECK (stats.finite && stats.peak > 0.05f);
            p.parameters().getParameter (ids::frame)->setValueNotifyingHost (0.0f);
        }

        // Undo goes back through both imports (and the frame count) to the formula before.
        p.undo();
        p.undo();
        CHECK (p.document().formulaText() == formulaBefore);
        CHECK (p.document().state.frameCount == kDefaultFrames);
        p.redo();
        p.redo();
        CHECK (p.document().state.frameCount == 512 && p.document().state.root->isSample());

        // Into a sketch, and several files as one cycle each.
        CHECK (p.importAudioFiles ({ cycleB.getFullPathName(), cycleA.getFullPathName() }, {}, true).isEmpty());
        CHECK (p.document().state.sketches.size() == 1);
        if (p.document().state.sketches.size() == 1)
        {
            const auto& sk = p.document().state.sketches[0];
            CHECK (sk->isSample() && sk->sample != nullptr && sk->sample->numFrames == 2 && sk->sample->name == "2 files");
        }

        // Retyping keeps the audio.
        CHECK (p.setFormulaText ("fold(sample(warp(phase)), 0.3)").isEmpty());
        CHECK (sampleNodes (*p.document().state.root).size() == 1 && sampleNodes (*p.document().state.root)[0]->sample != nullptr);

        // Saved with the project and with patches (the original audio isn't).
        juce::MemoryBlock state;
        p.getStateInformation (state);
        std::printf ("state with a 512-frame sample: %d KB\n", (int) (state.getSize() / 1024));
        {
            FD2Processor q;
            q.setStateInformation (state.getData(), (int) state.getSize());
            pump (100);
            CHECK (q.document().formulaText() == p.document().formulaText());
            CHECK (q.document().state.frameCount == 512);
            const auto nodes = sampleNodes (*q.document().state.root);
            CHECK (nodes.size() == 1 && nodes[0]->sample != nullptr && nodes[0]->sample->numFrames == kMaxFrames);
            if (! nodes.empty() && nodes[0]->sample != nullptr)
                CHECK (nodes[0]->sample->source == nullptr && nodes[0]->sample->mode == ImportMode::PitchAverage);
            CHECK (q.document().state.sketches.size() == 1 && q.document().state.sketches[0]->sample != nullptr);
            CHECK (q.reimportSample (nodes.empty() ? 0 : nodes[0]->id, fft).isNotEmpty()); // no audio to re-import
            auto qr = waitForRender (q);
            CHECK (qr != nullptr && ! qr->silent);
        }
        {
            const auto patch = dir.getChildFile ("with sample.fd2patch");
            CHECK (p.savePatchFile (patch).isEmpty());
            FD2Processor q;
            CHECK (q.loadPatchFile (patch).isEmpty());
            CHECK (q.document().formulaText() == p.document().formulaText());
            CHECK (! sampleNodes (*q.document().state.root).empty() && sampleNodes (*q.document().state.root)[0]->sample != nullptr);
        }

        // The editor: dragging a file over it shows the modes; dropping on one imports.
        {
            CHECK (p.setFormulaText ("saw()").isEmpty());
            std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditorAndMakeActive());
            editor->setSize (1360, 900);
            pump (100);
            auto* target = dynamic_cast<juce::FileDragAndDropTarget*> (editor.get());
            auto* overlay = findChild<ImportOverlay> (*editor);
            CHECK (target != nullptr && overlay != nullptr);
            if (target != nullptr && overlay != nullptr)
            {
                const juce::StringArray files { steady.getFullPathName() };
                CHECK (target->isInterestedInFileDrag (files));
                CHECK (! target->isInterestedInFileDrag ({ "a.txt" }));

                // Find "Pitch follow" (into the formula) and hover it.
                juce::Point<int> spot;
                target->fileDragEnter (files, 0, 0);
                for (int y = 0; y < overlay->getHeight() && spot.isOrigin(); y += 4)
                    for (int x = 0; x < overlay->getWidth() && spot.isOrigin(); x += 8)
                    {
                        auto c = overlay->choiceAt ({ x, y });
                        if (c.has_value() && c->settings.mode == ImportMode::PitchFollow && ! c->asSketch)
                            spot = editor->getLocalPoint (overlay, juce::Point<int> (x, y));
                    }
                CHECK (! spot.isOrigin());
                target->fileDragMove (files, spot.x, spot.y);
                CHECK (overlay->isVisible());
                snapshot (*editor, "ui_14a_import_overlay");

                target->filesDropped (files, spot.x, spot.y);
                pump (100);
                CHECK (! overlay->isVisible());
                CHECK (p.document().state.root->isSample() && p.document().state.root->sample->mode == ImportMode::PitchFollow);
                waitForRender (p);
                snapshot (*editor, "ui_14b_imported");

                // Dragging out again leaves everything as it was.
                const auto before = p.document().formulaText();
                target->fileDragEnter (files, spot.x, spot.y);
                target->fileDragExit (files);
                CHECK (! overlay->isVisible() && p.document().formulaText() == before);
            }
            editor.reset();
            pump (50);
        }

        dir.deleteRecursively();
    }

    // ---- The built VST3, loaded the way a DAW loads it ----------------------------
    {
        const juce::File bundle (FD2_VST3_PATH);
        std::printf ("hosting %s\n", bundle.getFullPathName().toRawUTF8());
        CHECK (bundle.exists());

        juce::AudioPluginFormatManager formats;
        juce::addDefaultFormatsToManager (formats);

        juce::OwnedArray<juce::PluginDescription> types;
        for (auto* format : formats.getFormats())
            if (format->getName() == "VST3")
                format->findAllTypesForFile (types, bundle.getFullPathName());

        CHECK (types.size() == 1);

        if (types.size() == 1)
        {
            CHECK (types[0]->isInstrument);

            juce::String error;
            auto instance = formats.createPluginInstance (*types[0], 48000.0, 512, error);
            CHECK (instance != nullptr);

            if (instance != nullptr)
            {
                std::printf ("  loaded '%s', %d parameters, %d outputs\n", instance->getName().toRawUTF8(),
                             (int) instance->getParameters().size(), instance->getTotalNumOutputChannels());
                CHECK (instance->getParameters().size() >= 39);

                // A new instance starts from the (empty) init patch: give it a sound, as a project would.
                {
                    FD2Processor withSound;
                    juce::MemoryBlock sound;
                    withSound.getStateInformation (sound);
                    juce::XmlElement hostState ("VST3PluginState"); // how the host wraps the plugin's own state
                    hostState.createNewChildElement ("IComponent")->addTextElement (sound.toBase64Encoding());
                    juce::MemoryBlock wrapped;
                    juce::AudioProcessor::copyXmlToBinary (hostState, wrapped);
                    instance->setStateInformation (wrapped.getData(), (int) wrapped.getSize());
                }

                instance->prepareToPlay (48000.0, 512);
                pump (400); // let the plugin render its first wavetable

                juce::AudioBuffer<float> buffer (juce::jmax (2, instance->getTotalNumOutputChannels()), 512);
                float peak = 0.0f;
                bool finite = true;

                for (int b = 0; b < 40; ++b)
                {
                    juce::MidiBuffer midi;
                    if (b == 0)
                        midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0);

                    buffer.clear();
                    instance->processBlock (buffer, midi);

                    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                        for (int i = 0; i < buffer.getNumSamples(); ++i)
                        {
                            const float v = buffer.getSample (ch, i);
                            finite = finite && std::isfinite (v);
                            peak = juce::jmax (peak, std::abs (v));
                        }
                }

                std::printf ("  hosted note: peak %.3f\n", peak);
                CHECK (finite && peak > 0.05f && peak <= 1.0f);

                juce::MemoryBlock state;
                instance->getStateInformation (state);
                CHECK (state.getSize() > 100);
                instance->setStateInformation (state.getData(), (int) state.getSize());
                pump (100);

                instance->releaseResources();
            }
        }
    }

    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
