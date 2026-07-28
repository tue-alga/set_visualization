#pragma once

#include <cartocrow/renderer/geometry_widget.h>
#include <QMainWindow>

#include <ogdf/basic/GraphAttributes.h>
#include <ogdf/basic/GraphList.h>
#include <ogdf/basic/Graph.h>

using namespace cartocrow;
using namespace cartocrow::renderer;

class OGDFKKDemo : public QMainWindow {
Q_OBJECT

private:
    GeometryWidget* m_renderer;
    ogdf::Graph m_G;
    ogdf::GraphAttributes m_GA;

public:
    OGDFKKDemo();
};
