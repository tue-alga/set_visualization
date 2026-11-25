#pragma once

#include <ogdf/basic/GraphAttributes.h>
#include <ogdf/fileformats/GraphIO.h>

#include "set_system.h"
#include "helpers.h"
#include "ogdf_helpers.h"

namespace cartocrow::set_visualization {
// The name of set sh attached to element e to be drawn in the set's ring (see Zone::ringLabels), or nullptr.
// Elements without attached names, such as plain text elements, have none.
template <class Element, class Set_handle>
const DrawableObject* attachedRingLabel(const Element& e, const Set_handle& sh) {
    if constexpr (requires { e.ringLabel(sh.ptr.get()); }) {
        return e.ringLabel(sh.ptr.get());
    } else {
        return nullptr;
    }
}

// The corner where element e's set names go (see Zone::labelCorner); top left for elements without that choice.
template <class Element>
LabelCorner labelCornerOf(const Element& e) {
    if constexpr (requires { e.labelCorner; }) {
        return e.labelCorner;
    } else {
        return LabelCorner::TopLeft;
    }
}

// The rings of element eh placed with its bottom-left corner at elementPos, one for each of its sets in setsOf
// order (outermost first), before smoothing. Ring k is the element's rectangle grown by padding per ring. If the
// name of set k is attached to the element as a ring label, ring k also extends by the name's height, upwards or
// with the labels at the bottom downwards, and to the right as far as needed, so that the name fits between
// ring k and the next ring inwards.
template <class Set_system>
std::vector<Rectangle<Inexact>> ringRects(const Set_system& ss, const typename Set_system::Element_handle& eh,
                                          Point<Inexact> elementPos, double padding) {
    const auto& sets = ss.setsOf(eh);
    size_t n = sets.size();
    bool atBottom = labelsAtBottom(labelCornerOf(*eh));
    std::vector<Rectangle<Inexact>> rings(n);
    Rectangle<Inexact> e = eh->rectangle(elementPos);
    for (size_t k = n; k-- > 0;) {
        double d = padding * static_cast<double>(n - k);
        double left = e.xmin() - d;
        double bottom = e.ymin() - d;
        double right = e.xmax() + d;
        double top = e.ymax() + d;
        if (k + 1 < n) {
            right = std::max(right, rings[k + 1].xmax() + padding);
            if (atBottom) {
                bottom = rings[k + 1].ymin() - padding;
            } else {
                top = rings[k + 1].ymax() + padding;
            }
        }
        if (const auto* label = attachedRingLabel(*eh, sets[k])) {
            right = std::max(right, left + label->width() + 2 * padding);
            if (atBottom) {
                bottom -= label->height();
            } else {
                top += label->height();
            }
        }
        rings[k] = Rectangle<Inexact>(left, bottom, right, top);
    }
    return rings;
}

// Offset from the bottom-left corner of element eh's node (its outer ring) to the element's own bottom-left corner.
// This is padding * (number of sets) in both directions, plus, with the labels at the bottom, the height the ring
// labels add below the element.
template <class Set_system>
Vector<Inexact> elementOffset(const Set_system& ss, const typename Set_system::Element_handle& eh, double padding) {
    auto rings = ringRects(ss, eh, Point<Inexact>(0, 0), padding);
    if (rings.empty()) return {0, 0};
    return {-rings.front().xmin(), -rings.front().ymin()};
}

// The rectangle of the name of set k in its ring, given element eh's rings, or nothing if k has no ring label.
// The name lies in the space ring k has beyond the next ring inwards (above it, or below it with the labels at the
// bottom), padding from the ring's left edge, or right edge with the labels at the right.
template <class Set_system>
std::optional<Rectangle<Inexact>> ringLabelRect(const Set_system& ss, const typename Set_system::Element_handle& eh,
                                                const std::vector<Rectangle<Inexact>>& rings, size_t k, double padding) {
    const auto& sets = ss.setsOf(eh);
    if (k + 1 >= sets.size()) return std::nullopt;
    const auto* label = attachedRingLabel(*eh, sets[k]);
    if (!label) return std::nullopt;
    auto corner = labelCornerOf(*eh);
    double x = labelsAtRight(corner) ? rings[k].xmax() - padding - label->width() : rings[k].xmin() + padding;
    double y = labelsAtBottom(corner) ? rings[k].ymin() + padding / 2 : rings[k + 1].ymax() + padding / 2;
    return Rectangle<Inexact>(x, y, x + label->width(), y + label->height());
}

// Width and height of the node of element eh: its outer ring, or the element itself if it has no sets. The size
// does not depend on the label corner.
template <class Set_system>
std::pair<double, double> elementNodeSize(const Set_system& ss, const typename Set_system::Element_handle& eh, double padding) {
    auto rings = ringRects(ss, eh, Point<Inexact>(0, 0), padding);
    if (rings.empty()) return {eh->width(), eh->height()};
    return {rings.front().xmax() - rings.front().xmin(), rings.front().ymax() - rings.front().ymin()};
}

template <class Set_system>
struct SetGraph {
    ogdf::Graph m_G;
    ogdf::GraphAttributes m_GA;
    typename Set_system::Set_handle m_setHandle;
    ogdf::NodeArray<std::optional<std::variant<typename Set_system::Element_handle, typename Set_system::Set_handle>>> m_setSystemHandles;

