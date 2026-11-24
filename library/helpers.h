#pragma once

#include "set_system.h"
#include "drawable_object.h"
#include "text_object.h"

#include <cartocrow/renderer/geometry_widget.h>

#include <cartocrow/circle_segment_helpers/cavc_helpers.h>
#include <cartocrow/circle_segment_helpers/cs_polygon_helpers.h>
#include <cartocrow/circle_segment_helpers/cs_render_helpers.h>

#include "cartocrow/core/arrangement_helpers.h"

#include <CGAL/approximated_offset_2.h>

#include <optional>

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
	// Vertical space between the set name and the card below it.
	double labelGap = 4.0;
	int numColumns = 1;

	// Set names attached to this zone instead of being elements of their own. The name of the zone's top-most set
	// (its innermost ring) is the zone's title; the names of other sets are drawn in their own rings, which are
	// extended to fit them (see ringRects in set_system_graph.h).
	std::shared_ptr<SetLabelObject> attachedTitle;
	std::vector<std::pair<std::shared_ptr<Set>, std::shared_ptr<SetLabelObject>>> ringLabels;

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

		void draw(GeometryRenderer& renderer, Point<Inexact> pos) const override {
			using namespace cartocrow;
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

	// The set name shown as the zone's title, if any: a set-name element among the zone's elements, or else the
	// attached title. A zone holds at most one set-name element: its elements all have the same sets, and a set
	// name element belongs only to its own set.
	const DrawableObject* title() const {
		for (const auto& eh : elementHandles) {
			if (eh->containsSetLabel()) return &*eh;
		}
		return attachedTitle.get();
	}

	// The elements on the white card: all elements except the set name.
	std::vector<Element_handle> cardElements() const {
		std::vector<Element_handle> result;
		for (const auto& eh : elementHandles) {
			if (!eh->containsSetLabel()) result.push_back(eh);
		}
		return result;
	}

	double cardWidth() const {
		auto clmns = columns();
		if (clmns.empty() || cardElements().empty()) return 0;
		double w = 0;
		for (const auto& clmn : clmns) {
			w += clmn.width();
		}
		return w + 2 * zonePadding + (clmns.size() - 1) * columnPadding;
	}

	double cardHeight() const {
		if (cardElements().empty()) return 0;
		double h = 0;
		for (const auto& clmn : columns()) {
			h = std::max(h, clmn.height());
		}
		return h + 2 * zonePadding;
	}

	std::vector<Column> columns() const {
		auto sortedHandles = cardElements();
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
	bool containsSetLabel() const override {
		return title() != nullptr;
	}

	// The name of set s, attached to this zone to be drawn in the ring of s, or nullptr.
	const SetLabelObject* ringLabel(const Set* s) const {
		for (const auto& [set, label] : ringLabels) {
			if (set.get() == s) return label.get();
		}
		return nullptr;
	}

	// With a set name, the zone is the name above the card, or only the name if there are no other elements.
	double width() const override {
		auto l = title();
		double cw = cardWidth();
		return l ? std::max(l->width(), cw) : cw;
	}
	double height() const override {
		auto l = title();
		double ch = cardHeight();
		if (!l) return ch;
		if (ch == 0) return l->height();
		return ch + labelGap + l->height();
	}
	void draw(GeometryRenderer& renderer, Point<Inexact> pos) const override {
		using namespace cartocrow;
		if (elementHandles.empty()) return;

		double w = width();
		double ch = cardHeight();

		// The card spans the full width of the zone, at the bottom.
		double zoneWidth = w - 2 * zonePadding;
		double zoneHeight = ch - 2 * zonePadding;

		if (ch > 0 && zoneWidth > 0 && zoneHeight > 0) {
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

		// The set name goes above the card (y grows upwards), at the zone's left edge: padding from the edge of its
		// ring, like the set names drawn in outer rings.
		if (auto l = title()) {
			double y = ch > 0 ? pos.y() + ch + labelGap : pos.y();
			l->draw(renderer, { pos.x(), y });
		}
	}

private:
	std::strong_ordering compare_same_type(const DrawableObject& other) const override {
        return *elementHandles.front() <=> *static_cast<const Zone<Element, Set>&>(other).elementHandles.front();
	}
};
}