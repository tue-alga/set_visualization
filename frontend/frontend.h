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
        auto [G, GA] = element2Section(ss);
        layout(*GA);
        scaleNonOverlapping(*GA, 1.05);
        auto bbox1 = drawGraph(ss.elements(), G, GA, name);
        auto [T, TA] = computeSpanningTreeGraph(*G, *GA);
        layout(*TA);
        scaleNonOverlapping(*TA, 1.05);
        auto bbox2 = drawGraph(ss.elements(), T, TA, "Spanning tree graph");

        m_renderer->fitInView(bbox1 + bbox2);
    }

    template <class Set_system>
    std::pair<std::shared_ptr<ogdf::Graph>, std::shared_ptr<ogdf::GraphAttributes>> 
    element2Section(Set_system& ss) {
        using namespace ogdf;

        auto G = std::make_shared<ogdf::Graph>();
        auto GA = std::make_shared<ogdf::GraphAttributes>(*G, GraphAttributes::nodeGraphics | GraphAttributes::nodeType |
          GraphAttributes::edgeGraphics | GraphAttributes::edgeType);
        GA->addAttributes(GraphAttributes::nodeGraphics);

        std::vector<node> nodes;

        const auto elementHandles = ss.elementHandles();

        for (const auto& elmntHandle : elementHandles) {
            nodes.push_back(G->newNode());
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
                    G->newEdge(nodes[hI], nodes[hJ]);
                }
            }
        }

        int index = 0;
        for (node v : G->nodes) {
            auto h = elementHandles[index];
            GA->width(v) = h->width();
            GA->height(v) = h->height();
            GA->x(v) = 0;
            GA->y(v) = 0;
            ++index;
        }

        return {G, GA};
    }

	template <std::derived_from<DrawableObject> DO>
    Box drawGraph(const std::vector<std::shared_ptr<DO>>& drawables, std::shared_ptr<ogdf::Graph> G, std::shared_ptr<ogdf::GraphAttributes>& GA, std::string name) {
	    auto points = getPoints(*G, *GA);
        auto polylines = getPolylines(*G, *GA);

        std::optional<Box> bbox;
        for (int i = 0; i < drawables.size(); ++i) {
            Box box(points[i].x(), points[i].y(), points[i].x() + drawables[i]->width(), points[i].y() + drawables[i]->height());
            if (!bbox.has_value()) {
                bbox = box;
            } else {
                *bbox += box;
            }
        }

        for (const auto pl : polylines) {
            *bbox += pl.bbox();
        }

        m_renderer->addPainting([this, polylines](GeometryRenderer& r) { 
            for (int i = 0; i < polylines.size(); ++i) {
                r.draw(polylines[i]);
            }
        }, name + ": edges");

        m_renderer->addPainting([this, points, drawables](GeometryRenderer& r) { 
            for (int i = 0; i < drawables.size(); ++i) {
                drawables[i]->draw(r, points[i]);
            }
        }, name + ": zones");

        return *bbox;
    }

public:
	Frontend();
};