#include "MalakiteLookAndFeel.h"

using namespace juce;

Font Theme::font (float height, bool bold)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain)).withExtraKerningFactor (0.08f);
}

Font Theme::titleFont (float height)
{
    return Font (FontOptions (height, Font::bold)).withExtraKerningFactor (0.25f);
}

Path Theme::chamfer (Rectangle<float> r, float c)
{
    c = jmin (c, r.getWidth() * 0.5f, r.getHeight() * 0.5f);
    Path p;
    p.startNewSubPath (r.getX() + c, r.getY());
    p.lineTo (r.getRight() - c, r.getY());
    p.lineTo (r.getRight(), r.getY() + c);
    p.lineTo (r.getRight(), r.getBottom() - c);
    p.lineTo (r.getRight() - c, r.getBottom());
    p.lineTo (r.getX() + c, r.getBottom());
    p.lineTo (r.getX(), r.getBottom() - c);
    p.lineTo (r.getX(), r.getY() + c);
    p.closeSubPath();
    return p;
}

void Theme::glow (Graphics& g, const Path& p, Colour c, int radius)
{
    DropShadow (c, radius, {}).drawForPath (g, p);
}

//==============================================================================
MalakiteLookAndFeel::MalakiteLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, Theme::bg);
    setColour (Label::textColourId, Theme::text);
    setColour (TextButton::buttonColourId, Theme::panel);
    setColour (TextButton::textColourOffId, Theme::text);
    setColour (TextButton::textColourOnId, Theme::neon);
    setColour (PopupMenu::backgroundColourId, Theme::panel);
    setColour (PopupMenu::textColourId, Theme::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Theme::neon.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, Theme::neon);
    setColour (AlertWindow::backgroundColourId, Theme::panel);
    setColour (AlertWindow::textColourId, Theme::text);
    setColour (AlertWindow::outlineColourId, Theme::neon);
    setColour (TooltipWindow::backgroundColourId, Theme::panel);
    setColour (TooltipWindow::textColourId, Theme::text);
    setColour (TooltipWindow::outlineColourId, Theme::neon.withAlpha (0.6f));

    setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffc9d6c5));
    setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff060906));
    setColour (MidiKeyboardComponent::keySeparatorLineColourId, Colour (0xff3a4a37));
    setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, Theme::neon.withAlpha (0.35f));
    setColour (MidiKeyboardComponent::keyDownOverlayColourId, Theme::neon);
    setColour (MidiKeyboardComponent::textLabelColourId, Colours::transparentBlack);
    setColour (MidiKeyboardComponent::shadowColourId, Colours::transparentBlack);
    setColour (MidiKeyboardComponent::upDownButtonBackgroundColourId, Theme::panel);
    setColour (MidiKeyboardComponent::upDownButtonArrowColourId, Theme::neon);
}

//==============================================================================
// Knob: a faceted hexagonal crystal with a neon value arc
void MalakiteLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                            float a0, float a1, Slider& s)
{
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float size = jmin (bounds.getWidth(), bounds.getHeight());
    const auto c = bounds.getCentre();
    const float rArc = size * 0.5f - 2.0f;
    const float rBody = rArc * 0.70f;
    const float angle = a0 + pos * (a1 - a0);
    const bool hot = s.isMouseOverOrDragging();

    // Track
    Path track;
    track.addCentredArc (c.x, c.y, rArc, rArc, 0.0f, a0, a1, true);
    g.setColour (Theme::line);
    g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::butt));

    // Value arc
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    if (std::abs (angle - from) > 0.01f)
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, rArc, rArc, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (arc, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::butt));
        g.setColour (accent);
        g.strokePath (arc, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::butt));
    }

    // Crystal body: hexagon split into six facets that catch "light" from above-left
    const int sides = 6;
    Point<float> v[sides];
    for (int i = 0; i < sides; ++i)
    {
        const float a = angle + MathConstants<float>::twoPi * (float) i / (float) sides;
        v[i] = c.getPointOnCircumference (rBody, a);
    }
    for (int i = 0; i < sides; ++i)
    {
        Path facet;
        facet.addTriangle (c, v[i], v[(i + 1) % sides]);
        const auto mid = (v[i] + v[(i + 1) % sides]) * 0.5f;
        const float light = 0.5f + 0.5f * std::cos (std::atan2 (mid.y - c.y, mid.x - c.x) + 2.3f);
        g.setColour (Theme::panelHi.interpolatedWith (accent, 0.06f + 0.22f * light)
                         .brighter (hot ? 0.15f : 0.0f));
        g.fillPath (facet);
    }
    Path hex;
    hex.startNewSubPath (v[0]);
    for (int i = 1; i < sides; ++i) hex.lineTo (v[i]);
    hex.closeSubPath();
    g.setColour (accent.withAlpha (hot ? 0.9f : 0.55f));
    g.strokePath (hex, PathStrokeType (1.2f));

    // Pointer shard
    const auto tip = c.getPointOnCircumference (rBody * 0.95f, angle);
    const auto l = c.getPointOnCircumference (rBody * 0.25f, angle - 0.5f);
    const auto r = c.getPointOnCircumference (rBody * 0.25f, angle + 0.5f);
    Path ptr;
    ptr.addTriangle (l, tip, r);
    g.setColour (accent);
    g.fillPath (ptr);
}

