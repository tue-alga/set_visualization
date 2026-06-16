#pragma once

#include <cartocrow/renderer/geometry_renderer.h>
#include <cartocrow/core/core.h>

namespace cartocrow::set_visualization {
struct DrawableObject {
    virtual double width() const = 0;
    virtual double height() const = 0;
    virtual void draw(renderer::GeometryRenderer& renderer, Point<Inexact> pos) const = 0;
};
}