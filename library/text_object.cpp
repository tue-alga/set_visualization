#include "text_object.h"

#include <QString>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>

namespace cartocrow::set_visualization {
FontSpec TextObject::defaultFont{ "Cambria", 9 };

double fontScale() {
    return TextObject::defaultFont.pixelSize / 14.0;
}

TextObject::TextObject(std::string text, bool bold, FontSpec font)
    : m_text(std::move(text)), m_font(std::move(font)), m_bold(bold)
{
    computeLayout();
}

void TextObject::computeLayout() {
    if (!QGuiApplication::instance()) {
        throw std::runtime_error("QGuiApplication required for TextObject");
    }

    QFont qfont(QString::fromStdString(m_font.family));
    qfont.setPixelSize(m_font.pixelSize);
    qfont.setKerning(true);
    qfont.setBold(m_bold);

    QFontMetricsF metrics(qfont);

    QString qtext = QString::fromStdString(m_text);

    m_width = metrics.boundingRect(qtext).width();
    // For some reason the width is about 3/4 character too small for bold text
    if (m_bold) {
        m_width += m_width / m_text.size() * 0.75;
    }
    m_height = metrics.height();
    m_ascent = metrics.ascent();
}

double TextObject::width() const { return m_width; }
double TextObject::height() const { return m_height; }

const std::string& TextObject::text() const { return m_text; }
const FontSpec& TextObject::font() const { return m_font; }
}