#pragma once

#include "set_system.h"
#include "drawable_object.h"

#include <cartocrow/renderer/geometry_widget.h>

#include <cartocrow/circle_segment_helpers/cavc_helpers.h>
#include <cartocrow/circle_segment_helpers/cs_polygon_helpers.h>
#include <cartocrow/circle_segment_helpers/cs_render_helpers.h>

#include "cartocrow/core/arrangement_helpers.h"

#include <CGAL/approximated_offset_2.h>

namespace cartocrow::set_visualization {
CSPolygon dilateSegment(const Segment<Inexact>& segment, double dilationRadius);
CSPolygonWithHoles dilatePolyline(const Polyline<Inexact>& polyline, double dilationRadius);

CSPolygonSet rectToCSPS(Rectangle<Inexact>& r);

Rectangle<Inexact> straightDilate(Rectangle<Inexact>& r, Number<Inexact> d);

template <class Element, class Set>
struct Zone : public DrawableObject {
	using Element_handle = typename SetSystem<Element, Set>::Element_handle;

	std::vector<Element_handle> elementHandles;
	SetSystem<Element, Set>* ss;

	double zonePadding = 10.0;
	double columnPadding = 5.0;
	int numColumns = 1;

	Zone(std::vector<Element_handle> elementHandles, SetSystem<Element, Set>* ss) : elementHandles(elementHandles), ss(ss) {};

private:
	struct Column : public DrawableObject {
		std::vector<Element_handle> elementHandles;

		double width() const override {
			if (elementHandles.empty()) return 0;

			double w = 0;
			for (const auto& elmt : elementHandles) {
				w = std::max(w, elmt->width());
			}
			return w;
		}

		double height() const override {
			if (elementHandles.empty()) return 0;

			double h = 0;
			for (const auto& elmt : elementHandles) {
				h += elmt->height();
			}
			return h;
		}

		void draw(renderer::GeometryRenderer& renderer, Point<Inexact> pos) const override {
			using namespace renderer;
			renderer.setMode(GeometryRenderer::stroke);
			renderer.setFill({ 0, 0, 0 });
			renderer.setStroke({ 0, 0, 0 }, 1.0);

			double y = pos.y();
			for (const auto& elmt : elementHandles) {
				elmt->draw(renderer, { pos.x(), y });
				y += elmt->height();
			}
		}

	private:
		std::strong_ordering compare_same_type(const DrawableObject& other) const override {
			return *elementHandles.front() <=> *static_cast<const Column&>(other).elementHandles.front();
		}
	};

	std::vector<Column> columns() const {
		auto sortedHandles = elementHandles;
		std::sort(sortedHandles.begin(), sortedHandles.end(), [](const auto& obj1, const auto& obj2) {
			return *obj1 > *obj2;
		});

		int quotient = sortedHandles.size() / numColumns;
		int remainder = sortedHandles.size() - quotient * numColumns;
		
		std::vector<Column> clmns;

		int lastIndex = 0;
		for (int i = 0; i < numColumns; ++i) {
			int length = i < remainder ? quotient + 1 : quotient;

			auto& clmn = clmns.emplace_back();
			for (int j = lastIndex; j < lastIndex + length; ++j) {
				clmn.elementHandles.push_back(sortedHandles[j]);
			}

			lastIndex = lastIndex + length;
		}

		std::reverse(clmns.begin(), clmns.end());

		return clmns;
	}
public:
	void determineColumns() {
		auto copy = *this;
		copy.numColumns = 2;
		if (std::max(copy.width() / copy.height(), copy.height() / copy.width()) < std::max(width() / height(), height() / width())) {
			numColumns = 2;
		}
	}
	double width() const override {
		if (elementHandles.empty()) return 0;

		auto clmns = columns();
		double w = 0;
		for (const auto& clmn : clmns) {
			w += clmn.width();
		}
		return w + 2 * zonePadding + (clmns.size() - 1) * columnPadding;
	}
	double height() const override {
		if (elementHandles.empty()) return 0;

		auto clmns = columns();
		double h = 0;
		for (const auto& clmn : clmns) {
			h = std::max(h, clmn.height());
		}
		return h + 2 * zonePadding;
	}
	void draw(renderer::GeometryRenderer& renderer, Point<Inexact> pos) const override {
		using namespace renderer;
		if (elementHandles.empty()) return;

		auto sortedHandles = elementHandles;
		std::sort(sortedHandles.begin(), sortedHandles.end(), [](const auto& obj1, const auto& obj2) {
			return *obj1 > *obj2;
		});

		double zoneWidth = width() - 2 * zonePadding;
		double zoneHeight = height() - 2 * zonePadding;

		if (zoneWidth <= 0 || zoneHeight <= 0) return;

		Rectangle<Inexact> r_(pos.x() + zonePadding, pos.y() + zonePadding, pos.x() + zoneWidth + zonePadding, pos.y() + zoneHeight + zonePadding);
		auto card = approximateDilate(rectToCSPS(r_), zonePadding);

		renderer.setFill(Color(250, 250, 250));
		renderer.setMode(GeometryRenderer::fill);
		renderer.draw(renderPath(card));

		renderer.setMode(GeometryRenderer::stroke);
		renderer.setFill({ 0, 0, 0 });
		renderer.setStroke({ 0, 0, 0 }, 1.0);

		double x = pos.x();
		for (const auto& clmn : columns()) {
			clmn.draw(renderer, { x + zonePadding, pos.y() + zonePadding });
			x += clmn.width() + columnPadding;
		}


	}

private:
	std::strong_ordering compare_same_type(const DrawableObject& other) const override {
        return *elementHandles.front() <=> *static_cast<const Zone<Element, Set>&>(other).elementHandles.front();
	}
};
}