#pragma once

#include "set_system_graph.h"

#include <cartocrow/renderer/geometry_painting.h>

#include <CGAL/convex_hull_2.h>

#include <algorithm>
#include <map>

namespace cartocrow::set_visualization {
template<class Set_system>
class SetSystemGraphKelpPainting : public GeometryPainting {
private:
    // The colour of each set, by set index; read only when painting, so it can change afterwards.
    std::shared_ptr<const std::vector<Color>> m_colors;
    std::vector<CSPolygonSet> m_setShapes;
    double m_padding;
    double m_smoothing;
    // Whether edges are drawn as bands as wide as the rings they connect, where that covers no other ring.
    bool m_wideEdges;
    // Whether edges with bends (not straight) can also get wide bands.
    bool m_wideBentEdges;
    // Whether an edge also gets the sets with rings at both its ends whose band on it would be wide.
    bool m_freeWideSets;
    // Where straight edge ends would miss the rings of their sets: true ends them diagonally at the node center,
    // false gives them a jog (see Jog).
    bool m_diagonalEnds;
    // Whether holes in a set's shape are filled where that covers nothing drawn earlier (see fillEmptyHoles).
    bool m_fillGaps;
    std::shared_ptr<SetSystemGraph<Set_system>> m_ssg;
    // The sets that m_freeWideSets added to each edge (indices).
    std::map<ogdf::edge, std::vector<size_t>> m_addedSets;

    using Set_handle = typename Set_system::Set_handle;
    using Element_handle = typename Set_system::Element_handle;

    // Sets that have a ring at node x, outermost ring first.
    std::vector<Set_handle> setsAt(ogdf::node x) const {
        auto handle = *m_ssg->m_setSystemHandles[x];
        if (auto* ehP = std::get_if<Element_handle>(&handle)) {
            const auto& sets = m_ssg->m_ss.setsOf(*ehP);
            return {sets.begin(), sets.end()};
        }
        return {std::get<Set_handle>(handle)};
    }

    // Rings of the element at node x, one per set in setsOf order (see ringRects).
    std::vector<Rectangle<Inexact>> elementRings(ogdf::node x) const {
        const auto& eh = std::get<Element_handle>(*m_ssg->m_setSystemHandles[x]);
        auto elmntPoint = getPoint(x, m_ssg->m_GA) + elementOffset(m_ssg->m_ss, eh, m_padding);
        return ringRects(m_ssg->m_ss, eh, elmntPoint, m_padding);
    }

    // Rectangle of the ring of set sh at node x, before smoothing.
    Rectangle<Inexact> ringRect(ogdf::node x, const Set_handle& sh) const {
        const auto& GA = m_ssg->m_GA;
        auto handle = *m_ssg->m_setSystemHandles[x];
        if (auto* ehP = std::get_if<Element_handle>(&handle)) {
            const auto& sets = m_ssg->m_ss.setsOf(*ehP);
            auto pos = std::find(sets.begin(), sets.end(), sh) - sets.begin();
            return elementRings(x)[pos];
        }
        const auto& setH = std::get<Set_handle>(handle);
        auto setPoint = getPoint(x, GA) + Vector<Inexact>(m_padding, m_padding);
        auto rect = setH->rectangle(setPoint);
        return straightDilate(rect, m_padding);
    }

    // Whether a wide band of set sh would cover the boundary of a ring at node x that is drawn before sh.
    // A ring of a set that is also on the edge is not covered, because that set's band is wider.
    bool coversEarlierRing(ogdf::node x, const Set_handle& sh, const std::vector<Set_handle>& edgeSets) const {
        for (const auto& other : setsAt(x)) {
            if (other.index >= sh.index) continue;
            if (std::find(edgeSets.begin(), edgeSets.end(), other) == edgeSets.end()) return true;
        }
        return false;
    }

    enum class Side { Right, Left, Top, Bottom };

