#include "catch.hpp"

#include "library/something.h"

using namespace cartocrow;
using namespace cartocrow::template_module;

TEST_CASE("Computing something") {
	Point<Exact> p = computeSomething();
	CHECK(p == Point<Exact>{1, 1});
}
