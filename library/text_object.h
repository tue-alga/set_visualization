#pragma once

#include <string>
#include "drawable_object.h"

#include <cartocrow/renderer/geometry_widget.h>

namespace cartocrow::set_visualization {
struct FontSpec {
    std::string family;
    int pixelSize;
};

// Factor for the lengths in the drawings (paddings, gaps, line widths), which were chosen for text 14 px high, so
// that they keep their size relative to the font (TextObject::defaultFont).
double fontScale();

class TextObject : public DrawableObject {
public:
    static FontSpec defaultFont;

    TextObject(std::string text, bool bold = false, FontSpec font = defaultFont);

    double width() const override;
    double height() const override;

    const std::string& text() const;
    const FontSpec& font() const;

private:
    std::string m_text;
    FontSpec m_font;
    bool m_bold;

    double m_width = 0.0;
    double m_height = 0.0;
    double m_ascent = 0.0;

    void computeLayout();

    std::strong_ordering compare_same_type(const DrawableObject& other) const override {
        return m_text <=> static_cast<const TextObject&>(other).m_text;
    }
public:
    double ascent() const { return m_ascent; }

    void draw(GeometryRenderer& renderer, Point<Inexact> pos) const override {
        using namespace cartocrow;

        renderer.setVerticalTextAlignment(GeometryRenderer::AlignBottom);
        renderer.setHorizontalTextAlignment(GeometryRenderer::AlignLeft);
        renderer.setFontWeight(m_bold);
        renderer.setFontSize(font().pixelSize);
        renderer.setFontFamily(font().family);

        if (auto* wP = dynamic_cast<GeometryWidget*>(&renderer)) {
            auto& w = *wP;
            w.setTextScaling(true);
        }

        renderer.drawText(pos, text());
    }
};

// The name of a set, added as an element that belongs only to that set.
// It is drawn in bold white, on the set's colour and without a card.
class SetLabelObject : public TextObject {
public:
    explicit SetLabelObject(std::string text, FontSpec font = defaultFont) : TextObject(std::move(text), true, std::move(font)) {}

    bool containsSetLabel() const override { return true; }

    void draw(GeometryRenderer& renderer, Point<Inexact> pos) const override {
        renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
        renderer.setStroke(Color(255, 255, 255), 2.0 * fontScale(), true);
        renderer.setFill(Color(255, 255, 255));
        TextObject::draw(renderer, pos);
    }
};
}