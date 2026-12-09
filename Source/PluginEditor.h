#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MalakiteLookAndFeel.h"
#include "SlotPanel.h"

/** The central "fusion crystal": two halves light up according to the blend. */
class FusionCrystal : public juce::Component
{
public:
    void setState (float blend, float level, bool soloA, bool soloB);
    void paint (juce::Graphics&) override;

private:
    float blend = 0.5f, level = 0.0f;
    bool soloA = false, soloB = false;
};

class MalakiteBlenderEditor : public juce::AudioProcessorEditor,
                             private juce::ChangeListener,
                             private juce::Timer
{
public:
    explicit MalakiteBlenderEditor (MalakiteBlenderProcessor&);
    ~MalakiteBlenderEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 1040, baseHeight = 496;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void showPresetMenu();
    void savePresetDialog();
    void loadPresetDialog();
    void exportDialog();
    void showError (const juce::String& title, const juce::String& msg);
    void paintBackground (juce::Graphics&);

    struct Content : public juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
    };

    MalakiteBlenderProcessor& proc;
    MalakiteLookAndFeel lnf;
    Content content;
    juce::Image logo;
    juce::Image backdrop;

    SlotPanel slotA, slotB;
    FusionCrystal crystal;
    juce::Slider blendSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> blendAttach;
    Knob attack, release, volume;

    juce::TextButton initButton { "INIT" }, prevButton { "<" }, nextButton { ">" },
                     presetButton { "Init" }, saveButton { "SAVE" }, loadButton { "LOAD" },
                     exportButton { "EXPORT" };

    juce::MidiKeyboardComponent keyboard;
    juce::TooltipWindow tooltips { this, 600 };
    std::unique_ptr<juce::FileChooser> chooser;
    bool blendHot = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MalakiteBlenderEditor)
};