    SetGraph(typename Set_system::Set_handle setHandle) : m_setHandle(setHandle), m_GA(m_G, ogdf::GraphAttributes::nodeGraphics | ogdf::GraphAttributes::nodeType |
          ogdf::GraphAttributes::edgeGraphics | ogdf::GraphAttributes::edgeType), m_setSystemHandles(m_G) {};
};

template <class Set_system>
struct SetSystemGraph {
    const Set_system& m_ss;
    ogdf::Graph m_G;
    ogdf::GraphAttributes m_GA;

    // Map from set system to node
    std::vector<ogdf::node> m_elmntIndexToNode;
    std::vector<ogdf::node> m_setIndexToNode;

    // Map from node to set system
    ogdf::NodeArray<std::optional<std::variant<typename Set_system::Element_handle, typename Set_system::Set_handle>>> m_setSystemHandles;
    
    SetSystemGraph(const Set_system& ss) : m_ss(ss), m_GA(m_G, ogdf::GraphAttributes::nodeGraphics | ogdf::GraphAttributes::nodeType |
          ogdf::GraphAttributes::edgeGraphics | ogdf::GraphAttributes::edgeType), m_setSystemHandles(m_G) {};

    ogdf::node handleToNode(std::variant<typename Set_system::Element_handle, typename Set_system::Set_handle>& handle) {
        if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&handle)) {
            return m_elmntIndexToNode[ehP->index];
        } else if (auto* shP = std::get_if<typename Set_system::Set_handle>(&handle)) {
            return m_setIndexToNode[shP->index];
        }
        throw std::runtime_error("Unknown variant type!");
    }

    Box bbox() {
        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        std::optional<Box> bbox;
        for (int i = 0; i < m_ss.elements().size(); ++i) {
            Box box(points[i].x(), points[i].y(), points[i].x() + m_ss.elements()[i]->width(), points[i].y() + m_ss.elements()[i]->height());
            if (!bbox.has_value()) {
                bbox = box;
            } else {
                *bbox += box;
            }
        }

        for (const auto pl : polylines) {
            *bbox += pl.bbox();
        }

        return *bbox;
    }

    virtual
    std::vector<typename Set_system::Set_handle>
    edgeToSets(ogdf::edge edge) {
        auto s = edge->source();
        auto t = edge->target();
        if (std::holds_alternative<typename Set_system::Set_handle>(*m_setSystemHandles[s]) || std::holds_alternative<typename Set_system::Set_handle>(*m_setSystemHandles[t])) {
            std::vector<typename Set_system::Set_handle> sets;
            if (std::holds_alternative<typename Set_system::Set_handle>(*m_setSystemHandles[s])) {
                sets.push_back(std::get<typename Set_system::Set_handle>(*m_setSystemHandles[s]));
            }
            if (std::holds_alternative<typename Set_system::Set_handle>(*m_setSystemHandles[t])) {
                sets.push_back(std::get<typename Set_system::Set_handle>(*m_setSystemHandles[t]));
            }
            return sets;
        }
        auto sElmnt = std::get<typename Set_system::Element_handle>(*m_setSystemHandles[s]);
        auto tElmnt = std::get<typename Set_system::Element_handle>(*m_setSystemHandles[t]);
        return m_ss.commonSets(sElmnt, tElmnt);
    }

    std::shared_ptr<SetGraph<Set_system>> getSetGraph(typename Set_system::Set_handle sh) {
        auto setGraph = std::make_shared<SetGraph<Set_system>>(sh);
        auto& G = setGraph->m_G;
        auto& GA = setGraph->m_GA;
        auto& setSystemHandles = setGraph->m_setSystemHandles;

        using namespace ogdf;

        std::vector<node> nodes;

        ogdf::NodeArray<std::optional<ogdf::node>> ogNodeToNew(m_G);
        
        for (const auto& ogNode : m_G.nodes) {
            auto h = *m_setSystemHandles[ogNode];
            if (auto shP = std::get_if<typename Set_system::Set_handle>(&h)) {
                if (*shP != sh) {
                    continue;
                }
            }
            if (auto ehP = std::get_if<typename Set_system::Element_handle>(&h)) {
                if (!m_ss.isElementOf(*ehP, sh)) continue;
            }
            auto newNode = G.newNode();
            ogNodeToNew[ogNode] = newNode;
            setSystemHandles[newNode] = h;

            if (m_GA.has(ogdf::GraphAttributes::nodeGraphics)) {
                GA.width(newNode) = m_GA.width(ogNode);
                GA.height(newNode) = m_GA.height(ogNode);
                GA.x(newNode) = m_GA.x(ogNode);
                GA.y(newNode) = m_GA.y(ogNode);
            }
        }

        for (const auto& ogEdge : m_G.edges) {
            auto s = ogNodeToNew[ogEdge->source()];
            auto t = ogNodeToNew[ogEdge->target()];
            if (!s || !t) continue;
            
            auto newEdge = G.newEdge(*s, *t);
            if (m_GA.has(ogdf::GraphAttributes::edgeGraphics)) {
                GA.bends(newEdge) = m_GA.bends(ogEdge);
            }
        }

        return setGraph;
    }

    std::shared_ptr<SetSystemGraph<Set_system>>
    static element2Section(const Set_system& ss, double padding) {
        using namespace ogdf;

        auto ssg = std::make_shared<SetSystemGraph<Set_system>>(ss);
        ogdf::Graph& G = ssg->m_G;
        ogdf::GraphAttributes& GA = ssg->m_GA;
        auto& elmntIndexToNode = ssg->m_elmntIndexToNode;
        GA.addAttributes(GraphAttributes::nodeGraphics);

        const auto elementHandles = ss.elementHandles();

        for (const auto& elmntHandle : elementHandles) {
            elmntIndexToNode.push_back(G.newNode());
            ssg->m_setSystemHandles[elmntIndexToNode.back()] = elmntHandle;
        }

        for (int hI = 0; hI < elementHandles.size(); ++hI) {
            auto& h1 = elementHandles[hI];
            for (int hJ = hI + 1; hJ < elementHandles.size(); ++hJ) {
                auto& h2 = elementHandles[hJ];

                if (!ss.commonSets(h1, h2).empty()) {
                    G.newEdge(elmntIndexToNode[hI], elmntIndexToNode[hJ]);
                }
            }
        }

        int index = 0;
        for (node v : G.nodes) {
            auto h = elementHandles[index];
            
            auto [w, hgt] = elementNodeSize(ss, h, padding);
            GA.width(v) = w;
            GA.height(v) = hgt;
            GA.x(v) = 0;
            GA.y(v) = 0;
            ++index;
        }

        return ssg;
    }

    std::shared_ptr<SetSystemGraph<Set_system>>
    static bipartite(const Set_system& ss, double padding) {
        using namespace ogdf;

        auto ssg = std::make_shared<SetSystemGraph<Set_system>>(ss);
        ogdf::Graph& G = ssg->m_G;
        ogdf::GraphAttributes& GA = ssg->m_GA;
        auto& elmntIndexToNode = ssg->m_elmntIndexToNode;
        auto& setIndexToNode = ssg->m_setIndexToNode;

        for (const auto& eh : ss.elementHandles()) {
            elmntIndexToNode.push_back(G.newNode());
            auto& newNode = elmntIndexToNode.back();
            ssg->m_setSystemHandles[elmntIndexToNode.back()] = eh;

            auto [w, h] = elementNodeSize(ss, eh, padding);
            GA.width(newNode) = w;
            GA.height(newNode) = h;
            GA.x(newNode) = 0;
            GA.y(newNode) = 0;
        }

        for (const auto& sh : ss.setHandles()) {
            setIndexToNode.push_back(G.newNode());
            auto& newNode = setIndexToNode.back();

            GA.width(newNode) = sh->width() + 2 * padding;
            GA.height(newNode) = sh->height() + 2 * padding;
            GA.x(newNode) = 0;
            GA.y(newNode) = 0;

            ssg->m_setSystemHandles[newNode] = sh;

            for (const auto& eh : ss.elementsOf(sh)) {
                G.newEdge(newNode, elmntIndexToNode[eh.index]);
            }
        }

        return ssg;
    }
};
// For each element node of g with set names, chooses the corner for the names (see Zone::labelCorner) where the
// bands of the node's edges cover them least: the first of top left, top right, bottom left and bottom right that
// no band covers, or else the one with the smallest covered area. The node sizes do not change.
// A band is estimated from the edge's polyline into the node (getPolyline), extended to the node centre to cover
// jogs and diagonal ends, with the half width of a thin band for the edge's sets. With wide edges on, a wide band
// may cover the whole side where the edge leaves the node, so that half of the node is counted as covered too.
template <class Set_system>
void chooseLabelCorners(SetSystemGraph<Set_system>& g, double padding, bool wideEdges) {
    using namespace ogdf;
    using Element_handle = typename Set_system::Element_handle;

    const auto& GA = g.m_GA;
    for (node x : g.m_G.nodes) {
        auto handle = *g.m_setSystemHandles[x];
        auto* ehP = std::get_if<Element_handle>(&handle);
        if (!ehP) continue;
        auto& eh = *ehP;
        if constexpr (!requires { eh->labelCorner; }) {
            return;
        } else {
            double cx = GA.x(x), cy = GA.y(x), hw = GA.width(x) / 2, hh = GA.height(x) / 2;
            Rectangle<Inexact> box(cx - hw, cy - hh, cx + hw, cy + hh);

            // The polylines of x's edges, starting at x's centre, and the indices of their sets (ascending: the
            // first set has the widest band).
            struct EdgeBand {
                std::vector<Point<Inexact>> pts;
                std::vector<size_t> setIndices;
            };
            std::vector<EdgeBand> bands;
            for (adjEntry adj : x->adjEntries) {
                edge e = adj->theEdge();
                auto pl = getPolyline(e, GA);
                EdgeBand band;
                band.pts.assign(pl.vertices_begin(), pl.vertices_end());
                if (e->source() != x) std::reverse(band.pts.begin(), band.pts.end());
                band.pts.insert(band.pts.begin(), Point<Inexact>(cx, cy));
                for (const auto& sh : g.edgeToSets(e)) band.setIndices.push_back(sh.index);
                std::sort(band.setIndices.begin(), band.setIndices.end());
                bands.push_back(std::move(band));
            }

            // Boxes covered near x by the bands of sets drawn after the set with index setIndex. Bands of sets
            // drawn before it lie under its ring and do not hide its name.
            auto coveredBy = [&](size_t setIndex) {
                std::vector<Rectangle<Inexact>> covered;
                for (const auto& band : bands) {
                    auto later = std::upper_bound(band.setIndices.begin(), band.setIndices.end(), setIndex);
                    if (later == band.setIndices.end()) continue;
                    // The widest band of those sets is the thin band of the first of them.
                    double position = static_cast<double>(later - band.setIndices.begin());
                    double halfWidth = (static_cast<double>(band.setIndices.size()) - 0.5 - position) * padding;
                    // Each segment in short pieces, so that the boxes follow diagonal segments closely.
                    double step = std::max(halfWidth, padding);
                    const auto& pts = band.pts;
                    for (size_t i = 0; i + 1 < pts.size(); ++i) {
                        auto a = pts[i];
                        auto d = pts[i + 1] - pts[i];
                        int pieces = std::max(1, static_cast<int>(std::ceil(std::sqrt(d.squared_length()) / step)));
                        for (int j = 0; j < pieces; ++j) {
                            auto p = a + d * (static_cast<double>(j) / pieces);
                            auto q = a + d * (static_cast<double>(j + 1) / pieces);
                            covered.emplace_back(std::min(p.x(), q.x()) - halfWidth, std::min(p.y(), q.y()) - halfWidth,
                                                 std::max(p.x(), q.x()) + halfWidth, std::max(p.y(), q.y()) + halfWidth);
                        }
                    }
                    if (wideEdges && pts.size() >= 3) {
                        // A wide band may cover the whole side through which the edge leaves the node: the side
                        // towards the first point outside the node.
                        Point<Inexact> q = pts.back();
                        for (const auto& p : pts) {
                            if (std::abs(p.x() - cx) > hw || std::abs(p.y() - cy) > hh) { q = p; break; }
                        }
                        double dx = q.x() - cx, dy = q.y() - cy;
                        if (std::abs(dx) * hh > std::abs(dy) * hw) {
                            covered.emplace_back(dx > 0 ? cx : box.xmin(), box.ymin(), dx > 0 ? box.xmax() : cx, box.ymax());
                        } else {
                            covered.emplace_back(box.xmin(), dy > 0 ? cy : box.ymin(), box.xmax(), dy > 0 ? box.ymax() : cy);
                        }
                    }
                }
                return covered;
            };

            auto overlapArea = [](const Rectangle<Inexact>& a, const Rectangle<Inexact>& b) {
                double w = std::min(a.xmax(), b.xmax()) - std::max(a.xmin(), b.xmin());
                double h = std::min(a.ymax(), b.ymax()) - std::max(a.ymin(), b.ymin());
                return w > 0 && h > 0 ? w * h : 0.0;
            };

            // Only the names in the rings count: the zone's title belongs to its innermost set, which is drawn last
            // at this node, so no band hides it.
            const auto& sets = g.m_ss.setsOf(eh);
            bool hasLabels = false;
            LabelCorner best = LabelCorner::TopLeft;
            double bestArea = std::numeric_limits<double>::infinity();
            for (auto corner : {LabelCorner::TopLeft, LabelCorner::TopRight, LabelCorner::BottomLeft, LabelCorner::BottomRight}) {
                eh->labelCorner = corner;
                auto elementPos = Point<Inexact>(box.xmin(), box.ymin()) + elementOffset(g.m_ss, eh, padding);
                auto rings = ringRects(g.m_ss, eh, elementPos, padding);
                double area = 0;
                for (size_t k = 0; k < rings.size(); ++k) {
                    auto r = ringLabelRect(g.m_ss, eh, rings, k, padding);
                    if (!r) continue;
                    hasLabels = true;
                    for (const auto& c : coveredBy(sets[k].index)) area += overlapArea(*r, c);
                }
                if (!hasLabels) break;
                if (area < bestArea) {
                    bestArea = area;
                    best = corner;
                }
                if (area == 0) break;
            }
            eh->labelCorner = hasLabels ? best : LabelCorner::TopLeft;
        }
    }
}
}
