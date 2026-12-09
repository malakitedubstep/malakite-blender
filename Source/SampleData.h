#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <memory>
#include <vector>

/** An immutable, loaded sample. Shared between the UI and audio thread via shared_ptr. */
struct SampleData
{
    juce::AudioBuffer<float> audio;      // 1 or 2 channels
    double sampleRate = 44100.0;
    juce::String name;
    juce::String sourcePath;
    std::vector<float> peaks;            // interleaved min/max pairs, kNumPeaks pairs
    juce::MemoryBlock encoded;           // FLAC copy, embedded in presets / host sessions

    static constexpr int kNumPeaks = 600;
    static constexpr double kMaxSeconds = 120.0;

    int getNumSamples() const noexcept  { return audio.getNumSamples(); }
    int getNumChannels() const noexcept { return audio.getNumChannels(); }

    /** Loads an audio file (wav, aiff, flac, ogg, mp3). Returns nullptr and fills error on failure. */
    static std::shared_ptr<const SampleData> loadFromFile (const juce::File& file, juce::String& error);

    /** Restores a sample that was embedded in a preset/session. */
    static std::shared_ptr<const SampleData> loadFromEncoded (const juce::MemoryBlock& flac,
                                                             const juce::String& name,
                                                             const juce::String& path,
                                                             juce::String& error);

    /** Builds from an in-memory buffer (used by tests). */
    static std::shared_ptr<const SampleData> fromBuffer (juce::AudioBuffer<float> buffer, double rate,
                                                        const juce::String& name);

private:
    void buildPeaks();
    void encode();
};

using SamplePtr = std::shared_ptr<const SampleData>;
