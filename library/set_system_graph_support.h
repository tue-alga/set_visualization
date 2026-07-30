#pragma once

#include "set_system_graph.h"

namespace cartocrow::set_visualization {
template <class Set_system>
struct SetSystemGraphSupport : public SetSystemGraph<Set_system> {
    using Set_System = Set_system;

    ogdf::EdgeArray<std::vector<typename Set_system::Set_handle>> m_edgeToSets;

    SetSystemGraphSupport(Set_system& ss) : SetSystemGraph<Set_system>(ss), m_edgeToSets(this->m_G) {};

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
    auto& elementHandles = sup->m_elementHandles;
    GA.addAttributes(GraphAttributes::nodeGraphics);

    for (const auto& eh : ssg.m_ss.elementHandles()) {
        elmntIndexToNode.push_back(G.newNode());
        elementHandles[elmntIndexToNode.back()] = eh;
        if (ssg.m_GA.has(ogdf::GraphAttributes::nodeGraphics)) {
            GA.width(elmntIndexToNode.back()) = ssg.m_GA.width(ssg.m_elmntIndexToNode[eh.index]);
            GA.height(elmntIndexToNode.back()) = ssg.m_GA.height(ssg.m_elmntIndexToNode[eh.index]);
        }
    }

    for (auto sh : ssg.m_ss.setHandles()) {
        auto setGraph = ssg.getSetGraph(sh);
        EdgeArray<double> weights(setGraph->m_G);

        for (edge e : setGraph->m_G.edges) {
            const double dx = setGraph->m_GA.x(e->source()) - setGraph->m_GA.x(e->target());
            const double dy = setGraph->m_GA.y(e->source()) - setGraph->m_GA.y(e->target());
            weights[e] = std::sqrt(dx * dx + dy * dy);
        }

        EdgeArray<bool> isInTree(setGraph->m_G, false);
        computeMinST(setGraph->m_G, weights, isInTree);

        for (edge e : setGraph->m_G.edges) {
            auto& u = elmntIndexToNode[setGraph->m_elementHandles[e->source()]->index];
            auto& v = elmntIndexToNode[setGraph->m_elementHandles[e->target()]->index];

            if (isInTree[e]) {
                auto existing = edgeExists(u, v);
                auto edge = existing == nullptr ? G.newEdge(u, v) : existing;
                sup->m_edgeToSets[edge].push_back(sh);
            }
        }
    }

    return sup;
}
}