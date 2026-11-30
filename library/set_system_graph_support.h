#pragma once

#include "set_system_graph.h"

#include <map>
#include <memory>
#include <optional>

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

// The part [t0, t1] of segment ab (as fractions of its length) that lies in the box, or an empty interval (t0 > t1).
inline std::pair<double, double> segmentInBox(const Point<Inexact>& a, const Point<Inexact>& b,
                                              const Rectangle<Inexact>& box) {
    double t0 = 0, t1 = 1;
    double d[2] = {b.x() - a.x(), b.y() - a.y()};
    double p[2] = {a.x(), a.y()};
    double lo[2] = {box.xmin(), box.ymin()};
    double hi[2] = {box.xmax(), box.ymax()};
    for (int k = 0; k < 2; ++k) {
        if (d[k] == 0) {
            if (p[k] < lo[k] || p[k] > hi[k]) return {1, 0};
            continue;
        }
        double ta = (lo[k] - p[k]) / d[k];
        double tb = (hi[k] - p[k]) / d[k];
        t0 = std::max(t0, std::min(ta, tb));
        t1 = std::min(t1, std::max(ta, tb));
    }
    return {t0, t1};
}

// Euclidean edge weights of a set graph: the lengths of the edges' polylines (getPolyline, which runs from node
// centre to node centre). With betweenBoundaries, only the parts outside the boxes of the edge's two nodes count.
template <class Set_system>
ogdf::EdgeArray<double> euclideanWeights(const SetGraph<Set_system>& setGraph, bool betweenBoundaries = false) {
    const auto& GA = setGraph.m_GA;
    auto boxOf = [&](ogdf::node x) {
        return Rectangle<Inexact>(GA.x(x) - GA.width(x) / 2, GA.y(x) - GA.height(x) / 2,
                                  GA.x(x) + GA.width(x) / 2, GA.y(x) + GA.height(x) / 2);
    };
    ogdf::EdgeArray<double> weights(setGraph.m_G);
    for (ogdf::edge e : setGraph.m_G.edges) {
        auto bs = boxOf(e->source());
        auto bt = boxOf(e->target());
        double len = 0;
        auto pl = getPolyline(e, GA);
        for (int i = 0; i < pl.num_vertices() - 1; ++i) {
            auto a = pl.vertex(i);
            auto b = pl.vertex(i + 1);
            double segment = std::sqrt(CGAL::squared_distance(a, b));
            if (!betweenBoundaries || segment == 0) {
                len += segment;
                continue;
            }
            // The fraction of the segment in either box: the measure of the union of two intervals.
            auto [s0, s1] = segmentInBox(a, b, bs);
            auto [u0, u1] = segmentInBox(a, b, bt);
            double inS = std::max(0.0, s1 - s0);
            double inT = std::max(0.0, u1 - u0);
            double inBoth = std::max(0.0, std::min(s1, u1) - std::max(s0, u0));
            if (inS == 0 || inT == 0) inBoth = 0;
            len += segment * std::max(0.0, 1 - (inS + inT - inBoth));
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
mstApproximateSupport(SetSystemGraph<Set_system>& ssg, bool betweenBoundaries = false) {
    auto sup = emptySupport(ssg);
    for (auto sh : ssg.m_ss.setHandles()) {
        auto setGraph = ssg.getSetGraph(sh);
        auto weights = euclideanWeights(*setGraph, betweenBoundaries);
        ogdf::EdgeArray<bool> isInTree(setGraph->m_G, false);
        ogdf::computeMinST(setGraph->m_G, weights, isInTree);
        addTreeToSupport(*sup, *setGraph, isInTree, sh);
    }
    return sup;
}

// Edge weights of a set graph from the hypergraph alone: 1 / the number of sets the edge's ends share, so that
// ends with more sets in common are preferred.
template <class Set_system>
ogdf::EdgeArray<double> sharedSetWeights(const Set_system& ss, const SetGraph<Set_system>& setGraph) {
    using Set_handle = typename Set_system::Set_handle;
    using Element_handle = typename Set_system::Element_handle;
    auto setsOf = [&](ogdf::node x) {
        auto h = *setGraph.m_setSystemHandles[x];
        if (auto* ehP = std::get_if<Element_handle>(&h)) {
            const auto& sets = ss.setsOf(*ehP);
            return std::vector<Set_handle>(sets.begin(), sets.end());
        }
        return std::vector<Set_handle>{std::get<Set_handle>(h)};
    };
    ogdf::EdgeArray<double> weights(setGraph.m_G);
    for (ogdf::edge e : setGraph.m_G.edges) {
        auto a = setsOf(e->source());
        auto b = setsOf(e->target());
        int shared = 0;
        for (const auto& sh : a) {
            if (std::find(b.begin(), b.end(), sh) != b.end()) ++shared;
        }
        weights[e] = 1.0 / std::max(shared, 1);
    }
    return weights;
}

// MSTIteration from Castermans et al., "Short Plane Supports for Spatial Hypergraphs" (JGAA 2019), Algorithm 1.
// The spanning trees of the sets are recomputed along the computation sequence <s_1, ..., s_k> repeated k times
// (k sets), as in the paper's experiments. Each time a set's tree is recomputed, its previous tree is first taken
// out of the support, and edges that the other sets' trees put in the support have weight 0, so that sets share
// edges where they can. The support is the union of the final trees.
// The weights are the edges' Euclidean lengths (between the node boundaries if betweenBoundaries), or with
// useSharedSetWeights, sharedSetWeights, which do not depend
// on the layout.
template <class Set_system>
std::shared_ptr<SetSystemGraphSupport<Set_system>>
mstIterationSupport(SetSystemGraph<Set_system>& ssg, bool useSharedSetWeights = false, bool betweenBoundaries = false) {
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
        weights.push_back(std::make_unique<EdgeArray<double>>(
            useSharedSetWeights ? sharedSetWeights(ssg.m_ss, *setGraph) : euclideanWeights(*setGraph, betweenBoundaries)));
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

// Candidate edges for recomputing a support after its layout: a graph with the nodes of the laid-out support sup at
// their positions there, and those edges of the original graph ssg that can be drawn without moving the nodes.
// If orthogonal, an edge is either an edge of sup, with its route, or a new straight horizontal or vertical edge
// between two nodes whose boxes overlap by at least minOverlap across the edge, with no other node box in between;
// it gets two bends on the node boundaries, in the middle of the overlap. Otherwise every edge of ssg is a
// candidate, straight between the node centres. The edges of sup are always candidates, so every set stays
// connected. A support algorithm run on the result gives the recomputed support.
template <class Set_system>
std::shared_ptr<SetSystemGraphSupport<Set_system>>
repositionedCandidates(SetSystemGraphSupport<Set_system>& sup, SetSystemGraph<Set_system>& ssg, bool orthogonal,
                       double minOverlap) {
    using namespace ogdf;

    auto cand = emptySupport(sup);
    auto& GA = cand->m_GA;
    auto boxOf = [&](node x) {
        return Rectangle<Inexact>(GA.x(x) - GA.width(x) / 2, GA.y(x) - GA.height(x) / 2,
                                  GA.x(x) + GA.width(x) / 2, GA.y(x) + GA.height(x) / 2);
    };

    for (edge e : ssg.m_G.edges) {
        auto hs = *ssg.m_setSystemHandles[e->source()];
        auto ht = *ssg.m_setSystemHandles[e->target()];
        node u = cand->handleToNode(hs);
        node v = cand->handleToNode(ht);
        if (edgeExists(u, v) != nullptr) continue;
        edge existing = edgeExists(sup.handleToNode(hs), sup.handleToNode(ht));

        if (!orthogonal) {
            cand->m_G.newEdge(u, v);
            continue;
        }
        if (existing != nullptr) {
            // The route as laid out, oriented from u to v.
            DPolyline bends = sup.m_GA.bends(existing);
            if (existing->source() != sup.handleToNode(hs)) bends.reverse();
            edge ne = cand->m_G.newEdge(u, v);
            GA.bends(ne) = bends;
            continue;
        }

        auto bu = boxOf(u);
        auto bv = boxOf(v);
        for (int horizontal = 0; horizontal < 2; ++horizontal) {
            double acrossLo = horizontal ? std::max(bu.ymin(), bv.ymin()) : std::max(bu.xmin(), bv.xmin());
            double acrossHi = horizontal ? std::min(bu.ymax(), bv.ymax()) : std::min(bu.xmax(), bv.xmax());
            if (acrossHi - acrossLo < minOverlap) continue;
            bool uFirst = horizontal ? bu.xmax() <= bv.xmin() : bu.ymax() <= bv.ymin();
            const auto& first = uFirst ? bu : bv;
            const auto& second = uFirst ? bv : bu;
            double lo = horizontal ? first.xmax() : first.ymax();
            double hi = horizontal ? second.xmin() : second.ymin();
            if (hi <= lo) continue;
            Rectangle<Inexact> corridor = horizontal ? Rectangle<Inexact>(lo, acrossLo, hi, acrossHi)
                                                     : Rectangle<Inexact>(acrossLo, lo, acrossHi, hi);
            bool blocked = false;
            for (node x : cand->m_G.nodes) {
                if (x == u || x == v) continue;
                auto bx = boxOf(x);
                if (bx.xmin() < corridor.xmax() && bx.xmax() > corridor.xmin() && bx.ymin() < corridor.ymax() &&
                    bx.ymax() > corridor.ymin()) {
                    blocked = true;
                }
            }
            if (blocked) continue;
            double mid = (acrossLo + acrossHi) / 2;
            DPoint pFirst = horizontal ? DPoint(lo, mid) : DPoint(mid, lo);
            DPoint pSecond = horizontal ? DPoint(hi, mid) : DPoint(mid, hi);
            edge ne = cand->m_G.newEdge(u, v);
            GA.bends(ne).pushBack(uFirst ? pFirst : pSecond);
            GA.bends(ne).pushBack(uFirst ? pSecond : pFirst);
            break;
        }
    }
    return cand;
}

// Edges added to a support to close gaps (see addGapClosingEdges), so that they can be taken out again.
struct GapEdges {
    // Edges that were new in the support.
    std::vector<ogdf::edge> added;
    // Existing edges that got the set with this index.
    std::vector<std::pair<ogdf::edge, size_t>> extended;
};

// Takes the edges recorded in gapEdges out of the support again.
template <class Set_system>
void removeGapClosingEdges(SetSystemGraphSupport<Set_system>& sup, GapEdges& gapEdges) {
    for (auto& [e, setIndex] : gapEdges.extended) {
        auto& sets = sup.m_edgeToSets[e];
        auto it = std::find_if(sets.begin(), sets.end(), [&](const auto& sh) { return sh.index == setIndex; });
        if (it != sets.end()) sets.erase(it);
    }
    for (auto e : gapEdges.added) {
        sup.m_G.delEdge(e);
    }
    gapEdges = GapEdges();
}

// Adds edges to the laid-out support where they let a gap in a set's shape be filled, without changing the layout.
// For a set S, candidates connect two nodes u and v of S:
//  (a) a support edge between u and v that other sets use but S does not (it already has a route);
//  (b) a new straight edge, if u's and v's boxes face each other horizontally or vertically, overlapping by at
//      least padding across the gap, at most maxGap apart, and no other node lies in between.
// S's edges already connect u and v, so a candidate closes a cycle: the path between u and v in S's edges plus the
// candidate. The face of that cycle (its polygon through the node centres) must satisfy the KelpFusion rules for
// filling faces (Meulemans et al. 2013): it contains no node outside S; no edge of a set drawn before S (lower
// index) runs through it or through the new edge's corridor; and where the cycle uses an edge of such a set T, all
// of the cycle's nodes are in T. Sets are handled in drawing order, candidates (a) before (b), shortest first.
template <class Set_system>
GapEdges addGapClosingEdges(SetSystemGraphSupport<Set_system>& sup, double padding, double maxGap) {
    using namespace ogdf;
    using Set_handle = typename Set_system::Set_handle;
    using Element_handle = typename Set_system::Element_handle;

    GapEdges result;
    auto& G = sup.m_G;
    auto& GA = sup.m_GA;
    const auto& ss = sup.m_ss;

    auto inSet = [&](node x, const Set_handle& sh) {
        auto h = *sup.m_setSystemHandles[x];
        if (auto* ehP = std::get_if<Element_handle>(&h)) return ss.isElementOf(*ehP, sh);
        return std::get<Set_handle>(h) == sh;
    };
    auto hasSet = [&](edge e, size_t setIndex) {
        for (const auto& sh : sup.m_edgeToSets[e]) {
            if (sh.index == setIndex) return true;
        }
        return false;
    };
    auto boxOf = [&](node x) {
        return Rectangle<Inexact>(GA.x(x) - GA.width(x) / 2, GA.y(x) - GA.height(x) / 2,
                                  GA.x(x) + GA.width(x) / 2, GA.y(x) + GA.height(x) / 2);
    };
    auto centre = [&](node x) { return Point<Inexact>(GA.x(x), GA.y(x)); };
    auto addSetSorted = [&](edge e, const Set_handle& sh) {
        auto& sets = sup.m_edgeToSets[e];
        auto it = std::find_if(sets.begin(), sets.end(), [&](const auto& other) { return other.index > sh.index; });
        sets.insert(it, sh);
    };
    // Points along the edge's polyline, half a padding apart, outside its end nodes' boxes.
    auto samples = [&](edge e) {
        std::vector<Point<Inexact>> points;
        auto pl = getPolyline(e, GA);
        auto bs = boxOf(e->source());
        auto bt = boxOf(e->target());
        for (int i = 0; i + 1 < pl.num_vertices(); ++i) {
            auto a = pl.vertex(i);
            auto d = pl.vertex(i + 1) - a;
            int n = std::max(1, static_cast<int>(std::ceil(std::sqrt(d.squared_length()) / (padding / 2))));
            for (int j = 0; j <= n; ++j) {
                auto p = a + d * (static_cast<double>(j) / n);
                if (!bs.has_on_unbounded_side(p) || !bt.has_on_unbounded_side(p)) continue;
                points.push_back(p);
            }
        }
        return points;
    };

    for (const auto& sh : ss.setHandles()) {
        std::vector<node> members;
        for (node x : G.nodes) {
            if (inSet(x, sh)) members.push_back(x);
        }
        if (members.size() < 3) continue; // a gap needs at least three nodes of the set

        // Whether the cycle closed by connecting u and v (through viaEdge, or a new edge in the given corridor)
        // may be filled.
        auto faceAllowed = [&](node u, node v, edge viaEdge, const std::optional<Rectangle<Inexact>>& corridor) {
            // The path from u to v in S's current edges (fewest edges), not using viaEdge.
            NodeArray<edge> pred(G, nullptr);
            NodeArray<bool> seen(G, false);
            std::vector<node> queue{u};
            seen[u] = true;
            for (size_t i = 0; i < queue.size() && !seen[v]; ++i) {
                node x = queue[i];
                for (adjEntry adj : x->adjEntries) {
                    edge e = adj->theEdge();
                    if (e == viaEdge || !hasSet(e, sh.index)) continue;
                    node y = adj->twinNode();
                    if (seen[y]) continue;
                    seen[y] = true;
                    pred[y] = e;
                    queue.push_back(y);
                }
            }
            if (!seen[v]) return false;
            std::vector<node> cycle{v};
            std::vector<edge> cycleEdges;
            for (node x = v; x != u;) {
                edge e = pred[x];
                cycleEdges.push_back(e);
                x = e->opposite(x);
                cycle.push_back(x);
            }
            if (cycle.size() < 3) return false;

            Polygon<Inexact> face;
            for (node x : cycle) face.push_back(centre(x));
            if (!face.is_simple()) return false;

            // Rule 2: no node outside S inside the face.
            for (node x : G.nodes) {
                if (!inSet(x, sh) && face.bounded_side(centre(x)) == CGAL::ON_BOUNDED_SIDE) return false;
            }
            // Rule 3: no edge of a set drawn before S through the face or the corridor.
            // The cycle's own edges bound the face; rule 4 handles them.
            for (edge e : G.edges) {
                if (e == viaEdge || std::find(cycleEdges.begin(), cycleEdges.end(), e) != cycleEdges.end()) continue;
                bool earlier = false;
                for (const auto& other : sup.m_edgeToSets[e]) {
                    if (other.index < sh.index) earlier = true;
                }
                if (!earlier) continue;
                for (const auto& p : samples(e)) {
                    if (face.bounded_side(p) == CGAL::ON_BOUNDED_SIDE) return false;
                    if (corridor && corridor->has_on_bounded_side(p)) return false;
                }
            }
            // Rule 4: an edge of the cycle shared with an earlier set T needs all the cycle's nodes in T.
            std::vector<edge> boundary = cycleEdges;
            if (viaEdge) boundary.push_back(viaEdge);
            for (edge e : boundary) {
                for (const auto& other : sup.m_edgeToSets[e]) {
                    if (other.index >= sh.index) continue;
                    for (node x : cycle) {
                        if (!inSet(x, other)) return false;
                    }
                }
            }
            return true;
        };

        // (a) Edges that other sets use between two nodes of S.
        std::vector<std::pair<double, edge>> shared;
        for (edge e : G.edges) {
            if (hasSet(e, sh.index) || !inSet(e->source(), sh) || !inSet(e->target(), sh)) continue;
            auto pl = getPolyline(e, GA);
            double length = 0;
            for (int i = 0; i + 1 < pl.num_vertices(); ++i) {
                length += std::sqrt(CGAL::squared_distance(pl.vertex(i), pl.vertex(i + 1)));
            }
            shared.emplace_back(length, e);
        }
        std::sort(shared.begin(), shared.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (const auto& [length, e] : shared) {
            if (!faceAllowed(e->source(), e->target(), e, std::nullopt)) continue;
            addSetSorted(e, sh);
            result.extended.emplace_back(e, sh.index);
        }

        // (b) New straight edges between facing nodes of S.
        struct Facing {
            double gap;
            node u;
            node v;
            Rectangle<Inexact> corridor;
            DPoint pu;
            DPoint pv;
        };
        std::vector<Facing> facing;
        for (size_t i = 0; i < members.size(); ++i) {
            for (size_t j = i + 1; j < members.size(); ++j) {
                node u = members[i];
                node v = members[j];
                if (edgeExists(u, v) != nullptr) continue;
                auto bu = boxOf(u);
                auto bv = boxOf(v);
                for (int horizontal = 0; horizontal < 2; ++horizontal) {
                    double acrossLo = horizontal ? std::max(bu.ymin(), bv.ymin()) : std::max(bu.xmin(), bv.xmin());
                    double acrossHi = horizontal ? std::min(bu.ymax(), bv.ymax()) : std::min(bu.xmax(), bv.xmax());
                    if (acrossHi - acrossLo < padding) continue;
                    bool uFirst = horizontal ? bu.xmax() <= bv.xmin() : bu.ymax() <= bv.ymin();
                    const auto& first = uFirst ? bu : bv;
                    const auto& second = uFirst ? bv : bu;
                    double lo = horizontal ? first.xmax() : first.ymax();
                    double hi = horizontal ? second.xmin() : second.ymin();
                    double gap = hi - lo;
                    if (gap <= 0 || gap > maxGap) continue;
                    Rectangle<Inexact> corridor = horizontal ? Rectangle<Inexact>(lo, acrossLo, hi, acrossHi)
                                                             : Rectangle<Inexact>(acrossLo, lo, acrossHi, hi);
                    bool blocked = false;
                    for (node x : G.nodes) {
                        if (x == u || x == v) continue;
                        auto bx = boxOf(x);
                        if (bx.xmin() < corridor.xmax() && bx.xmax() > corridor.xmin() &&
                            bx.ymin() < corridor.ymax() && bx.ymax() > corridor.ymin()) {
                            blocked = true;
                        }
                    }
                    if (blocked) continue;
                    double mid = (acrossLo + acrossHi) / 2;
                    DPoint pFirst = horizontal ? DPoint(lo, mid) : DPoint(mid, lo);
                    DPoint pSecond = horizontal ? DPoint(hi, mid) : DPoint(mid, hi);
                    facing.push_back({gap, u, v, corridor, uFirst ? pFirst : pSecond, uFirst ? pSecond : pFirst});
                }
            }
        }
        std::sort(facing.begin(), facing.end(), [](const auto& a, const auto& b) { return a.gap < b.gap; });
        for (const auto& f : facing) {
            if (edgeExists(f.u, f.v) != nullptr) continue;
            if (!faceAllowed(f.u, f.v, nullptr, f.corridor)) continue;
            edge e = G.newEdge(f.u, f.v);
            GA.bends(e).clear();
            GA.bends(e).pushBack(f.pu);
            GA.bends(e).pushBack(f.pv);
            sup.m_edgeToSets[e].push_back(sh);
            result.added.push_back(e);
        }
    }
    return result;
}
}
