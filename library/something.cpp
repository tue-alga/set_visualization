#include "something.h"

#include <CGAL/intersection_2.h>

namespace cartocrow::template_module {

Point<Exact> computeSomething() {
	Segment<Exact> segment1(Point<Exact>{0, 0}, Point<Exact>{2, 2});
	Segment<Exact> segment2(Point<Exact>{0, 2}, Point<Exact>{2, 0});
	auto intersection = CGAL::intersection(segment1, segment2);
	assert(intersection);
	assert(std::holds_alternative<Point<Exact>>(*intersection));
	return std::get<Point<Exact>>(*intersection);
}

}