    // Side of rectangle r through which the ray from its center towards q leaves r, and the length of that side.
    static std::pair<Side, double> exitSide(const Rectangle<Inexact>& r, const Point<Inexact>& q) {
        auto c = CGAL::midpoint(r.min(), r.max());
        auto d = q - c;
        double hw = (r.xmax() - r.xmin()) / 2;
        double hh = (r.ymax() - r.ymin()) / 2;
        if (std::abs(d.x()) * hh > std::abs(d.y()) * hw) {
            return {d.x() > 0 ? Side::Right : Side::Left, 2 * hh};
        }
        return {d.y() > 0 ? Side::Top : Side::Bottom, 2 * hw};
    }

    // The part within distance w of rectangle r that lies outside r and not beyond the given side.
    static CSPolygonSet outsideExceptSide(Rectangle<Inexact> r, Side side, double w) {
        auto e = straightDilate(r, w);
        Rectangle<Inexact> slab;
        switch (side) {
        case Side::Right:  slab = {r.xmax(), e.ymin(), e.xmax(), e.ymax()}; break;
        case Side::Left:   slab = {e.xmin(), e.ymin(), r.xmin(), e.ymax()}; break;
        case Side::Top:    slab = {e.xmin(), r.ymax(), e.xmax(), e.ymax()}; break;
        case Side::Bottom: slab = {e.xmin(), e.ymin(), e.xmax(), r.ymin()}; break;
        }
        auto zone = rectToCSPS(e);
        zone.difference(rectToCSPS(r));
        zone.difference(rectToCSPS(slab));
        return zone;
    }

    // Part of length w of the given side of r, centered on the middle of that side.
    static std::pair<Point<Inexact>, Point<Inexact>> exitSegment(const Rectangle<Inexact>& r, Side side, double w) {
        auto c = CGAL::midpoint(r.min(), r.max());
        if (side == Side::Left || side == Side::Right) {
            double x = side == Side::Right ? r.xmax() : r.xmin();
            return {{x, c.y() - w / 2}, {x, c.y() + w / 2}};
        }
        double y = side == Side::Top ? r.ymax() : r.ymin();
        return {{c.x() - w / 2, y}, {c.x() + w / 2, y}};
    }

    // Rectangle inside r between the given side and a line at distance inset from it, spanning the exit segment
    // of length w.
    static Rectangle<Inexact> exitInset(const Rectangle<Inexact>& r, Side side, double w, double inset) {
        auto c = CGAL::midpoint(r.min(), r.max());
        switch (side) {
        case Side::Right:  return {r.xmax() - inset, c.y() - w / 2, r.xmax(), c.y() + w / 2};
        case Side::Left:   return {r.xmin(), c.y() - w / 2, r.xmin() + inset, c.y() + w / 2};
        case Side::Top:    return {c.x() - w / 2, r.ymax() - inset, c.x() + w / 2, r.ymax()};
        default:           return {c.x() - w / 2, r.ymin(), c.x() + w / 2, r.ymin() + inset};
        }
    }

