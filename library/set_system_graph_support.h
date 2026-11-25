#pragma once

#include "set_system_graph.h"

#include <map>
#include <memory>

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

// A support with the same nodes as ssg (with their handles, sizes and positions) and no edges yet.
template <class Set_system>
std::shared_ptr<SetSystemGraphSupport<Set_system>>
emptySupport(SetSystemGraph<Set_system>& ssg) {
    using namespace ogdf;

    auto sup = std::make_shared<SetSystemGraphSupport<Set_system>>(ssg.m_ss);
    Graph& G = sup->m_G;
    GraphAttributes& GA = sup->m_GA;
    GA.addAttributes(GraphAttributes::nodeGraphics);

    sup->m_elmntIndexToNode.resize(ssg.m_ss.elements().size());
    sup->m_setIndexToNode.resize(ssg.m_ss.sets().size());

    for (const auto& ogNode : ssg.m_G.nodes) {
        auto newNode = G.newNode();
        auto h = ssg.m_setSystemHandles[ogNode];
        sup->m_setSystemHandles[newNode] = h;
        if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&*h)) {
            sup->m_elmntIndexToNode[ehP->index] = newNode;
        } else if (auto* shP = std::get_if<typename Set_system::Set_handle>(&*h)) {
            sup->m_setIndexToNode[shP->index] = newNode;
        }

        if (ssg.m_GA.has(GraphAttributes::nodeGraphics)) {
            GA.width(newNode) = ssg.m_GA.width(ogNode);
            GA.height(newNode) = ssg.m_GA.height(ogNode);
            GA.x(newNode) = ssg.m_GA.x(ogNode);
            GA.y(newNode) = ssg.m_GA.y(ogNode);
        }
    }

    return sup;
}

// Euclidean edge weights of a set graph: the lengths of the edges' polylines.
template <class Set_system>
ogdf::EdgeArray<double> euclideanWeights(const SetGraph<Set_system>& setGraph) {
    ogdf::EdgeArray<double> weights(setGraph.m_G);
    for (ogdf::edge e : setGraph.m_G.edges) {
        double len = 0;
        auto pl = getPolyline(e, setGraph.m_GA);
        for (int i = 0; i < pl.num_vertices() - 1; ++i) {
            len += CGAL::sqrt(CGAL::squared_distance(pl.vertex(i), pl.vertex(i + 1)));
        }
        weights[e] = len;
    }
    return weights;
}

// The support node of the end of set graph edge e (source if source is true).
template <class Set_system>
ogdf::node supportNode(SetSystemGraphSupport<Set_system>& sup, const SetGraph<Set_system>& setGraph, ogdf::edge e, bool source) {
    auto handle = *setGraph.m_setSystemHandles[source ? e->source() : e->target()];
    return sup.handleToNode(handle);
}

// Adds the edges of set sh's spanning tree (the edges of setGraph with isInTree) to the support, and records that
// they belong to sh. An edge that is already in the support for another set is shared.
template <class Set_system>
void addTreeToSupport(SetSystemGraphSupport<Set_system>& sup, const SetGraph<Set_system>& setGraph,
                      const ogdf::EdgeArray<bool>& isInTree, const typename Set_system::Set_handle& sh) {
    for (ogdf::edge e : setGraph.m_G.edges) {
        if (!isInTree[e]) continue;
        auto u = supportNode(sup, setGraph, e, true);
        auto v = supportNode(sup, setGraph, e, false);
        auto existing = edgeExists(u, v);
        auto edge = existing == nullptr ? sup.m_G.newEdge(u, v) : existing;
        sup.m_GA.bends(edge) = setGraph.m_GA.bends(e);
        sup.m_edgeToSets[edge].push_back(sh);
    }
}

