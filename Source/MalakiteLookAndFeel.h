#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace Theme
{
    const juce::Colour bg        { 0xff030503 };
    const juce::Colour panel     { 0xff0a110a };
    const juce::Colour panelHi   { 0xff122012 };
    const juce::Colour lime      { 0xff9cff2e };   // Shard A: toxic lime
    const juce::Colour emerald   { 0xff1dff8e };   // Shard B: cold emerald
    const juce::Colour neon      { 0xff6dff2a };   // brand neon
    const juce::Colour text      { 0xffd8ffd0 };
    const juce::Colour textDim   { 0xff6c8f66 };
    const juce::Colour line      { 0xff1f3a1c };

    juce::Font font (float height, bool bold = true);
    juce::Font titleFont (float height);

    /** Rectangle with chamfered ("cut crystal") corners. */
    juce::Path chamfer (juce::Rectangle<float> r, float cut);

    /** Soft glow behind a path. */
    void glow (juce::Graphics& g, const juce::Path& p, juce::Colour c, int radius);
}

class MalakiteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MalakiteLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& bg,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return Theme::font (12.0f); }
    juce::Font getPopupMenuFont() override { return Theme::font (14.0f, false); }
    juce::Font getLabelFont (juce::Label&) override { return Theme::font (12.0f); }
};
