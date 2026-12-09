#include "SlotPanel.h"

using namespace juce;

//==============================================================================
Knob::Knob (AudioProcessorValueTreeState& state, const String& paramID, const String& l,
            Colour accent, bool bipolar)
    : label (l)
{
    param = state.getParameter (paramID);
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setColour (Slider::rotarySliderFillColourId, accent);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setMouseDragSensitivity (220);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);
    // Attach before setting the double-click reset so the attachment's range is in place
    slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    slider.addMouseListener (this, false);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (16);
    slider.setBounds (r);
}

void Knob::paint (Graphics& g)
{
    // Name normally; the live value while you hover or turn it
    const bool hot = slider.isMouseOverOrDragging();
    g.setFont (Theme::font (10.5f, ! hot));
    g.setColour (hot ? Theme::text : Theme::textDim);
    g.drawText (hot ? param->getCurrentValueAsText() : label, getLocalBounds().removeFromTop (16),
                Justification::centred);
}

//==============================================================================
WaveformView::WaveformView (MalakiteBlenderProcessor& p, int s, Colour a)
    : proc (p), slot (s), accent (a)
{
    setRepaintsOnMouseActivity (true);
}

bool WaveformView::isAudioFile (const String& path)
{
    return File (path).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
}

void WaveformView::setSample (SamplePtr s)
{
    sample = std::move (s);
    cache = {};
    repaint();
}

void WaveformView::setPlayhead (float p)
{
    if (std::abs (p - playhead) > 0.0005f || (p < 0) != (playhead < 0))
    {
        playhead = p;
        repaint();
    }
}

RangedAudioParameter* WaveformView::markerParam (int which) const
{
    return proc.apvts.getParameter (ParamID::slot (slot, which == 0 ? ParamID::start : ParamID::end));
}

Rectangle<float> WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().reduced (10.0f, 8.0f);
}

float WaveformView::markerX (int which) const
{
    auto a = waveArea();
    return a.getX() + a.getWidth() * markerParam (which)->getValue();
}

void WaveformView::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    auto frame = Theme::chamfer (bounds, 12.0f);

    g.setColour (Colour (0xff050a05));
    g.fillPath (frame);

    g.setColour (Theme::line.withAlpha (0.6f));
    g.drawHorizontalLine ((int) bounds.getCentreY(), bounds.getX() + 12, bounds.getRight() - 12);

    if (sample == nullptr)
    {
        g.setColour (dragHover ? accent : Theme::textDim);
        g.setFont (Theme::font (13.0f));
        g.drawText (dragHover ? "RELEASE TO LOAD" : "DROP A SAMPLE",
                    getLocalBounds(), Justification::centred);
    }
    else
    {
        const float sp = markerParam (0)->getValue(), ep = markerParam (1)->getValue();
        if (cache.isNull() || ! juce::exactlyEqual (cachedStart, sp) || ! juce::exactlyEqual (cachedEnd, ep))
        {
            const float scale = 2.0f;
            cache = Image (Image::ARGB, roundToInt (getWidth() * scale), roundToInt (getHeight() * scale), true);
            Graphics cg (cache);
            cg.addTransform (AffineTransform::scale (scale));

            auto a = waveArea();
            const int n = SampleData::kNumPeaks;
            float maxPeak = 0.001f;
            for (auto v : sample->peaks) maxPeak = jmax (maxPeak, std::abs (v));
            const float norm = 0.95f / maxPeak;

            Path wave;
            for (int i = 0; i < n; ++i)
            {
                const float x = a.getX() + a.getWidth() * (float) i / (float) (n - 1);
                const float y = a.getCentreY() - sample->peaks[(size_t) i * 2 + 1] * norm * a.getHeight() * 0.5f;
                if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
            }
            for (int i = n - 1; i >= 0; --i)
            {
                const float x = a.getX() + a.getWidth() * (float) i / (float) (n - 1);
                const float y = a.getCentreY() - sample->peaks[(size_t) i * 2] * norm * a.getHeight() * 0.5f;
                wave.lineTo (x, y);
            }
            wave.closeSubPath();

            Theme::glow (cg, wave, accent.withAlpha (0.55f), 10);
            ColourGradient grad (accent.brighter (0.4f), 0, a.getY(), accent.darker (0.6f), 0, a.getCentreY(), true);
            cg.setGradientFill (grad);
            cg.fillPath (wave);

            // Dim trimmed-off regions
            const float sx = a.getX() + a.getWidth() * jmin (sp, ep);
            const float ex = a.getX() + a.getWidth() * jmax (sp, ep);
            cg.setColour (Colours::black.withAlpha (0.72f));
            cg.fillRect (Rectangle<float> (0, 0, sx, (float) getHeight()));
            cg.fillRect (Rectangle<float> (ex, 0, (float) getWidth() - ex, (float) getHeight()));

            cachedStart = sp;
            cachedEnd = ep;
        }

        {
            Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (frame);
            g.drawImage (cache, getLocalBounds().toFloat());
        }

        // Start / end markers with crystal flags
        for (int m = 0; m < 2; ++m)
        {
            const float x = markerX (m);
            const bool active = hovering == m || dragging == m;
            g.setColour (active ? Theme::text : accent);
            g.drawLine (x, bounds.getY() + 4, x, bounds.getBottom() - 4, active ? 2.0f : 1.4f);
            Path flag;
            const float dir = m == 0 ? 1.0f : -1.0f;
            const float fy = m == 0 ? bounds.getY() + 4 : bounds.getBottom() - 4;
            const float fdy = m == 0 ? 1.0f : -1.0f;
            flag.addTriangle (x, fy, x + dir * 9.0f, fy + fdy * 6.0f, x, fy + fdy * 12.0f);
            g.fillPath (flag);
        }

        if (playhead >= 0.0f)
        {
            auto a = waveArea();
            const float x = a.getX() + a.getWidth() * playhead;
            g.setColour (Colours::white.withAlpha (0.85f));
            g.drawVerticalLine ((int) x, bounds.getY() + 3, bounds.getBottom() - 3);
        }
    }

    if (sample != nullptr)
    {
        g.setFont (Theme::font (11.0f, false));
        g.setColour (Theme::text.withAlpha (0.75f));
        g.drawFittedText (sample->name, getLocalBounds().reduced (22, 10).removeFromBottom (14),
                          Justification::bottomRight, 1);
    }

    if (dragHover) Theme::glow (g, frame, accent.withAlpha (0.8f), 14);
    g.setColour (accent.withAlpha (dragHover || isMouseOver (true) ? 0.9f : 0.45f));
    g.strokePath (frame, PathStrokeType (1.0f));
}

