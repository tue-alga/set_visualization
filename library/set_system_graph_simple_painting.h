#pragma once

#include "set_system_graph.h"

#include <cartocrow/renderer/geometry_painting.h>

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
    // The colour of each set, by set index; read only when painting, so it can change afterwards.
    std::shared_ptr<const std::vector<Color>> m_colors;

public:
    SetSystemGraphSimplePainting(std::shared_ptr<SetSystemGraph<Set_system>> ssg, double padding, double edgeSpace = 0,
                                 std::shared_ptr<const ogdf::GraphAttributes> GA = nullptr,
                                 std::optional<std::vector<SupportEdgeDrawing>> edges = std::nullopt,
                                 std::shared_ptr<const std::vector<Color>> colors = nullptr) :
        m_ssg(ssg), m_padding(padding), m_edgeSpace(edgeSpace), m_GA(std::move(GA)), m_edges(std::move(edges)),
        m_colors(std::move(colors)) {};

    // The background of set set index's name: the set's colour, or dark grey without colours.
    Color setColor(size_t index) const {
        if (!m_colors || m_colors->empty()) return Color(110, 110, 110);
        return (*m_colors)[index % m_colors->size()];
    }

	 void paint(GeometryRenderer& renderer) const override {
        auto& G = m_ssg->m_G;
        const auto& GA = m_GA ? *m_GA : m_ssg->m_GA;
        auto& ss = m_ssg->m_ss;
        auto& setSystemHandles = m_ssg->m_setSystemHandles;

        using namespace cartocrow;

        // The edges as laid out. They run to the node centres, under the elements.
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

        // The full rectangle of each node, in a faint colour, under the edges.
        for (const auto& node : G.nodes) {
            Rectangle<Inexact> box(GA.x(node) - GA.width(node) / 2, GA.y(node) - GA.height(node) / 2,
                                   GA.x(node) + GA.width(node) / 2, GA.y(node) + GA.height(node) / 2);
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
            renderer.setFill(Color(240, 242, 246));
            renderer.setStroke(Color(200, 205, 215), fontScale(), true);
            renderer.draw(box);
        }

        renderer.setMode(GeometryRenderer::stroke);
        if (m_edges) {
            // One line per set, side by side, ordered by set index, each half a padding wide in drawing coordinates
            // (absoluteWidth = true), so that the screen and exports look the same.
            double width = m_padding / 2;
            for (const auto& d : *m_edges) {
                for (size_t j = 0; j < d.sets.size(); ++j) {
                    double offset = (static_cast<double>(j) - (static_cast<double>(d.sets.size()) - 1) / 2) * width;
                    renderer.setStroke((*m_colors)[d.sets[j] % m_colors->size()], width, true);
                    renderer.draw(offsetPolyline(d.polyline, offset));
                }
            }
        } else {
            for (auto& pl : polylines) {
                renderer.setStroke(Color(0, 0, 0), fontScale(), true);
                renderer.draw(pl);
            }
        }

        for (const auto& node : G.nodes) {
            auto handle = *m_ssg->m_setSystemHandles[node];
            if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&handle)) {
                auto& eh = *ehP;
                // The kelp painting chooses the corner of a zone's set names for its rings; this drawing has no
                // rings, so the names always go at the top left. The corner is restored after drawing.
                std::optional<LabelCorner> kelpCorner;
                if constexpr (requires { eh->labelCorner; }) {
                    kelpCorner = eh->labelCorner;
                    eh->labelCorner = LabelCorner::TopLeft;
                }
                auto elmntPoint = getPoint(node, GA) + elementOffset(ss, eh, m_padding);

                // Set names are drawn in white, on their set's colour; other elements get no background.
                // The title is the name of the element's last (top-most) set.
                if (eh->containsSetLabel()) {
                    renderer.setMode(GeometryRenderer::fill);
                    renderer.setFill(setColor(ss.setsOf(eh).back().index));
                    renderer.draw(eh->rectangle(elmntPoint));
                }
                renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
                renderer.setStroke(Color(0, 0, 0), 2.0 * fontScale(), true);
                renderer.setFill(Color(0, 0, 0));
                eh->draw(renderer, elmntPoint);

                // The names of other sets attached to a zone (drawn in their rings in the kelp painting), stacked
                // above the title, the innermost set nearest, each on its set's colour.
                if constexpr (requires { eh->ringLabels; }) {
                    std::vector<std::pair<size_t, const SetLabelObject*>> labels;
                    for (const auto& [set, label] : eh->ringLabels) {
                        for (const auto& sh : ss.setHandles()) {
                            if (sh.ptr == set) labels.emplace_back(sh.index, label.get());
                        }
                    }
                    std::sort(labels.begin(), labels.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
                    auto r = eh->rectangle(elmntPoint);
                    double y = r.ymax();
                    for (const auto& [index, label] : labels) {
                        Rectangle<Inexact> box(r.xmin(), y, r.xmin() + label->width(), y + label->height());
                        renderer.setMode(GeometryRenderer::fill);
                        renderer.setFill(setColor(index));
                        renderer.draw(box);
                        label->draw(renderer, {r.xmin(), y});
                        y += label->height();
                    }
                    eh->labelCorner = *kelpCorner;
                }

            } else if (auto* shP = std::get_if<typename Set_system::Set_handle>(&handle)) {
                auto& sh = *shP;

                auto elmntPoint = getPoint(node, GA) + Vector<Inexact>(m_padding, m_padding);
                renderer.setMode(GeometryRenderer::fill);
                renderer.setFill(Color(255, 255, 255));
                renderer.draw(sh->rectangle(elmntPoint));
                renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
                renderer.setStroke(Color(0, 0, 0), 2.0 * fontScale(), true);
                renderer.setFill(Color(0, 0, 0));
                sh->draw(renderer, elmntPoint);
            }
        }
     }
};
}
