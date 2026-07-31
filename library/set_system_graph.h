#pragma once

#include <ogdf/basic/GraphAttributes.h>
#include <ogdf/fileformats/GraphIO.h>

#include "set_system.h"
#include "helpers.h"
#include "ogdf_helpers.h"

namespace cartocrow::set_visualization {
template <class Set_system>
struct SetGraph {
    ogdf::Graph m_G;
    ogdf::GraphAttributes m_GA;
    typename Set_system::Set_handle m_setHandle;
    ogdf::NodeArray<std::optional<typename Set_system::Element_handle>> m_elementHandles;

    SetGraph(typename Set_system::Set_handle setHandle) : m_setHandle(setHandle), m_GA(m_G, ogdf::GraphAttributes::nodeGraphics | ogdf::GraphAttributes::nodeType |
          ogdf::GraphAttributes::edgeGraphics | ogdf::GraphAttributes::edgeType), m_elementHandles(m_G) {};
};

template <class Set_system>
struct SetSystemGraph {
    Set_system& m_ss;
    ogdf::Graph m_G;
    ogdf::GraphAttributes m_GA;

    // Map from set system element index to node
    std::vector<ogdf::node> m_elmntIndexToNode;
    ogdf::NodeArray<std::optional<typename Set_system::Element_handle>> m_elementHandles;
    
    SetSystemGraph(Set_system& ss) : m_ss(ss), m_GA(m_G, ogdf::GraphAttributes::nodeGraphics | ogdf::GraphAttributes::nodeType |
          ogdf::GraphAttributes::edgeGraphics | ogdf::GraphAttributes::edgeType), m_elementHandles(m_G) {};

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

        return m_ss.commonSets(*m_elementHandles[s], *m_elementHandles[t]);
    }

    std::shared_ptr<SetGraph<Set_system>> getSetGraph(typename Set_system::Set_handle sh) {
        auto setGraph = std::make_shared<SetGraph<Set_system>>(sh);
        auto& G = setGraph->m_G;
        auto& GA = setGraph->m_GA;
        auto& elementHandles = setGraph->m_elementHandles;

        using namespace ogdf;

        std::vector<node> nodes;

        ogdf::NodeArray<std::optional<ogdf::node>> ogNodeToNew(m_G);
        
        for (const auto& ogNode : m_G.nodes) {
            auto eh = *m_elementHandles[ogNode];
            if (!m_ss.isElementOf(eh, sh)) continue;
            auto newNode = G.newNode();
            ogNodeToNew[ogNode] = newNode;
            elementHandles[newNode] = eh;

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
    static element2Section(Set_system& ss, double padding) {
        using namespace ogdf;

        auto ssg = std::make_shared<SetSystemGraph<Set_system>>(ss);
        ogdf::Graph& G = ssg->m_G;
        ogdf::GraphAttributes& GA = ssg->m_GA;
        auto& elmntIndexToNode = ssg->m_elmntIndexToNode;
        GA.addAttributes(GraphAttributes::nodeGraphics);

        const auto elementHandles = ss.elementHandles();

        for (const auto& elmntHandle : elementHandles) {
            elmntIndexToNode.push_back(G.newNode());
            ssg->m_elementHandles[elmntIndexToNode.back()] = elmntHandle;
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
            
            auto maxPadding = ss.setsOf(h).size() * padding;
            GA.width(v) = h->width() + 2 * maxPadding;
            GA.height(v) = h->height() + 2 * maxPadding;
            GA.x(v) = 0;
            GA.y(v) = 0;
            ++index;
        }

        return ssg;
    }
};
}