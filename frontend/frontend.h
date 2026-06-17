#pragma once

#include <QMainWindow>
#include <QObject>

#include <cartocrow/renderer/geometry_widget.h>

#include "library/set_system.h"
#include "library/text_object.h"
#include "library/image_object.h"
#include "library/comed.h"

using namespace cartocrow;
using namespace cartocrow::renderer;
using namespace cartocrow::set_visualization;

class Frontend : public QMainWindow {
	Q_OBJECT

private:
	GeometryWidget* m_renderer;
	SetSystem<Base64ImageObject, TextObject> m_ss;
	ComED<Base64ImageObject, TextObject> m_vis;

public:
	Frontend();
};