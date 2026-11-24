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

// The rings of element eh placed with its bottom-left corner at elementPos, one for each of its sets in setsOf
// order (outermost first), before smoothing. Ring k is the element's rectangle grown by padding per ring. If the
// name of set k is attached to the element as a ring label, ring k also extends upwards by the name's height, and
// to the right as far as needed, so that the name fits between ring k and the next ring inwards. The element's
// bottom-left corner stays at padding * (number of sets) from the outer ring's bottom-left corner.
template <class Set_system>
std::vector<Rectangle<Inexact>> ringRects(const Set_system& ss, const typename Set_system::Element_handle& eh,
                                          Point<Inexact> elementPos, double padding) {
    const auto& sets = ss.setsOf(eh);
    size_t n = sets.size();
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
            top = rings[k + 1].ymax() + padding;
        }
        if (const auto* label = attachedRingLabel(*eh, sets[k])) {
            right = std::max(right, left + label->width() + 2 * padding);
            top += label->height();
        }
        rings[k] = Rectangle<Inexact>(left, bottom, right, top);
    }
    return rings;
}

// Width and height of the node of element eh: its outer ring, or the element itself if it has no sets.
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
}