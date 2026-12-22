#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace Theme
{
    const juce::Colour bgTop (0xff2b2f36), bgBottom (0xff22252b), panel (0xff1e2127), panelRev (0xff1c232e),
        border (0xff363c46), borderRev (0xff2c4a68), accent (0xff3d9be9), blueTop (0xff35a0ec),
        blueBottom (0xff1f6fb8), text (0xffeef1f5), dim (0xff9aa3ae), wave (0xff6b7684),
        waveRev (0xff57b3f2), greenTop (0xff4cc46a), greenBottom (0xff2f9e4f);

    inline juce::Font font (float size, int style = juce::Font::plain)
    {
        return juce::Font (juce::FontOptions (size, style));
    }

    // Subtle 3D toolbar-style buttons
    struct Look : juce::LookAndFeel_V4
    {
        Look()
        {
            setColour (juce::TextButton::textColourOffId, dim);
            setColour (juce::TextButton::textColourOnId, text);
            setColour (juce::Slider::thumbColourId, accent);
            setColour (juce::Slider::trackColourId, blueBottom);
            setColour (juce::Slider::backgroundColourId, panel);
            setColour (juce::Slider::textBoxTextColourId, text);
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                   bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            const bool blue = b.getToggleState() || b.getProperties().contains ("blue");
            auto top = blue ? blueTop : juce::Colour (0xff414750);
            auto bottom = blue ? blueBottom : juce::Colour (0xff2e333b);
            if (over) { top = top.brighter (0.1f); bottom = bottom.brighter (0.1f); }
            if (down) std::swap (top, bottom);
            g.setGradientFill (juce::ColourGradient::vertical (top, r.getY(), bottom, r.getBottom()));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (border);
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (12.5f, juce::Font::bold); }
    };
}