    // Band as wide as the smaller of the two exit sides of ru and rv. Returns the band and, for a straight edge,
    // the vertices of its convex hull.
    // For a straight edge, the band is the convex hull of the two exit sides, each shortened to that width around
    // its middle. The shorter side is covered fully, and the band meets the longer side at its middle.
    // To nest the bands of the sets on one edge, innerHull holds the hull vertices of the band of the next set
    // inwards. Each of them is added to the hull moved by (±padding, ±padding), so the band contains the inner band
    // with a margin of at least padding. These points lie within the rings ru and rv.
    // A rectangle of depth padding is added inside each ring, so that the band overlaps the rings instead of only
    // touching them: the smoothing loses parts of a shape whose pieces only touch.
    // For an edge with bends, the polyline is dilated, and parts that stick out of a ring past a side other than
    // its exit side are removed.
    static std::pair<CSPolygonSet, std::vector<Point<Inexact>>>
    wideBand(const Polyline<Inexact>& pl, Rectangle<Inexact> ru, Rectangle<Inexact> rv, double padding,
             const std::vector<Point<Inexact>>& innerHull) {
        auto [sideU, lengthU] = exitSide(ru, pl.vertex(1));
        auto [sideV, lengthV] = exitSide(rv, pl.vertex(pl.num_vertices() - 2));
        double w = std::min(lengthU, lengthV);

        if (pl.num_vertices() == 2) {
            auto [a0, a1] = exitSegment(ru, sideU, w);
            auto [b0, b1] = exitSegment(rv, sideV, w);
            std::vector<Point<Inexact>> pts{a0, a1, b0, b1};
            for (const auto& q : innerHull) {
                for (double dx : {-padding, padding}) {
                    for (double dy : {-padding, padding}) {
                        pts.push_back(q + Vector<Inexact>(dx, dy));
                    }
                }
            }
            std::vector<Point<Inexact>> hull;
            CGAL::convex_hull_2(pts.begin(), pts.end(), std::back_inserter(hull));
            if (hull.size() >= 3) {
                Polygon<Inexact> polygon(hull.begin(), hull.end());
                CSPolygonSet band;
                band.insert(polygonToCSPolygon(pretendExact(polygon)));
                auto insetU = exitInset(ru, sideU, w, padding);
                auto insetV = exitInset(rv, sideV, w, padding);
                band.join(rectToCSPS(insetU));
                band.join(rectToCSPS(insetV));
                return {band, hull};
            }
        }

        CSPolygonSet band;
        band.insert(dilatePolyline(pl, w / 2));
        band.difference(outsideExceptSide(ru, sideU, w));
        band.difference(outsideExceptSide(rv, sideV, w));
        return {band, {}};
    }

    // pl without the interior vertices that lie on the line through their neighbours.
    static Polyline<Inexact> withoutCollinearVertices(const Polyline<Inexact>& pl) {
        std::vector<Point<Inexact>> pts;
        for (int j = 0; j < pl.num_vertices(); ++j) {
            const auto& p = pl.vertex(j);
            if (!pts.empty() && pts.back() == p) continue;
            if (pts.size() >= 2 && CGAL::collinear(pts[pts.size() - 2], pts.back(), p)) {
                pts.back() = p;
            } else {
                pts.push_back(p);
            }
        }
        return Polyline<Inexact>(pts.begin(), pts.end());
    }

    // Whether band overlaps the box of a node other than u and v. The boxes are shrunk slightly, so that a band
    // that only touches a box does not count.
    bool overlapsOtherNode(const CSPolygonSet& band, ogdf::node u, ogdf::node v) const {
        const auto& GA = m_ssg->m_GA;
        for (const auto& x : m_ssg->m_G.nodes) {
            if (x == u || x == v) continue;
            double hw = GA.width(x) / 2 - 1;
            double hh = GA.height(x) / 2 - 1;
            if (hw <= 0 || hh <= 0) continue;
            Rectangle<Inexact> box(GA.x(x) - hw, GA.y(x) - hh, GA.x(x) + hw, GA.y(x) + hh);
            if (band.do_intersect(rectToCSPS(box))) return true;
        }
        return false;
    }

    // Wide band of a straight horizontal (or vertical) orthogonal edge between the rings ru and rv of a set: the
    // rectangle between the facing sides of the rings, spanning the overlap of the rings across the edge, and
    // reaching padding into each ring so that it overlaps them. For the sets on one edge these rectangles are
    // nested, as each outer ring extends padding further on every side. Returns nullopt if the rings overlap
    // across the edge by less than padding.
    static std::optional<CSPolygonSet> axisBand(const Rectangle<Inexact>& ru, const Rectangle<Inexact>& rv, bool horizontal, double padding) {
        double acrossLo = horizontal ? std::max(ru.ymin(), rv.ymin()) : std::max(ru.xmin(), rv.xmin());
        double acrossHi = horizontal ? std::min(ru.ymax(), rv.ymax()) : std::min(ru.xmax(), rv.xmax());
        if (acrossHi - acrossLo < padding) return std::nullopt;

        bool uFirst = horizontal ? ru.xmin() + ru.xmax() < rv.xmin() + rv.xmax() : ru.ymin() + ru.ymax() < rv.ymin() + rv.ymax();
        const auto& first = uFirst ? ru : rv;
        const auto& second = uFirst ? rv : ru;
        double alongLo = (horizontal ? first.xmax() : first.ymax()) - padding;
        double alongHi = (horizontal ? second.xmin() : second.ymin()) + padding;
        if (alongHi <= alongLo) return std::nullopt;

        Rectangle<Inexact> r = horizontal ? Rectangle<Inexact>(alongLo, acrossLo, alongHi, acrossHi)
                                          : Rectangle<Inexact>(acrossLo, alongLo, acrossHi, alongHi);
        return rectToCSPS(r);
    }

