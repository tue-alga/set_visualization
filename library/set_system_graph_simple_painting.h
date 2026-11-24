#pragma once

#include "set_system_graph.h"

#include <cartocrow/renderer/geometry_painting.h>

namespace cartocrow::set_visualization {
template<class Set_system>
class SetSystemGraphSimplePainting : public GeometryPainting {
private:
    std::shared_ptr<SetSystemGraph<Set_system>> m_ssg;
    double m_padding;

public:
    SetSystemGraphSimplePainting(std::shared_ptr<SetSystemGraph<Set_system>> ssg, double padding) : m_ssg(ssg), m_padding(padding) {};

	 void paint(GeometryRenderer& renderer) const override {
        auto& G = m_ssg->m_G;
        auto& GA = m_ssg->m_GA;
        auto& ss = m_ssg->m_ss;
        auto& setSystemHandles = m_ssg->m_setSystemHandles;

        using namespace cartocrow;

        auto polylines = getPolylines(G, GA);

        for (auto& pl : polylines) {
		    renderer.setStroke(Color(0, 0, 0), 1, true);
            renderer.draw(pl);
        }


        for (const auto& node : G.nodes) {
            auto handle = *m_ssg->m_setSystemHandles[node];
            if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&handle)) {
                auto& eh = *ehP;
                auto& sets = ss.setsOf(eh);
                auto maxPadding = sets.size() * m_padding;
                auto elmntPoint = getPoint(node, GA) + Vector<Inexact>(maxPadding, maxPadding);
            
                renderer.setMode(GeometryRenderer::fill);
                // Set names are drawn in white, so they get a dark background here.
                renderer.setFill(eh->containsSetLabel() ? Color(110, 110, 110) : Color(255, 255, 255));
                renderer.draw(eh->rectangle(elmntPoint));
                renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
                renderer.setStroke(Color(0, 0, 0), 2.0, true);
                renderer.setFill(Color(0, 0, 0));
                eh->draw(renderer, elmntPoint);

            } else if (auto* shP = std::get_if<typename Set_system::Set_handle>(&handle)) {
                auto& sh = *shP;

                auto elmntPoint = getPoint(node, GA) + Vector<Inexact>(m_padding, m_padding);
                renderer.setMode(GeometryRenderer::fill);
                renderer.setFill(Color(255, 255, 255));
                renderer.draw(sh->rectangle(elmntPoint));
                renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
                renderer.setStroke(Color(0, 0, 0), 2.0, true);
                renderer.setFill(Color(0, 0, 0));
                sh->draw(renderer, elmntPoint);
            }
        }
     }
};
}