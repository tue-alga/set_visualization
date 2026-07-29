#pragma once

#include <string>
#include "drawable_object.h"

#include <cartocrow/renderer/geometry_widget.h>

#include <QImage>

namespace cartocrow::set_visualization {
class Base64ImageObject : public DrawableObject {
    private:
        std::string m_base64;
        std::string m_format;
        // scale down the image by this factor so that there is margin
        double m_scale;
        QImage m_qimage;

        std::strong_ordering compare_same_type(const DrawableObject& other) const override {
            return m_base64 <=> static_cast<const Base64ImageObject&>(other).m_base64;
        }

    public:
        /// format is a string such as "png"
        Base64ImageObject(std::string base64, std::string format, double scale = 0.6) : m_base64(base64), m_format(format), m_scale(scale) {
            m_qimage = QImage::fromData(QByteArray::fromBase64(QString::fromStdString(m_base64).toLatin1()), m_format.c_str());
        };

        double width() const override {
            return m_qimage.width();
        }
        double height() const override {
            return m_qimage.height();
        }
        const std::string& base64() const {
            return m_base64;
        }
        const std::string& format() const {
            return m_format;
        }
        const QImage& qimage() const {
            return m_qimage;
        }
        void draw(renderer::GeometryRenderer& renderer, Point<Inexact> pos) const override {
            using namespace renderer;
            auto& w = dynamic_cast<GeometryWidget&>(renderer);
            double offsetX = (1 - m_scale) / 2 * width();
            double offsetY = (1 - m_scale) / 2 * height();
            Box r(pos.x() + offsetX, pos.y() + offsetY, pos.x() + width() - offsetX, pos.y() + height() - offsetY);
            w.drawImage(r, m_qimage);
        }
    };
}