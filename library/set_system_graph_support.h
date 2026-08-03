#pragma once

#include "set_system_graph.h"

namespace cartocrow::set_visualization {
template <class Set_system>
struct SetSystemGraphSupport : public SetSystemGraph<Set_system> {
    using Set_System = Set_system;

    ogdf::EdgeArray<std::vector<typename Set_system::Set_handle>> m_edgeToSets;

    SetSystemGraphSupport(const Set_system& ss) : SetSystemGraph<Set_system>(ss), m_edgeToSets(this->m_G) {};

    std::vector<typename Set_system::Set_handle>
    edgeToSets(ogdf::edge edge) override {
        return m_edgeToSets[edge];
    }
};

template <class Set_system>
std::shared_ptr<SetSystemGraphSupport<Set_system>>
mstApproximateSupport(SetSystemGraph<Set_system>& ssg) {
    using namespace ogdf;

    auto sup = std::make_shared<SetSystemGraphSupport<Set_system>>(ssg.m_ss);
    ogdf::Graph& G = sup->m_G;
    ogdf::GraphAttributes& GA = sup->m_GA;
    auto& elmntIndexToNode = sup->m_elmntIndexToNode;
    auto& setIndexToNode = sup->m_setIndexToNode;
    auto& setSystemHandles = sup->m_setSystemHandles;
    GA.addAttributes(GraphAttributes::nodeGraphics);

    //for (const auto& eh : ssg.m_ss.elementHandles()) {
    //    elmntIndexToNode.push_back(G.newNode());
    //    elementHandles[elmntIndexToNode.back()] = eh;
    //    if (ssg.m_GA.has(ogdf::GraphAttributes::nodeGraphics)) {
    //        auto& supportNode = elmntIndexToNode.back();
    //        auto& ogNode = ssg.m_elmntIndexToNode[eh.index];
    //        GA.width(supportNode) = ssg.m_GA.width(ogNode);
    //        GA.height(supportNode) = ssg.m_GA.height(ogNode);
    //        GA.x(supportNode) = ssg.m_GA.x(ogNode);
    //        GA.y(supportNode) = ssg.m_GA.y(ogNode);
    //    }
    //}

    elmntIndexToNode.resize(ssg.m_ss.elements().size());
    setIndexToNode.resize(ssg.m_ss.sets().size());

    for (const auto& ogNode : ssg.m_G.nodes) {
        auto newNode = G.newNode();
        auto h = ssg.m_setSystemHandles[ogNode];
        setSystemHandles[newNode] = h;
        if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&*h)) {
            elmntIndexToNode[ehP->index] = newNode;
        } else if (auto* shP = std::get_if<typename Set_system::Set_handle>(&*h)) {
            setIndexToNode[shP->index] = newNode;
        }

        if (ssg.m_GA.has(ogdf::GraphAttributes::nodeGraphics)) {
            GA.width(newNode) = ssg.m_GA.width(ogNode);
            GA.height(newNode) = ssg.m_GA.height(ogNode);
            GA.x(newNode) = ssg.m_GA.x(ogNode);
            GA.y(newNode) = ssg.m_GA.y(ogNode);
        }
    }

    for (auto sh : ssg.m_ss.setHandles()) {
        auto setGraph = ssg.getSetGraph(sh);
        EdgeArray<double> weights(setGraph->m_G);

        for (edge e : setGraph->m_G.edges) {
            double len = 0;
            auto pl = getPolyline(e, setGraph->m_GA);
            for (int i = 0; i < pl.num_vertices() - 1; ++i) {
                len += CGAL::sqrt(CGAL::squared_distance(pl.vertex(i), pl.vertex(i+1)));
            }
            weights[e] = len;
        }

        EdgeArray<bool> isInTree(setGraph->m_G, false);
        computeMinST(setGraph->m_G, weights, isInTree);

        for (edge e : setGraph->m_G.edges) {
            auto sourceHandle = *setGraph->m_setSystemHandles[e->source()];
            auto targetHandle = *setGraph->m_setSystemHandles[e->target()];

            auto u = sup->handleToNode(sourceHandle);
            auto v = sup->handleToNode(targetHandle);

            if (isInTree[e]) {
                auto existing = edgeExists(u, v);
                auto edge = existing == nullptr ? G.newEdge(u, v) : existing;
                
                GA.bends(edge) = setGraph->m_GA.bends(e);
                sup->m_edgeToSets[edge].push_back(sh);
            }
        }
    }

    return sup;
}
}