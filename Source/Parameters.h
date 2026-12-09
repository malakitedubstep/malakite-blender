#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>

namespace ParamID
{
    // Per-slot parameters are prefixed "a_" or "b_"
    inline juce::String slot (int slotIndex, const char* name)
    {
        return juce::String (slotIndex == 0 ? "a_" : "b_") + name;
    }

    inline constexpr const char* gain    = "gain";
    inline constexpr const char* cut     = "cut";
    inline constexpr const char* pitch   = "pitch";
    inline constexpr const char* fine    = "fine";
    inline constexpr const char* start   = "start";
    inline constexpr const char* end     = "end";
    inline constexpr const char* reverse = "reverse";
    inline constexpr const char* solo    = "solo";

    inline constexpr const char* blend   = "blend";
    inline constexpr const char* attack  = "attack";
    inline constexpr const char* release = "release";
    inline constexpr const char* volume  = "volume";
}

/** Cut knob: -1..0 sweeps a low-pass down, 0..+1 sweeps a high-pass up, 0 is off. */
namespace CutMap
{
    inline constexpr float deadZone = 0.01f;

    inline float lowpassHz (float c)  { return 20000.0f * std::pow (40.0f / 20000.0f, -c); }  // c in [-1,0]
    inline float highpassHz (float c) { return 20.0f * std::pow (8000.0f / 20.0f, c); }      // c in [0,1]

    inline juce::String toText (float c)
    {
        auto hz = [] (float f) {
            return f >= 1000.0f ? juce::String (f / 1000.0f, 1) + "k" : juce::String ((int) f);
        };
        if (std::abs (c) < deadZone) return "OFF";
        return c < 0 ? "LP " + hz (lowpassHz (c)) : "HP " + hz (highpassHz (c));
    }
}

/** Raw pointers to the parameter values, read on the audio thread. */
struct FusionParams
{
    struct Slot
    {
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* cut = nullptr;
        std::atomic<float>* pitch = nullptr;
        std::atomic<float>* fine = nullptr;
        std::atomic<float>* start = nullptr;
        std::atomic<float>* end = nullptr;
        std::atomic<float>* reverse = nullptr;
        std::atomic<float>* solo = nullptr;
    };

    Slot slot[2];
    std::atomic<float>* blend = nullptr;
    std::atomic<float>* attack = nullptr;
    std::atomic<float>* release = nullptr;
    std::atomic<float>* volume = nullptr;

    void attach (juce::AudioProcessorValueTreeState& s)
    {
        for (int i = 0; i < 2; ++i)
        {
            auto& p = slot[i];
            p.gain    = s.getRawParameterValue (ParamID::slot (i, ParamID::gain));
            p.cut     = s.getRawParameterValue (ParamID::slot (i, ParamID::cut));
            p.pitch   = s.getRawParameterValue (ParamID::slot (i, ParamID::pitch));
            p.fine    = s.getRawParameterValue (ParamID::slot (i, ParamID::fine));
            p.start   = s.getRawParameterValue (ParamID::slot (i, ParamID::start));
            p.end     = s.getRawParameterValue (ParamID::slot (i, ParamID::end));
            p.reverse = s.getRawParameterValue (ParamID::slot (i, ParamID::reverse));
            p.solo    = s.getRawParameterValue (ParamID::slot (i, ParamID::solo));
        }
        blend   = s.getRawParameterValue (ParamID::blend);
        attack  = s.getRawParameterValue (ParamID::attack);
        release = s.getRawParameterValue (ParamID::release);
        volume  = s.getRawParameterValue (ParamID::volume);
    }
};

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto dbText = [] (float v, int) { return v <= -47.9f ? String ("-inf") : String (v, 1) + " dB"; };
    auto pctText = [] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + "%"; };
    auto secText = [] (float v, int) {
        return v < 1.0f ? String (juce::roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s";
    };

    for (int i = 0; i < 2; ++i)
    {
        const String tag = i == 0 ? "A " : "B ";
        auto group = std::make_unique<AudioProcessorParameterGroup> (i == 0 ? "shardA" : "shardB",
                                                                     i == 0 ? "Shard A" : "Shard B", " | ");
        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { ParamID::slot (i, ParamID::gain), 1 }, tag + "Gain",
            NormalisableRange<float> (-48.0f, 12.0f, 0.01f, 2.0f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (dbText).withLabel ("dB")));

        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { ParamID::slot (i, ParamID::cut), 1 }, tag + "Cut",
            NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return CutMap::toText (v); })));

        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { ParamID::slot (i, ParamID::pitch), 1 }, tag + "Pitch",
            NormalisableRange<float> (-24.0f, 24.0f, 1.0f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
                const int st = juce::roundToInt (v);
                return (st > 0 ? "+" : "") + String (st) + " st";
            })));

        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { ParamID::slot (i, ParamID::fine), 1 }, tag + "Fine",
            NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
                const int c = juce::roundToInt (v);
                return (c > 0 ? "+" : "") + String (c) + " ct";
            })));

        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { ParamID::slot (i, ParamID::start), 1 }, tag + "Start",
            NormalisableRange<float> (0.0f, 1.0f, 0.0001f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));

        group->addChild (std::make_unique<AudioParameterFloat> (
            ParameterID { ParamID::slot (i, ParamID::end), 1 }, tag + "End",
            NormalisableRange<float> (0.0f, 1.0f, 0.0001f), 1.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));

        group->addChild (std::make_unique<AudioParameterBool> (
            ParameterID { ParamID::slot (i, ParamID::reverse), 1 }, tag + "Reverse", false));

        group->addChild (std::make_unique<AudioParameterBool> (
            ParameterID { ParamID::slot (i, ParamID::solo), 1 }, tag + "Solo", false));

        layout.add (std::move (group));
    }

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamID::blend, 1 }, "Blend",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            const int b = juce::roundToInt (v * 100.0f);
            return "A " + String (100 - b) + " / B " + String (b);
        })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamID::attack, 1 }, "Attack",
        NormalisableRange<float> (0.0f, 5.0f, 0.0001f, 0.3f), 0.002f,
        AudioParameterFloatAttributes().withStringFromValueFunction (secText)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamID::release, 1 }, "Release",
        NormalisableRange<float> (0.005f, 10.0f, 0.0001f, 0.3f), 0.15f,
        AudioParameterFloatAttributes().withStringFromValueFunction (secText)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamID::volume, 1 }, "Volume",
        NormalisableRange<float> (-48.0f, 6.0f, 0.01f, 2.0f), -3.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (dbText).withLabel ("dB")));

    return layout;
}