// The union of a Euclidean minimum spanning tree per set.
template <class Set_system>
std::shared_ptr<SetSystemGraphSupport<Set_system>>
mstApproximateSupport(SetSystemGraph<Set_system>& ssg) {
    auto sup = emptySupport(ssg);
    for (auto sh : ssg.m_ss.setHandles()) {
        auto setGraph = ssg.getSetGraph(sh);
        auto weights = euclideanWeights(*setGraph);
        ogdf::EdgeArray<bool> isInTree(setGraph->m_G, false);
        ogdf::computeMinST(setGraph->m_G, weights, isInTree);
        addTreeToSupport(*sup, *setGraph, isInTree, sh);
    }
    return sup;
}

// MSTIteration from Castermans et al., "Short Plane Supports for Spatial Hypergraphs" (JGAA 2019), Algorithm 1.
// The spanning trees of the sets are recomputed along the computation sequence <s_1, ..., s_k> repeated k times
// (k sets), as in the paper's experiments. Each time a set's tree is recomputed, its previous tree is first taken
// out of the support, and edges that the other sets' trees put in the support have weight 0, so that sets share
// edges where they can. The support is the union of the final trees.
template <class Set_system>
std::shared_ptr<SetSystemGraphSupport<Set_system>>
mstIterationSupport(SetSystemGraph<Set_system>& ssg) {
    using namespace ogdf;

    auto sup = emptySupport(ssg);
    auto setHandles = ssg.m_ss.setHandles();
    size_t k = setHandles.size();

    // Per set: its graph, Euclidean weights, current tree, and the support node pairs of the set graph's edges.
    using NodePair = std::pair<int, int>;
    std::vector<std::shared_ptr<SetGraph<Set_system>>> setGraphs;
    std::vector<std::unique_ptr<EdgeArray<double>>> weights;
    std::vector<std::unique_ptr<EdgeArray<bool>>> trees;
    std::vector<std::unique_ptr<EdgeArray<NodePair>>> pairs;
    for (const auto& sh : setHandles) {
        auto setGraph = ssg.getSetGraph(sh);
        weights.push_back(std::make_unique<EdgeArray<double>>(euclideanWeights(*setGraph)));
        trees.push_back(std::make_unique<EdgeArray<bool>>(setGraph->m_G, false));
        auto edgePairs = std::make_unique<EdgeArray<NodePair>>(setGraph->m_G);
        for (edge e : setGraph->m_G.edges) {
            int a = supportNode(*sup, *setGraph, e, true)->index();
            int b = supportNode(*sup, *setGraph, e, false)->index();
            (*edgePairs)[e] = {std::min(a, b), std::max(a, b)};
        }
        pairs.push_back(std::move(edgePairs));
        setGraphs.push_back(std::move(setGraph));
    }

    // For every edge in the support G: the number of current trees that contain it.
    std::map<NodePair, int> counter;

    for (size_t round = 0; round < k; ++round) {
        for (size_t i = 0; i < k; ++i) {
            const auto& setGraph = *setGraphs[i];
            auto& tree = *trees[i];
            const auto& edgePairs = *pairs[i];

            // Take the set's current tree out of G.
            for (edge e : setGraph.m_G.edges) {
                if (!tree[e]) continue;
                auto it = counter.find(edgePairs[e]);
                if (--it->second == 0) counter.erase(it);
            }

            // Recompute the tree: edges in G cost nothing.
            EdgeArray<double> w(setGraph.m_G);
            for (edge e : setGraph.m_G.edges) {
                w[e] = counter.count(edgePairs[e]) > 0 ? 0.0 : (*weights[i])[e];
            }
            tree.fill(false);
            computeMinST(setGraph.m_G, w, tree);

            // Put the new tree into G.
            for (edge e : setGraph.m_G.edges) {
                if (tree[e]) ++counter[edgePairs[e]];
            }
        }
    }

    for (size_t i = 0; i < k; ++i) {
        addTreeToSupport(*sup, *setGraphs[i], *trees[i], setHandles[i]);
    }
    return sup;
}
}
