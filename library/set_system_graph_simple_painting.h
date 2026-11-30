#pragma once

#include "set_system_graph.h"

#include <cartocrow/renderer/geometry_painting.h>
#include <cartocrow/renderer/geometry_widget.h>

namespace cartocrow::set_visualization {
// An edge of a support as drawn: its polyline and the indices of its sets (ascending).
struct SupportEdgeDrawing {
    Polyline<Inexact> polyline;
    std::vector<size_t> sets;
};

// The edges of g with the given positions and bends, and their sets plus, per edge, extraSets(e).
template <class Set_system>
std::vector<SupportEdgeDrawing> supportEdgeDrawings(SetSystemGraph<Set_system>& g, const ogdf::GraphAttributes& GA,
                                                    const std::function<std::vector<size_t>(ogdf::edge)>& extraSets = nullptr) {
    std::vector<SupportEdgeDrawing> drawings;
    for (auto e : g.m_G.edges) {
        SupportEdgeDrawing d{getPolyline(e, GA), {}};
        for (const auto& sh : g.edgeToSets(e)) d.sets.push_back(sh.index);
        if (extraSets) {
            for (size_t s : extraSets(e)) d.sets.push_back(s);
        }
        std::sort(d.sets.begin(), d.sets.end());
        drawings.push_back(std::move(d));
    }
    return drawings;
}

// The polyline moved sideways by distance d (to the left of its direction), with mitred corners.
inline Polyline<Inexact> offsetPolyline(const Polyline<Inexact>& pl, double d) {
    std::vector<Point<Inexact>> pts;
    for (auto it = pl.vertices_begin(); it != pl.vertices_end(); ++it) {
        if (pts.empty() || pts.back() != *it) pts.push_back(*it);
    }
    if (pts.size() < 2) return Polyline<Inexact>(pts.begin(), pts.end());
    std::vector<Vector<Inexact>> normals;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        auto dir = pts[i + 1] - pts[i];
        dir /= std::sqrt(dir.squared_length());
        normals.emplace_back(-dir.y(), dir.x());
    }
    std::vector<Point<Inexact>> result;
    for (size_t j = 0; j < pts.size(); ++j) {
        if (j == 0) { result.push_back(pts[j] + normals.front() * d); continue; }
        if (j + 1 == pts.size()) { result.push_back(pts[j] + normals.back() * d); continue; }
        auto m = normals[j - 1] + normals[j];
        double len = std::sqrt(m.squared_length());
        if (len < 1e-9) { result.push_back(pts[j] + normals[j] * d); continue; }
        m /= len;
        // Limit the mitre at sharp corners.
        double cosHalf = std::max(m * normals[j], 0.25);
        result.push_back(pts[j] + m * (d / cosHalf));
    }
    return Polyline<Inexact>(result.begin(), result.end());
}

template<class Set_system>
class SetSystemGraphSimplePainting : public GeometryPainting {
private:
    std::shared_ptr<SetSystemGraph<Set_system>> m_ssg;
    double m_padding;
    // Width of the space the layout keeps free around each edge (the orthogonal layout's separation), or 0.
    double m_edgeSpace;
    // If set, the positions and bends used instead of the graph's own (attributes of the same graph).
    std::shared_ptr<const ogdf::GraphAttributes> m_GA;
    // If set, these edges are drawn instead of the graph's, as one parallel line per set in the set's colour.
    std::optional<std::vector<SupportEdgeDrawing>> m_edges;
    std::vector<Color> m_colors;

public:
    SetSystemGraphSimplePainting(std::shared_ptr<SetSystemGraph<Set_system>> ssg, double padding, double edgeSpace = 0,
                                 std::shared_ptr<const ogdf::GraphAttributes> GA = nullptr,
                                 std::optional<std::vector<SupportEdgeDrawing>> edges = std::nullopt,
                                 std::vector<Color> colors = {}) :
        m_ssg(ssg), m_padding(padding), m_edgeSpace(edgeSpace), m_GA(std::move(GA)), m_edges(std::move(edges)),
        m_colors(std::move(colors)) {};

	 void paint(GeometryRenderer& renderer) const override {
        auto& G = m_ssg->m_G;
        const auto& GA = m_GA ? *m_GA : m_ssg->m_GA;
        auto& ss = m_ssg->m_ss;
        auto& setSystemHandles = m_ssg->m_setSystemHandles;

        using namespace cartocrow;

        // The edges as laid out. They run into the nodes, which are drawn on top of them.
        std::vector<Polyline<Inexact>> polylines;
        if (m_edges) {
            for (const auto& d : *m_edges) polylines.push_back(d.polyline);
        } else {
            for (auto e : G.edges) {
                polylines.push_back(getPolyline(e, GA));
            }
        }

        // The space the layout keeps free around each edge, in a faint colour under everything else.
        if (m_edgeSpace > 0) {
            renderer.setMode(GeometryRenderer::stroke);
            renderer.setStroke(Color(228, 232, 240), m_edgeSpace, true);
            for (auto& pl : polylines) {
                renderer.draw(pl);
            }
        }

        renderer.setMode(GeometryRenderer::stroke);
        if (m_edges) {
            // One line per set, side by side, ordered by set index. On screen the lines are a fixed number of pixels
            // wide at every zoom level, so the offsets between them follow the zoom; other renderers (export) get
            // lines half a padding wide.
            // (setStroke's absoluteWidth = true means a width in drawing coordinates, false one in screen pixels.)
            double width = m_padding / 2;
            double strokeWidth = width;
            bool absolute = true;
            if (auto* widget = dynamic_cast<GeometryWidget*>(&renderer)) {
                strokeWidth = 3;
                width = strokeWidth / widget->zoomFactor();
                absolute = false;
            }
            for (const auto& d : *m_edges) {
                for (size_t j = 0; j < d.sets.size(); ++j) {
                    double offset = (static_cast<double>(j) - (static_cast<double>(d.sets.size()) - 1) / 2) * width;
                    renderer.setStroke(m_colors[d.sets[j] % m_colors.size()], strokeWidth, absolute);
                    renderer.draw(offsetPolyline(d.polyline, offset));
                }
            }
        } else {
            for (auto& pl : polylines) {
                renderer.setStroke(Color(0, 0, 0), 1, true);
                renderer.draw(pl);
            }
        }

        // The full rectangle of each node, in a faint colour, on top of the edges.
        for (const auto& node : G.nodes) {
            Rectangle<Inexact> box(GA.x(node) - GA.width(node) / 2, GA.y(node) - GA.height(node) / 2,
                                   GA.x(node) + GA.width(node) / 2, GA.y(node) + GA.height(node) / 2);
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
            renderer.setFill(Color(240, 242, 246));
            renderer.setStroke(Color(200, 205, 215), 1, true);
            renderer.draw(box);
        }

        for (const auto& node : G.nodes) {
            auto handle = *m_ssg->m_setSystemHandles[node];
            if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&handle)) {
                auto& eh = *ehP;
                auto elmntPoint = getPoint(node, GA) + elementOffset(ss, eh, m_padding);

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
