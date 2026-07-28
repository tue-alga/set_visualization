#pragma once

#include <QMainWindow>
#include <QObject>
#include <QComboBox>

#include <cartocrow/renderer/geometry_widget.h>

#include <ogdf/basic/GraphAttributes.h>

#include "library/set_system.h"
#include "library/text_object.h"
#include "library/image_object.h"
#include "library/comed.h"
#include "library/ogdf_helpers.h"

using namespace cartocrow;
using namespace cartocrow::renderer;
using namespace cartocrow::set_visualization;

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
    
    SetSystemGraph(Set_system& ss) : m_ss(ss), m_GA(m_G, ogdf::GraphAttributes::nodeGraphics | ogdf::GraphAttributes::nodeType |
          ogdf::GraphAttributes::edgeGraphics | ogdf::GraphAttributes::edgeType) {};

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

    void draw(GeometryRenderer& renderer) {
        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        for (int i = 0; i < polylines.size(); ++i) {
            renderer.draw(polylines[i]);
        }
        for (int i = 0; i < m_ss.elements().size(); ++i) {
            m_ss.elements()[i]->draw(renderer, points[i]);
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
        GA.addAttributes(GraphAttributes::nodeGraphics);

        const auto elementHandles = m_ss.elementHandles();

        for (const auto& eh : elementHandles) {
            elmntIndexToNode.push_back(G.newNode());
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
        }

        for (int hI = 0; hI < elementHandles.size(); ++hI) {
            auto& h1 = elementHandles[hI];
            for (int hJ = hI + 1; hJ < elementHandles.size(); ++hJ) {
                auto& h2 = elementHandles[hJ];

                auto sets1 = ss.setsOf(h1);
                auto sets2 = ss.setsOf(h2);

                bool common = false;
                for (auto set1 : sets1) {
                    for (auto set2 : sets2) {
                        if (set1.index == set2.index) {
                            common = true;
                            break;
                        }
                    }
                    if (common) break;
                }

                if (common) {
                    G.newEdge(elmntIndexToNode[hI], elmntIndexToNode[hJ]);
                }
            }
        }

        int index = 0;
        for (node v : G.nodes) {
            auto h = elementHandles[index];
            GA.width(v) = h->width();
            GA.height(v) = h->height();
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

	QComboBox* m_layoutCB;

	void update();
    void updateZoneSetSystem();

    template <class Set_system>
    void run(Set_system& ss, std::function<void(ogdf::GraphAttributes&)> layout, std::string name) {
        using namespace ogdf;
        auto ssg = SetSystemGraph<Set_system>::element2Section(ss);
        auto& GA = ssg->m_GA;
        auto& G = ssg->m_G;
        layout(GA);
        scaleNonOverlapping(GA, 1.05);
        auto bbox1 = ssg->bbox();

        m_renderer->addPainting([ssg](GeometryRenderer& r) { 
            ssg->draw(r);
        }, name);

        auto support = ssg->mstApproximateSupport();
        layout(support->m_GA);
        scaleNonOverlapping(support->m_GA, 1.05);
        auto bbox2 = support->bbox();

        m_renderer->addPainting([support](GeometryRenderer& r) { 
            support->draw(r);
        }, name + ": Support");

        m_renderer->fitInView(bbox1);
    }

    
public:
	Frontend();
};