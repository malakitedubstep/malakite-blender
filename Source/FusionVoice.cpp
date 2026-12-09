#include "FusionVoice.h"

namespace
{
    // 4-point, 3rd-order Hermite interpolation
    inline float hermite (float xm1, float x0, float x1, float x2, float t) noexcept
    {
        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    inline float readSample (const float* d, int n, double pos) noexcept
    {
        const int i = (int) pos;
        const float t = (float) (pos - i);
        auto at = [d, n] (int k) { return (k >= 0 && k < n) ? d[k] : 0.0f; };
        return hermite (at (i - 1), at (i), at (i + 1), at (i + 2), t);
    }

    constexpr int kControlInterval = 16;
}

FusionVoice::FusionVoice (const FusionParams& p, const SampleView& s, PlayheadInfo* ph)
    : params (p), samples (s), playheads (ph)
{
    for (auto& sh : shards)
    {
        sh.filter.setResonance (0.85f);
        sh.filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    }
}

void FusionVoice::setCurrentPlaybackSampleRate (double newRate)
{
    juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);
    if (newRate <= 0) return;

    envelope.setSampleRate (newRate);
    for (auto& sh : shards)
    {
        sh.filter.prepare ({ newRate, (juce::uint32) 512, 2 });
        sh.cutSmooth.reset (newRate, 0.03);
        sh.gainSmooth.reset (newRate, 0.02);
    }
}

float FusionVoice::targetGainFor (int index) const
{
    const float blend = params.blend->load();
    const bool soloA = params.slot[0].solo->load() > 0.5f;
    const bool soloB = params.slot[1].solo->load() > 0.5f;

    float mix;
    if (soloA != soloB)
        mix = (index == 0) == soloA ? 1.0f : 0.0f;
    else
        mix = index == 0 ? std::cos (blend * juce::MathConstants<float>::halfPi)
                         : std::sin (blend * juce::MathConstants<float>::halfPi);

    return mix * juce::Decibels::decibelsToGain (params.slot[index].gain->load(), -47.9f);
}

double FusionVoice::incrementFor (int index) const
{
    const auto* d = shards[index].data;
    if (d == nullptr || getSampleRate() <= 0) return 0.0;
    const double semis = (noteNumber - rootNote) + bendSemitones
                       + params.slot[index].pitch->load()
                       + params.slot[index].fine->load() / 100.0;
    return std::pow (2.0, semis / 12.0) * d->sampleRate / getSampleRate();
}

void FusionVoice::beginShard (int index)
{
    auto& sh = shards[index];
    sh.data = samples.slot[index];
    sh.active = sh.data != nullptr && sh.data->getNumSamples() > 1;
    if (! sh.active) return;

    const double n = sh.data->getNumSamples();
    double a = juce::jlimit (0.0, 1.0, (double) params.slot[index].start->load());
    double b = juce::jlimit (0.0, 1.0, (double) params.slot[index].end->load());
    if (b < a) std::swap (a, b);
    sh.first = std::floor (a * n);
    sh.last  = juce::jmax (sh.first + 1.0, std::floor (b * n));
    sh.reverse = params.slot[index].reverse->load() > 0.5f;
    sh.pos = sh.reverse ? sh.last - 1.0 : sh.first;

    sh.filter.reset();
    sh.filterMode = 0;
    sh.cutSmooth.setCurrentAndTargetValue (params.slot[index].cut->load());
    sh.gainSmooth.setCurrentAndTargetValue (targetGainFor (index));
    updateFilter (sh, sh.cutSmooth.getCurrentValue());
}

void FusionVoice::updateFilter (ShardState& sh, float c)
{
    int mode = std::abs (c) < CutMap::deadZone ? 0 : (c < 0 ? -1 : 1);
    if (mode != sh.filterMode)
    {
        if (mode != 0)
            sh.filter.setType (mode < 0 ? juce::dsp::StateVariableTPTFilterType::lowpass
                                        : juce::dsp::StateVariableTPTFilterType::highpass);
        if (sh.filterMode == 0) sh.filter.reset();
        sh.filterMode = mode;
    }
    if (mode != 0)
    {
        const float nyq = (float) getSampleRate() * 0.45f;
        sh.filter.setCutoffFrequency (juce::jlimit (20.0f, nyq, mode < 0 ? CutMap::lowpassHz (c)
                                                                       : CutMap::highpassHz (c)));
    }
}

