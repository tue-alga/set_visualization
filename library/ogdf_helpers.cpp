#include "ogdf_helpers.h"

#include <ogdf/basic/extended_graph_alg.h>

#ifdef HAVE_HOLA
#include <libdialect/graphs.h>
#include <libdialect/hola.h>
#include <libdialect/opts.h>
#endif

#include <functional>
#include <mutex>
#include <random>

namespace cartocrow {
ogdf::edge edgeExists(ogdf::node u, ogdf::node v)
{
    for (ogdf::adjEntry adj : u->adjEntries) {
        if (adj->twinNode() == v) {
            return adj->theEdge();
        }
    }
    return nullptr;
}

double minimumNonOverlappingScale(const ogdf::GraphAttributes &GA) {
    double requiredScale = 0.0;

    for (ogdf::node v : GA.constGraph().nodes) {
        for (ogdf::node w = v->succ(); w; w = w->succ()) {

            const double dx = std::abs(GA.x(v) - GA.x(w));
            const double dy = std::abs(GA.y(v) - GA.y(w));

            const double minDx =
                0.5 * (GA.width(v) + GA.width(w));

            const double minDy =
                0.5 * (GA.height(v) + GA.height(w));

            double pairScale = std::numeric_limits<double>::infinity();

            if (dx > 0.0)
                pairScale = std::min(pairScale, minDx / dx);

            if (dy > 0.0)
                pairScale = std::min(pairScale, minDy / dy);

            requiredScale = std::max(requiredScale, pairScale);
        }
    }

    return requiredScale;
}

// The point where the line from `from` through `toward` enters the box of node n, coming from `from`, which lies
// outside the box. The point may lie before or beyond `toward`. Returns `toward` if `from` lies inside the box or
// the line misses it.
static ogdf::DPoint enterNodeBox(const ogdf::node& n, const ogdf::GraphAttributes& GA, const ogdf::DPoint& from, const ogdf::DPoint& toward) {
    double d[2] = {toward.m_x - from.m_x, toward.m_y - from.m_y};
    double p[2] = {from.m_x, from.m_y};
    double lo[2] = {GA.x(n) - GA.width(n) / 2, GA.y(n) - GA.height(n) / 2};
    double hi[2] = {GA.x(n) + GA.width(n) / 2, GA.y(n) + GA.height(n) / 2};
    double tEnter = -std::numeric_limits<double>::infinity();
    double tExit = std::numeric_limits<double>::infinity();
    for (int axis = 0; axis < 2; ++axis) {
        if (d[axis] == 0) {
            if (p[axis] < lo[axis] || p[axis] > hi[axis]) return toward;
            continue;
        }
        double t1 = (lo[axis] - p[axis]) / d[axis];
        double t2 = (hi[axis] - p[axis]) / d[axis];
        tEnter = std::max(tEnter, std::min(t1, t2));
        tExit = std::min(tExit, std::max(t1, t2));
    }
    if (tEnter > tExit || tEnter < 0) return toward;
    return ogdf::DPoint(p[0] + tEnter * d[0], p[1] + tEnter * d[1]);
}

void scaleGraph(ogdf::GraphAttributes &GA, double scale) {
    // Nodes
    for (ogdf::node v : GA.constGraph().nodes) {
        GA.x(v) *= scale;
        GA.y(v) *= scale;
    }

    // Edge bends
    for (ogdf::edge e : GA.constGraph().edges) {
        auto &bends = GA.bends(e);

        for (ogdf::DPoint &p : bends) {
            p.m_x *= scale;
            p.m_y *= scale;
        }

        // The node sizes are not scaled, so the first and last bends (the edge's attachment points on the node
        // boundaries in the orthogonal layouts) no longer lie on the boundaries. They are moved along their end
        // segment back onto the node box, which keeps the segment's direction: horizontal and vertical segments
        // stay that way.
        if (bends.size() < 2) continue;
        std::vector<ogdf::DPoint> pts(bends.begin(), bends.end());
        size_t n = pts.size();
        pts[0] = enterNodeBox(e->source(), GA, pts[1], pts[0]);
        pts[n - 1] = enterNodeBox(e->target(), GA, pts[n - 2], pts[n - 1]);
        bends.clear();
        for (const auto& p : pts) {
            bends.pushBack(p);
        }
    }
}

double scaleNonOverlapping(ogdf::GraphAttributes &GA, double factor) {
    double s = factor * minimumNonOverlappingScale(GA);
    scaleGraph(GA, s);
    return s;
}

void translateGraph(ogdf::GraphAttributes &GA, double dx, double dy) {
    // Nodes
    for (ogdf::node v : GA.constGraph().nodes) {
        GA.x(v) += dx;
        GA.y(v) += dy;
    }

    // Edge bends
    for (ogdf::edge e : GA.constGraph().edges) {
        auto &bends = GA.bends(e);

        for (ogdf::DPoint &p : bends) {
            p.m_x += dx;
            p.m_y += dy;
        }
    }
}

void centerGraphAtOrigin(ogdf::GraphAttributes &GA) {
    double minX = std::numeric_limits<double>::max();
    double maxX = std::numeric_limits<double>::lowest();
    double minY = std::numeric_limits<double>::max();
    double maxY = std::numeric_limits<double>::lowest();

    auto updateBounds = [&](double x, double y) {
        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
    };

    // Nodes
    for (ogdf::node v : GA.constGraph().nodes) {
        updateBounds(GA.x(v), GA.y(v));
    }

    // Bends
    for (ogdf::edge e : GA.constGraph().edges) {
        for (const ogdf::DPoint &p : GA.bends(e)) {
            updateBounds(p.m_x, p.m_y);
        }
    }

    const double cx = 0.5 * (minX + maxX);
    const double cy = 0.5 * (minY + maxY);

    translateGraph(GA, -cx, -cy);
}

void runKamadaKawai(ogdf::GraphAttributes& GA) {
    using namespace ogdf;

    SpringEmbedderKK kk;
    kk.setUseLayout(false);
    kk.call(GA);

    centerGraphAtOrigin(GA);
}

// Kamada-Kawai on a connected graph, from a random start drawn with rng: the same start as SpringEmbedderKK without
// a layout (uniform in [0, n] x [0, n]), but from a generator of our own, so that runs on several threads do not
// share OGDF's global random generator.
static void runKamadaKawaiConnected(ogdf::GraphAttributes& GA, std::mt19937& rng) {
    using namespace ogdf;

    double n = GA.constGraph().numberOfNodes();
    std::uniform_real_distribution<double> coordinate(0.0, n);
    for (node v : GA.constGraph().nodes) {
        GA.x(v) = coordinate(rng);
        GA.y(v) = coordinate(rng);
    }
    if (GA.constGraph().numberOfNodes() < 2) return;

    SpringEmbedderKK kk;
    kk.setUseLayout(true);
    kk.call(GA);
}

// Lays out the graph of GA one connected component at a time with layoutConnected, which only has to handle
// connected graphs, and places the components side by side in a row, a gap of the largest node size apart.
// Node positions and edge bends are copied back. (SpringEmbedderKK gives NaN positions on a disconnected graph, as
// the distance between components is infinite, and HOLA expects a connected graph too.)
static void layoutPerComponent(ogdf::GraphAttributes& GA, const std::function<void(ogdf::GraphAttributes&)>& layoutConnected) {
    using namespace ogdf;

    const Graph& G = GA.constGraph();
    NodeArray<int> component(G);
    int components = connectedComponents(G, component);
    if (components <= 1) {
        layoutConnected(GA);
        return;
    }

    double gap = 0;
    for (node v : G.nodes) {
        gap = std::max({gap, GA.width(v), GA.height(v)});
    }
    double x = 0;
    for (int c = 0; c < components; ++c) {
        Graph H;
        GraphAttributes HA(H, GraphAttributes::nodeGraphics | GraphAttributes::edgeGraphics);
        NodeArray<node> toH(G, nullptr);
        EdgeArray<edge> toHEdge(G, nullptr);
        for (node v : G.nodes) {
            if (component[v] != c) continue;
            toH[v] = H.newNode();
            HA.width(toH[v]) = GA.width(v);
            HA.height(toH[v]) = GA.height(v);
        }
        for (edge e : G.edges) {
            if (component[e->source()] == c) toHEdge[e] = H.newEdge(toH[e->source()], toH[e->target()]);
        }

        layoutConnected(HA);

        double minX = std::numeric_limits<double>::max(), maxX = std::numeric_limits<double>::lowest();
        double minY = std::numeric_limits<double>::max(), maxY = std::numeric_limits<double>::lowest();
        for (node h : H.nodes) {
            minX = std::min(minX, HA.x(h) - HA.width(h) / 2);
            maxX = std::max(maxX, HA.x(h) + HA.width(h) / 2);
            minY = std::min(minY, HA.y(h) - HA.height(h) / 2);
            maxY = std::max(maxY, HA.y(h) + HA.height(h) / 2);
        }
        for (edge h : H.edges) {
            for (const DPoint& p : HA.bends(h)) {
                minX = std::min(minX, p.m_x);
                maxX = std::max(maxX, p.m_x);
                minY = std::min(minY, p.m_y);
                maxY = std::max(maxY, p.m_y);
            }
        }
        double dx = x - minX;
        double dy = -(minY + maxY) / 2;
        for (node v : G.nodes) {
            if (component[v] != c) continue;
            GA.x(v) = HA.x(toH[v]) + dx;
            GA.y(v) = HA.y(toH[v]) + dy;
        }
        for (edge e : G.edges) {
            if (component[e->source()] != c) continue;
            DPolyline& bends = GA.bends(e);
            bends.clear();
            for (const DPoint& p : HA.bends(toHEdge[e])) {
                bends.pushBack(DPoint(p.m_x + dx, p.m_y + dy));
            }
        }
        x += maxX - minX + gap;
    }
}

void runKamadaKawai(ogdf::GraphAttributes& GA, unsigned seed) {
    std::mt19937 rng(seed);
    layoutPerComponent(GA, [&rng](ogdf::GraphAttributes& HA) { runKamadaKawaiConnected(HA, rng); });
    centerGraphAtOrigin(GA);
}

#ifdef HAVE_HOLA
// Point where the segment from p0, inside the box with the given center and half sizes, towards p1 leaves the box,
// or p1 if p1 is inside the box too.
static ogdf::DPoint leaveBox(const Avoid::Point& p0, const Avoid::Point& p1, double cx, double cy, double hw, double hh) {
    double dx = p1.x - p0.x;
    double dy = p1.y - p0.y;
    double t = 1;
    if (dx > 0) t = std::min(t, (cx + hw - p0.x) / dx);
    if (dx < 0) t = std::min(t, (cx - hw - p0.x) / dx);
    if (dy > 0) t = std::min(t, (cy + hh - p0.y) / dy);
    if (dy < 0) t = std::min(t, (cy - hh - p0.y) / dy);
    t = std::max(t, 0.0);
    return ogdf::DPoint(p0.x + t * dx, p0.y + t * dy);
}

// HOLA on a connected graph. The edge routes from HOLA run between the node centres; they are stored as OGDF bends
// whose first and last points lie on the node boundaries, as in OGDF's orthogonal layout.
static void runHolaConnected(ogdf::GraphAttributes& GA, double nudgingDistance) {
    using namespace ogdf;

    const Graph& G = GA.constGraph();
    if (G.numberOfNodes() < 2) {
        for (node v : G.nodes) {
            GA.x(v) = 0;
            GA.y(v) = 0;
        }
        return;
    }

    dialect::Graph D;
    NodeArray<dialect::Node_SP> toD(G);
    EdgeArray<dialect::Edge_SP> toDEdge(G);
    for (node v : G.nodes) {
        toD[v] = dialect::Node::allocate(GA.width(v), GA.height(v));
        D.addNode(toD[v]);
    }
    for (edge e : G.edges) {
        toDEdge[e] = D.addEdge(toD[e->source()], toD[e->target()]);
    }

    dialect::HolaOpts opts;
    opts.routingAbs_nudgingDistance = nudgingDistance;
    // HOLA can fail on some graphs, for example with "Infeasible collateral tree sep"; the exception is passed on.
    dialect::doHOLA(D, opts);

    for (node v : G.nodes) {
        auto c = toD[v]->getCentre();
        GA.x(v) = c.x;
        GA.y(v) = c.y;
    }
    for (edge e : G.edges) {
        DPolyline& bends = GA.bends(e);
        bends.clear();
        auto route = toDEdge[e]->getRoutePoints();
        if (route.size() < 2) continue;
        node s = e->source();
        node t = e->target();
        // Make the route run from the source to the target.
        auto distance2 = [](const Avoid::Point& p, double x, double y) { return (p.x - x) * (p.x - x) + (p.y - y) * (p.y - y); };
        if (distance2(route.front(), GA.x(s), GA.y(s)) > distance2(route.back(), GA.x(s), GA.y(s))) {
            std::reverse(route.begin(), route.end());
        }
        size_t n = route.size();
        bends.pushBack(leaveBox(route[0], route[1], GA.x(s), GA.y(s), GA.width(s) / 2, GA.height(s) / 2));
        for (size_t i = 1; i + 1 < n; ++i) {
            bends.pushBack(DPoint(route[i].x, route[i].y));
        }
        bends.pushBack(leaveBox(route[n - 1], route[n - 2], GA.x(t), GA.y(t), GA.width(t) / 2, GA.height(t) / 2));
    }
}

void runHola(ogdf::GraphAttributes& GA, double nudgingDistance) {
    // libdialect numbers its nodes, edges and faces with static counters that are not thread-safe, so only one
    // HOLA layout runs at a time.
    static std::mutex holaMutex;
    std::lock_guard<std::mutex> lock(holaMutex);
    layoutPerComponent(GA, [nudgingDistance](ogdf::GraphAttributes& HA) { runHolaConnected(HA, nudgingDistance); });
    centerGraphAtOrigin(GA);
}
#endif

double layoutSize(const ogdf::GraphAttributes& GA, LayoutSizeCriterion criterion) {
    double minX = std::numeric_limits<double>::max();
    double maxX = std::numeric_limits<double>::lowest();
    double minY = std::numeric_limits<double>::max();
    double maxY = std::numeric_limits<double>::lowest();

    for (ogdf::node v : GA.constGraph().nodes) {
        minX = std::min(minX, GA.x(v) - GA.width(v) / 2);
        maxX = std::max(maxX, GA.x(v) + GA.width(v) / 2);
        minY = std::min(minY, GA.y(v) - GA.height(v) / 2);
        maxY = std::max(maxY, GA.y(v) + GA.height(v) / 2);
    }
    for (ogdf::edge e : GA.constGraph().edges) {
        for (const ogdf::DPoint& p : GA.bends(e)) {
            minX = std::min(minX, p.m_x);
            maxX = std::max(maxX, p.m_x);
            minY = std::min(minY, p.m_y);
            maxY = std::max(maxY, p.m_y);
        }
    }

    if (minX > maxX) return 0.0;
    double width = maxX - minX;
    double height = maxY - minY;
    return criterion == LayoutSizeCriterion::MaxDimension ? std::max(width, height) : width * height;
}

void runOrthogonal(ogdf::GraphAttributes& GA, double separation, double overhang) {
    using namespace ogdf;

    PlanarizationLayout pl;
 
    SubgraphPlanarizer *crossMin = new SubgraphPlanarizer;
    PlanarSubgraphFast<int> *ps = new PlanarSubgraphFast<int>;
    // The randomized runs look for a large planar subgraph. A planar graph is its own planar subgraph, so one run
    // gives the same result. The runs are not spread over threads here: the callers run several layouts at once.
    ps->runs(isPlanar(GA.constGraph()) ? 1 : 100);
    ps->maxThreads(1);
    VariableEmbeddingInserter *ves = new VariableEmbeddingInserter;
    ves->removeReinsert(RemoveReinsertType::All);
 
    crossMin->setSubgraph(ps);
    crossMin->setInserter(ves);
    pl.setCrossMin(crossMin);
 
    EmbedderMinDepthMaxFaceLayers *emb = new EmbedderMinDepthMaxFaceLayers;
    pl.setEmbedder(emb);
 
    OrthoLayout *ol = new OrthoLayout;
    ol->separation(separation);
    ol->cOverhang(overhang);
    pl.setPlanarLayouter(ol);

    //ol->scaling(true);
 
    pl.call(GA);

    //std::cout << "Scaling: " << ol->scaling() << std::endl;
    //std::cout << "Margin: " << ol->margin() << std::endl;
    //std::cout << "Progressive: " << ol->progressive() << std::endl;

    centerGraphAtOrigin(GA);
}

Point<Inexact> getPoint(const ogdf::node& n, const ogdf::GraphAttributes& GA) {
    return {GA.x(n) - GA.width(n) / 2, GA.y(n) - GA.height(n) / 2};
}

std::vector<Point<Inexact>> getPoints(const ogdf::Graph& G, const ogdf::GraphAttributes& GA) {
    using namespace ogdf;

    std::vector<Point<Inexact>> points;
    for (node v : G.nodes) {
        points.emplace_back(GA.x(v) - GA.width(v) / 2, GA.y(v) - GA.height(v) / 2);
    }

    return points;
}

// Point on the horizontal or vertical line through the node center c that lines up with bend b: the end of an
// axis-parallel segment from b into the node.
static Point<Inexact> alignWithBend(const Point<Inexact>& c, const ogdf::DPoint& b) {
    if (std::abs(b.m_x - c.x()) <= std::abs(b.m_y - c.y())) {
        return {b.m_x, c.y()};
    }
    return {c.x(), b.m_y};
}

Polyline<Inexact> getPolyline(const ogdf::edge& edge, const ogdf::GraphAttributes& GA) {
    auto ogdfPolyline = GA.bends(edge);
    Polyline<Inexact> pl;
    auto s = edge->source();
    auto t = edge->target();
    Point<Inexact> sPt{GA.x(s), GA.y(s)};
    Point<Inexact> tPt{GA.x(t), GA.y(t)};
    // The orthogonal layout attaches edges at points on the node boundary that are not in line with the node
    // center. Starting at the center would make the first and last segments slightly diagonal, so the ends are
    // moved to line up with the first and last bends instead.
    if (!ogdfPolyline.empty()) {
        sPt = alignWithBend(sPt, ogdfPolyline.front());
        tPt = alignWithBend(tPt, ogdfPolyline.back());
    }
    pl.push_back(sPt);
    for (const auto& pt : ogdfPolyline) {
        pl.push_back(Point<Inexact>(pt.m_x, pt.m_y));
    }
    pl.push_back(tPt);

    return pl;
}

// Point where the segment from the center of node n towards q leaves the node's box, or q if q lies inside it.
static Point<Inexact> leaveNodeBox(const ogdf::node& n, const ogdf::GraphAttributes& GA, const Point<Inexact>& q) {
    double dx = q.x() - GA.x(n);
    double dy = q.y() - GA.y(n);
    double t = std::numeric_limits<double>::infinity();
    if (dx != 0) t = std::min(t, GA.width(n) / 2 / std::abs(dx));
    if (dy != 0) t = std::min(t, GA.height(n) / 2 / std::abs(dy));
    if (t >= 1) return q;
    return {GA.x(n) + t * dx, GA.y(n) + t * dy};
}

Polyline<Inexact> getLayoutPolyline(const ogdf::edge& edge, const ogdf::GraphAttributes& GA) {
    const auto& bends = GA.bends(edge);
    std::vector<Point<Inexact>> pts;
    for (const auto& p : bends) {
        pts.emplace_back(p.m_x, p.m_y);
    }
    // The orthogonal layout gives the attachment points on the node boundaries as the first and last bends.
    if (pts.size() >= 2) return Polyline<Inexact>(pts.begin(), pts.end());

    // Otherwise the edge runs between the node centers (through a single bend, if any), cut off at the node boxes.
    auto s = edge->source();
    auto t = edge->target();
    pts.insert(pts.begin(), Point<Inexact>(GA.x(s), GA.y(s)));
    pts.emplace_back(GA.x(t), GA.y(t));
    pts.front() = leaveNodeBox(s, GA, pts[1]);
    pts.back() = leaveNodeBox(t, GA, pts[pts.size() - 2]);
    return Polyline<Inexact>(pts.begin(), pts.end());
}

std::vector<Polyline<Inexact>> getPolylines(const ogdf::Graph& G, const ogdf::GraphAttributes& GA) {
    std::vector<Polyline<Inexact>> pls;

    for (auto edge : G.edges) {
        pls.push_back(getPolyline(edge, GA));
    }

    return pls;
}

std::vector<Segment<Inexact>> getSegments(ogdf::Graph& G, ogdf::GraphAttributes& GA) {
    using namespace ogdf;

    std::vector<Segment<Inexact>> segs;
    for (auto edge : G.edges) {
        auto s = edge->source();
        auto t = edge->target();
        segs.emplace_back(Point<Inexact>{GA.x(s), GA.y(s)}, Point<Inexact>{GA.x(t), GA.y(t)});
    }

    return segs;
}

std::pair<std::shared_ptr<ogdf::Graph>, std::shared_ptr<ogdf::GraphAttributes>>
computeSpanningTreeGraph(const ogdf::Graph& G,
                         const ogdf::GraphAttributes& GA)
{
    using namespace ogdf;
    auto T = std::make_shared<Graph>();
    auto TA = std::make_shared<GraphAttributes>(*T, GA.attributes());

    NodeArray<node> nodeMap(G);
    for (node v : G.nodes) {
        auto tv = T->newNode();
        nodeMap[v] = tv;

        if (GA.has(ogdf::GraphAttributes::nodeGraphics)) {
            TA->width(tv) = GA.width(v);
            TA->height(tv) = GA.height(v);
        }
    }

    EdgeArray<double> weights(G);
    for (edge e : G.edges) {
        const double dx = GA.x(e->source()) - GA.x(e->target());
        const double dy = GA.y(e->source()) - GA.y(e->target());
        weights[e] = std::sqrt(dx * dx + dy * dy);
    }

    EdgeArray<bool> isInTree(G, false);
    computeMinST(G, weights, isInTree);

    for (edge e : G.edges) {
        if (isInTree[e]) {
            T->newEdge(
                nodeMap[e->source()],
                nodeMap[e->target()]
            );
        }
    }

    return {T, TA};
}
}