#include "SampleData.h"

namespace
{
    std::shared_ptr<SampleData> readAll (juce::AudioFormatReader& reader, juce::String& error)
    {
        if (reader.lengthInSamples <= 0 || reader.sampleRate <= 0)
        {
            error = "The file contains no audio.";
            return nullptr;
        }

        const auto maxLen = (juce::int64) (SampleData::kMaxSeconds * reader.sampleRate);
        const auto len = (int) juce::jmin (reader.lengthInSamples, maxLen);
        const int chans = juce::jlimit (1, 2, (int) reader.numChannels);

        auto data = std::make_shared<SampleData>();
        data->sampleRate = reader.sampleRate;
        data->audio.setSize (chans, len);
        data->audio.clear();
        // If the file has one channel, read it into both "L"/"R" slots of the reader call
        reader.read (&data->audio, 0, len, 0, true, chans > 1);
        return data;
    }
}

void SampleData::buildPeaks()
{
    peaks.assign ((size_t) kNumPeaks * 2, 0.0f);
    const int n = getNumSamples();
    if (n <= 0) return;

    for (int p = 0; p < kNumPeaks; ++p)
    {
        const int s0 = (int) ((juce::int64) p * n / kNumPeaks);
        const int s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (p + 1) * n / kNumPeaks));
        float lo = 0.0f, hi = 0.0f;
        for (int ch = 0; ch < getNumChannels(); ++ch)
        {
            auto r = audio.findMinMax (ch, s0, juce::jmin (s1, n) - s0);
            lo = juce::jmin (lo, r.getStart());
            hi = juce::jmax (hi, r.getEnd());
        }
        peaks[(size_t) p * 2]     = lo;
        peaks[(size_t) p * 2 + 1] = hi;
    }
}

void SampleData::encode()
{
    encoded.reset();
    juce::FlacAudioFormat flac;
    // FLAC supports up to 655 kHz; clamp silly rates just in case
    const double rate = juce::jlimit (8000.0, 384000.0, sampleRate);
    auto* stream = new juce::MemoryOutputStream (encoded, false);
    std::unique_ptr<juce::AudioFormatWriter> writer (
        flac.createWriterFor (stream, rate, (unsigned int) getNumChannels(), 24, {}, 0));
    if (writer == nullptr)
    {
        delete stream;
        return;
    }
    writer->writeFromAudioSampleBuffer (audio, 0, getNumSamples());
    writer.reset(); // flushes into `encoded`
}

std::shared_ptr<const SampleData> SampleData::loadFromFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Couldn't read \"" + file.getFileName() + "\". Use WAV, AIFF, FLAC, OGG or MP3.";
        return nullptr;
    }

    auto data = readAll (*reader, error);
    if (data == nullptr) return nullptr;
    data->name = file.getFileNameWithoutExtension();
    data->sourcePath = file.getFullPathName();
    data->buildPeaks();
    data->encode();
    return data;
}

std::shared_ptr<const SampleData> SampleData::loadFromEncoded (const juce::MemoryBlock& flacData,
                                                               const juce::String& name,
                                                               const juce::String& path,
                                                               juce::String& error)
{
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> reader (
        flac.createReaderFor (new juce::MemoryInputStream (flacData, true), true));
    if (reader == nullptr)
    {
        error = "Embedded sample data is damaged.";
        return nullptr;
    }

    auto data = readAll (*reader, error);
    if (data == nullptr) return nullptr;
    data->name = name;
    data->sourcePath = path;
    data->buildPeaks();
    data->encoded = flacData;
    return data;
}

std::shared_ptr<const SampleData> SampleData::fromBuffer (juce::AudioBuffer<float> buffer, double rate,
                                                          const juce::String& name)
{
    auto data = std::make_shared<SampleData>();
    data->audio = std::move (buffer);
    data->sampleRate = rate;
    data->name = name;
    data->buildPeaks();
    data->encode();
    return data;
}
