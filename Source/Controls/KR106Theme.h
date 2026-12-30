#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// ============================================================================
// KR106Theme : une seule palette pour l'ecran, les menus, la liste des sons, l'aide, la fenetre de
// variance et les fenetres de dialogue. Ce sont les verts de l'ecran de la maquette 2, le meme sur
// les facades 60 et 106.
// ============================================================================
namespace KR106Theme
{
    inline constexpr int kTextOffset = 2;  // px up from cell bottom for text baseline

    inline juce::Colour bg()        { return juce::Colour(3, 8, 5); }
    inline juce::Colour bright()    { return juce::Colour(70, 255, 110); }
    inline juce::Colour mid()       { return juce::Colour(50, 180, 78); }
    inline juce::Colour nav()       { return juce::Colour(47, 158, 75); }
    inline juce::Colour disabled()  { return juce::Colour(28, 102, 45); }
    inline juce::Colour hoverBg()   { return juce::Colour(22, 72, 33); }
    inline juce::Colour grid()      { return juce::Colour(16, 48, 24); }
    inline juce::Colour border()    { return juce::Colour(28, 102, 45); }

    inline juce::Font ledFont(juce::Typeface::Ptr tf)
    {
        return juce::Font(juce::FontOptions(tf)
            .withMetricsKind(juce::TypefaceMetricsKind::legacy)).withHeight(8.f);
    }

    // Draw a single cell: hover fill + coloured text at baseline
    inline void drawCell(juce::Graphics& g, const juce::String& text,
                         int x, int y, int w, int h, bool hover, bool active)
    {
        if (active)
        {
            g.setColour(bright());
            g.fillRect(x, y, w, h);
            g.setColour(bg());
        }
        else
        {
            if (hover)
            {
                g.setColour(hoverBg());
                g.fillRect(x, y, w, h);
            }
            g.setColour(bright());
        }
        g.drawSingleLineText(text, x + 4, y + h - kTextOffset);
    }

    // Bulle de la maquette, avec un bord discret (sinon elle se perd sur la facade noire)
    inline juce::Colour bubbleText()  { return juce::Colour(0xfff2f0eb); }
    inline juce::Colour bubbleText2() { return juce::Colour(0xffa9a7a1); }
    inline void bubble(juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour(juce::Colour(8, 8, 9).withAlpha(0.94f));
        g.fillRoundedRectangle(r.toFloat(), 2.f);
        g.setColour(juce::Colour(0xff6b6a66));
        g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 2.f, 1.f);
    }
}

// Champ de saisie d'une valeur : la meme bulle que l'infobulle.
struct KR106EditBoxLook : juce::LookAndFeel_V4
{
    static KR106EditBoxLook& get() { static KR106EditBoxLook look; return look; }
    static void apply(juce::TextEditor& e)
    {
        e.setLookAndFeel(&get());
        e.setColour(juce::TextEditor::textColourId, KR106Theme::bubbleText());
        e.setColour(juce::TextEditor::highlightColourId, juce::Colour(0xff55544f));
        e.setColour(juce::TextEditor::highlightedTextColourId, KR106Theme::bubbleText());
        e.setColour(juce::CaretComponent::caretColourId, KR106Theme::bubbleText());
    }
    void fillTextEditorBackground(juce::Graphics& g, int w, int h, juce::TextEditor&) override { KR106Theme::bubble(g, { w, h }); }
    void drawTextEditorOutline(juce::Graphics&, int, int, juce::TextEditor&) override {}
};

// Fenetres Save / Clear / erreur. A poser sur chaque fenetre, jamais comme style par defaut : il
// toucherait tout le programme hote. A garder en vie (SharedResourcePointer) tant qu'elle est ouverte.
struct KR106DialogLook : juce::LookAndFeel_V4
{
    KR106DialogLook() : juce::LookAndFeel_V4(ColourScheme {
        KR106Theme::bg(), KR106Theme::grid(), KR106Theme::bg(), KR106Theme::border(), KR106Theme::bright(),
        KR106Theme::nav(), KR106Theme::bright(), KR106Theme::hoverBg(), KR106Theme::bright() })
    {
        setColour(juce::AlertWindow::backgroundColourId, KR106Theme::bg());
    }
};
