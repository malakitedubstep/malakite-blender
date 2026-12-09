#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "SampleData.h"

/** Everything that plays: one sound that accepts every note. */
struct FusionSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

/** Shared, audio-thread view of the two loaded samples (set at the top of each block). */
struct SampleView
{
    const SampleData* slot[2] { nullptr, nullptr };
};

/** Live UI feedback: normalised playhead per shard, written by the most recent voice. */
struct PlayheadInfo
{
    std::atomic<float> position[2] { -1.0f, -1.0f };
};

/**
 * One voice plays BOTH shards at once, each with its own pitch, filter, trim and gain,
 * mixed by the equal-power Blend control.
 */
class FusionVoice : public juce::SynthesiserVoice
{
public:
    static constexpr int rootNote = 60; // C3 in Ableton's naming

    FusionVoice (const FusionParams& params, const SampleView& samples, PlayheadInfo* playheads);

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<FusionSound*> (s) != nullptr; }
    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples) override;
    using juce::SynthesiserVoice::renderNextBlock;
    void setCurrentPlaybackSampleRate (double newRate) override;

private:
    struct ShardState
    {
        const SampleData* data = nullptr;
        double pos = 0.0;
        double first = 0.0, last = 0.0; // playable range in samples (inclusive first, exclusive last)
        bool reverse = false;
        bool active = false;
        juce::dsp::StateVariableTPTFilter<float> filter;
        int filterMode = 0; // -1 LP, 0 off, +1 HP
        juce::LinearSmoothedValue<float> cutSmooth;
        juce::LinearSmoothedValue<float> gainSmooth;
    };

    void beginShard (int index);
    void updateFilter (ShardState& s, float cutValue);
    float targetGainFor (int index) const;
    double incrementFor (int index) const;

    const FusionParams& params;
    const SampleView& samples;
    PlayheadInfo* playheads;

    ShardState shards[2];
    juce::ADSR envelope;
    int noteNumber = rootNote;
    float velocityGain = 1.0f;
    float bendSemitones = 0.0f;
    bool  released = false;
};