    // Width of the wide band of a set along polyline pl between its rings ru and rv.
    static double wideBandWidth(const Polyline<Inexact>& pl, const Rectangle<Inexact>& ru, const Rectangle<Inexact>& rv) {
        return std::min(exitSide(ru, pl.vertex(1)).second, exitSide(rv, pl.vertex(pl.num_vertices() - 2)).second);
    }

    // A jog at one end of an edge. The orthogonal layout can attach an edge near a corner of a node, so that bands
    // along the straight end segment miss the rings of their sets (the rings shrink towards the center). The end
    // segment is then moved across its direction to `target`, and a sideways segment at `along` (a coordinate along
    // the end segment) connects it to the rest of the edge. All segments stay horizontal or vertical.
    struct Jog {
        double target;
        double along;
    };

    // Whether the segment from pts[0] to pts[1] is vertical (true), horizontal (false), or neither (nullopt).
    static std::optional<bool> endIsVertical(const std::vector<Point<Inexact>>& pts) {
        if (pts.size() < 3) return std::nullopt;
        const auto& p0 = pts[0];
        const auto& p1 = pts[1];
        if (p0.x() == p1.x() && p0.y() != p1.y()) return true;
        if (p0.y() == p1.y() && p0.x() != p1.x()) return false;
        return std::nullopt;
    }

    // The jog for the end pts[0] of an edge in a node with center c and half sizes halfW and halfH, shared by all
    // sets on the edge so that their bands stay nested. rings[k] is the ring at this node of the k-th set on the
    // edge and halfWidths[k] the half width of its band. The rings are concentric, so the band of every set fits in
    // its ring when the end segment is within d of the center, with d the smallest (ring half size - half width).
    // The sideways segment runs halfway between the node's boundary and the side of the outermost of these rings.
    static std::optional<Jog> endJog(const std::vector<Point<Inexact>>& pts, const Point<Inexact>& c, double halfW, double halfH,
                                     const std::vector<Rectangle<Inexact>>& rings, const std::vector<double>& halfWidths) {
        auto vertical = endIsVertical(pts);
        if (!vertical || rings.empty()) return std::nullopt;
        bool vert = *vertical;

        double a = vert ? pts[0].x() : pts[0].y();
        double center = vert ? c.x() : c.y();
        double d = std::numeric_limits<double>::infinity();
        double outerHalfAlong = 0;
        for (size_t k = 0; k < rings.size(); ++k) {
            double ringHalfAcross = vert ? (rings[k].xmax() - rings[k].xmin()) / 2 : (rings[k].ymax() - rings[k].ymin()) / 2;
            d = std::min(d, std::max(0.0, ringHalfAcross - halfWidths[k]));
            double ringHalfAlong = vert ? (rings[k].ymax() - rings[k].ymin()) / 2 : (rings[k].xmax() - rings[k].xmin()) / 2;
            outerHalfAlong = std::max(outerHalfAlong, ringHalfAlong);
        }
        double target = std::clamp(a, center - d, center + d);
        if (target == a) return std::nullopt;

        double centerAlong = vert ? c.y() : c.x();
        double along1 = vert ? pts[1].y() : pts[1].x();
        double sign = along1 > centerAlong ? 1.0 : -1.0;
        double boxHalf = vert ? halfH : halfW;
        return Jog{target, centerAlong + sign * (boxHalf + outerHalfAlong) / 2};
    }

