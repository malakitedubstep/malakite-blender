#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

namespace Layout
{
    constexpr int menuH = 24;
    constexpr int headerY = menuH, headerH = 130;
    const Rectangle<int> menu { 0, 0, 1040, menuH };
    const Rectangle<int> slotA { 28, 172, 376, 300 };
    const Rectangle<int> slotB { 636, 172, 376, 300 };
    const Rectangle<int> centre { 420, 172, 200, 300 };
    const Rectangle<int> keys { 0, 462, 1040, 34 };
}

//==============================================================================
void FusionCrystal::setState (float b, float l, bool sa, bool sb)
{
    if (std::abs (b - blend) > 0.001f || std::abs (l - level) > 0.01f || sa != soloA || sb != soloB)
    {
        blend = b; level = l; soloA = sa; soloB = sb;
        repaint();
    }
}

void FusionCrystal::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (24.0f, 6.0f);
    const float cx = r.getCentreX(), top = r.getY(), bot = r.getBottom(), w = r.getWidth(), h = r.getHeight();

    float wA = std::cos (blend * MathConstants<float>::halfPi);
    float wB = std::sin (blend * MathConstants<float>::halfPi);
    if (soloA != soloB) { wA = soloA ? 1.0f : 0.0f; wB = soloB ? 1.0f : 0.0f; }
    const float pulse = jlimit (0.0f, 1.0f, level * 1.5f);

    // Outline points of a tall, slightly asymmetric crystal
    const Point<float> pTop (cx, top), pBot (cx, bot),
        uL (cx - w * 0.46f, top + h * 0.30f), uR (cx + w * 0.46f, top + h * 0.26f),
        lL (cx - w * 0.36f, top + h * 0.80f), lR (cx + w * 0.38f, top + h * 0.78f),
        coreT (cx, top + h * 0.22f), coreB (cx, top + h * 0.70f);

    Path outline;
    outline.startNewSubPath (pTop);
    outline.lineTo (uR); outline.lineTo (lR); outline.lineTo (pBot);
    outline.lineTo (lL); outline.lineTo (uL); outline.closeSubPath();

    auto glowCol = Theme::lime.interpolatedWith (Theme::emerald, blend);
    Theme::glow (g, outline, glowCol.withAlpha (0.35f + 0.5f * pulse), 18 + (int) (pulse * 16));
    g.setColour (Colour (0xff040804));
    g.fillPath (outline);

    auto facet = [&] (Point<float> a, Point<float> b, Point<float> c, Colour col, float alpha) {
        Path p; p.addTriangle (a, b, c);
        g.setColour (col.withAlpha (jlimit (0.0f, 1.0f, alpha)));
        g.fillPath (p);
    };

    // Left half = Shard A (lime), right half = Shard B (emerald)
    const float base = 0.10f, span = 0.75f, boost = 0.15f * pulse;
    facet (pTop, uL, coreT, Theme::lime, base + span * wA * 0.85f + boost);
    facet (uL, coreT, coreB, Theme::lime, base + span * wA * 0.55f + boost);
    facet (uL, lL, coreB, Theme::lime, base + span * wA * 0.40f + boost);
    facet (lL, coreB, pBot, Theme::lime, base + span * wA * 0.65f + boost);

    facet (pTop, uR, coreT, Theme::emerald, base + span * wB * 0.65f + boost);
    facet (uR, coreT, coreB, Theme::emerald, base + span * wB * 0.90f + boost);
    facet (uR, lR, coreB, Theme::emerald, base + span * wB * 0.50f + boost);
    facet (lR, coreB, pBot, Theme::emerald, base + span * wB * 0.35f + boost);

    // Facet edges
    g.setColour (Colours::black.withAlpha (0.55f));
    for (auto [a, b] : { std::pair { pTop, coreT }, { coreT, coreB }, { coreB, pBot }, { uL, coreT },
                         { uR, coreT }, { uL, coreB }, { uR, coreB }, { lL, coreB }, { lR, coreB } })
        g.drawLine ({ a, b }, 1.2f);

    g.setColour (glowCol.brighter (0.5f).withAlpha (0.9f));
    g.strokePath (outline, PathStrokeType (1.6f));

    // Highlight sparkle at the top
    g.setColour (Colours::white.withAlpha (0.35f + 0.4f * pulse));
    g.drawLine (cx - 1, top + 6, uL.x + 10, uL.y - 4, 1.0f);

    // A / B tags
    g.setFont (Theme::titleFont (13.0f));
    g.setColour (Theme::lime.withAlpha (0.4f + 0.6f * wA));
    g.drawText ("A", Rectangle<float> (0, uL.y - 8, 20, 16), Justification::centred);
    g.setColour (Theme::emerald.withAlpha (0.4f + 0.6f * wB));
    g.drawText ("B", Rectangle<float> ((float) getWidth() - 20, uR.y - 8, 20, 16), Justification::centred);
}

