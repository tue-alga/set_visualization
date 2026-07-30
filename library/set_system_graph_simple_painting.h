#pragma once

#include "set_system_graph.h"

#include <cartocrow/renderer/geometry_painting.h>

namespace cartocrow::set_visualization {
template<class Set_system>
class SetSystemGraphSimplePainting : public renderer::GeometryPainting {
private:
    std::shared_ptr<SetSystemGraph<Set_system>> m_ssg;
    double m_padding;

public:
    SetSystemGraphSimplePainting(std::shared_ptr<SetSystemGraph<Set_system>> ssg, double padding) : m_ssg(ssg), m_padding(padding) {};

	 void paint(renderer::GeometryRenderer& renderer) const override {
        auto& m_G = m_ssg->m_G;
        auto& m_GA = m_ssg->m_GA;
        auto& m_ss = m_ssg->m_ss;
        auto& m_elementHandles = m_ssg->m_elementHandles;

        using namespace cartocrow::renderer;

        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        for (auto& pl : polylines) {
		    renderer.setStroke(Color(0, 0, 0), 1, true);
            renderer.draw(pl);
        }

        for (int i = 0; i < m_ss.elements().size(); ++i) {
            auto elmnt = m_ss.elementHandles()[i];
            auto& sets = m_ss.setsOf(elmnt);
            auto maxPadding = sets.size() * m_padding;
            auto elmntPoint = points[i] + Vector<Inexact>(maxPadding, maxPadding);
            
            renderer.setMode(GeometryRenderer::fill);
            renderer.setFill(Color(255, 255, 255));
            renderer.draw(elmnt->rectangle(elmntPoint));
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
            renderer.setStroke(Color(0, 0, 0), 2.0, true);
            renderer.setFill(Color(0, 0, 0));

            m_ss.elements()[i]->draw(renderer, elmntPoint);
        }
     }
};
}