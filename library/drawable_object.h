#pragma once

#include <cartocrow/renderer/geometry_renderer.h>
#include <cartocrow/core/core.h>

namespace cartocrow::set_visualization {
struct DrawableObject {
    virtual double width() const = 0;
    virtual double height() const = 0;
    virtual void draw(GeometryRenderer& renderer, Point<Inexact> pos) const = 0;
    // Whether the object is or contains a set name, which is drawn in white without a card.
    virtual bool containsSetLabel() const { return false; }
    Rectangle<Inexact> rectangle(Point<Inexact>& pos) const {
        return {pos.x(), pos.y(), pos.x() + width(), pos.y() + height()};
    }

private:
    virtual std::strong_ordering
    compare_same_type(const DrawableObject&) const = 0;

public:
    std::strong_ordering operator<=>(const DrawableObject& other) const
    {
        if (auto t = std::type_index(typeid(*this))
                   <=> std::type_index(typeid(other));
            t != 0)
        {
            return t;
        }

        return compare_same_type(other);
    }
};
}