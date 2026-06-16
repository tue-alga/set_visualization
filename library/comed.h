#pragma once

#include "set_system.h"
#include "drawable_object.h"

#include <cartocrow/renderer/geometry_widget.h>

#include <cartocrow/circle_segment_helpers/cavc_helpers.h>
#include <cartocrow/circle_segment_helpers/cs_polygon_helpers.h>
#include <cartocrow/circle_segment_helpers/cs_render_helpers.h>

namespace cartocrow::set_visualization {
CSPolygonSet rectToCSPS(Rectangle<Inexact> r);

template <class Element, class Set>
struct Zone : public DrawableObject {
	using Element_handle = typename SetSystem<Element, Set>::Element_handle;

	std::vector<Element_handle> elementHandles;
	SetSystem<Element, Set>* ss;

	double zonePadding = 5.0;

	double width() const override {
		if (elementHandles.empty()) return 0;

		std::vector<Element> elements;

		for (const auto& eh : elementHandles) {
			elements.push_back(ss->elements()[eh]);
		}

		double zoneWidth = 0;
		for (const auto& elmt : elements) {
			zoneWidth = std::max(zoneWidth, elmt.width());
		}
		return zoneWidth + 2 * zonePadding;
	}
	double height() const override {
		if (elementHandles.empty()) return 0;

		std::vector<Element> elements;

		for (const auto& eh : elementHandles) {
			elements.push_back(ss->elements()[eh]);
		}

		double zoneHeight = 0;
		for (const auto& elmt : elements) {
			zoneHeight += elmt.height();
		}
		return zoneHeight + 2 * zonePadding;
	}
	void draw(renderer::GeometryRenderer& renderer, Point<Inexact> pos) const override {
		using namespace renderer;
		if (elementHandles.empty()) return;

		std::vector<Element> elements;

		for (const auto& eh : elementHandles) {
			elements.push_back(ss->elements()[eh]);
		}

		std::sort(elements.begin(), elements.end(), [](const auto& obj1, const auto& obj2) {
			return obj1.text() > obj2.text();
			});

		double zoneHeight = 0;
		double zoneWidth = 0;

		for (const auto& elmt : elements) {
			zoneHeight += elmt.height();
			zoneWidth = std::max(zoneWidth, elmt.width());
		}

		Rectangle<Inexact> r_(pos.x() + zonePadding, pos.y() + zonePadding, pos.x() + zoneWidth + zonePadding, pos.y() + zoneHeight + zonePadding);
		auto card = approximateDilate(rectToCSPS(r_), zonePadding);

		renderer.setFill(Color(250, 250, 250));
		renderer.setMode(GeometryRenderer::fill);
		renderer.draw(renderPath(card));

		renderer.setMode(GeometryRenderer::stroke);
		renderer.setFill({ 0, 0, 0 });
		renderer.setStroke({ 0, 0, 0 }, 1.0);

		double y = pos.y();
		for (const auto& elmt : elements) {
			elmt.draw(renderer, { pos.x() + zonePadding, y + zonePadding});
			y += elmt.height();
		}

	}
};

template<class Element, class Set>
class ComED {
public:
	struct Settings {
		std::vector<Color> colors;
	};

	Settings m_settings;

private:
	SetSystem<Element, Set>& m_ss;

	using Element_handle = SetSystem<Element, Set>::Element_handle;

	struct Group : public DrawableObject {
		std::vector<std::shared_ptr<Group>> children;
		Zone<Element, Set> zone;
		std::weak_ptr<Group> parent;
		Color color;
		bool root = false;
		double yMargin = 10;

		double groupPadding() const {
			return root ? 0 : 7.5;
		}

		double width() const override {
			double groupWidth = zone.width();
			for (const auto& child : children) {
				groupWidth = std::max(groupWidth, child->width());
			}
			return groupWidth + 2 * groupPadding();
		}

