/*
    SNK Projects - grafica condivisa dai plugin (bianco / nero / grigio)
*/
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace snkui
{
    inline juce::Font font (float size, bool bold = false, float kerning = 0.0f)
    {
        juce::Font f (size, bold ? juce::Font::bold : juce::Font::plain);
        f.setExtraKerningFactor (kerning);
        return f;
    }

    const juce::Colour bg      { 0xff0e0e0e };
    const juce::Colour head    { 0xff141414 };
    const juce::Colour panel   { 0xff161616 };
    const juce::Colour panel2  { 0xff1f1f1f };
    const juce::Colour line    { 0xff2a2a2a };
    const juce::Colour accent  { 0xffededed };
    const juce::Colour accent2 { 0xff9a9a9a };
    const juce::Colour text    { 0xffededed };
    const juce::Colour dim     { 0xff8c8c8c };
    const juce::Colour dim2    { 0xff5e5e5e };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            using namespace juce;
            setColour (ComboBox::textColourId, text);
            setColour (ComboBox::arrowColourId, dim);
            setColour (PopupMenu::backgroundColourId, panel2);
            setColour (PopupMenu::textColourId, text);
            setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff2e2e2e));
            setColour (PopupMenu::highlightedTextColourId, Colours::white);
            setColour (TextButton::textColourOffId, text);
            setColour (TextButton::textColourOnId, bg);
            setColour (Slider::textBoxTextColourId, text);
            setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
            setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
            setColour (Label::textColourId, dim);
            setColour (TooltipWindow::backgroundColourId, panel2);
            setColour (TooltipWindow::textColourId, text);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float start, float end, juce::Slider& s) override
        {
            using namespace juce;
            auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (7.0f);
            const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
            const auto c = b.getCentre();
            const float angle = start + pos * (end - start);
            const bool bipolar = s.getProperties()["bipolar"];
            const float from = bipolar ? (start + end) * 0.5f : start;

            Path track; track.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, end, true);
            g.setColour (line); g.strokePath (track, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::butt));
            Path val; val.addCentredArc (c.x, c.y, r - 2, r - 2, 0, jmin (from, angle), jmax (from, angle), true);
            g.setColour (s.isEnabled() ? accent : dim2);
            g.strokePath (val, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::butt));

            for (int i = 0; i <= 10; ++i)
            {
                const float a = start + (end - start) * (float) i / 10.0f;
                const Point<float> p1 (c.x + std::sin (a) * (r + 2), c.y - std::cos (a) * (r + 2));
                const Point<float> p2 (c.x + std::sin (a) * (r + 5), c.y - std::cos (a) * (r + 5));
                g.setColour (i == 0 || i == 10 || (bipolar && i == 5) ? dim : dim2); g.drawLine ({ p1, p2 }, 1.0f);
            }
            const float kr = r - 8;
            g.setColour (Colour (0xff1a1a1a)); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
            g.setColour (Colour (0xff303030)); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);
            const Point<float> tip (c.x + std::sin (angle) * (kr - 4), c.y - std::cos (angle) * (kr - 4));
            const Point<float> base (c.x + std::sin (angle) * (kr * 0.4f), c.y - std::cos (angle) * (kr * 0.4f));
            g.setColour (text); g.drawLine ({ base, tip }, 2.0f);
        }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
        {
            using namespace juce;
            auto b = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
            g.setColour (panel2); g.fillRoundedRectangle (b, 3.0f);
            g.setColour (line);   g.drawRoundedRectangle (b, 3.0f, 1.0f);
            Path arrow;
            const float ax = (float) w - 14, ay = (float) h * 0.5f;
            arrow.startNewSubPath (ax - 4, ay - 2); arrow.lineTo (ax, ay + 2); arrow.lineTo (ax + 4, ay - 2);
            g.setColour (dim); g.strokePath (arrow, PathStrokeType (1.3f));
        }
        juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
        juce::Font getPopupMenuFont() override { return font (14.0f); }
        juce::Font getTextButtonFont (juce::TextButton&, int h) override
        {
            return font (juce::jmin (12.5f, (float) h * 0.42f), true, 0.08f);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            using namespace juce;
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            const bool on = b.getToggleState();
            if (on) g.setColour (down ? Colour (0xffcfcfcf) : over ? Colours::white : accent);
            else    g.setColour (down ? panel2.brighter (0.15f) : over ? panel2.brighter (0.07f) : Colours::transparentBlack);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (on ? accent : Colour (0xff333333));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
        }

        juce::Label* createSliderTextBox (juce::Slider& s) override
        {
            auto* l = LookAndFeel_V4::createSliderTextBox (s);
            l->setFont (font (12.0f));
            l->setColour (juce::Label::textColourId, text);
            l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
            return l;
        }
    };

    /** manopola con etichetta, collegata a un parametro */
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;

        void setup (juce::Component& parent, juce::AudioProcessorValueTreeState& st, const juce::String& id,
                    const juce::String& name, std::function<juce::String (double)> fmt, bool bipolar = false)
        {
            using namespace juce;
            slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 16);
            slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
            slider.getProperties().set ("bipolar", bipolar);
            slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
            slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
            slider.setColour (Slider::textBoxTextColourId, text);
            att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (st, id, slider);
            if (fmt) { slider.textFromValueFunction = fmt; slider.updateText(); }
            parent.addAndMakeVisible (slider);
            label.setText (name, dontSendNotification);
            label.setJustificationType (Justification::centred);
            label.setFont (font (10.0f, true, 0.12f));
            label.setColour (Label::textColourId, dim);
            parent.addAndMakeVisible (label);
        }
        void setBounds (juce::Rectangle<int> r)
        {
            label.setBounds (r.removeFromTop (16));
            slider.setBounds (r);
        }
    };

    /** pulsante acceso/spento collegato a un parametro */
    struct Toggle
    {
        juce::TextButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
        void setup (juce::Component& parent, juce::AudioProcessorValueTreeState& st, const juce::String& id, const juce::String& text)
        {
            button.setButtonText (text);
            button.setClickingTogglesState (true);
            att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (st, id, button);
            parent.addAndMakeVisible (button);
        }
    };

    inline void setParam (juce::AudioProcessorValueTreeState& st, const juce::String& id, float value)
    {
        if (auto* p = st.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    }

    inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title = {})
    {
        g.setColour (panel); g.fillRoundedRectangle (r.toFloat(), 4.0f);
        g.setColour (line);  g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4.0f, 1.0f);
        if (title.isNotEmpty())
        {
            g.setColour (dim); g.setFont (font (10.0f, true, 0.14f));
            g.drawText (title, r.reduced (14, 0).removeFromTop (30), juce::Justification::centredLeft);
        }
    }

    /** intestazione: nome plugin | SNK PROJECTS ; ritorna l'area libera a destra */
    inline juce::Rectangle<int> drawHeader (juce::Graphics& g, int width, const juce::String& name)
    {
        using namespace juce;
        Rectangle<int> h (0, 0, width, 70);
        g.setColour (head); g.fillRect (h);
        g.setColour (line); g.drawHorizontalLine (h.getBottom() - 1, 0.0f, (float) width);
        auto r = h.reduced (22, 12);
        g.setColour (text); g.setFont (font (22.0f, true, 0.06f));
        const int nw = (int) std::ceil (g.getCurrentFont().getStringWidthFloat (name)) + 14;
        g.drawText (name, r.removeFromLeft (nw), Justification::centredLeft);
        g.setColour (line); g.fillRect (r.getX(), r.getCentreY() - 10, 1, 20);
        r.removeFromLeft (14);
        g.setColour (dim); g.setFont (font (10.5f, true, 0.14f));
        g.drawText ("SNK PROJECTS", r.removeFromLeft (120), Justification::centredLeft);
        return r;
    }

    inline void drawFooter (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& name, const juce::String& version)
    {
        auto foot = bounds.removeFromBottom (26).reduced (22, 0);
        g.setColour (dim2); g.setFont (font (10.5f));
        g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc2\xa9 SNK Projects")) + "  -  " + name + " v" + version,
                    foot, juce::Justification::centredLeft);
        g.drawText ("snkstudio.it", foot, juce::Justification::centredRight);
    }

    inline float toDb (float lin) { return lin > 1.0e-6f ? 20.0f * std::log10 (lin) : -120.0f; }

    /** barra di livello verticale (dB, da -60 a +6) */
    inline void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float lin, const juce::String& label)
    {
        using namespace juce;
        auto lab = r.removeFromBottom (16);
        g.setColour (dim); g.setFont (font (9.5f, true, 0.12f));
        g.drawText (label, lab, Justification::centred);
        g.setColour (Colour (0xff121212)); g.fillRect (r);
        g.setColour (line); g.drawRect (r, 1.0f);
        const float db = jlimit (-60.0f, 6.0f, toDb (lin));
        const float f = (db + 60.0f) / 66.0f;
        auto fill = r.reduced (2.0f);
        fill = fill.removeFromBottom (fill.getHeight() * f);
        g.setColour (db > -0.5f ? Colours::white : accent2);
        g.fillRect (fill);
        const float y0 = r.getY() + 2.0f + (r.getHeight() - 4.0f) * (1.0f - 60.0f / 66.0f);
        g.setColour (dim2); g.fillRect (r.getX() - 3.0f, y0, 3.0f, 1.0f);
    }

    /** barra di riduzione guadagno (cresce dall'alto, 0..maxDb) */
    inline void drawGR (juce::Graphics& g, juce::Rectangle<float> r, float grDb, float maxDb, const juce::String& label)
    {
        using namespace juce;
        auto lab = r.removeFromBottom (16);
        g.setColour (dim); g.setFont (font (9.5f, true, 0.12f));
        g.drawText (label, lab, Justification::centred);
        g.setColour (Colour (0xff121212)); g.fillRect (r);
        g.setColour (line); g.drawRect (r, 1.0f);
        const float f = jlimit (0.0f, 1.0f, grDb / maxDb);
        auto fill = r.reduced (2.0f);
        g.setColour (accent);
        g.fillRect (fill.removeFromTop (fill.getHeight() * f));
    }
}