    // Replaces the end pts[0] by the jog.
    static void applyJog(std::vector<Point<Inexact>>& pts, const Jog& jog) {
        auto vertical = endIsVertical(pts);
        if (!vertical) return;
        bool vert = *vertical;
        auto point = [vert](double across, double along) {
            return vert ? Point<Inexact>(across, along) : Point<Inexact>(along, across);
        };
        double a = vert ? pts[0].x() : pts[0].y();
        double along0 = vert ? pts[0].y() : pts[0].x();
        std::vector<Point<Inexact>> start{point(jog.target, along0), point(jog.target, jog.along), point(a, jog.along)};
        pts.erase(pts.begin());
        pts.insert(pts.begin(), start.begin(), start.end());
    }

    // The polyline pl of the edge from u to v with jogs where needed for the sets on the edge, given the half width
    // of each set's band. All sets use the same jogs, so that their bands stay nested.
    Polyline<Inexact> joggedPolyline(const Polyline<Inexact>& pl, ogdf::node u, ogdf::node v,
                                     const std::vector<Set_handle>& sets, const std::vector<double>& halfWidths) const {
        if (pl.num_vertices() < 3) return pl;
        const auto& GA = m_ssg->m_GA;
        std::vector<Point<Inexact>> pts(pl.vertices_begin(), pl.vertices_end());
        auto jogEnd = [&](ogdf::node x) {
            std::vector<Rectangle<Inexact>> rings;
            for (const auto& sh : sets) rings.push_back(ringRect(x, sh));
            Point<Inexact> c{GA.x(x), GA.y(x)};
            if (auto jog = endJog(pts, c, GA.width(x) / 2, GA.height(x) / 2, rings, halfWidths)) {
                if (m_diagonalEnds) {
                    // Instead of a jog, end at the node center: a diagonal end segment that reaches every ring.
                    pts[0] = c;
                } else {
                    applyJog(pts, *jog);
                }
            }
        };
        jogEnd(u);
        std::reverse(pts.begin(), pts.end());
        jogEnd(v);
        std::reverse(pts.begin(), pts.end());
        return Polyline<Inexact>(pts.begin(), pts.end());
    }

public:
    SetSystemGraphKelpPainting(std::shared_ptr<SetSystemGraph<Set_system>> ssg, std::shared_ptr<const std::vector<Color>> colors, double padding, double smoothing, bool wideEdges = true, bool diagonalEnds = false, bool fillGaps = false, bool wideBentEdges = false, bool freeWideSets = false) :
        m_colors(std::move(colors)), m_padding(padding), m_smoothing(smoothing), m_wideEdges(wideEdges), m_wideBentEdges(wideBentEdges), m_freeWideSets(freeWideSets), m_diagonalEnds(diagonalEnds), m_fillGaps(fillGaps), m_ssg(ssg) {
        // Put each zone's set names in the corner of its node that the edge bands cover least. This changes the
        // rings (and where the element sits in its node), so it comes before anything else.
        chooseLabelCorners(*m_ssg, m_padding, m_wideEdges);

        auto& m_G = m_ssg->m_G;
        auto& m_GA = m_ssg->m_GA;
        auto& m_ss = m_ssg->m_ss;
        auto& m_setSystemHandles = m_ssg->m_setSystemHandles;

        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        m_setShapes.resize(m_ss.sets().size());

        std::vector<std::vector<CSPolygonSet>> setShapes(m_setShapes.size());

        // The bands of the given sets on edge e with the given polyline, and which of them are wide.
        auto edgeBands = [&](ogdf::edge edge, const Polyline<Inexact>& polyline, const std::vector<Set_handle>& sets) {
            auto u = edge->source();
            auto v = edge->target();

            // An edge without bends (from a non-orthogonal layout) runs between the node centers; its wide bands are
            // hulls between the rings' exit sides.
            bool centerToCenter = polyline.num_vertices() == 2;
            // An orthogonal edge whose bends all lie on one horizontal or vertical line is straight. It can attach
            // far from the node centers, so its wide bands are axis-parallel rectangles spanning the overlap of the
            // two rings across the edge (see axisBand) instead of hulls.
            auto simplified = withoutCollinearVertices(polyline);
            std::optional<bool> axisHorizontal;
            if (!centerToCenter && simplified.num_vertices() == 2) {
                auto s = simplified.vertex(0);
                auto t = simplified.vertex(1);
                if (s.y() == t.y()) axisHorizontal = true;
                else if (s.x() == t.x()) axisHorizontal = false;
            }

            // Edges with bends only get wide bands with m_wideBentEdges.
            bool mayBeWide = m_wideEdges && (m_wideBentEdges || centerToCenter || axisHorizontal.has_value());
            std::vector<bool> wide;
            for (const auto& sh : sets) {
                wide.push_back(mayBeWide && !coversEarlierRing(u, sh, sets) && !coversEarlierRing(v, sh, sets));
            }

            // Wide bands go from the innermost set (highest index) outwards, so each band can contain the previous one.
            std::vector<size_t> inwardFirst(sets.size());
            std::iota(inwardFirst.begin(), inwardFirst.end(), 0);
            std::sort(inwardFirst.begin(), inwardFirst.end(),
                      [&](size_t a, size_t b) { return sets[a].index > sets[b].index; });

            // The bands are computed for the current choice of wide bands. A wide band that overlaps a node other
            // than u and v is made thin, together with the bands of the sets inside it (higher index) on this edge,
            // as a wide band inside a thin one would cover that set's ring boundary. Then the bands are computed again.
            std::vector<CSPolygonSet> bands(sets.size());
            while (true) {
                // Half width of each set's band on this edge: thin bands get narrower from the first set to the last,
                // wide bands are as wide as the smaller exit side of the set's rings. Wide bands of straight
                // orthogonal edges are rectangles where the rings overlap enough (axisBands[k]).
                std::vector<double> halfWidths;
                std::vector<std::optional<CSPolygonSet>> axisBands;
                // Half widths of the bands that follow the polyline, for the jogs. Rectangles and hulls do not follow
                // it, so they count as 0: they do not need a jog.
                std::vector<double> jogHalfWidths;
                auto currentPadding = (sets.size() - 0.5) * m_padding;
                for (size_t k = 0; k < sets.size(); ++k) {
                    auto ru = ringRect(u, sets[k]);
                    auto rv = ringRect(v, sets[k]);
                    halfWidths.push_back(wide[k] ? wideBandWidth(polyline, ru, rv) / 2 : currentPadding);
                    axisBands.push_back(wide[k] && axisHorizontal ? axisBand(ru, rv, *axisHorizontal, m_padding) : std::nullopt);
                    bool followsPolyline = !wide[k] || (!centerToCenter && !axisBands.back());
                    jogHalfWidths.push_back(followsPolyline ? halfWidths.back() : 0.0);
                    currentPadding -= m_padding;
                }
                auto pl = joggedPolyline(polyline, u, v, sets, jogHalfWidths);

                std::vector<Point<Inexact>> innerHull;
                for (size_t k : inwardFirst) {
                    if (!wide[k]) {
                        CSPolygonSet ps;
                        ps.insert(dilatePolyline(pl, halfWidths[k]));
                        bands[k] = std::move(ps);
                    } else if (axisBands[k]) {
                        bands[k] = std::move(*axisBands[k]);
                    } else {
                        auto [band, hull] = wideBand(pl, ringRect(u, sets[k]), ringRect(v, sets[k]), m_padding, innerHull);
                        bands[k] = std::move(band);
                        innerHull = std::move(hull);
                    }
                }

                bool changed = false;
                for (size_t k = 0; k < sets.size(); ++k) {
                    if (!wide[k] || !overlapsOtherNode(bands[k], u, v)) continue;
                    for (size_t j = 0; j < sets.size(); ++j) {
                        if (wide[j] && sets[j].index >= sets[k].index) {
                            wide[j] = false;
                            changed = true;
                        }
                    }
                }
                if (!changed) break;
            }
            return std::make_pair(std::move(bands), std::move(wide));
        };

        int i = 0;
        for (const auto& edge : m_G.edges) {
            auto sets = m_ssg->edgeToSets(edge);
            auto u = edge->source();
            auto v = edge->target();

            // With m_freeWideSets, the edge also gets each set with rings at both u and v whose band on the edge
            // would be wide. Sets whose band is thin are dropped and the bands computed again, as dropping a set
            // can change which bands are wide.
            std::vector<Set_handle> extra;
            if (m_freeWideSets && m_wideEdges) {
                auto atV = setsAt(v);
                for (const auto& sh : setsAt(u)) {
                    if (std::find(sets.begin(), sets.end(), sh) != sets.end()) continue;
                    if (std::find(atV.begin(), atV.end(), sh) == atV.end()) continue;
                    extra.push_back(sh);
                }
            }
            while (true) {
                auto all = sets;
                all.insert(all.end(), extra.begin(), extra.end());
                std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.index < b.index; });
                auto [bands, wide] = edgeBands(edge, polylines[i], all);
                std::vector<Set_handle> keep;
                for (size_t k = 0; k < all.size(); ++k) {
                    if (wide[k] && std::find(extra.begin(), extra.end(), all[k]) != extra.end()) keep.push_back(all[k]);
                }
                if (keep.size() == extra.size()) {
                    for (const auto& sh : extra) m_addedSets[edge].push_back(sh.index);
                    for (size_t k = 0; k < all.size(); ++k) {
                        setShapes[all[k].index].push_back(std::move(bands[k]));
                    }
                    break;
                }
                extra = std::move(keep);
            }
            ++i;
        }