//==============================================================================
// Blend slider: lime-to-emerald energy rail with a diamond crystal thumb
void MalakiteLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos,
                                            float, float, Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, 0, 0, style, s);
        return;
    }

    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float cy = r.getCentreY();
    auto rail = Rectangle<float> (r.getX(), cy - 5.0f, r.getWidth(), 10.0f);
    auto railPath = Theme::chamfer (rail, 4.0f);

    g.setColour (Theme::panel);
    g.fillPath (railPath);

    ColourGradient grad (Theme::lime, rail.getX(), cy, Theme::emerald, rail.getRight(), cy, false);
    const float t = (sliderPos - r.getX()) / jmax (1.0f, r.getWidth());
    grad.multiplyOpacity (0.85f);
    g.setGradientFill (grad);
    g.fillPath (railPath);

    // Dim the side being blended away from
    g.setColour (Colours::black.withAlpha (0.45f * (1.0f - std::abs (t - 0.5f) * 2.0f) + 0.15f));
    g.fillPath (railPath);

    // Thumb
    const float tw = 14.0f, th = h * 0.5f;
    Path diamond;
    diamond.startNewSubPath (sliderPos, cy - th);
    diamond.lineTo (sliderPos + tw, cy);
    diamond.lineTo (sliderPos, cy + th);
    diamond.lineTo (sliderPos - tw, cy);
    diamond.closeSubPath();

    const auto thumbCol = Theme::lime.interpolatedWith (Theme::emerald, t);
    Theme::glow (g, diamond, thumbCol.withAlpha (0.8f), 14);
    g.setColour (Theme::bg);
    g.fillPath (diamond);
    Path halfL;
    halfL.addTriangle (sliderPos, cy - th, sliderPos - tw, cy, sliderPos, cy + th);
    g.setColour (thumbCol.withAlpha (0.55f));
    g.fillPath (halfL);
    g.setColour (thumbCol.brighter (0.3f));
    g.strokePath (diamond, PathStrokeType (1.6f));
    g.drawLine (sliderPos, cy - th, sliderPos, cy + th, 1.0f);
}

//==============================================================================
void MalakiteLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&,
                                                bool highlighted, bool down)
{
    // Minimal: text-only buttons. Only buttons tagged "boxed" get a thin crystal outline.
    if (! (bool) b.getProperties().getWithDefault ("boxed", false)) return;

    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    auto p = Theme::chamfer (r, 5.0f);
    g.setColour (Theme::panel.withAlpha (down ? 1.0f : 0.7f));
    g.fillPath (p);
    g.setColour (Theme::neon.withAlpha (highlighted ? 0.8f : 0.35f));
    g.strokePath (p, PathStrokeType (1.0f));
}

void MalakiteLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool down)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    const auto accent = b.findColour (TextButton::textColourOnId);
    g.setColour (! b.isEnabled() ? Theme::textDim.withAlpha (0.4f)
                 : down ? accent
                 : highlighted ? accent.brighter (0.2f)
                 : Theme::text.withAlpha (0.65f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (2, 0), Justification::centred, 1);
}

void MalakiteLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    // Text toggle: dim when off, glowing accent with a small underline when on
    const auto accent = b.findColour (ToggleButton::tickColourId);
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds();

    g.setFont (Theme::font (11.0f));
    g.setColour (on ? accent : Theme::text.withAlpha (highlighted ? 0.9f : 0.45f));
    g.drawFittedText (b.getButtonText(), r.withTrimmedBottom (3), Justification::centred, 1);

    if (on)
    {
        auto line = Rectangle<float> ((float) r.getCentreX() - 10.0f, (float) r.getBottom() - 3.0f, 20.0f, 2.0f);
        g.setColour (accent.withAlpha (0.35f));
        g.fillRect (line.expanded (2.0f, 1.5f));
        g.setColour (accent);
        g.fillRect (line);
    }
}