void FusionVoice::startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel)
{
    noteNumber = midiNote;
    velocityGain = 0.25f + 0.75f * velocity; // keep quiet notes audible
    pitchWheelMoved (pitchWheel);
    released = false;

    for (int i = 0; i < 2; ++i) beginShard (i);

    if (! shards[0].active && ! shards[1].active)
    {
        clearCurrentNote();
        return;
    }

    envelope.setParameters ({ juce::jmax (0.0005f, params.attack->load()), 0.0f, 1.0f,
                              juce::jmax (0.005f, params.release->load()) });
    envelope.reset();
    envelope.noteOn();
}

void FusionVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        released = true;
        envelope.setParameters ({ juce::jmax (0.0005f, params.attack->load()), 0.0f, 1.0f,
                                  juce::jmax (0.005f, params.release->load()) });
        envelope.noteOff();
    }
    else
    {
        envelope.reset();
        clearCurrentNote();
        if (playheads != nullptr)
            for (auto& p : playheads->position) p.store (-1.0f);
    }
}

void FusionVoice::pitchWheelMoved (int v)
{
    bendSemitones = 2.0f * (float) (v - 8192) / 8192.0f; // +/- 2 semitones
}

void FusionVoice::renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples)
{
    if (! isVoiceActive()) return;

    double inc[2];
    for (int i = 0; i < 2; ++i)
    {
        auto& sh = shards[i];
        // If the sample was swapped while the note was ringing, silence that shard
        if (sh.active && samples.slot[i] != sh.data) sh.active = false;
        inc[i] = sh.active ? incrementFor (i) : 0.0;
        sh.cutSmooth.setTargetValue (params.slot[i].cut->load());
        sh.gainSmooth.setTargetValue (targetGainFor (i));
    }

    auto* outL = out.getWritePointer (0);
    auto* outR = out.getNumChannels() > 1 ? out.getWritePointer (1) : nullptr;

    for (int n = 0; n < numSamples; ++n)
    {
        float l = 0.0f, r = 0.0f;

        for (int i = 0; i < 2; ++i)
        {
            auto& sh = shards[i];
            if (! sh.active) continue;

            if ((n % kControlInterval) == 0 && sh.cutSmooth.isSmoothing())
                updateFilter (sh, sh.cutSmooth.getNextValue());
            else if (sh.cutSmooth.isSmoothing())
                sh.cutSmooth.getNextValue();

            const auto& buf = sh.data->audio;
            const int len = buf.getNumSamples();
            const float* d0 = buf.getReadPointer (0);
            const float* d1 = buf.getNumChannels() > 1 ? buf.getReadPointer (1) : d0;

            float sl = readSample (d0, len, sh.pos);
            float sr = d1 == d0 ? sl : readSample (d1, len, sh.pos);

            if (sh.filterMode != 0)
            {
                sl = sh.filter.processSample (0, sl);
                sr = sh.filter.processSample (1, sr);
            }

            float g = sh.gainSmooth.getNextValue();

            // De-click: fade the last ~2 ms before the trimmed end point
            const double remaining = (sh.reverse ? sh.pos - sh.first : sh.last - sh.pos) / juce::jmax (1.0e-6, inc[i]);
            if (remaining < 96.0) g *= (float) juce::jmax (0.0, remaining / 96.0);
            l += sl * g;
            r += sr * g;

            sh.pos += sh.reverse ? -inc[i] : inc[i];
            if (sh.pos >= sh.last || sh.pos < sh.first)
                sh.active = false;
        }

        const float env = envelope.getNextSample() * velocityGain;
        outL[startSample + n] += l * env;
        if (outR != nullptr) outR[startSample + n] += r * env;

        if ((! shards[0].active && ! shards[1].active) || (released && ! envelope.isActive()))
        {
            stopNote (0.0f, false);
            return;
        }
    }

    if (playheads != nullptr)
        for (int i = 0; i < 2; ++i)
        {
            const auto& sh = shards[i];
            playheads->position[i].store (sh.active && sh.data != nullptr
                                              ? (float) (sh.pos / sh.data->getNumSamples()) : -1.0f);
        }
}
