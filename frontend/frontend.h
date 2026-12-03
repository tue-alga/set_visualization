#pragma once

#include <QMainWindow>
#include <QObject>
#include <QComboBox>
#include <QCheckBox>
#include <QProgressDialog>
#include <QScrollArea>

#include <map>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <future>
#include <thread>

#include <cartocrow/renderer/geometry_widget.h>

#include <ogdf/basic/GraphAttributes.h>
#include <ogdf/fileformats/GraphIO.h>

#include "library/set_system.h"
#include "library/text_object.h"
#include "library/image_object.h"
#include "library/helpers.h"
#include "library/ogdf_helpers.h"
#include "library/set_system_graph_support.h"
#include "library/set_system_graph_kelp_painting.h"
#include "library/set_system_graph_simple_painting.h"

#include "colors.h"

using namespace cartocrow;
using namespace cartocrow::set_visualization;

// The palette from which set colours are chosen.
inline auto colors = color_palettes::tableau_20;

class Frontend : public QMainWindow {
	Q_OBJECT

private:
	GeometryWidget* m_renderer;

    using SS = SetSystem<DrawableObject, TextObject>;
    using SSZ = SetSystem<Zone<DrawableObject, TextObject>, TextObject>;

	// The file the set system is read from; empty until a file is loaded.
	std::filesystem::path m_filePath;
	// The set system as read from the file, and the one that is drawn (with set names as elements, if enabled).
	SS m_ssRead;
	SS m_ss;
	bool m_setLabels = true;
	// In the zone layouts: attach set names to existing zones instead of adding them as elements.
	bool m_attachSetLabels = true;
	SSZ m_ss_zone;

    int m_seed = 0;
    double m_padding;
    double m_smoothing;
    double m_scale;
    // Whether layouts are scaled with scaleNonOverlapping, to m_nonOverlapFactor times the smallest scale at which
    // nodes do not overlap. This scales node positions and edge bends but not node sizes; edge ends are moved back
    // onto the node boundaries.
    bool m_scaleNonOverlapping = true;
    double m_nonOverlapFactor = 1.05;
    bool m_wideEdges = true;
    // Whether edges with bends can also get wide bands.
    bool m_wideBentEdges = false;
    // Whether the kelp painting adds a set to an edge between two of its nodes where its band would be wide.
    bool m_freeWideSets = true;
    bool m_diagonalEnds = true;
    bool m_fillGaps = true;
    // Whether to add support edges that let gaps in set shapes be filled (addGapClosingEdges), and the largest gap
    // between facing nodes bridged by a new edge, as a factor of the padding. m_gapEdges records the added edges.
    bool m_closeGaps = true;
    double m_maxGapFactor = 3;
    GapEdges m_gapEdges;
    int m_orthogonalRuns = 100;
    // Whether the support graph is laid out with the orthogonal layout (set in update()).
    bool m_supportIsOrthogonal = false;

    // Separation of the orthogonal layout: OGDF has one spacing for all edges, so it is chosen for the edge with
    // the most sets (maxEdgeSets). A thin band for k sets is 2 (k - 0.5) padding wide, and adjacent bands keep a
    // gap of padding.
    double orthogonalSeparation(int maxEdgeSets) const {
        return std::max(20.0 * fontScale(), 2 * maxEdgeSets * m_padding);
    }
    LayoutSizeCriterion m_layoutSizeCriterion = LayoutSizeCriterion::MaxDimension;

    // How the support graph is computed: the union of a minimum spanning tree per set, or MSTIteration.
    // How the support is computed: the union of a minimum spanning tree per set, MSTIteration with Euclidean
    // weights, or MSTIteration with weights from the number of shared sets (sharedSetWeights), which does not use
    // the first layout. A support recomputed after its layout always uses Euclidean weights.
    enum class SupportAlgorithm { UnionOfSpanningTrees, MSTIteration, MSTIterationSharedSets };
    SupportAlgorithm m_supportAlgorithm = SupportAlgorithm::MSTIteration;
    // Whether Euclidean edge lengths for the support are measured between the node boundaries instead of the
    // node centres.
    bool m_lengthsBetweenBoundaries = true;


    QCheckBox* m_layoutSupport;

    // The colour of each set, by set name (set indices differ between m_ssRead, m_ss and m_ss_zone).
    std::map<std::string, Color> m_setColors;
    // The colours by set index of the drawn set system, shared with the paintings, which read them when painting.
    std::shared_ptr<std::vector<Color>> m_drawColors = std::make_shared<std::vector<Color>>();
    // The list of sets with their colours in the panel.
    QScrollArea* m_setColorsArea;
    // Gives every set of m_ssRead without a colour the first palette colour not used yet, largest set first.
    void assignDefaultSetColors();
    // Fills m_drawColors from m_setColors for the set system that is drawn.
    void refreshDrawColors();
    // Rebuilds the list of sets with a colour chooser each.
    void rebuildSetColorRows();

