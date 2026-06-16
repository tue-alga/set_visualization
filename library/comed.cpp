#include "comed.h"

namespace cartocrow::set_visualization {
CSPolygonSet rectToCSPS(Rectangle<Inexact> r) {
	std::vector<Point<Inexact>> pts({ r.vertex(0), r.vertex(1), r.vertex(2), r.vertex(3) });
	Polygon<Inexact> p(pts.begin(), pts.end());
	CSPolygonSet ps;
	ps.insert(polygonToCSPolygon(pretendExact(p)));
	return ps;
}
}