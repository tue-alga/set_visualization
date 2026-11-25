#pragma once

#include <ogdf/basic/GraphAttributes.h>
#include <ogdf/basic/GraphList.h>
#include <ogdf/basic/Graph.h>
#include <ogdf/energybased/SpringEmbedderKK.h>
#include <ogdf/energybased/FMMMLayout.h>
#include <ogdf/fileformats/GraphIO.h>

#include <ogdf/orthogonal/OrthoLayout.h>
#include <ogdf/planarity/EmbedderMinDepthMaxFaceLayers.h>
#include <ogdf/planarity/PlanarSubgraphFast.h>
#include <ogdf/planarity/PlanarizationLayout.h>
#include <ogdf/planarity/RemoveReinsertType.h>
#include <ogdf/planarity/SubgraphPlanarizer.h>
#include <ogdf/planarity/VariableEmbeddingInserter.h>
#include <ogdf/basic/EdgeArray.h>
#include <ogdf/basic/simple_graph_alg.h>

#include <cartocrow/core/core.h>
#include <cartocrow/core/polyline.h>

namespace cartocrow {

// Smallest scale of the node positions at which no two nodes overlap (node sizes are not scaled).
double minimumNonOverlappingScale(const ogdf::GraphAttributes &GA);
void scaleGraph(ogdf::GraphAttributes &GA, double scale);
// Scales the layout to factor times the smallest scale at which no two nodes overlap; a factor above 1 leaves room
// between the nodes in proportion to their distances. Returns the scale used.
double scaleNonOverlapping(ogdf::GraphAttributes &GA, double factor);
void translateGraph(ogdf::GraphAttributes &GA, double dx, double dy);
void centerGraphAtOrigin(ogdf::GraphAttributes &GA);
void runKamadaKawai(ogdf::GraphAttributes& GA);
// Kamada-Kawai from a random start drawn with the given seed, without OGDF's global random generator, so that it
// can run on several threads at once with reproducible results.
void runKamadaKawai(ogdf::GraphAttributes& GA, unsigned seed);
// How the size of a layout is measured: the area of its bounding box, or the larger of its width and height.
enum class LayoutSizeCriterion { Area, MaxDimension };

// Size of the bounding box of the layout (node boxes and edge bends) according to the criterion.
double layoutSize(const ogdf::GraphAttributes& GA, LayoutSizeCriterion criterion);

// Orthogonal layout. For a given graph the result does not depend on the OGDF seed.
void runOrthogonal(ogdf::GraphAttributes& GA, double separation, double overhang);
#ifdef HAVE_HOLA
// HOLA (human-like orthogonal layout, from adaptagrams' libdialect), one connected component at a time. Parallel
// edges at a node are nudgingDistance apart. Edge bends start and end on the node boundaries, as in runOrthogonal.
// Calls from several threads run one after another. Throws if HOLA fails on the graph.
void runHola(ogdf::GraphAttributes& GA, double nudgingDistance);
#endif
Point<Inexact> getPoint(const ogdf::node& n, const ogdf::GraphAttributes& GA);
std::vector<Point<Inexact>> getPoints(const ogdf::Graph& G, const ogdf::GraphAttributes& GA);
Polyline<Inexact> getPolyline(const ogdf::edge& edge, const ogdf::GraphAttributes& GA);
std::vector<Polyline<Inexact>> getPolylines(const ogdf::Graph& G, const ogdf::GraphAttributes& GA);
// The edge as the layout created it: the bends from OGDF, which in the orthogonal layout start and end on the node
// boundaries. Edges with fewer than two bends run between the node centers, cut off at the node boxes.
Polyline<Inexact> getLayoutPolyline(const ogdf::edge& edge, const ogdf::GraphAttributes& GA);
std::vector<Segment<Inexact>> getSegments(ogdf::Graph& G, ogdf::GraphAttributes& GA);
std::pair<std::shared_ptr<ogdf::Graph>, std::shared_ptr<ogdf::GraphAttributes>>
computeSpanningTreeGraph(const ogdf::Graph& G,
                         const ogdf::GraphAttributes& GA);
ogdf::edge edgeExists(ogdf::node u, ogdf::node v);
}