        for (const auto& node : m_G.nodes) {
            for (const auto& sh : setsAt(node)) {
                auto r = ringRect(node, sh);
                auto smoothed = approximateSmoothCO(rectToCSPS(r), m_padding);
                setShapes[sh.index].push_back(smoothed);
            }
        }


        for (int si = 0; si < setShapes.size(); ++si) {
            CSPolygonSet setShape;

            for (const auto& shape : setShapes[si]) {
                setShape.join(shape);
            }

            m_setShapes[si] = approximateClosing(setShape, m_smoothing);
        }

        if (m_fillGaps) fillEmptyHoles();
    };

    // Fills the holes of each set's shape where the fill would not cover anything: the hole may not contain any
    // part of the shapes of sets drawn earlier (lower index), unless it lies within that set's outer boundary, and no
    // node outside the set. Sets drawn later and the nodes are drawn on top of the
    // fill, so they stay visible. The test uses the shapes before any hole is filled.
    void fillEmptyHoles() {
        std::vector<CSPolygonSet> filled = m_setShapes;
        // Each set's shape with all its holes filled.
        std::vector<CSPolygonSet> outer(m_setShapes.size());
        for (size_t si = 0; si < m_setShapes.size(); ++si) {
            std::vector<CSPolygonWithHoles> polygons;
            m_setShapes[si].polygons_with_holes(std::back_inserter(polygons));
            for (const auto& polygon : polygons) outer[si].join(polygon.outer_boundary());
        }
        for (size_t si = 0; si < m_setShapes.size(); ++si) {
            std::vector<CSPolygonWithHoles> polygons;
            m_setShapes[si].polygons_with_holes(std::back_inserter(polygons));
            for (const auto& polygon : polygons) {
                for (auto hit = polygon.holes_begin(); hit != polygon.holes_end(); ++hit) {
                    CSPolygon hole = *hit;
                    hole.reverse_orientation();
                    CSPolygonSet holeSet;
                    holeSet.insert(hole);

                    // Whether filling the hole would cover an earlier set or a node of another set.
                    bool coversEarlier = false;
                    // An earlier set may be covered where the hole lies within that set's outer boundary: it then
                    // stays one region around the hole.
                    for (size_t ti = 0; ti < si && !coversEarlier; ++ti) {
                        CSPolygonSet common = holeSet;
                        common.intersection(m_setShapes[ti]);
                        if (common.is_empty()) continue;
                        CSPolygonSet outside = holeSet;
                        outside.difference(outer[ti]);
                        coversEarlier = !outside.is_empty();
                    }
                    // KelpFusion's rule against false memberships: no node outside the set inside the hole.
                    for (const auto& x : m_ssg->m_G.nodes) {
                        if (coversEarlier) break;
                        auto sets = setsAt(x);
                        if (std::any_of(sets.begin(), sets.end(), [si](const auto& sh) { return sh.index == si; })) continue;
                        const auto& GA = m_ssg->m_GA;
                        Rectangle<Inexact> box(GA.x(x) - GA.width(x) / 2, GA.y(x) - GA.height(x) / 2,
                                               GA.x(x) + GA.width(x) / 2, GA.y(x) + GA.height(x) / 2);
                        CSPolygonSet common = holeSet;
                        common.intersection(rectToCSPS(box));
                        coversEarlier = !common.is_empty();
                    }
                    if (!coversEarlier) filled[si].join(holeSet);
                }
            }
        }
        m_setShapes = std::move(filled);
    }

    // The sets added to edge e because their band on it is wide (see m_freeWideSets).
    std::vector<size_t> addedSets(ogdf::edge e) const {
        auto it = m_addedSets.find(e);
        return it == m_addedSets.end() ? std::vector<size_t>{} : it->second;
    }
    bool addedAnySets() const { return !m_addedSets.empty(); }

    void paint(GeometryRenderer& renderer) const override {
        auto& m_G = m_ssg->m_G;
        auto& m_GA = m_ssg->m_GA;
        auto& m_ss = m_ssg->m_ss;
        auto& m_setSystemHandles = m_ssg->m_setSystemHandles;

        using namespace cartocrow;

        auto points = getPoints(m_G, m_GA);
        auto polylines = getPolylines(m_G, m_GA);

        for (auto setIndex = 0; setIndex < m_setShapes.size(); ++setIndex) {
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
		    renderer.setFill((*m_colors)[setIndex % m_colors->size()]);
		    renderer.setStroke(Color(255, 255, 255), fontScale(), true);
            renderer.draw(renderPath(m_setShapes[setIndex]));
        }

        for (int i = 0; i < m_ss.elements().size(); ++i) {
            auto elmnt = m_ss.elementHandles()[i];
            auto elmntPoint = points[i] + elementOffset(m_ss, elmnt, m_padding);
            renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
            renderer.setStroke(Color(255, 255, 255), 2.0 * fontScale(), true);
            renderer.setFill(Color(255, 255, 255));
            m_ss.elements()[i]->draw(renderer, elmntPoint);
        }

        for (const auto& node : m_G.nodes) {
            auto handle = *m_ssg->m_setSystemHandles[node];
            if (auto* ehP = std::get_if<typename Set_system::Element_handle>(&handle)) {
                auto& eh = *ehP;
                auto& sets = m_ss.setsOf(eh);
                auto elmntPoint = getPoint(node, m_GA) + elementOffset(m_ss, eh, m_padding);

                renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
                renderer.setStroke(Color(0, 0, 0), 2.0 * fontScale(), true);
                renderer.setFill(Color(0, 0, 0));
                eh->draw(renderer, elmntPoint);

                // Set names attached to this element in their own rings, in the label corner. Set names draw
                // themselves in white.
                auto rings = elementRings(node);
                for (size_t k = 0; k < sets.size(); ++k) {
                    if (auto r = ringLabelRect(m_ss, eh, rings, k, m_padding)) {
                        attachedRingLabel(*eh, sets[k])->draw(renderer, {r->xmin(), r->ymin()});
                    }
                }

            } else if (auto* shP = std::get_if<typename Set_system::Set_handle>(&handle)) {
                auto& sh = *shP;

                auto elmntPoint = getPoint(node, m_GA) + Vector<Inexact>(m_padding, m_padding);
                renderer.setMode(GeometryRenderer::fill | GeometryRenderer::stroke);
                renderer.setStroke(Color(255, 255, 255), 2.0 * fontScale(), true);
                renderer.setFill(Color(255, 255, 255));
                sh->draw(renderer, elmntPoint);
            }
        }
    }
};
}