//==============================================================================
MalakiteBlenderEditor::MalakiteBlenderEditor (MalakiteBlenderProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      slotA (p, 0), slotB (p, 1),
      attack  (p.apvts, ParamID::attack,  "ATTACK",  Theme::neon),
      release (p.apvts, ParamID::release, "RELEASE", Theme::neon),
      volume  (p.apvts, ParamID::volume,  "VOLUME",  Theme::neon),
      keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    logo = ImageCache::getFromMemory (BinaryData::header_blender_jpg, BinaryData::header_blender_jpgSize);

    addAndMakeVisible (content);
    content.painter = [this] (Graphics& g) { paintBackground (g); };

    for (auto* c : std::initializer_list<Component*> { &slotA, &slotB, &crystal, &blendSlider,
                                                       &attack, &release, &volume, &keyboard })
        content.addAndMakeVisible (c);

    blendSlider.setSliderStyle (Slider::LinearHorizontal);
    blendSlider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    blendSlider.setTooltip ("Blend between Shard A and Shard B (equal-power)");
    blendAttach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, ParamID::blend, blendSlider);
    blendSlider.setDoubleClickReturnValue (true, 0.5);
    blendSlider.onValueChange = [this] { content.repaint (Layout::centre); };

    for (auto* b : { &initButton, &prevButton, &nextButton, &presetButton, &saveButton, &loadButton, &exportButton })
    {
        b->setColour (TextButton::textColourOffId, Theme::text);
        content.addAndMakeVisible (b);
    }
    for (auto* b : { &prevButton, &nextButton })
        b->setColour (TextButton::textColourOnId, Theme::neon);
    presetButton.getProperties().set ("boxed", true);
    initButton.setTooltip ("Reset everything");
    exportButton.setTooltip ("Render one C3 hit of the current blend to a WAV file");
    presetButton.setTooltip ("Browse presets");

    initButton.onClick   = [this] { proc.initPreset(); };
    prevButton.onClick   = [this] { String e; if (! proc.stepPreset (-1, e)) showError ("Presets", e); };
    nextButton.onClick   = [this] { String e; if (! proc.stepPreset (+1, e)) showError ("Presets", e); };
    presetButton.onClick = [this] { showPresetMenu(); };
    saveButton.onClick   = [this] { savePresetDialog(); };
    loadButton.onClick   = [this] { loadPresetDialog(); };
    exportButton.onClick = [this] { exportDialog(); };

    // Slim full-range strip (88 keys), no scroll buttons or labels
    keyboard.setAvailableRange (21, 108);
    keyboard.setLowestVisibleKey (21);
    keyboard.setKeyWidth ((float) Layout::keys.getWidth() / 52.0f);
    keyboard.setBlackNoteLengthProportion (0.62f);
    keyboard.setOctaveForMiddleC (3); // Ableton naming: MIDI 60 = C3
    keyboard.setScrollButtonsVisible (false);

    proc.addChangeListener (this);
    changeListenerCallback (nullptr);

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);

    startTimerHz (30);
}

