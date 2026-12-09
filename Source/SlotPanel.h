#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "MalakiteLookAndFeel.h"

/** Crystal knob with its name above and live value below. */
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
          const juce::String& label, juce::Colour accent, bool bipolar = false);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseUp (const juce::MouseEvent&) override    { repaint(); }

    juce::Slider slider;

private:
    juce::String label;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** Waveform with draggable start/end markers, playhead and drag-and-drop loading. */
class WaveformView : public juce::Component,
                     public juce::FileDragAndDropTarget
{
public:
    WaveformView (MalakiteBlenderProcessor&, int slot, juce::Colour accent);

    void setSample (SamplePtr s);
    void setPlayhead (float normalised);

    void paint (juce::Graphics&) override;
    void resized() override { cache = {}; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override              { dragHover = false; repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;

    std::function<void (const juce::File&)> onFileDropped;
    std::function<void()> onRequestLoad;

    static bool isAudioFile (const juce::String& path);

private:
    juce::RangedAudioParameter* markerParam (int which) const;
    float markerX (int which) const;
    juce::Rectangle<float> waveArea() const;

    MalakiteBlenderProcessor& proc;
    int slot;
    juce::Colour accent;
    SamplePtr sample;
    float playhead = -1.0f;
    bool dragHover = false;
    int dragging = -1, hovering = -1;
    juce::Image cache;
    float cachedStart = -1, cachedEnd = -1;
};

/** One sample slot ("shard"): waveform, buttons and six knobs. */
class SlotPanel : public juce::Component,
                  private juce::AudioProcessorValueTreeState::Listener
{
public:
    SlotPanel (MalakiteBlenderProcessor&, int slot);
    ~SlotPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshSample();
    void setPlayhead (float p) { waveform.setPlayhead (p); }

private:
    void parameterChanged (const juce::String&, float) override;
    void openLoadDialog();
    void loadFile (const juce::File&);

    MalakiteBlenderProcessor& proc;
    int slot;
    juce::Colour accent;
    juce::String sampleName;

    WaveformView waveform;
    juce::TextButton loadButton { "LOAD" }, clearButton { "CLEAR" };
    juce::ToggleButton reverseButton { "REV" }, soloButton { "SOLO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverseAttach, soloAttach;
    Knob gain, cut, pitch, fine, start, end;
    std::unique_ptr<juce::FileChooser> chooser;
};
