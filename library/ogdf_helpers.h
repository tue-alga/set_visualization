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

double minimumNonOverlappingScale(const ogdf::GraphAttributes &GA);
void scaleGraph(ogdf::GraphAttributes &GA, double scale);
void scaleNonOverlapping(ogdf::GraphAttributes &GA, double factor);
void translateGraph(ogdf::GraphAttributes &GA, double dx, double dy);
void centerGraphAtOrigin(ogdf::GraphAttributes &GA);
void runKamadaKawai(ogdf::GraphAttributes& GA);
void runOrthogonal(ogdf::GraphAttributes& GA, double separation, double overhang);
Point<Inexact> getPoint(const ogdf::node& n, const ogdf::GraphAttributes& GA);
std::vector<Point<Inexact>> getPoints(const ogdf::Graph& G, const ogdf::GraphAttributes& GA);
Polyline<Inexact> getPolyline(const ogdf::edge& edge, const ogdf::GraphAttributes& GA);
std::vector<Polyline<Inexact>> getPolylines(const ogdf::Graph& G, const ogdf::GraphAttributes& GA);
std::vector<Segment<Inexact>> getSegments(ogdf::Graph& G, ogdf::GraphAttributes& GA);
std::pair<std::shared_ptr<ogdf::Graph>, std::shared_ptr<ogdf::GraphAttributes>>
computeSpanningTreeGraph(const ogdf::Graph& G,
                         const ogdf::GraphAttributes& GA);
ogdf::edge edgeExists(ogdf::node u, ogdf::node v);
}