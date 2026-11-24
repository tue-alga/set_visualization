#pragma once

#include "set_system_graph.h"

#include <cartocrow/renderer/geometry_painting.h>

namespace cartocrow::set_visualization {
template<class Set_system>
class SetSystemGraphSimplePainting : public GeometryPainting {
private:
    std::shared_ptr<SetSystemGraph<Set_system>> m_ssg;
    double m_padding;
    // Width of the space the layout keeps free around each edge (the orthogonal layout's separation), or 0.
    double m_edgeSpace;

public:
    SetSystemGraphSimplePainting(std::shared_ptr<SetSystemGraph<Set_system>> ssg, double padding, double edgeSpace = 0) :
        m_ssg(ssg), m_padding(padding), m_edgeSpace(edgeSpace) {};

	 void paint(GeometryRenderer& renderer) const override {
        auto& G = m_ssg->m_G;
        auto& GA = m_ssg->m_GA;
        auto& ss = m_ssg->m_ss;
        auto& setSystemHandles = m_ssg->m_setSystemHandles;

        using namespace cartocrow;

        // The edges as the layout created them, ending at the node boxes.
        std::vector<Polyline<Inexact>> polylines;
        for (auto e : G.edges) {
            polylines.push_back(getLayoutPolyline(e, GA));
        }

        // The layout's own geometry, in faint colours under everything else: the space kept free around each edge,
        // and the full rectangle of each node.
        if (m_edgeSpace > 0) {
            renderer.setMode(GeometryRenderer::stroke);
            renderer.setStroke(Color(228, 232, 240), m_edgeSpace, false);
            for (auto& pl : polylines) {
                renderer.draw(pl);
            }
        }
        for (const auto& node : G.nodes) {
            Rectangle<Inexact> box(GA.x(node) - GA.width(node) / 2, GA.y(node) - GA.height(node) / 2,
                                   GA.x(node) + GA.width(node) / 2, GA.y(node) + GA.height(node) / 2);
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
            renderer.setFill(Color(240, 242, 246));
            renderer.setStroke(Color(200, 205, 215), 1, true);
            renderer.draw(box);
        }

        renderer.setMode(GeometryRenderer::stroke);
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