    using KelpPainting = std::variant<
            std::shared_ptr<
                SetSystemGraphKelpPainting<
                    SS
                >
            >,
            std::shared_ptr<
                SetSystemGraphKelpPainting<
                    SSZ
                >
            >
        >;

    using SSG = std::variant<
        std::shared_ptr<SetSystemGraph<SS>>,
        std::shared_ptr<SetSystemGraph<SSZ>>
    >;

    using SSGS = std::variant<
        std::shared_ptr<SetSystemGraphSupport<SS>>,
        std::shared_ptr<SetSystemGraphSupport<SSZ>>
    >;


    KelpPainting m_kelpPainting;
    // Paintings of the graph layout and the support, which do not depend on the kelp settings; re-added when
    // updateKelpPaintings recomputes the others.
    std::vector<std::pair<std::shared_ptr<GeometryPainting>, std::string>> m_otherPaintings;
    // All paintings currently shown, in order, and the view box used to export them.
    std::vector<std::pair<std::shared_ptr<GeometryPainting>, std::string>> m_allPaintings;
    Box m_exportBox;
    ogdf::GraphAttributes m_supportGA;
    // Space the support's orthogonal layout keeps free around each edge (0 if none).
    double m_supportEdgeSpace = 0;
    // Whether the support is computed again after its layout, on the new node positions (see
    // repositionedCandidates), and whether the current support was.
    bool m_recomputeSupport = false;
    bool m_supportRecomputed = false;
    SSG m_setSystemGraph;
    SSGS m_setSystemGraphSupport;

	QComboBox* m_layoutCB;

