#include "frontend.h"

#include "library/comed.h"
#include "library/set_system.h"
#include "library/text_object.h"
#include "library/read_csv.h"

#include <cartocrow/renderer/painting_renderer.h>

#include <iostream>

#include "colors.h"

#include <QApplication>

using namespace cartocrow;
using namespace cartocrow::set_visualization;

auto colors = color_palettes::tableau_20;

Frontend::Frontend() : m_ss(readSetSystemCSVImages("data/CountryFlags_images.csv")), m_vis(m_ss, ComED<Base64ImageObject, TextObject>::Settings{ colors }) {
	setWindowTitle("CartoCrow: Set visualization");
	m_renderer = new GeometryWidget();
	m_renderer->setDrawAxes(false);
	setCentralWidget(m_renderer);

	m_renderer->addPainting([this](GeometryRenderer& r) { m_vis.draw(r); }, "Visualization");
}

int main(int argc, char* argv[]) {
	QApplication app(argc, argv);
	Frontend demo;
	demo.show();
	app.exec();
}