void WaveformView::mouseMove (const MouseEvent& e)
{
    int h = -1;
    if (sample != nullptr)
        for (int m = 0; m < 2; ++m)
            if (std::abs ((float) e.x - markerX (m)) < 7.0f) h = m;
    if (h != hovering)
    {
        hovering = h;
        setMouseCursor (h >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void WaveformView::mouseDown (const MouseEvent& e)
{
    if (sample == nullptr) return;
    mouseMove (e);
    if (hovering < 0)
    {
        // Grab whichever marker is closer
        hovering = std::abs ((float) e.x - markerX (0)) < std::abs ((float) e.x - markerX (1)) ? 0 : 1;
    }
    dragging = hovering;
    markerParam (dragging)->beginChangeGesture();
    mouseDrag (e);
}

void WaveformView::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    auto a = waveArea();
    float v = jlimit (0.0f, 1.0f, ((float) e.x - a.getX()) / a.getWidth());
    // Keep start before end
    if (dragging == 0) v = jmin (v, markerParam (1)->getValue() - 0.002f);
    else               v = jmax (v, markerParam (0)->getValue() + 0.002f);
    markerParam (dragging)->setValueNotifyingHost (jlimit (0.0f, 1.0f, v));
    repaint();
}

void WaveformView::mouseUp (const MouseEvent&)
{
    if (dragging >= 0) markerParam (dragging)->endChangeGesture();
    dragging = -1;
}

void WaveformView::mouseDoubleClick (const MouseEvent&)
{
    if (onRequestLoad) onRequestLoad();
}

bool WaveformView::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files) if (isAudioFile (f)) return true;
    return false;
}

void WaveformView::filesDropped (const StringArray& files, int, int)
{
    dragHover = false;
    for (auto& f : files)
        if (isAudioFile (f))
        {
            if (onFileDropped) onFileDropped (File (f));
            break;
        }
    repaint();
}

