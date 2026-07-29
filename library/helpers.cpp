#include "helpers.h"

namespace cartocrow::set_visualization {
CSPolygonSet rectToCSPS(Rectangle<Inexact>& r) {
	std::vector<Point<Inexact>> pts({ r.vertex(0), r.vertex(1), r.vertex(2), r.vertex(3) });
	Polygon<Inexact> p(pts.begin(), pts.end());
	CSPolygonSet ps;
	ps.insert(polygonToCSPolygon(pretendExact(p)));
	return ps;
}

Rectangle<Inexact> straightDilate(Rectangle<Inexact>& r, Number<Inexact> d) {
	return {r.xmin() -d, r.ymin() - d, r.xmax() + d, r.ymax() + d};
}

CSPolygon dilateSegment(const Segment<Inexact>& segment, double dilationRadius) {
	std::vector<Point<Exact>> points({pretendExact(segment.source()), pretendExact(segment.target())});
	Polygon<Exact> polygon(points.begin(), points.end());
	auto dilation = CGAL::approximated_offset_2(polygon, dilationRadius, M_EPSILON);
	return dilation.outer_boundary();
}

CSPolygonWithHoles dilatePolyline(const Polyline<Inexact>& polyline, double dilationRadius) {
	CSArrangement arr;
	for (auto eit = polyline.edges_begin(); eit != polyline.edges_end(); ++eit) {
		auto seg = *eit;
		auto dilated = dilateSegment(seg, dilationRadius);
		for (auto cit = dilated.curves_begin(); cit != dilated.curves_end(); ++cit) {
			CGAL::insert(arr, *cit);
		}
	}
	auto outerClosed = *(arr.unbounded_face()->inner_ccbs_begin());
	
	auto face = outerClosed->twin()->face();

	auto poly = ccb_to_general_polygon<ArrCSTraits>(*(arr.unbounded_face()->inner_ccbs_begin()));
	if (poly.orientation() == CGAL::CLOCKWISE) {
		poly.reverse_orientation();
	}

	CSPolygonWithHoles withHoles(poly);
	return withHoles;
}
}