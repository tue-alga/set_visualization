#include "ogdf_kk.h"

#include <QApplication>
#include <QDockWidget>
#include <QVBoxLayout>
#include <QCheckBox>

#include <ogdf/energybased/SpringEmbedderKK.h>

#include "library/ogdf_helpers.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    OGDFKKDemo demo;
    demo.show();
    app.exec();
}

OGDFKKDemo::OGDFKKDemo() : m_GA(m_G) {
    setWindowTitle("OGDF Kamada-Kawai demo");
    m_renderer = new GeometryWidget();
    m_renderer->setDrawAxes(false);
    setCentralWidget(m_renderer);

    using namespace ogdf;

    auto n1 = m_G.newNode();
    auto n2 = m_G.newNode();
    auto n3 = m_G.newNode();
    auto n4 = m_G.newNode();
    m_G.newEdge(n1, n2);
    m_G.newEdge(n2, n3);
    m_G.newEdge(n3, n1);
    m_G.newEdge(n2, n4);

    m_GA = GraphAttributes(m_G);

    auto x = 0;
    auto y = 0;

    for (node v : m_G.nodes) {
        m_GA.width(v) = 10.0;
        m_GA.height(v) = 5.0;
        m_GA.x(v) = x;
        m_GA.y(v) = y;
        x += 5;
        y += 0;
    }

    runKamadaKawai(m_GA);

    m_renderer->addPainting([this](GeometryRenderer& renderer) {
        for (edge e : m_G.edges) {
            auto s = e->source();
            auto t = e->target();
            Point<Inexact> sP(m_GA.x(s), m_GA.y(s));
            Point<Inexact> tP(m_GA.x(t), m_GA.y(t));

            renderer.draw(Segment<Inexact>(sP, tP));
        }
        for (node v : m_G.nodes) {
            auto x = m_GA.x(v);
            auto y = m_GA.y(v);
            auto w = m_GA.width(v);
            auto h = m_GA.height(v);
            Rectangle<Inexact> rect(x - w/2, y - h/2, x + w/2, y + h/2);
            renderer.draw(rect);
            renderer.draw(Point<Inexact>(x, y));
        }
    }, "Nodes");
}