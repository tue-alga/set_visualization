#pragma once

#include <QMainWindow>
#include <QObject>
#include <QComboBox>

#include <cartocrow/renderer/geometry_widget.h>

#include <ogdf/basic/GraphAttributes.h>
#include <ogdf/fileformats/GraphIO.h>

#include "library/set_system.h"
#include "library/text_object.h"
#include "library/image_object.h"
#include "library/helpers.h"
#include "library/ogdf_helpers.h"

#include "colors.h"

using namespace cartocrow;
using namespace cartocrow::renderer;
using namespace cartocrow::set_visualization;

inline auto colors = color_palettes::tableau_20;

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
    inline static constexpr double padding = 5.0;

    Set_system& m_ss;
    ogdf::Graph m_G;
    ogdf::GraphAttributes m_GA;

    std::vector<CSPolygonSet> m_setShapes;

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

    void computeDrawing() {
        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        m_setShapes.resize(m_ss.sets().size());

        std::vector<std::vector<CSPolygonSet>> setShapes(m_setShapes.size());

        int i = 0;
        for (const auto& edge : m_G.edges) {
            auto s = edge->source();
            auto t = edge->target();

            
            auto common = m_ss.commonSets(*m_elementHandles[s], *m_elementHandles[t]);
            auto currentPadding = common.size() * padding;
            for (const auto& sh : common) {
                CSPolygonSet ps;
                ps.insert(dilatePolyline(polylines[i], currentPadding));
                setShapes[sh.index].push_back(std::move(ps));
                currentPadding -= padding;
            }
            ++i;
        }
        for (int i = 0; i < m_ss.elements().size(); ++i) {
            auto elmnt = m_ss.elementHandles()[i];
            
            auto& sets = m_ss.setsOf(elmnt);
            auto maxPadding = sets.size() * padding;
            auto elmntPoint = points[i] + Vector<Inexact>(maxPadding, maxPadding);
            auto rect = elmnt->rectangle(elmntPoint);

            auto currentPadding = maxPadding;
            for (const auto& sh : sets) {
                auto r = straightDilate(rect, currentPadding);
				auto smoothed = approximateSmoothCO(rectToCSPS(r), padding);
                auto color = colors[sh.index];
                setShapes[sh.index].push_back(smoothed);
                currentPadding -= padding;
            }
        }

        for (int si = 0; si < setShapes.size(); ++si) {
            CSPolygonSet setShape;
            
            for (const auto& shape : setShapes[si]) {
                setShape.join(shape);
            }

            m_setShapes[si] = approximateSmoothCO(setShape, padding/3);
        }
    }

    void draw(GeometryRenderer& renderer) {
        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        for (auto setIndex = 0; setIndex < m_setShapes.size(); ++setIndex) {
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
			renderer.setFill(colors[setIndex]);
			renderer.setStroke(Color(255, 255, 255), 1, true);
            renderer.draw(renderPath(m_setShapes[setIndex]));
        }

        for (int i = 0; i < m_ss.elements().size(); ++i) {
            auto elmnt = m_ss.elementHandles()[i];
            auto& sets = m_ss.setsOf(elmnt);
            auto maxPadding = sets.size() * padding;
            auto elmntPoint = points[i] + Vector<Inexact>(maxPadding, maxPadding);
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
            renderer.setStroke(Color(0, 0, 0), 2.0, true);
            renderer.setFill(Color(0, 0, 0));
            m_ss.elements()[i]->draw(renderer, elmntPoint);
        }
    }

    std::shared_ptr<SetGraph<Set_system>> getSetGraph(typename Set_system::Set_handle sh) {
        auto setGraph = std::make_shared<SetGraph<Set_system>>(sh);
        auto& G = setGraph->m_G;
        auto& GA = setGraph->m_GA;
        auto& elementHandles = setGraph->m_elementHandles;

        using namespace ogdf;

        std::vector<node> nodes;
        
        for (auto eh : m_ss.elementsOf(sh)) {
            nodes.push_back(G.newNode());
            elementHandles[nodes.back()] = eh;
            if (m_GA.has(ogdf::GraphAttributes::nodeGraphics)) {
                GA.width(nodes.back()) = m_GA.width(m_elmntIndexToNode[eh.index]);
                GA.height(nodes.back()) = m_GA.height(m_elmntIndexToNode[eh.index]);
            }
        }

        for (int i = 0; i < nodes.size(); ++i) {
            for (int j = i + 1; j < nodes.size(); ++j) {
                G.newEdge(nodes[i], nodes[j]);
            }
        }

        return setGraph;
    }

    std::shared_ptr<SetSystemGraph<Set_system>>
    mstApproximateSupport() {
        using namespace ogdf;

        auto ssg = std::make_shared<SetSystemGraph<Set_system>>(m_ss);
        ogdf::Graph& G = ssg->m_G;
        ogdf::GraphAttributes& GA = ssg->m_GA;
        auto& elmntIndexToNode = ssg->m_elmntIndexToNode;
        auto& elementHandles = ssg->m_elementHandles;
        GA.addAttributes(GraphAttributes::nodeGraphics);

        for (const auto& eh : m_ss.elementHandles()) {
            elmntIndexToNode.push_back(G.newNode());
            elementHandles[elmntIndexToNode.back()] = eh;
            if (m_GA.has(ogdf::GraphAttributes::nodeGraphics)) {
                GA.width(elmntIndexToNode.back()) = m_GA.width(m_elmntIndexToNode[eh.index]);
                GA.height(elmntIndexToNode.back()) = m_GA.height(m_elmntIndexToNode[eh.index]);
            }
        }

        for (auto sh : m_ss.setHandles()) {
            auto setGraph = getSetGraph(sh);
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

                if (isInTree[e] && !edgeExists(u, v)) {
                    G.newEdge(u, v);
                }
            }
        }

        return ssg;
    }

    std::shared_ptr<SetSystemGraph<Set_system>>
    static element2Section(Set_system& ss) {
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

class Frontend : public QMainWindow {
	Q_OBJECT

private:
	GeometryWidget* m_renderer;
	SetSystem<DrawableObject, TextObject> m_ss;
	SetSystem<Zone<DrawableObject, TextObject>, TextObject> m_ss_zone;
    int m_seed = 0;

	QComboBox* m_layoutCB;

	void update();
    void updateZoneSetSystem();

    template <class Set_system>
    void run(Set_system& ss, std::function<void(ogdf::GraphAttributes&)> layout, std::string name) {
        ogdf::setSeed(m_seed);

        using namespace ogdf;
        auto ssg = SetSystemGraph<Set_system>::element2Section(ss);
        auto& GA = ssg->m_GA;
        auto& G = ssg->m_G;
        layout(GA);
        scaleNonOverlapping(GA, 1.05);
        auto bbox1 = ssg->bbox();

        ssg->computeDrawing();

        m_renderer->addPainting([ssg](GeometryRenderer& r) { 
            ssg->draw(r);
        }, name);

        int supportIters = 3;
        int supportIter = 0;

        std::shared_ptr<SetSystemGraph<Set_system>> support = ssg;
        do {
            support = support->mstApproximateSupport();
            layout(support->m_GA);
            scaleNonOverlapping(support->m_GA, 1.05);
            ++supportIter;
        } while (supportIter < supportIters);

        auto bbox2 = support->bbox();

        support->computeDrawing();

        m_renderer->addPainting([support](GeometryRenderer& r) { 
            support->draw(r);
        }, name + ": Support");

        m_renderer->fitInView(bbox1);
    }

    
public:
	Frontend();
};