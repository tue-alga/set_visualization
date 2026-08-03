#pragma once

#include "set_system_graph.h"

#include <cartocrow/renderer/geometry_painting.h>

namespace cartocrow::set_visualization {
template<class Set_system>
class SetSystemGraphKelpPainting : public renderer::GeometryPainting {
private:
    std::vector<Color> m_colors;
    std::vector<CSPolygonSet> m_setShapes;
    double m_padding;
    double m_smoothing;
    std::shared_ptr<SetSystemGraph<Set_system>> m_ssg;

public:
    SetSystemGraphKelpPainting(std::shared_ptr<SetSystemGraph<Set_system>> ssg, std::vector<Color> colors, double padding, double smoothing) : 
        m_colors(std::move(colors)), m_padding(padding), m_smoothing(smoothing), m_ssg(ssg) {
        auto& m_G = m_ssg->m_G;
        auto& m_GA = m_ssg->m_GA;
        auto& m_ss = m_ssg->m_ss;
        auto& m_setSystemHandles = m_ssg->m_setSystemHandles;

        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        m_setShapes.resize(m_ss.sets().size());

        std::vector<std::vector<CSPolygonSet>> setShapes(m_setShapes.size());

        int i = 0;
        for (const auto& edge : m_G.edges) {
            auto sets = m_ssg->edgeToSets(edge);
            auto currentPadding = (sets.size() - 0.5) * m_padding;
            for (const auto& sh : sets) {
                CSPolygonSet ps;
                ps.insert(dilatePolyline(polylines[i], currentPadding));
                setShapes[sh.index].push_back(std::move(ps));
                currentPadding -= m_padding;
            }
            ++i;
        }

        for (const auto& node : m_G.nodes) {
            auto handle = *m_ssg->m_setSystemHandles[node];
            if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&handle)) {
                auto& eh = *ehP;
                auto& sets = m_ss.setsOf(eh);
                auto maxPadding = sets.size() * m_padding;
                auto elmntPoint = getPoint(node, m_GA) + Vector<Inexact>(maxPadding, maxPadding);
                auto rect = eh->rectangle(elmntPoint);

                auto currentPadding = maxPadding;
                for (const auto& sh : sets) {
                    auto r = straightDilate(rect, currentPadding);
			        auto smoothed = approximateSmoothCO(rectToCSPS(r), m_padding);
                    setShapes[sh.index].push_back(smoothed);
                    currentPadding -= m_padding;
                }

            } else if (auto* shP = std::get_if<typename Set_system::Set_handle>(&handle)) {
                auto& sh = *shP;

                auto elmntPoint = getPoint(node, m_GA) + Vector<Inexact>(m_padding, m_padding);
                auto rect = sh->rectangle(elmntPoint);

                auto r = straightDilate(rect, m_padding);
			    auto smoothed = approximateSmoothCO(rectToCSPS(r), m_padding);
                setShapes[sh.index].push_back(smoothed);
            }
        }


        for (int si = 0; si < setShapes.size(); ++si) {
            CSPolygonSet setShape;
            
            for (const auto& shape : setShapes[si]) {
                setShape.join(shape);
            }

            m_setShapes[si] = approximateClosing(setShape, m_smoothing);
        }
    };

    void paint(renderer::GeometryRenderer& renderer) const override {
        auto& m_G = m_ssg->m_G;
        auto& m_GA = m_ssg->m_GA;
        auto& m_ss = m_ssg->m_ss;
        auto& m_setSystemHandles = m_ssg->m_setSystemHandles;

        using namespace cartocrow::renderer;

        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        for (auto setIndex = 0; setIndex < m_setShapes.size(); ++setIndex) {
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
		    renderer.setFill(m_colors[setIndex]);
		    renderer.setStroke(Color(255, 255, 255), 1, true);
            renderer.draw(renderPath(m_setShapes[setIndex]));
        }

        for (int i = 0; i < m_ss.elements().size(); ++i) {
            auto elmnt = m_ss.elementHandles()[i];
            auto& sets = m_ss.setsOf(elmnt);
            auto maxPadding = sets.size() * m_padding;
            auto elmntPoint = points[i] + Vector<Inexact>(maxPadding, maxPadding);
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
            renderer.setStroke(Color(255, 255, 255), 2.0, true);
            renderer.setFill(Color(255, 255, 255));
            m_ss.elements()[i]->draw(renderer, elmntPoint);
        }

        for (const auto& node : m_G.nodes) {
            auto handle = *m_ssg->m_setSystemHandles[node];
            if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&handle)) {
                auto& eh = *ehP;
                auto& sets = m_ss.setsOf(eh);
                auto maxPadding = sets.size() * m_padding;
                auto elmntPoint = getPoint(node, m_GA) + Vector<Inexact>(maxPadding, maxPadding);
            
                renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
                renderer.setStroke(Color(0, 0, 0), 2.0, true);
                renderer.setFill(Color(0, 0, 0));
                eh->draw(renderer, elmntPoint);

            } else if (auto* shP = std::get_if<typename Set_system::Set_handle>(&handle)) {
                auto& sh = *shP;

                auto elmntPoint = getPoint(node, m_GA) + Vector<Inexact>(m_padding, m_padding);
                renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
                renderer.setStroke(Color(255, 255, 255), 2.0, true);
                renderer.setFill(Color(255, 255, 255));
                sh->draw(renderer, elmntPoint);
            }
        }
    }
};
}