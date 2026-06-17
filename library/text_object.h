#pragma once

#include <string>
#include "drawable_object.h"

#include <cartocrow/renderer/geometry_widget.h>

namespace cartocrow::set_visualization {
struct FontSpec {
    std::string family;
    int pixelSize;
};

class TextObject : public DrawableObject {
public:
    static FontSpec defaultFont;

    TextObject(std::string text, FontSpec font = defaultFont);

    double width() const override;
    double height() const override;

    const std::string& text() const;
    const FontSpec& font() const;

private:
    std::string m_text;
    FontSpec m_font;

    double m_width = 0.0;
    double m_height = 0.0;
    double m_ascent = 0.0;

    void computeLayout();

public:
    double ascent() const { return m_ascent; }

    auto operator<=>(const TextObject& other) const {
        return m_text <=> other.m_text;
    }

    void draw(renderer::GeometryRenderer& renderer, Point<Inexact> pos) const override {
        using namespace renderer;
        auto& w = dynamic_cast<GeometryWidget&>(renderer);
        QFont f(QString::fromStdString(font().family));
        f.setPixelSize(font().pixelSize);
        w.setTextFont(f);
        w.setTextScaling(true);
        w.setVerticalTextAlignment(GeometryRenderer::AlignBottom);
        w.setHorizontalTextAlignment(GeometryRenderer::AlignLeft);
        w.drawText(pos, text());
    }
};
}