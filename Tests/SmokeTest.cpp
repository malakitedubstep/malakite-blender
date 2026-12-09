// Headless smoke test: loads samples, plays notes, checks blend/solo, state round-trip,
// preset save/load, WAV export, and renders a screenshot of the editor.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

using namespace juce;

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::cout << "FAIL: " #cond " (line " << __LINE__ << ")\n"; } \
                         else std::cout << "ok:   " #cond "\n"; } while (0)

static AudioBuffer<float> makeGrowl (double sr, float seconds)
{
    AudioBuffer<float> b (2, (int) (sr * seconds));
    double ph = 0, lfo = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float env = std::exp (-1.5f * (float) i / (float) sr);
        const float wob = 0.5f + 0.5f * (float) std::sin (lfo);
        const float saw = (float) (2.0 * ph - 1.0);
        b.setSample (0, i, 0.7f * env * saw * (0.3f + 0.7f * wob));
        b.setSample (1, i, 0.7f * env * saw * (0.3f + 0.7f * (1.0f - wob)));
        ph += 55.0 / sr; ph -= std::floor (ph);
        lfo += MathConstants<double>::twoPi * 4.0 / sr;
    }
    return b;
}

static AudioBuffer<float> makeImpact (double sr, float seconds)
{
    AudioBuffer<float> b (1, (int) (sr * seconds));
    Random r (42);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float t = (float) i / (float) sr;
        b.setSample (0, i, std::exp (-6.0f * t) * (0.6f * std::sin (MathConstants<float>::twoPi * 50.0f * t * (1.0f + std::exp (-30.0f * t) * 3.0f))
                                                  + 0.3f * (r.nextFloat() * 2 - 1) * std::exp (-25.0f * t)));
    }
    return b;
}

static float playNote (MalakiteBlenderProcessor& p, int note, int blocks = 40)
{
    const int bs = 256;
    AudioBuffer<float> buf (2, bs);
    float peak = 0;
    for (int i = 0; i < blocks; ++i)
    {
        MidiBuffer midi;
        if (i == 0) midi.addEvent (MidiMessage::noteOn (1, note, (uint8) 110), 0);
        if (i == blocks - 1) midi.addEvent (MidiMessage::noteOff (1, note), 0);
        p.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
        {
            peak = jmax (peak, buf.getMagnitude (ch, 0, bs));
            for (int s = 0; s < bs; ++s)
                if (! std::isfinite (buf.getSample (ch, s))) return -1.0f;
        }
    }
    // let release finish
    for (int i = 0; i < 400; ++i) { MidiBuffer m; p.processBlock (buf, m); }
    return peak;
}