//==============================================================================
SlotPanel::SlotPanel (MalakiteBlenderProcessor& p, int s)
    : proc (p), slot (s),
      accent (s == 0 ? Theme::lime : Theme::emerald),
      waveform (p, s, accent),
      gain  (p.apvts, ParamID::slot (s, ParamID::gain),  "GAIN",  accent),
      cut   (p.apvts, ParamID::slot (s, ParamID::cut),   "CUT",   accent, true),
      pitch (p.apvts, ParamID::slot (s, ParamID::pitch), "PITCH", accent, true),
      fine  (p.apvts, ParamID::slot (s, ParamID::fine),  "FINE",  accent, true),
      start (p.apvts, ParamID::slot (s, ParamID::start), "START", accent),
      end   (p.apvts, ParamID::slot (s, ParamID::end),   "END",   accent)
{
    addAndMakeVisible (waveform);
    waveform.onFileDropped = [this] (const File& f) { loadFile (f); };
    waveform.onRequestLoad = [this] { openLoadDialog(); };

    for (auto* b : { &loadButton, &clearButton })
    {
        b->setColour (TextButton::textColourOnId, accent);
        addAndMakeVisible (b);
    }
    loadButton.onClick = [this] { openLoadDialog(); };
    clearButton.onClick = [this] { proc.setSample (slot, nullptr); };

    for (auto* b : { &reverseButton, &soloButton })
    {
        b->setColour (ToggleButton::tickColourId, accent);
        addAndMakeVisible (b);
    }
    reverseAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, ParamID::slot (slot, ParamID::reverse), reverseButton);
    soloAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, ParamID::slot (slot, ParamID::solo), soloButton);

    for (auto* k : { &gain, &cut, &pitch, &fine, &start, &end })
        addAndMakeVisible (k);

    proc.apvts.addParameterListener (ParamID::slot (slot, ParamID::start), this);
    proc.apvts.addParameterListener (ParamID::slot (slot, ParamID::end), this);

    gain.slider.setTooltip ("Shard volume");
    cut.slider.setTooltip ("Left: low-pass sweep. Right: high-pass sweep. Centre: off.");
    pitch.slider.setTooltip ("Transpose in semitones");
    fine.slider.setTooltip ("Fine tune in cents");
    start.slider.setTooltip ("Sample start point (or drag the marker)");
    end.slider.setTooltip ("Sample end point (or drag the marker)");
    reverseButton.setTooltip ("Play this shard backwards");
    soloButton.setTooltip ("Hear only this shard");

    refreshSample();
}

SlotPanel::~SlotPanel()
{
    proc.apvts.removeParameterListener (ParamID::slot (slot, ParamID::start), this);
    proc.apvts.removeParameterListener (ParamID::slot (slot, ParamID::end), this);
}

void SlotPanel::parameterChanged (const String&, float)
{
    MessageManager::callAsync ([safe = Component::SafePointer<WaveformView> (&waveform)] {
        if (safe != nullptr) safe->repaint();
    });
}

void SlotPanel::refreshSample()
{
    auto s = proc.getSample (slot);
    sampleName = s != nullptr ? s->name : String ("EMPTY");
    clearButton.setEnabled (s != nullptr);
    waveform.setSample (s);
    repaint();
}

void SlotPanel::openLoadDialog()
{
    auto startDir = File::getSpecialLocation (File::userMusicDirectory);
    if (auto s = proc.getSample (slot); s != nullptr && File (s->sourcePath).existsAsFile())
        startDir = File (s->sourcePath).getParentDirectory();

    chooser = std::make_unique<FileChooser> ("Load a sample into Shard " + String (slot == 0 ? "A" : "B"),
                                             startDir, "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc) {
                              auto f = fc.getResult();
                              if (f.existsAsFile()) loadFile (f);
                          });
}

void SlotPanel::loadFile (const File& f)
{
    String error;
    if (! proc.loadSample (slot, f, error))
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Couldn't load sample", error);
}

void SlotPanel::paint (Graphics& g)
{
    // Title only: no box, keeps the face clean
    auto head = getLocalBounds().removeFromTop (22).toFloat();
    Path gem;
    const float gx = head.getX() + 6, gy = head.getCentreY();
    gem.startNewSubPath (gx, gy - 7);
    gem.lineTo (gx + 5, gy - 2);
    gem.lineTo (gx + 3, gy + 7);
    gem.lineTo (gx - 3, gy + 7);
    gem.lineTo (gx - 5, gy - 2);
    gem.closeSubPath();
    Theme::glow (g, gem, accent, 6);
    g.setColour (accent);
    g.fillPath (gem);

    g.setFont (Theme::titleFont (13.0f));
    g.drawText (slot == 0 ? "SHARD A" : "SHARD B", head.withTrimmedLeft (18), Justification::centredLeft);
}

void SlotPanel::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop (22);
    // LOAD  CLEAR  REV  SOLO as quiet text buttons on the title line
    for (auto* b : std::initializer_list<Component*> { &soloButton, &reverseButton, &clearButton, &loadButton })
        b->setBounds (head.removeFromRight (b == &clearButton || b == &loadButton ? 50 : 42));

    r.removeFromTop (6);
    waveform.setBounds (r.removeFromTop (150));
    r.removeFromTop (12);
    auto knobs = r.removeFromTop (84);
    const int kw = knobs.getWidth() / 6;
    for (auto* k : { &gain, &cut, &pitch, &fine, &start, &end })
        k->setBounds (knobs.removeFromLeft (kw));
}
