#pragma once

#include <QMainWindow>
#include <QObject>
#include <QComboBox>
#include <QCheckBox>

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

inline auto colors = color_palettes::tableau_20;

class Frontend : public QMainWindow {
	Q_OBJECT

private:
	GeometryWidget* m_renderer;

    using SS = SetSystem<DrawableObject, TextObject>;
    using SSZ = SetSystem<Zone<DrawableObject, TextObject>, TextObject>;

	SS m_ss;
	SSZ m_ss_zone;

    int m_seed = 0;
    double m_padding;
    double m_smoothing;
    double m_scale;
    bool m_wideEdges = true;
    bool m_diagonalEnds = true;
    bool m_fillGaps = true;

    QCheckBox* m_layoutSupport;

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
    ogdf::GraphAttributes m_supportGA;
    SSG m_setSystemGraph;
    SSGS m_setSystemGraphSupport;

	QComboBox* m_layoutCB;

	void update();
    void updateZoneSetSystem();
    void updateKelpPaintings();

    template <class Set_system>
    void run(const Set_system& ss, std::function<std::shared_ptr<SetSystemGraph<Set_system>>(const Set_system&, double)> ssToGraph, std::function<void(ogdf::GraphAttributes&)> layoutInitial, std::function<void(ogdf::GraphAttributes&)> layoutSupport, std::string name, bool doLayoutSupport) {
        ogdf::setSeed(m_seed);
        
        using namespace ogdf;
        auto ssg = ssToGraph(ss, m_padding);
        m_setSystemGraph = ssg;
        auto& GA = ssg->m_GA;
        auto& G = ssg->m_G;
        layoutInitial(GA);
        scaleNonOverlapping(GA, 1.05);
        auto bbox1 = ssg->bbox();

        //auto ssgP = std::make_shared<SetSystemGraphKelpPainting<Set_system>>(ssg, colors, m_padding, m_smoothing);
        //m_renderer->addPainting(ssgP, name);

        auto ssgP = std::make_shared<SetSystemGraphSimplePainting<Set_system>>(ssg, m_padding);
        m_renderer->addPainting(ssgP, name);

        int supportIters = 10;
        int supportIter = 0;

        std::shared_ptr<SetSystemGraphSupport<Set_system>> support;
        do {
            support = mstApproximateSupport(support == nullptr ? *ssg : *support);
            m_renderer->addPainting(std::make_shared<SetSystemGraphSimplePainting<Set_system>>(support, m_padding),  name + ": Support" + std::to_string(supportIter));
            if (doLayoutSupport) {
                layoutSupport(support->m_GA);
                scaleNonOverlapping(support->m_GA, 1.05);
            }
            ++supportIter;
        } while (doLayoutSupport && supportIter < supportIters);

        auto bbox2 = support->bbox();

        m_setSystemGraphSupport = support;
        m_supportGA = support->m_GA;
        auto supportP = std::make_shared<SetSystemGraphKelpPainting<Set_system>>(support, colors, m_padding, m_smoothing, m_wideEdges, m_diagonalEnds, m_fillGaps);
        m_kelpPainting = supportP;
        m_renderer->addPainting(supportP, name + ": Final support");

        m_renderer->fitInView(bbox1);
    }

    
public:
	Frontend();
};