		double height() const override {
			double groupHeight = zone.height();
			if (groupHeight > 0) {
				groupHeight += yMargin;
			}
			for (const auto& child : children) {
				groupHeight += child->height() + yMargin;
			}
			groupHeight -= yMargin;
			return groupHeight + 2 * groupPadding();
		}

		void draw(renderer::GeometryRenderer& renderer, Point<Inexact> pos) const override {
			using namespace renderer;
			
			if (!root) {
				Rectangle<Inexact> r(pos.x(), pos.y(), pos.x() + width(), pos.y() + height());
				auto smoothed = approximateSmoothCO(rectToCSPS(r), 5.0);

				renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
				renderer.setMode(GeometryRenderer::fill);
				renderer.setFill(color);
				renderer.setStroke(Color(0, 0, 0), 2.0, true);
				renderer.draw(renderPath(smoothed));
			}

			zone.draw(renderer, pos + Vector<Inexact>(groupPadding(), groupPadding()));
			double deltaY = zone.height();
			if (deltaY > 0) {
				deltaY += yMargin;
			}
			for (const auto& child : children) {
				child->draw(renderer, pos + Vector<Inexact>(0, deltaY) + Vector<Inexact>(groupPadding(), groupPadding()));
				deltaY += child->height() + yMargin;
			}
		}
	};

	std::shared_ptr<Group> m_hierarchy;

	void computeHierarchy() {
		auto elmnts = m_ss.elementHandles();
		if (elmnts.size() == 0) return;

		auto sets = m_ss.setHandles();
		std::sort(sets.begin(), sets.end(), [this](const auto& s1, const auto& s2) {
			return m_ss.elementsOf(s1).size() > m_ss.elementsOf(s2).size();
		});
		
		std::vector<size_t> setLabel(sets.size());
		for (size_t i = 0; i < sets.size(); ++i) {
			setLabel[sets[i]] = i;
		}


		std::vector<std::vector<size_t>> signatures(elmnts.size());

		for (auto eh : elmnts) {
			auto s = m_ss.setsOf(eh);

			std::vector<size_t> sig;
			sig.reserve(s.size());

			for (auto sh : s) {
				sig.push_back(setLabel[sh]);
			}

			std::sort(sig.begin(), sig.end());
			signatures[eh] = std::move(sig);
		}


		std::sort(elmnts.begin(), elmnts.end(),
			[&](auto e1, auto e2) {
				const auto& a = signatures[e1];
				const auto& b = signatures[e2];
				return a < b;
			});


		m_hierarchy = std::make_shared<Group>();
		m_hierarchy->root = true;

		std::vector<std::shared_ptr<Group>> path;
		path.push_back(m_hierarchy);

		std::vector<size_t> prevSig;

		for (auto eh : elmnts) {
			const auto& sig = signatures[eh];

			size_t lcp = 0;
			while (lcp < sig.size() && lcp < prevSig.size()
				&& sig[lcp] == prevSig[lcp]) {
				++lcp;
			}

			path.resize(lcp + 1);

			for (size_t i = lcp; i < sig.size(); ++i) {
				auto child = std::make_shared<Group>();
				child->parent = path.back();
				child->zone.ss = &m_ss;
				child->color = m_settings.colors[sig[i] % m_settings.colors.size()];

				path.back()->children.push_back(child);
				path.push_back(child);
			}

			path.back()->zone.elementHandles.push_back(eh);

			prevSig = sig;
		}
	}
public:
	void recompute() {
		computeHierarchy();
	}

	ComED(SetSystem<Element, Set>& setSystem, Settings settings) : m_ss(setSystem), m_settings(std::move(settings)) {
		recompute();
	}

	void draw(renderer::GeometryRenderer& renderer) {
		using namespace renderer;
		auto& colors = m_settings.colors;

		auto& w = dynamic_cast<GeometryWidget&>(renderer);

		m_hierarchy->draw(renderer, { 0, 0 });
	}
};
}