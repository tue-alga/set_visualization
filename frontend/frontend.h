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
using namespace cartocrow::renderer;
using namespace cartocrow::set_visualization;

inline auto colors = color_palettes::tableau_20;

class Frontend : public QMainWindow {
	Q_OBJECT

private:
	GeometryWidget* m_renderer;
	SetSystem<DrawableObject, TextObject> m_ss;
	SetSystem<Zone<DrawableObject, TextObject>, TextObject> m_ss_zone;

    int m_seed = 0;
    double m_padding;
    double m_smoothing;
    double m_scale;

    QCheckBox* m_layoutSupport;

    using KelpPainting = std::variant<
            std::shared_ptr<
                SetSystemGraphKelpPainting<
                    SetSystem<DrawableObject, TextObject>
                >
            >,
            std::shared_ptr<
                SetSystemGraphKelpPainting<
                    SetSystem<Zone<DrawableObject, TextObject>, TextObject>
                >
            >
        >;

    using SSG = std::variant<
        std::shared_ptr<SetSystemGraph<SetSystem<DrawableObject, TextObject>>>,
        std::shared_ptr<SetSystemGraph<SetSystem<Zone<DrawableObject, TextObject>, TextObject>>>
    >;

    using SSGS = std::variant<
        std::shared_ptr<SetSystemGraphSupport<SetSystem<DrawableObject, TextObject>>>,
        std::shared_ptr<SetSystemGraphSupport<SetSystem<Zone<DrawableObject, TextObject>, TextObject>>>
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
    void run(Set_system& ss, std::function<void(ogdf::GraphAttributes&)> layout, std::string name, bool layoutSupport) {
        ogdf::setSeed(m_seed);

        using namespace ogdf;
        auto ssg = SetSystemGraph<Set_system>::element2Section(ss, m_padding);
        m_setSystemGraph = ssg;
        auto& GA = ssg->m_GA;
        auto& G = ssg->m_G;
        layout(GA);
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
            //m_renderer->addPainting([support](GeometryRenderer& r) { 
            //    support->draw(r, colors);
            //}, name + ": Support" + std::to_string(supportIter));
            if (layoutSupport) {
                layout(support->m_GA);
                scaleNonOverlapping(support->m_GA, 1.05);
            }
            ++supportIter;
        } while (layoutSupport && supportIter < supportIters);

        auto bbox2 = support->bbox();

        m_setSystemGraphSupport = support;
        m_supportGA = support->m_GA;
        auto supportP = std::make_shared<SetSystemGraphKelpPainting<Set_system>>(support, colors, m_padding, m_smoothing);
        m_kelpPainting = supportP;
        m_renderer->addPainting(supportP, name + ": Final support");

        m_renderer->fitInView(bbox1);
    }

    
public:
	Frontend();
};