	void update();
    void updateZoneSetSystem();
    // Attaches each set's name to the zone that contains the set and in which it is the top-most set, with the
    // fewest sets; if there is none, to the zone containing the set with the fewest sets.
    void attachSetLabelsToZones();
    void updateKelpPaintings();
    // Lays out the set system graph, computes its support and, if doLayoutSupport, lays out the support.
    // layoutInitial gets a seed; layoutSupport gets a seed and the largest number of sets on one support edge.
    // With repeats > 1, this is done repeats times with different seeds (run i uses m_seed * 100003 + i) on several
    // threads, and the run whose support layout is smallest according to m_layoutSizeCriterion is kept (the
    // lowest run number among equally small ones, so the result does not depend on the threads). A progress
    // dialog with a Stop button is shown; stopping keeps the best run so far.
    template <class Set_system>
    void run(const Set_system& ss, std::function<std::shared_ptr<SetSystemGraph<Set_system>>(const Set_system&, double)> ssToGraph,
             std::function<void(ogdf::GraphAttributes&, unsigned)> layoutInitial,
             std::function<void(ogdf::GraphAttributes&, unsigned, int)> layoutSupport,
             std::string name, bool doLayoutSupport, int repeats = 1) {
        using namespace ogdf;

        // OGDF's global random generator is still used inside the orthogonal layout (only for non-planar
        // graphs); it is seeded once here.
        ogdf::setSeed(m_seed);

        struct RunResult {
            int run = -1;
            double size = std::numeric_limits<double>::infinity();
            std::shared_ptr<SetSystemGraph<Set_system>> ssg;
            std::shared_ptr<SetSystemGraphSupport<Set_system>> support;
            // The support's positions before its own layout (those of the first layout), and its edges there.
            std::shared_ptr<ogdf::GraphAttributes> supportInitialGA;
            std::vector<SupportEdgeDrawing> supportInitialEdges;
            // With m_recomputeSupport: the laid-out support before it was recomputed.
            std::shared_ptr<SetSystemGraphSupport<Set_system>> laidOutSupport;
            // Space the orthogonal layout keeps free around each edge, after scaling (0 if none).
            double edgeSpace = 0;
        };
        auto better = [](const RunResult& a, const RunResult& b) {
            if (!a.support) return false;
            if (!b.support) return true;
            return a.size < b.size || (a.size == b.size && a.run < b.run);
        };

        // With geometric, shared-set weights are replaced by Euclidean ones.
        auto computeSupport = [this](SetSystemGraph<Set_system>& g, bool geometric) {
            switch (m_supportAlgorithm) {
            case SupportAlgorithm::UnionOfSpanningTrees: return mstApproximateSupport(g, m_lengthsBetweenBoundaries);
            case SupportAlgorithm::MSTIteration: return mstIterationSupport(g, false, m_lengthsBetweenBoundaries);
            default: return mstIterationSupport(g, !geometric, m_lengthsBetweenBoundaries);
            }
        };

        // One run. It only reads shared state, so runs can execute on several threads at once.
        auto computeRun = [&](int r) {
            // Large stride, so that the runs for consecutive base seeds do not share seeds.
            unsigned seed = static_cast<unsigned>(repeats > 1 ? m_seed * 100003 + r : m_seed);
            RunResult result;
            result.run = r;
            result.ssg = ssToGraph(ss, m_padding);
            layoutInitial(result.ssg->m_GA, seed);
            if (m_scaleNonOverlapping) scaleNonOverlapping(result.ssg->m_GA, m_nonOverlapFactor);

            result.support = computeSupport(*result.ssg, false);
            result.supportInitialGA = std::make_shared<ogdf::GraphAttributes>();
            *result.supportInitialGA = result.support->m_GA;
            result.supportInitialEdges = supportEdgeDrawings(*result.support, *result.supportInitialGA);
            if (doLayoutSupport) {
                int maxEdgeSets = 1;
                for (auto e : result.support->m_G.edges) {
                    maxEdgeSets = std::max(maxEdgeSets, static_cast<int>(result.support->edgeToSets(e).size()));
                }
                try {
                    layoutSupport(result.support->m_GA, seed, maxEdgeSets);
                } catch (const std::exception& ex) {
                    // A failed layout (HOLA fails on some graphs) does not count as a result.
                    std::cerr << "Support layout of run " << r << " failed: " << ex.what() << std::endl;
                    result.support = nullptr;
                    return result;
                }
                double scale = 1;
                if (m_scaleNonOverlapping) scale = scaleNonOverlapping(result.support->m_GA, m_nonOverlapFactor);
                if (m_supportIsOrthogonal) result.edgeSpace = orthogonalSeparation(maxEdgeSets) * scale;

                if (m_recomputeSupport) {
                    // The nodes have new positions, so the support is computed again on them, from the edges that
                    // can be drawn there without moving the nodes.
                    result.laidOutSupport = result.support;
                    auto candidates = repositionedCandidates(*result.support, *result.ssg, m_supportIsOrthogonal, m_padding);
                    result.support = computeSupport(*candidates, true);
                }
            }
            result.size = layoutSize(result.support->m_GA, m_layoutSizeCriterion);
            return result;
        };

        RunResult best;
        if (repeats <= 1) {
            best = computeRun(0);
        } else {
            QProgressDialog dialog("Computing layouts...", "Stop", 0, repeats, this);
            dialog.setWindowModality(Qt::WindowModal);
            // Showing the dialog window takes about half a second, more than the layouts often take, so it is only
            // shown when they take longer than that.
            dialog.setMinimumDuration(500);

            // Each worker takes the next run number until all runs are taken or Stop is pressed, and keeps its
            // best result. Run 0 is always computed, so that there is a result unless its layout fails.
            std::atomic<int> next{0};
            std::atomic<int> done{0};
            std::atomic<bool> stop{false};
            int threads = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
            threads = std::min(threads, repeats);
            std::vector<std::future<RunResult>> workers;
            for (int t = 0; t < threads; ++t) {
                workers.push_back(std::async(std::launch::async, [&]() {
                    RunResult workerBest;
                    while (true) {
                        int r = next++;
                        if (r >= repeats || (r > 0 && stop)) break;
                        auto result = computeRun(r);
                        if (better(result, workerBest)) workerBest = std::move(result);
                        ++done;
                    }
                    return workerBest;
                }));
            }

            // The main thread only updates the dialog, a few times per second.
            for (auto& worker : workers) {
                while (worker.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready) {
                    int d = done;
                    dialog.setLabelText(QString("Computed %1 of %2 layouts").arg(d).arg(repeats));
                    dialog.setValue(d);
                    if (dialog.wasCanceled()) stop = true;
                }
            }
            for (auto& worker : workers) {
                auto result = worker.get();
                if (better(result, best)) best = std::move(result);
            }
        }

        if (!best.support) {
            std::cerr << "The support layout failed in every run; nothing is drawn." << std::endl;
            return;
        }
        auto ssg = best.ssg;
        auto support = best.support;
        double supportEdgeSpace = best.edgeSpace;

        m_setSystemGraph = ssg;
        refreshDrawColors();
        auto bbox1 = ssg->bbox();

        // The paintings of the first two steps; updateKelpPaintings adds those of the later steps.
        m_otherPaintings = {
            {std::make_shared<SetSystemGraphSimplePainting<Set_system>>(ssg, m_padding, 0, nullptr, std::nullopt, m_drawColors), "1. Graph layout"},
            {std::make_shared<SetSystemGraphSimplePainting<Set_system>>(support, m_padding, 0, best.supportInitialGA,
                                                                        best.supportInitialEdges, m_drawColors), "2. Support"},
        };
        if (best.laidOutSupport) {
            auto& laidOut = best.laidOutSupport;
            m_otherPaintings.emplace_back(
                std::make_shared<SetSystemGraphSimplePainting<Set_system>>(laidOut, m_padding, supportEdgeSpace, nullptr,
                                                                           supportEdgeDrawings(*laidOut, laidOut->m_GA), m_drawColors),
                "3. Support layout");
        }
        m_supportRecomputed = best.laidOutSupport != nullptr;

        m_setSystemGraphSupport = support;
        m_supportGA = support->m_GA;
        m_supportEdgeSpace = supportEdgeSpace;
        // A new support: the edges added to the previous one are gone with it.
        m_gapEdges = GapEdges();
        updateKelpPaintings();

        m_renderer->fitInView(bbox1);
    }

    
public:
	Frontend();
};