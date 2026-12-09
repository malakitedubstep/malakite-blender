#include "PluginProcessor.h"
#include "PluginEditor.h"

MalakiteBlenderProcessor::MalakiteBlenderProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
    params.attach (apvts);

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new FusionVoice (params, audioView, &playheads));
    synth.addSound (new FusionSound());
    synth.setNoteStealingEnabled (true);

    startTimer (500);
}

MalakiteBlenderProcessor::~MalakiteBlenderProcessor()
{
    stopTimer();
}

bool MalakiteBlenderProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void MalakiteBlenderProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    volumeSmooth.reset (sampleRate, 0.03);
    volumeSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (params.volume->load(), -47.9f));
    keyboardState.reset();
}

void MalakiteBlenderProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    // Pick up newly loaded samples without ever blocking the audio thread
    const int gen = sampleGeneration.load();
    if (gen != audioGeneration)
    {
        const juce::SpinLock::ScopedTryLockType lock (sampleLock);
        if (lock.isLocked())
        {
            for (int i = 0; i < 2; ++i)
            {
                audioSlots[i] = slots[i];
                audioView.slot[i] = audioSlots[i].get();
            }
            audioGeneration = gen;
        }
    }

    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // Render into a stereo scratch area even on a mono bus
    if (buffer.getNumChannels() >= 2)
    {
        synth.renderNextBlock (buffer, midi, 0, n);
    }
    else
    {
        juce::AudioBuffer<float> tmp (2, n);
        tmp.clear();
        synth.renderNextBlock (tmp, midi, 0, n);
        buffer.copyFrom (0, 0, tmp, 0, 0, n);
        buffer.addFrom (0, 0, tmp, 1, 0, n);
        buffer.applyGain (0.5f);
    }

    volumeSmooth.setTargetValue (juce::Decibels::decibelsToGain (params.volume->load(), -47.9f));
    if (volumeSmooth.isSmoothing())
    {
        for (int s = 0; s < n; ++s)
        {
            const float g = volumeSmooth.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[s] *= g;
        }
    }
    else
    {
        buffer.applyGain (volumeSmooth.getCurrentValue());
    }

    float peak = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, n));
    outputLevel.store (juce::jmax (peak, outputLevel.load() * 0.9f));
}

//==============================================================================
bool MalakiteBlenderProcessor::loadSample (int slot, const juce::File& file, juce::String& error)
{
    auto data = SampleData::loadFromFile (file, error);
    if (data == nullptr) return false;
    setSample (slot, std::move (data));
    return true;
}

void MalakiteBlenderProcessor::setSample (int slot, SamplePtr sample)
{
    jassert (slot == 0 || slot == 1);
    {
        const juce::SpinLock::ScopedLockType lock (sampleLock);
        if (slots[slot] != nullptr) graveyard.push_back (slots[slot]);
        slots[slot] = std::move (sample);
    }
    ++sampleGeneration;
    sendChangeMessage();
}

SamplePtr MalakiteBlenderProcessor::getSample (int slot) const
{
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    return slots[slot];
}

void MalakiteBlenderProcessor::timerCallback()
{
    // Free old samples once nothing but the graveyard refers to them. The audio
    // thread only ever acquires samples from `slots`, so this can't race.
    const juce::SpinLock::ScopedLockType lock (sampleLock);
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(),
                                     [] (const SamplePtr& p) { return p.use_count() <= 1; }),
                     graveyard.end());
}

//==============================================================================
std::unique_ptr<juce::XmlElement> MalakiteBlenderProcessor::createStateXml() const
{
    auto xml = std::make_unique<juce::XmlElement> ("MalakiteBlender");
    xml->setAttribute ("version", 1);
    xml->setAttribute ("presetName", presetName);

    auto state = const_cast<juce::AudioProcessorValueTreeState&> (apvts).copyState();
    xml->addChildElement (state.createXml().release());

    for (int i = 0; i < 2; ++i)
    {
        auto s = getSample (i);
        if (s == nullptr) continue;
        auto* e = xml->createNewChildElement ("Sample");
        e->setAttribute ("slot", i);
        e->setAttribute ("name", s->name);
        e->setAttribute ("path", s->sourcePath);
        e->addTextElement (s->encoded.toBase64Encoding());
    }
    return xml;
}

void MalakiteBlenderProcessor::restoreStateXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("MalakiteBlender")) return;

    presetName = xml.getStringAttribute ("presetName", "Init");

    if (auto* p = xml.getChildByName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*p));

    bool loaded[2] { false, false };
    for (auto* e : xml.getChildWithTagNameIterator ("Sample"))
    {
        const int slot = e->getIntAttribute ("slot", -1);
        if (slot < 0 || slot > 1) continue;

        juce::MemoryBlock mb;
        juce::String error;
        SamplePtr data;
        if (mb.fromBase64Encoding (e->getAllSubText().trim()))
            data = SampleData::loadFromEncoded (mb, e->getStringAttribute ("name"),
                                                e->getStringAttribute ("path"), error);

        // Fallback: re-read from disk if the embedded copy is missing
        if (data == nullptr)
        {
            juce::File f (e->getStringAttribute ("path"));
            if (f.existsAsFile()) data = SampleData::loadFromFile (f, error);
        }

        if (data != nullptr)
        {
            setSample (slot, data);
            loaded[slot] = true;
        }
    }
    for (int i = 0; i < 2; ++i)
        if (! loaded[i] && getSample (i) != nullptr) setSample (i, nullptr);

    sendChangeMessage();
}

void MalakiteBlenderProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    copyXmlToBinary (*createStateXml(), destData);
}

void MalakiteBlenderProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        restoreStateXml (*xml);
}

//==============================================================================
juce::File MalakiteBlenderProcessor::getPresetFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Malakite Blender").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

juce::Array<juce::File> MalakiteBlenderProcessor::listPresets() const
{
    auto files = getPresetFolder().findChildFiles (juce::File::findFiles, true,
                                                   juce::String ("*") + presetExtension);
    files.sort();
    return files;
}

bool MalakiteBlenderProcessor::savePreset (const juce::File& file)
{
    auto target = file.withFileExtension (presetExtension);
    presetName = target.getFileNameWithoutExtension();
    juce::MemoryBlock mb;
    getStateInformation (mb);
    if (! target.replaceWithData (mb.getData(), mb.getSize())) return false;
    presetFile = target;
    sendChangeMessage();
    return true;
}

bool MalakiteBlenderProcessor::loadPreset (const juce::File& file, juce::String& error)
{
    juce::MemoryBlock mb;
    if (! file.loadFileAsData (mb) || mb.getSize() == 0)
    {
        error = "Couldn't open " + file.getFileName();
        return false;
    }
    auto xml = getXmlFromBinary (mb.getData(), (int) mb.getSize());
    if (xml == nullptr || ! xml->hasTagName ("MalakiteBlender"))
    {
        error = file.getFileName() + " isn't a Blender preset.";
        return false;
    }
    restoreStateXml (*xml);
    presetName = file.getFileNameWithoutExtension();
    presetFile = file;
    sendChangeMessage();
    return true;
}

bool MalakiteBlenderProcessor::stepPreset (int delta, juce::String& error)
{
    auto files = listPresets();
    if (files.isEmpty())
    {
        error = "No presets yet. Hit SAVE to make one.";
        return false;
    }
    int idx = files.indexOf (presetFile);
    idx = idx < 0 ? (delta > 0 ? 0 : files.size() - 1)
                  : (idx + delta + files.size()) % files.size();
    return loadPreset (files[idx], error);
}

void MalakiteBlenderProcessor::initPreset()
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->getDefaultValue());
            rp->endChangeGesture();
        }
    setSample (0, nullptr);
    setSample (1, nullptr);
    presetName = "Init";
    presetFile = juce::File();
    sendChangeMessage();
}

//==============================================================================
bool MalakiteBlenderProcessor::renderBlend (juce::AudioBuffer<float>& out, double sampleRate)
{
    SampleView view;
    SamplePtr keep[2] { getSample (0), getSample (1) };
    view.slot[0] = keep[0].get();
    view.slot[1] = keep[1].get();
    if (view.slot[0] == nullptr && view.slot[1] == nullptr) return false;

    juce::Synthesiser offline;
    offline.addVoice (new FusionVoice (params, view, nullptr));
    offline.addSound (new FusionSound());
    offline.setCurrentPlaybackSampleRate (sampleRate);

    const int maxLen = (int) (sampleRate * 60.0);
    const int block = 512;
    juce::AudioBuffer<float> scratch (2, block);
    juce::Array<float> left, right;
    left.ensureStorageAllocated ((int) sampleRate * 4);
    right.ensureStorageAllocated ((int) sampleRate * 4);

    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, FusionVoice::rootNote, (juce::uint8) 127), 0);
    const float vol = juce::Decibels::decibelsToGain (params.volume->load(), -47.9f);

    for (int done = 0; done < maxLen; done += block)
    {
        scratch.clear();
        offline.renderNextBlock (scratch, midi, 0, block);
        midi.clear();
        for (int s = 0; s < block; ++s)
        {
            left.add (scratch.getSample (0, s) * vol);
            right.add (scratch.getSample (1, s) * vol);
        }
        if (! offline.getVoice (0)->isVoiceActive()) break;
    }

    // Trim trailing silence
    int len = left.size();
    while (len > 0 && std::abs (left[len - 1]) < 1.0e-5f && std::abs (right[len - 1]) < 1.0e-5f) --len;
    if (len == 0) return false;

    out.setSize (2, len);
    out.copyFrom (0, 0, left.getRawDataPointer(), len);
    out.copyFrom (1, 0, right.getRawDataPointer(), len);
    return true;
}

bool MalakiteBlenderProcessor::exportWav (const juce::File& file, juce::String& error)
{
    const double rate = getSampleRate() > 0 ? getSampleRate() : 48000.0;
    juce::AudioBuffer<float> audio;
    if (! renderBlend (audio, rate))
    {
        error = "Load a sample into at least one shard first.";
        return false;
    }

    auto target = file.withFileExtension (".wav");
    target.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream (target.createOutputStream());
    if (stream == nullptr)
    {
        error = "Couldn't write to " + target.getFullPathName();
        return false;
    }

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), rate, 2, 24, {}, 0));
    if (writer == nullptr)
    {
        error = "Couldn't create the WAV writer.";
        return false;
    }
    stream.release(); // writer owns it now
    writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    return true;
}

juce::AudioProcessorEditor* MalakiteBlenderProcessor::createEditor()
{
    return new MalakiteBlenderEditor (*this);
}

#ifndef MALAKITE_TEST_BUILD
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MalakiteBlenderProcessor();
}
#endif
