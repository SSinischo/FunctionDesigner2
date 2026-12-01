#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/FoldTab.h"
#include "ui/FormulaBar.h"
#include "ui/HarmonicsView.h"
#include "ui/Inspector.h"
#include "ui/MutateOverlay.h"
#include "ui/Palette.h"
#include "ui/PalettePreview.h"
#include "ui/ParamPanel.h"
#include "ui/PreviewPanel.h"
#include "ui/Splitter.h"
#include "ui/SynthPanel.h"
#include "ui/Theme.h"
#include "ui/Tips.h"
#include "ui/TopBar.h"
#include "ui/TreeEditor.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace fd2
{

class FD2Editor : public juce::AudioProcessorEditor,
                  public juce::DragAndDropContainer,
                  private FD2Processor::Listener
{
public:
    explicit FD2Editor (FD2Processor&);
    ~FD2Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;
    PreviewPanel& previewPanel() noexcept { return preview; }

private:
    void statusChanged() override;
    void tipEvent (const juce::String& id) override;
    void openMutate();
    void showHelpMenu (juce::Component& anchor);
    void showMainMenu (juce::Component& anchor);
    void openPatch();
    void savePatch (bool askForName);
    void requestTip (const juce::String& id, bool force = false);
    void showNextTip();
    void layoutTipCard();

    FD2Processor& proc;
    theme::LookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 700 };

    TopBar topBar;
    FormulaBar formulaBar;
    PreviewPanel preview;
    HarmonicsView harmonics;
    HarmonicsView phaseView;
    Palette palette;
    TreePanel tree;
    Inspector inspector;
    ParamPanel paramPanel;
    SynthPanel synthPanel;
    juce::MidiKeyboardComponent keyboardComponent;
    FoldTab synthFold { "Synth controls", "envelopes, LFO, frame mod, unison, voice, output" };
    FoldTab keyboardFold { "Keyboard", "" };
    std::unique_ptr<juce::FileChooser> fileChooser;
    MutateOverlay mutateOverlay;
    Splitter rowSplitter { false }, harmonicsSplitter { false }, phaseSplitter { false };
    int dragStartSize = 0;

    TipStore tipStore;
    TipCard tipCard;
    PalettePreviewCard palettePreview;
    juce::StringArray tipQueue;

    juce::Rectangle<int> statusArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FD2Editor)
};

} // namespace fd2