static void setParam (MalakiteBlenderProcessor& p, const String& id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const double sr = 48000.0;
    auto tmp = File::getSpecialLocation (File::tempDirectory).getChildFile ("malakite_blender_test");
    tmp.deleteRecursively();
    tmp.createDirectory();

    // Write test samples to disk so we exercise the real file loader
    auto writeWav = [&] (const AudioBuffer<float>& b, const String& name) {
        auto f = tmp.getChildFile (name);
        WavAudioFormat wav;
        std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (f.createOutputStream().release(), sr,
                                                                   (unsigned) b.getNumChannels(), 24, {}, 0));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        return f;
    };
    auto growlFile  = writeWav (makeGrowl (sr, 1.5f), "Growl Bass.wav");
    auto impactFile = writeWav (makeImpact (sr, 1.0f), "Sub Impact.wav");

    MalakiteBlenderProcessor proc;
    proc.setPlayConfigDetails (0, 2, sr, 256);
    proc.prepareToPlay (sr, 256);

    CHECK (playNote (proc, 60) == 0.0f); // nothing loaded -> silence

    String err;
    CHECK (proc.loadSample (0, growlFile, err));
    CHECK (proc.loadSample (1, impactFile, err));
    CHECK (! proc.loadSample (0, tmp.getChildFile ("missing.wav"), err));
    CHECK (proc.getSample (0)->name == "Growl Bass");
    CHECK (proc.getSample (1)->getNumChannels() == 1);
    CHECK (proc.getSample (0)->encoded.getSize() > 1000);

    const float both = playNote (proc, 60);
    std::cout << "  peak (blend 50%) = " << both << "\n";
    CHECK (both > 0.05f && both < 4.0f);

    // Blend fully to A with only B loaded -> silent
    proc.setSample (0, nullptr);
    setParam (proc, ParamID::blend, 0.0f);
    CHECK (playNote (proc, 60) < 1.0e-4f);
    setParam (proc, ParamID::blend, 1.0f);
    CHECK (playNote (proc, 60) > 0.05f);
    CHECK (proc.loadSample (0, growlFile, err));

    // Solo A wins over blend=1 (which would otherwise be all B)
    setParam (proc, ParamID::slot (0, ParamID::solo), 1.0f);
    CHECK (playNote (proc, 60) > 0.05f);
    setParam (proc, ParamID::slot (0, ParamID::solo), 0.0f);
    setParam (proc, ParamID::blend, 0.5f);

    // Every knob at an extreme stays finite and makes sound
    for (int s = 0; s < 2; ++s)
    {
        setParam (proc, ParamID::slot (s, ParamID::pitch), 24.0f);
        setParam (proc, ParamID::slot (s, ParamID::fine), -100.0f);
        setParam (proc, ParamID::slot (s, ParamID::cut), -0.8f);
        setParam (proc, ParamID::slot (s, ParamID::start), 0.2f);
        setParam (proc, ParamID::slot (s, ParamID::end), 0.6f);
        setParam (proc, ParamID::slot (s, ParamID::reverse), 1.0f);
    }
    const float extreme = playNote (proc, 84);
    std::cout << "  peak (extremes) = " << extreme << "\n";
    CHECK (extreme > 0.0f);
    setParam (proc, ParamID::slot (1, ParamID::cut), 0.9f);
    CHECK (playNote (proc, 30) >= 0.0f);

    // Chord: polyphony
    {
        AudioBuffer<float> buf (2, 256);
        MidiBuffer midi;
        for (int n : { 48, 52, 55, 60, 64, 67, 72, 76, 79, 84, 88, 91, 96, 100 })
            midi.addEvent (MidiMessage::noteOn (1, n, (uint8) 100), 0);
        proc.processBlock (buf, midi);
        bool finite = true;
        for (int s = 0; s < 256; ++s) finite &= std::isfinite (buf.getSample (0, s));
        CHECK (finite);
        MidiBuffer off;
        off.addEvent (MidiMessage::allNotesOff (1), 0);
        proc.processBlock (buf, off);
        proc.keyboardState.allNotesOff (0);
        for (int i = 0; i < 600; ++i) { MidiBuffer m; proc.processBlock (buf, m); }
    }

    // State round trip into a fresh instance
    MemoryBlock state;
    proc.getStateInformation (state);
    std::cout << "  state size = " << (int) state.getSize() << " bytes\n";
    {
        MalakiteBlenderProcessor other;
        other.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (other.getSample (0) != nullptr && other.getSample (1) != nullptr);
        CHECK (other.getSample (0)->getNumSamples() == proc.getSample (0)->getNumSamples());
        CHECK (other.getSample (1)->name == "Sub Impact");
        CHECK (std::abs (other.apvts.getRawParameterValue (ParamID::slot (0, ParamID::pitch))->load() - 24.0f) < 0.01f);
        CHECK (other.apvts.getRawParameterValue (ParamID::slot (1, ParamID::reverse))->load() > 0.5f);
        // Embedded audio must survive even if the original files vanish
        const float a = proc.getSample (0)->audio.getSample (0, 1000);
        const float b = other.getSample (0)->audio.getSample (0, 1000);
        CHECK (std::abs (a - b) < 1.0e-4f);
    }

    // Preset save / load
    auto presetFile = tmp.getChildFile ("Chug Blend.mblend");
    CHECK (proc.savePreset (presetFile));
    CHECK (proc.getPresetName() == "Chug Blend");
    proc.initPreset();
    CHECK (proc.getSample (0) == nullptr && proc.getSample (1) == nullptr);
    CHECK (proc.apvts.getRawParameterValue (ParamID::slot (0, ParamID::pitch))->load() == 0.0f);
    CHECK (proc.loadPreset (presetFile, err));
    CHECK (proc.getSample (0) != nullptr);
    CHECK (proc.apvts.getRawParameterValue (ParamID::slot (0, ParamID::pitch))->load() == 24.0f);
    CHECK (! proc.loadPreset (growlFile, err));

    // Export WAV of a neutral blend
    for (int s = 0; s < 2; ++s)
        for (auto id : { ParamID::pitch, ParamID::fine, ParamID::cut, ParamID::start, ParamID::reverse })
            setParam (proc, ParamID::slot (s, id), 0.0f);
    setParam (proc, ParamID::slot (0, ParamID::end), 1.0f);
    setParam (proc, ParamID::slot (1, ParamID::end), 1.0f);
    auto exportFile = tmp.getChildFile ("export.wav");
    CHECK (proc.exportWav (exportFile, err));
    {
        AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (exportFile));
        CHECK (r != nullptr);
        if (r != nullptr)
        {
            std::cout << "  export: " << r->lengthInSamples << " samples, " << r->numChannels << " ch\n";
            CHECK (std::abs ((double) r->lengthInSamples / sr - 1.5) < 0.05); // longest shard = 1.5 s
        }
    }

    // Editor screenshot
    {
        MessageManager::getInstance()->setCurrentThreadAsMessageThread();
        setParam (proc, ParamID::blend, 0.35f);
        setParam (proc, ParamID::slot (0, ParamID::start), 0.05f);
        setParam (proc, ParamID::slot (0, ParamID::end), 0.82f);
        setParam (proc, ParamID::slot (0, ParamID::cut), -0.35f);
        setParam (proc, ParamID::slot (1, ParamID::pitch), -5.0f);
        setParam (proc, ParamID::slot (1, ParamID::gain), -3.0f);
        std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
        ed->setSize (MalakiteBlenderEditor::baseWidth, MalakiteBlenderEditor::baseHeight);
        proc.playheads.position[0].store (0.4f);
        proc.keyboardState.noteOn (1, 60, 1.0f);
        proc.outputLevel.store (0.5f);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto out = File (argc > 1 ? String (argv[1]) : tmp.getChildFile ("screenshot.png").getFullPathName());
        out.deleteFile();
        FileOutputStream os (out);
        PNGImageFormat().writeImageToStream (img, os);
        std::cout << "  screenshot -> " << out.getFullPathName() << "\n";
        CHECK (img.isValid());

        // Resize path
        ed->setSize (MalakiteBlenderEditor::baseWidth * 3 / 4, MalakiteBlenderEditor::baseHeight * 3 / 4);
        CHECK (ed->getWidth() > 0);
    }

    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\nTESTS FAILED: ") ;
    if (failures) std::cout << failures << "\n";
    return failures == 0 ? 0 : 1;
}
