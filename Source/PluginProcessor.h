#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Parameters.h"
#include "SampleData.h"
#include "FusionVoice.h"

class MalakiteBlenderProcessor : public juce::AudioProcessor,
                                public juce::ChangeBroadcaster,
                                private juce::Timer
{
public:
    static constexpr int numVoices = 12;
    static constexpr const char* presetExtension = ".mblend";

    MalakiteBlenderProcessor();
    ~MalakiteBlenderProcessor() override;

    //== AudioProcessor ========================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Blender"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presetName; }
    void changeProgramName (int, const juce::String& n) override { presetName = n; }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //== Samples ===============================================================
    bool loadSample (int slot, const juce::File& file, juce::String& error);
    void setSample (int slot, SamplePtr sample);
    SamplePtr getSample (int slot) const;

    //== Presets ===============================================================
    bool savePreset (const juce::File& file);
    bool loadPreset (const juce::File& file, juce::String& error);
    void initPreset();
    juce::String getPresetName() const { return presetName; }
    juce::File getPresetFile() const   { return presetFile; }
    static juce::File getPresetFolder();
    juce::Array<juce::File> listPresets() const;
    bool stepPreset (int delta, juce::String& error);

    //== Export: renders one note (C3) of the current blend to a WAV ==========
    bool renderBlend (juce::AudioBuffer<float>& out, double sampleRate);
    bool exportWav (const juce::File& file, juce::String& error);

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    PlayheadInfo playheads;
    std::atomic<float> outputLevel { 0.0f };

private:
    void timerCallback() override;
    std::unique_ptr<juce::XmlElement> createStateXml() const;
    void restoreStateXml (const juce::XmlElement& xml);

    FusionParams params;
    juce::Synthesiser synth;

    // Message-thread ownership + lock-protected handoff to the audio thread
    mutable juce::SpinLock sampleLock;
    SamplePtr slots[2];
    std::atomic<int> sampleGeneration { 0 };
    int audioGeneration = -1;
    SamplePtr audioSlots[2];
    SampleView audioView;
    std::vector<SamplePtr> graveyard; // keeps old samples alive until the audio thread lets go

    juce::LinearSmoothedValue<float> volumeSmooth;
    juce::String presetName { "Init" };
    juce::File presetFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MalakiteBlenderProcessor)
};