MalakiteBlenderEditor::~MalakiteBlenderEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void MalakiteBlenderEditor::changeListenerCallback (ChangeBroadcaster*)
{
    slotA.refreshSample();
    slotB.refreshSample();
    presetButton.setButtonText (proc.getPresetName());
}

void MalakiteBlenderEditor::timerCallback()
{
    slotA.setPlayhead (proc.playheads.position[0].load());
    slotB.setPlayhead (proc.playheads.position[1].load());

    if (blendSlider.isMouseOverOrDragging() != blendHot)
    {
        blendHot = ! blendHot;
        content.repaint (Layout::centre);
    }

    const float lvl = proc.outputLevel.load();
    proc.outputLevel.store (lvl * 0.85f); // decay when audio stops
    crystal.setState ((float) blendSlider.getValue(), lvl,
                      proc.apvts.getRawParameterValue (ParamID::slot (0, ParamID::solo))->load() > 0.5f,
                      proc.apvts.getRawParameterValue (ParamID::slot (1, ParamID::solo))->load() > 0.5f);
}

void MalakiteBlenderEditor::paint (Graphics& g)
{
    g.fillAll (Theme::bg);
}

void MalakiteBlenderEditor::paintBackground (Graphics& g)
{
    if (backdrop.isNull())
    {
        backdrop = Image (Image::RGB, baseWidth * 2, baseHeight * 2, true);
        Graphics bg (backdrop);
        bg.addTransform (AffineTransform::scale (2.0f));
        bg.fillAll (Theme::bg);

        // One soft toxic glow behind the centre crystal
        const float gx = (float) Layout::centre.getCentreX(), gy = (float) Layout::centre.getY() + 70.0f;
        ColourGradient cg (Theme::neon.withAlpha (0.10f), gx, gy, Theme::neon.withAlpha (0.0f), gx + 320.0f, gy, true);
        bg.setGradientFill (cg);
        bg.fillEllipse (gx - 320.0f, gy - 320.0f, 640.0f, 640.0f);

        // Header art
        if (logo.isValid())
        {
            bg.setColour (Colours::black); // reset fill so the image draws at full opacity
            const float dstAspect = (float) baseWidth / Layout::headerH;
            const int srcH = jmin (logo.getHeight(), roundToInt (logo.getWidth() / dstAspect));
            const int srcY = (logo.getHeight() - srcH) / 2;
            bg.drawImage (logo, 0, Layout::headerY, baseWidth, Layout::headerH, 0, srcY, logo.getWidth(), srcH);
        }

        // Thin neon seams under the header and above the keys
        auto seam = [&] (float y) {
            ColourGradient sg (Theme::neon.withAlpha (0.0f), 0, 0, Theme::neon.withAlpha (0.0f), (float) baseWidth, 0, false);
            sg.addColour (0.5, Theme::neon.withAlpha (0.9f));
            bg.setGradientFill (sg);
            bg.fillRect (0.0f, y, (float) baseWidth, 1.0f);
        };
        seam ((float) (Layout::headerY + Layout::headerH));
        seam ((float) Layout::keys.getY() - 1.0f);
    }

    g.drawImage (backdrop, Rectangle<float> (0, 0, (float) baseWidth, (float) baseHeight));

    // BLEND label, which shows the mix while you touch the rail
    auto c = Layout::centre.toFloat();
    const bool hot = blendSlider.isMouseOverOrDragging();
    const int b = roundToInt (blendSlider.getValue() * 100.0);
    g.setFont (hot ? Theme::font (11.0f) : Theme::titleFont (12.0f));
    g.setColour (hot ? Theme::text : Theme::text.withAlpha (0.8f));
    g.drawText (hot ? "A " + String (100 - b) + "  :  B " + String (b) : String ("BLEND"),
                Rectangle<float> (c.getX(), c.getY() + 131, c.getWidth(), 16), Justification::centred);
}

void MalakiteBlenderEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.setTransform (AffineTransform::scale (scale));

    slotA.setBounds (Layout::slotA);
    slotB.setBounds (Layout::slotB);

    auto c = Layout::centre;
    crystal.setBounds (c.getX(), c.getY(), c.getWidth(), 128);
    blendSlider.setBounds (c.getX() + 24, c.getY() + 148, c.getWidth() - 48, 24);

    auto presetRow = Rectangle<int> (c.getX() + 10, c.getY() + 180, c.getWidth() - 20, 22);
    prevButton.setBounds (presetRow.removeFromLeft (22));
    nextButton.setBounds (presetRow.removeFromRight (22));
    presetButton.setBounds (presetRow.reduced (4, 0));

    auto knobs = Rectangle<int> (c.getX(), c.getY() + 212, c.getWidth(), 62);
    const int kw = knobs.getWidth() / 3;
    attack.setBounds (knobs.removeFromLeft (kw));
    release.setBounds (knobs.removeFromLeft (kw));
    volume.setBounds (knobs);

    // Small text menu across the top
    auto menu = Rectangle<int> (0, 0, 4 * 74, Layout::menuH).withCentre (Layout::menu.getCentre());
    for (auto* b : { &saveButton, &loadButton, &exportButton, &initButton })
        b->setBounds (menu.removeFromLeft (74));

    keyboard.setBounds (Layout::keys);
}

//==============================================================================
void MalakiteBlenderEditor::showError (const String& title, const String& msg)
{
    AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, title, msg);
}

void MalakiteBlenderEditor::showPresetMenu()
{
    PopupMenu m;
    auto files = proc.listPresets();
    m.addSectionHeader ("PRESETS");
    if (files.isEmpty())
        m.addItem (-1, "(none yet - hit SAVE)", false);
    for (int i = 0; i < files.size(); ++i)
        m.addItem (i + 1, files[i].getFileNameWithoutExtension(), true, files[i] == proc.getPresetFile());
    m.addSeparator();
    m.addItem (10000, "Open presets folder");

    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetButton),
                     [this, files] (int r) {
                         if (r == 10000) { MalakiteBlenderProcessor::getPresetFolder().startAsProcess(); return; }
                         if (r > 0 && r <= files.size())
                         {
                             String e;
                             if (! proc.loadPreset (files[r - 1], e)) showError ("Presets", e);
                         }
                     });
}

void MalakiteBlenderEditor::savePresetDialog()
{
    auto dir = MalakiteBlenderProcessor::getPresetFolder();
    const auto name = proc.getPresetName() == "Init" ? String ("My Blend") : proc.getPresetName();
    chooser = std::make_unique<FileChooser> ("Save preset", dir.getChildFile (name + MalakiteBlenderProcessor::presetExtension),
                                             String ("*") + MalakiteBlenderProcessor::presetExtension);
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                              | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc) {
                              auto f = fc.getResult();
                              if (f != File() && ! proc.savePreset (f))
                                  showError ("Save failed", "Couldn't write " + f.getFullPathName());
                          });
}

void MalakiteBlenderEditor::loadPresetDialog()
{
    chooser = std::make_unique<FileChooser> ("Load preset", MalakiteBlenderProcessor::getPresetFolder(),
                                             String ("*") + MalakiteBlenderProcessor::presetExtension);
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc) {
                              auto f = fc.getResult();
                              String e;
                              if (f.existsAsFile() && ! proc.loadPreset (f, e)) showError ("Load failed", e);
                          });
}

void MalakiteBlenderEditor::exportDialog()
{
    auto dir = File::getSpecialLocation (File::userDesktopDirectory);
    const auto name = (proc.getPresetName() == "Init" ? String ("Blender") : proc.getPresetName()) + ".wav";
    chooser = std::make_unique<FileChooser> ("Export blend as WAV", dir.getChildFile (name), "*.wav");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                              | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc) {
                              auto f = fc.getResult();
                              if (f == File()) return;
                              String e;
                              if (! proc.exportWav (f, e)) showError ("Export failed", e);
                              else f.withFileExtension (".wav").revealToUser();
                          });
}
