#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/FoldTab.h"
#include "ui/FormulaBar.h"
#include "ui/HarmonicsView.h"
#include "ui/Inspector.h"
#include "ui/ImportOverlay.h"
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
                  public juce::FileDragAndDropTarget,
                  private FD2Processor::Listener
{
public:
    explicit FD2Editor (FD2Processor&);
    ~FD2Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;
    PreviewPanel& previewPanel() noexcept { return preview; }
    /** Updates the UI text/controls scale live and saves it in UI settings. */
    void applyUiScale (float scale);

private:
    void statusChanged() override;
    void tipEvent (const juce::String& id) override;
    void openMutate();
    void showHelpMenu (juce::Component& anchor);
    void showMainMenu (juce::Component& anchor);
    /** The main and second colour pickers (themes with custom colours), in a callout from `anchor`. */
    void showColourPicker (juce::Component& anchor);
    /** Granular UI text/button size scaler callout from `anchor`. */
    void showUiScalePicker (juce::Component& anchor);
    /** Re-reads the theme's colours everywhere after they were picked. */
    void themeColoursChanged();
    void openPatch();

    // Audio files dropped on the window (or chosen from Menu > Import audio) become a wavetable.
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragMove (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void chooseAudioToImport (const ImportChoice& choice);
    /** Imports with a chosen mode; asks for the cycle length first when the choice says so. */
    void runImport (const juce::StringArray& files, const ImportChoice& choice);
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
    ImportOverlay importOverlay;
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
