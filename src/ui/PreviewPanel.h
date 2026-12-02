#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace fd2
{

/** The frame slider, with a marker that follows the frame position of the newest playing note. */
class FrameSlider : public juce::Slider
{
public:
    FrameSlider() : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox) {}

    void setLiveFrame (float f)
    {
        if (std::abs (f - liveFrame) > 0.001f)
        {
            liveFrame = f;
            repaint();
        }
    }

    void setDropHighlight (bool on)
    {
        if (on != dropHighlight)
        {
            dropHighlight = on;
            repaint();
        }
    }

    void paintOverChildren (juce::Graphics& g) override;

private:
    float liveFrame = -1.0f;
    bool dropHighlight = false;
};

class PreviewPanel : public juce::Component,
                     public juce::DragAndDropTarget,
                     private FD2Processor::Listener,
                     private juce::Timer
{
public:
    explicit PreviewPanel (FD2Processor&);
    ~PreviewPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    /** Sets the 3D view's camera (radians); also used by tests. */
    void setCamera (float newYaw, float newPitch, float newZoom = 1.0f)
    {
        yaw = newYaw;
        pitch = juce::jlimit (0.0f, 1.5f, newPitch);
        zoom = juce::jlimit (0.4f, 3.0f, newZoom);
        repaint();
    }

    bool isShowing3D() const noexcept { return show3D; }

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

private:
    void documentChanged() override;
    void renderUpdated() override { repaint(); }
    void timerCallback() override;

    void paintWave (juce::Graphics&, juce::Rectangle<int> area, const RenderResult& r);
    void paint3D (juce::Graphics&, juce::Rectangle<int> area, const RenderResult& r);
    void paintCrosshair (juce::Graphics&, juce::Rectangle<float> a, const float* wave, float scale);
    juce::Rectangle<float> waveArea() const { return viewArea.toFloat().reduced (8.0f, 10.0f); }
    void setHoverX (float x);
    void setShow3D (bool on);
    float displayFrame() const;
    void refreshAxisChoices();

    FD2Processor& proc;
    bool show3D = false;

    juce::TextButton waveTab { "Wave" }, tab3D { "3D" };
    juce::ComboBox axisBox, framesBox;
    FrameSlider frameSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> frameAttachment;

    juce::Rectangle<int> viewArea, hearingArea, footerLabelArea;
    float lastLiveFrame = -2.0f;
    float hoverX = -1.0f; // the wave view's crosshair, in component x; negative when the pointer is elsewhere

    // 3D view camera: yaw turns around the vertical axis, pitch tilts the stack towards you.
    static constexpr float kDefaultYaw = 0.42f, kDefaultPitch = 0.55f;
    float yaw = kDefaultYaw, pitch = kDefaultPitch, zoom = 1.0f;
    float dragYaw = 0.0f, dragPitch = 0.0f;
    bool rotating = false;
};

} // namespace fd2
