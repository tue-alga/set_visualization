#include "library/something.h"

#include <iostream>

using namespace cartocrow;
using namespace cartocrow::template_module;

int main() {
	Point<Exact> p = computeSomething();
	std::cout << p.x() << " " << p.y() << std::endl;
}
