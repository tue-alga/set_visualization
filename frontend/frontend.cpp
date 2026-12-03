#include "frontend.h"

#include "library/comed.h"
#include "library/set_system.h"
#include "library/text_object.h"
#include "library/read_csv.h"

#include <cartocrow/renderer/painting_renderer.h>
#include <cartocrow/renderer/svg_renderer.h>
#include <cartocrow/widgets/double_slider.h>

#include <iostream>

#include <QComboBox>
#include <QDockWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QApplication>
#include <QCheckBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QProgressDialog>
#include <QScrollArea>
#include <QGridLayout>
#include <QColorDialog>
#include <QPixmap>
#include <QIcon>

using namespace cartocrow;
using namespace cartocrow::set_visualization;

void Frontend::updateZoneSetSystem() {
    // A set name element is put in a zone of its own, also when other elements have exactly its set: set names are
    // only attached to zones by attachSetLabelsToZones.
    std::vector<std::vector<SS::Element_handle>> zs;
    for (const auto& z : m_ss.zones()) {
        std::vector<SS::Element_handle> others;
        for (const auto& eh : z) {
            if (eh->containsSetLabel()) zs.push_back({eh});
            else others.push_back(eh);
        }
        if (!others.empty()) zs.push_back(others);
    }

    m_ss_zone.clear();
    for (auto set : m_ss.sets()) {
        m_ss_zone.addSet(set);
    }
    auto ss_zone_shs = m_ss_zone.setHandles();
	for (const auto& z : zs) {
        auto eh = m_ss_zone.addElement(std::make_shared<Zone<DrawableObject, TextObject>>(z, &m_ss));
        eh->determineColumns();
        for (auto& set : m_ss.setsOf(z.front())) {
            m_ss_zone.addElementToSet(eh, ss_zone_shs[set.index]);
        }
	}

    m_ss_zone = m_ss_zone.sortedOnSetSize();
}

void Frontend::attachSetLabelsToZones() {
    for (const auto& sh : m_ss_zone.setHandles()) {
        const auto& zones = m_ss_zone.elementsOf(sh);
        if (zones.empty()) continue;

        // Prefer a zone in which the set is the top-most set (drawn last, highest index, innermost ring), so that
        // its name is the zone's title on the set's colour. Then prefer the zone with the fewest sets.
        auto isTopMost = [&](const auto& zone) { return m_ss_zone.setsOf(zone).back() == sh; };
        auto best = zones.front();
        for (const auto& zone : zones) {
            bool better = isTopMost(zone) != isTopMost(best)
                ? isTopMost(zone)
                : m_ss_zone.setsOf(zone).size() < m_ss_zone.setsOf(best).size();
            if (better) best = zone;
        }

        auto label = std::make_shared<SetLabelObject>(sh->text());
        if (isTopMost(best)) {
            best->attachedTitle = label;
        } else {
            best->ringLabels.emplace_back(sh.ptr, label);
        }
    }
}

void Frontend::update() {
    m_renderer->clear();
    // Nothing is drawn until a file is loaded.
    if (m_filePath.empty()) return;

    auto cur = m_layoutCB->currentText();

    // The bipartite layouts already show set names on the set nodes. In the zone layouts, set names can be
    // attached to existing zones instead of being elements, so that they add no zones.
    bool bipartite = cur.startsWith("Bipartite");
    bool attach = m_setLabels && m_attachSetLabels && cur.startsWith("Zone");
    m_ss = m_setLabels && !bipartite && !attach ? withSetLabels(m_ssRead) : m_ssRead;

    updateZoneSetSystem();
    if (attach) attachSetLabelsToZones();

    // Both the orthogonal layout and HOLA keep edges apart by orthogonalSeparation.
    m_supportIsOrthogonal = cur.endsWith("orthogonal") || cur.endsWith("HOLA");

    auto kk = [](ogdf::GraphAttributes& GA, unsigned seed) { runKamadaKawai(GA, seed); };
    auto kkSupport = [](ogdf::GraphAttributes& GA, unsigned seed, int) { runKamadaKawai(GA, seed); };
    auto orthogonalSupport = [this](ogdf::GraphAttributes& GA, unsigned, int maxEdgeSets) {
        runOrthogonal(GA, orthogonalSeparation(maxEdgeSets), 10);
    };
#ifdef HAVE_HOLA
    auto holaSupport = [this](ogdf::GraphAttributes& GA, unsigned, int maxEdgeSets) {
        runHola(GA, orthogonalSeparation(maxEdgeSets));
    };
#endif
    // The orthogonal layout does not depend on the seed, so different runs come from different KK layouts and
    // therefore different supports.
    int orthogonalRepeats = m_layoutSupport->isChecked() ? m_orthogonalRuns : 1;

    if (cur == "Element graph KK") {
        run<SS>(m_ss, ::SetSystemGraph<SS>::element2Section, kk, kkSupport, cur.toStdString(), m_layoutSupport->isChecked());
    } else if (cur == "Zone graph KK") {
        run<SSZ>(m_ss_zone, ::SetSystemGraph<SSZ>::element2Section, kk, kkSupport, cur.toStdString(), m_layoutSupport->isChecked());
    } else if (cur == "Zone graph orthogonal") {
        run<SSZ>(m_ss_zone, ::SetSystemGraph<SSZ>::element2Section, kk, orthogonalSupport, cur.toStdString(), m_layoutSupport->isChecked(), orthogonalRepeats);
    } else if (cur == "Bipartite zone graph orthogonal") {
        run<SSZ>(m_ss_zone, ::SetSystemGraph<SSZ>::bipartite, kk, orthogonalSupport, cur.toStdString(), m_layoutSupport->isChecked(), orthogonalRepeats);
    } else if (cur == "Bipartite zone graph KK") {
        run<SSZ>(m_ss_zone, ::SetSystemGraph<SSZ>::bipartite, kk, kkSupport, cur.toStdString(), m_layoutSupport->isChecked());
#ifdef HAVE_HOLA
    } else if (cur == "Zone graph HOLA") {
        // HOLA does not depend on the seed either.
        run<SSZ>(m_ss_zone, ::SetSystemGraph<SSZ>::element2Section, kk, holaSupport, cur.toStdString(), m_layoutSupport->isChecked(), orthogonalRepeats);
    } else if (cur == "Bipartite zone graph HOLA") {
        run<SSZ>(m_ss_zone, ::SetSystemGraph<SSZ>::bipartite, kk, holaSupport, cur.toStdString(), m_layoutSupport->isChecked(), orthogonalRepeats);
#endif
    } else {
        std::cerr << "Unknown layout!" << std::endl;
    }
}

void Frontend::updateKelpPaintings() {
    // There is no support before a file is loaded.
    if (m_filePath.empty()) return;
    std::visit([this](auto& sup) {
        auto copy = m_supportGA;
        scaleGraph(copy, m_scale);
        // The gap-closing edges depend on the drawn geometry and the settings, so they are recomputed.
        removeGapClosingEdges(*sup, m_gapEdges);
        sup->m_GA = copy;
        using Set_system = typename std::remove_reference_t<decltype(*sup)>::Set_System;
        using SimplePainting = SetSystemGraphSimplePainting<Set_system>;

        // The support as laid out, then after each post-processing step that changes it.
        std::vector<std::pair<std::shared_ptr<GeometryPainting>, std::string>> paintings;
        paintings.emplace_back(std::make_shared<SimplePainting>(sup, m_padding, m_supportEdgeSpace, nullptr,
                                                                supportEdgeDrawings(*sup, sup->m_GA), m_drawColors),
                               m_supportRecomputed ? "3'. Recomputed support" : "3. Support layout");
        if (m_closeGaps) m_gapEdges = addGapClosingEdges(*sup, m_padding, m_maxGapFactor * m_padding);
        if (!m_gapEdges.added.empty() || !m_gapEdges.extended.empty()) {
            paintings.emplace_back(std::make_shared<SimplePainting>(sup, m_padding, m_supportEdgeSpace, nullptr,
                                                                    supportEdgeDrawings(*sup, sup->m_GA), m_drawColors),
                                   "3a. Gap-closing edges");
        }
        auto kelpPainting = std::make_shared<SetSystemGraphKelpPainting<Set_system>>(
            sup, m_drawColors, m_padding, m_smoothing, m_wideEdges, m_diagonalEnds, m_fillGaps, m_wideBentEdges, m_freeWideSets);
        m_kelpPainting = kelpPainting;
        if (kelpPainting->addedAnySets()) {
            auto added = [&](ogdf::edge e) { return kelpPainting->addedSets(e); };
            paintings.emplace_back(std::make_shared<SimplePainting>(sup, m_padding, m_supportEdgeSpace, nullptr,
                                                                    supportEdgeDrawings(*sup, sup->m_GA, added), m_drawColors),
                                   "3b. Sets on wide edges");
        }
        paintings.emplace_back(kelpPainting, "4. Kelp");

        // GeometryWidget cannot remove a single painting, so clear it and add the other paintings again.
        m_renderer->clear();
        m_allPaintings = m_otherPaintings;
        m_allPaintings.insert(m_allPaintings.end(), paintings.begin(), paintings.end());
        for (const auto& [painting, paintingName] : m_allPaintings) {
            m_renderer->addPainting(painting, paintingName);
        }

        // A view box around both the first layout and the support layout, with room for set names around them.
        auto graphBox = std::visit([](auto& g) { return g->bbox(); }, m_setSystemGraph);
        auto supportBox = sup->bbox();
        double margin = 10 * m_padding;
        m_exportBox = Box(std::min(graphBox.xmin(), supportBox.xmin()) - margin,
                          std::min(graphBox.ymin(), supportBox.ymin()) - margin,
                          std::max(graphBox.xmax(), supportBox.xmax()) + margin,
                          std::max(graphBox.ymax(), supportBox.ymax()) + margin);
        m_renderer->repaint();
        }, m_setSystemGraphSupport);
}

void Frontend::assignDefaultSetColors() {
    for (const auto& sh : m_ssRead.setHandles()) {
        const auto& name = sh->text();
        if (m_setColors.count(name)) continue;
        // The first palette colour no set has yet; if all are taken, the palette starts over.
        Color chosen = colors[m_setColors.size() % colors.size()];
        for (const auto& c : colors) {
            bool used = false;
            for (const auto& [other, oc] : m_setColors) {
                if (oc.r == c.r && oc.g == c.g && oc.b == c.b) used = true;
            }
            if (!used) {
                chosen = c;
                break;
            }
        }
        m_setColors[name] = chosen;
    }
}

void Frontend::refreshDrawColors() {
    assignDefaultSetColors();
    std::visit([this](auto& g) {
        if (!g) return;
        m_drawColors->clear();
        for (const auto& sh : g->m_ss.setHandles()) {
            auto it = m_setColors.find(sh->text());
            m_drawColors->push_back(it != m_setColors.end() ? it->second : colors[sh.index % colors.size()]);
        }
    }, m_setSystemGraph);
}

void Frontend::rebuildSetColorRows() {
    auto swatch = [](const Color& c) {
        QPixmap pixmap(16, 16);
        pixmap.fill(QColor(c.r, c.g, c.b));
        return QIcon(pixmap);
    };
    auto same = [](const Color& a, const Color& b) { return a.r == b.r && a.g == b.g && a.b == b.b; };

    auto* rows = new QWidget();
    auto* grid = new QGridLayout(rows);
    int row = 0;
    for (const auto& sh : m_ssRead.setHandles()) {
        std::string name = sh->text();
        grid->addWidget(new QLabel(QString::fromStdString(name)), row, 0);
        auto* combo = new QComboBox();
        grid->addWidget(combo, row, 1);

        // The palette colours, then the set's own colour if it is not in the palette, then "Other...".
        auto fill = [=, this]() {
            const auto& current = m_setColors[name];
            combo->blockSignals(true);
            combo->clear();
            int currentIndex = -1;
            for (size_t i = 0; i < colors.size(); ++i) {
                combo->addItem(swatch(colors[i]), QString::number(i + 1));
                if (same(colors[i], current) && currentIndex < 0) currentIndex = static_cast<int>(i);
            }
            if (currentIndex < 0) {
                combo->addItem(swatch(current), "Custom");
                currentIndex = combo->count() - 1;
            }
            combo->addItem("Other...");
            combo->setCurrentIndex(currentIndex);
            combo->blockSignals(false);
        };
        fill();

        connect(combo, QOverload<int>::of(&QComboBox::activated), [=, this](int index) {
            Color chosen = m_setColors[name];
            if (index == combo->count() - 1) {
                const auto& c = m_setColors[name];
                QColor picked = QColorDialog::getColor(QColor(c.r, c.g, c.b), this, "Colour of " + QString::fromStdString(name));
                if (picked.isValid()) chosen = Color(picked.red(), picked.green(), picked.blue());
            } else if (index < static_cast<int>(colors.size())) {
                chosen = colors[index];
            }
            m_setColors[name] = chosen;
            fill();
            refreshDrawColors();
            m_renderer->repaint();
        });
        ++row;
    }
    grid->setRowStretch(row, 1);
    // Replaces (and deletes) the previous list.
    m_setColorsArea->setWidget(rows);
}

Frontend::Frontend() {
	setWindowTitle("CartoCrow: Set visualization");
	m_renderer = new GeometryWidget();
	m_renderer->setDrawAxes(false);
    m_renderer->setMinZoom(0.000001);
    m_renderer->setMaxZoom(10000000);
	setCentralWidget(m_renderer);

    auto *dockWidget = new QDockWidget();
    addDockWidget(Qt::RightDockWidgetArea, dockWidget);
    auto *vWidget = new QWidget();
    auto *vLayout = new QVBoxLayout(vWidget);
    vLayout->setAlignment(Qt::AlignTop);
    dockWidget->setWidget(vWidget);

    auto* loadFileButton = new QPushButton("Load file");
    vLayout->addWidget(loadFileButton);

    // Saves each painting in its own SVG file, all with the same view box, so that they line up.
    auto* exportButton = new QPushButton("Export all paintings as SVG");
    vLayout->addWidget(exportButton);
    connect(exportButton, &QPushButton::clicked, [this]() {
        QString dir = QFileDialog::getExistingDirectory(this, tr("Select output folder"), ".");
        if (dir.isEmpty()) return;
        for (const auto& [painting, paintingName] : m_allPaintings) {
            // "3a. Gap-closing edges" becomes "3a-gap-closing-edges.svg".
            std::string fileName;
            for (char c : paintingName) {
                if (std::isalnum(static_cast<unsigned char>(c))) {
                    fileName += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                } else if (c == '\'') {
                    fileName += "p";
                } else if (!fileName.empty() && fileName.back() != '-') {
                    fileName += '-';
                }
            }
            SvgRenderer renderer(painting, paintingName);
            renderer.save(std::filesystem::path(dir.toStdString()) / (fileName + ".svg"), m_exportBox);
        }
    });

    connect(loadFileButton, &QPushButton::clicked, [this, loadFileButton]() {
        QString startDir = ".";
        std::filesystem::path filePath = QFileDialog::getOpenFileName(this, tr("Select input file"), startDir, tr("CSV (*.csv)")).toStdString();
        if (filePath == "") return;
        m_filePath = filePath;
        m_ssRead = readSetSystemCSV(filePath).sortedOnSetSize();
        m_setColors.clear();
        assignDefaultSetColors();
        rebuildSetColorRows();
        update();

        std::stringstream ss;
        ss << "Load file (" << filePath.filename().string() << ")";
        loadFileButton->setText(QString::fromStdString(ss.str()));
    });

    m_layoutCB = new QComboBox();
    m_layoutCB->addItem("Zone graph orthogonal");
    m_layoutCB->addItem("Zone graph KK");
    m_layoutCB->addItem("Element graph KK");
    m_layoutCB->addItem("Bipartite zone graph orthogonal");
    m_layoutCB->addItem("Bipartite zone graph KK");
#ifdef HAVE_HOLA
    m_layoutCB->addItem("Zone graph HOLA");
    m_layoutCB->addItem("Bipartite zone graph HOLA");
#endif
    
    vLayout->addWidget(m_layoutCB);

    connect(m_layoutCB, &QComboBox::currentTextChanged, [this](const QString& layout) {
        // The support is laid out by default only for the orthogonal and HOLA layouts, not for Kamada-Kawai.
        // Signals are blocked so that the layout is computed once, below.
        m_layoutSupport->blockSignals(true);
        m_layoutSupport->setChecked(!layout.contains("KK"));
        m_layoutSupport->blockSignals(false);
        update();
    });

    auto seedSpinBox = new QSpinBox();
    seedSpinBox->setValue(0);
    seedSpinBox->setMinimum(0);
    seedSpinBox->setMaximum(100);
    vLayout->addWidget(seedSpinBox);

    auto* fontSizeLabel = new QLabel("Font size");
    vLayout->addWidget(fontSizeLabel);
    auto* fontSizeSpinBox = new QSpinBox();
    fontSizeSpinBox->setRange(4, 48);
    fontSizeSpinBox->setValue(TextObject::defaultFont.pixelSize);
    vLayout->addWidget(fontSizeSpinBox);

    auto paddingSliderLabel = new QLabel("Padding");
    vLayout->addWidget(paddingSliderLabel);
    auto paddingSlider = new DoubleSlider();
    paddingSlider->setOrientation(Qt::Horizontal);
    vLayout->addWidget(paddingSlider);
    // Lengths scale with the font size (fontScale), the defaults were chosen for 14 px text.
    paddingSlider->setMinimum(1 * fontScale());
    paddingSlider->setMaximum(20 * fontScale());
    paddingSlider->setValue(10 * fontScale());
    m_padding = paddingSlider->value();

    auto smoothingSliderLabel = new QLabel("Smoothing");
    vLayout->addWidget(smoothingSliderLabel);
    auto smoothingSlider = new DoubleSlider();
    smoothingSlider->setOrientation(Qt::Horizontal);
    vLayout->addWidget(smoothingSlider);
    smoothingSlider->setMinimum(1 * fontScale());
    smoothingSlider->setMaximum(20 * fontScale());
    smoothingSlider->setValue(10 * fontScale());
    m_smoothing = smoothingSlider->value();

    // Scales the support layout's node positions and edge bends (not the node sizes) before the kelp painting is
    // computed, to make the drawing more compact or more spread out without recomputing the layout.
    auto scalingSliderLabel = new QLabel();
    vLayout->addWidget(scalingSliderLabel);
    auto scalingSlider = new DoubleSlider();
    scalingSlider->setOrientation(Qt::Horizontal);
    vLayout->addWidget(scalingSlider);
    scalingSlider->setMinimum(0.1);
    scalingSlider->setMaximum(1.2);
    scalingSlider->setValue(1);
    m_scale = scalingSlider->value();
    auto showScaling = [scalingSliderLabel](double v) {
        scalingSliderLabel->setText(QString("Scaling: %1").arg(v, 0, 'f', 2));
    };
    showScaling(m_scale);
    connect(scalingSlider, &DoubleSlider::valueChanged, scalingSliderLabel, showScaling);

    auto* supportAlgorithmLabel = new QLabel("Support");
    vLayout->addWidget(supportAlgorithmLabel);
    auto* supportAlgorithmCB = new QComboBox();
    supportAlgorithmCB->addItem("Union of spanning trees");
    supportAlgorithmCB->addItem("MSTIteration");
    supportAlgorithmCB->addItem("MSTIteration on shared sets");
    supportAlgorithmCB->setCurrentIndex(static_cast<int>(m_supportAlgorithm));
    vLayout->addWidget(supportAlgorithmCB);

    connect(supportAlgorithmCB, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int index) {
        m_supportAlgorithm = static_cast<SupportAlgorithm>(index);
        update();
    });

    auto* lengthsBetweenBoundariesCheckBox = new QCheckBox("Measure edge lengths between node boundaries");
    lengthsBetweenBoundariesCheckBox->setChecked(m_lengthsBetweenBoundaries);
    vLayout->addWidget(lengthsBetweenBoundariesCheckBox);

    connect(lengthsBetweenBoundariesCheckBox, &QCheckBox::stateChanged, [this, lengthsBetweenBoundariesCheckBox]() {
        m_lengthsBetweenBoundaries = lengthsBetweenBoundariesCheckBox->isChecked();
        update();
    });

    m_layoutSupport = new QCheckBox("Layout support graph?");
    m_layoutSupport->setChecked(true);
    vLayout->addWidget(m_layoutSupport);

    connect(m_layoutSupport, &QCheckBox::stateChanged, [this]() {
        update();
    });

    // Only used when the support is laid out.
    auto* recomputeSupportCheckBox = new QCheckBox("Recompute support after its layout");
    recomputeSupportCheckBox->setChecked(m_recomputeSupport);
    recomputeSupportCheckBox->setEnabled(m_layoutSupport->isChecked());
    vLayout->addWidget(recomputeSupportCheckBox);

    connect(recomputeSupportCheckBox, &QCheckBox::stateChanged, [this, recomputeSupportCheckBox]() {
        m_recomputeSupport = recomputeSupportCheckBox->isChecked();
        update();
    });
    connect(m_layoutSupport, &QCheckBox::toggled, recomputeSupportCheckBox, &QCheckBox::setEnabled);
    // Changing the layout sets the layout support checkbox with its signals blocked.
    connect(m_layoutCB, &QComboBox::currentTextChanged, recomputeSupportCheckBox, [this, recomputeSupportCheckBox]() {
        recomputeSupportCheckBox->setEnabled(m_layoutSupport->isChecked());
    });

    auto* scaleNonOverlappingCheckBox = new QCheckBox("Scale layouts to remove node overlaps, times:");
    scaleNonOverlappingCheckBox->setChecked(m_scaleNonOverlapping);
    vLayout->addWidget(scaleNonOverlappingCheckBox);

    connect(scaleNonOverlappingCheckBox, &QCheckBox::stateChanged, [this, scaleNonOverlappingCheckBox]() {
        m_scaleNonOverlapping = scaleNonOverlappingCheckBox->isChecked();
        update();
    });

    // Factor on the smallest scale at which nodes do not overlap: 1 makes the closest nodes touch, larger values
    // leave room between the nodes in proportion to their distances.
    auto* nonOverlapFactorSpinBox = new QDoubleSpinBox();
    nonOverlapFactorSpinBox->setRange(1.0, 5.0);
    nonOverlapFactorSpinBox->setDecimals(2);
    nonOverlapFactorSpinBox->setSingleStep(0.05);
    nonOverlapFactorSpinBox->setValue(m_nonOverlapFactor);
    vLayout->addWidget(nonOverlapFactorSpinBox);

    connect(nonOverlapFactorSpinBox, &QDoubleSpinBox::editingFinished, [this, nonOverlapFactorSpinBox]() {
        if (nonOverlapFactorSpinBox->value() == m_nonOverlapFactor) return;
        m_nonOverlapFactor = nonOverlapFactorSpinBox->value();
        update();
    });

    // Options of the repeated orthogonal (and HOLA) support layouts, shown only when such a layout is used.
    auto* orthogonalOptions = new QWidget();
    auto* orthogonalLayout = new QVBoxLayout(orthogonalOptions);
    orthogonalLayout->setContentsMargins(0, 0, 0, 0);
    vLayout->addWidget(orthogonalOptions);

    auto* orthogonalRunsLabel = new QLabel("Orthogonal layout runs");
    orthogonalLayout->addWidget(orthogonalRunsLabel);
    auto* orthogonalRunsSpinBox = new QSpinBox();
    orthogonalRunsSpinBox->setMinimum(1);
    orthogonalRunsSpinBox->setMaximum(10000);
    orthogonalRunsSpinBox->setValue(m_orthogonalRuns);
    orthogonalLayout->addWidget(orthogonalRunsSpinBox);

    connect(orthogonalRunsSpinBox, &QSpinBox::editingFinished, [this, orthogonalRunsSpinBox]() {
        if (orthogonalRunsSpinBox->value() == m_orthogonalRuns) return;
        m_orthogonalRuns = orthogonalRunsSpinBox->value();
        update();
    });

    auto* layoutSizeLabel = new QLabel("Orthogonal layout: keep run with smallest");
    orthogonalLayout->addWidget(layoutSizeLabel);
    auto* layoutSizeCB = new QComboBox();
    layoutSizeCB->addItem("Bounding box area");
    layoutSizeCB->addItem("Bounding box max dimension");
    layoutSizeCB->setCurrentIndex(m_layoutSizeCriterion == LayoutSizeCriterion::MaxDimension ? 1 : 0);
    orthogonalLayout->addWidget(layoutSizeCB);

    connect(layoutSizeCB, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int index) {
        m_layoutSizeCriterion = index == 1 ? LayoutSizeCriterion::MaxDimension : LayoutSizeCriterion::Area;
        update();
    });

    auto showOrthogonalOptions = [this, orthogonalOptions]() {
        auto layout = m_layoutCB->currentText();
        bool orthogonal = layout.contains("orthogonal") || layout.contains("HOLA");
        orthogonalOptions->setVisible(m_layoutSupport->isChecked() && orthogonal);
    };
    showOrthogonalOptions();
    connect(m_layoutCB, &QComboBox::currentTextChanged, orthogonalOptions, showOrthogonalOptions);
    connect(m_layoutSupport, &QCheckBox::stateChanged, orthogonalOptions, showOrthogonalOptions);

    auto* setLabelsCheckBox = new QCheckBox("Set names as elements");
    setLabelsCheckBox->setChecked(m_setLabels);
    vLayout->addWidget(setLabelsCheckBox);

    connect(setLabelsCheckBox, &QCheckBox::stateChanged, [this, setLabelsCheckBox]() {
        m_setLabels = setLabelsCheckBox->isChecked();
        update();
    });

    auto* attachSetLabelsCheckBox = new QCheckBox("Attach set names to zones");
    attachSetLabelsCheckBox->setChecked(m_attachSetLabels);
    vLayout->addWidget(attachSetLabelsCheckBox);

    connect(attachSetLabelsCheckBox, &QCheckBox::stateChanged, [this, attachSetLabelsCheckBox]() {
        m_attachSetLabels = attachSetLabelsCheckBox->isChecked();
        update();
    });

    auto* wideEdgesCheckBox = new QCheckBox("Wide edges");
    wideEdgesCheckBox->setChecked(m_wideEdges);
    vLayout->addWidget(wideEdgesCheckBox);

    connect(wideEdgesCheckBox, &QCheckBox::stateChanged, [this, wideEdgesCheckBox]() {
        m_wideEdges = wideEdgesCheckBox->isChecked();
        updateKelpPaintings();
    });

    auto* wideBentEdgesCheckBox = new QCheckBox("Also widen edges with bends");
    wideBentEdgesCheckBox->setChecked(m_wideBentEdges);
    vLayout->addWidget(wideBentEdgesCheckBox);

    connect(wideBentEdgesCheckBox, &QCheckBox::stateChanged, [this, wideBentEdgesCheckBox]() {
        m_wideBentEdges = wideBentEdgesCheckBox->isChecked();
        updateKelpPaintings();
    });

    auto* freeWideSetsCheckBox = new QCheckBox("Add sets to edges where their band would be wide");
    freeWideSetsCheckBox->setChecked(m_freeWideSets);
    vLayout->addWidget(freeWideSetsCheckBox);

    connect(freeWideSetsCheckBox, &QCheckBox::stateChanged, [this, freeWideSetsCheckBox]() {
        m_freeWideSets = freeWideSetsCheckBox->isChecked();
        updateKelpPaintings();
    });

    auto* diagonalEndsCheckBox = new QCheckBox("Diagonal edge ends instead of jogs");
    diagonalEndsCheckBox->setChecked(m_diagonalEnds);
    vLayout->addWidget(diagonalEndsCheckBox);

    connect(diagonalEndsCheckBox, &QCheckBox::stateChanged, [this, diagonalEndsCheckBox]() {
        m_diagonalEnds = diagonalEndsCheckBox->isChecked();
        updateKelpPaintings();
    });

    auto* fillGapsCheckBox = new QCheckBox("Fill gaps");
    fillGapsCheckBox->setChecked(m_fillGaps);
    vLayout->addWidget(fillGapsCheckBox);

    connect(fillGapsCheckBox, &QCheckBox::stateChanged, [this, fillGapsCheckBox]() {
        m_fillGaps = fillGapsCheckBox->isChecked();
        updateKelpPaintings();
    });

    auto* closeGapsCheckBox = new QCheckBox("Close gaps with extra edges, up to (x padding):");
    closeGapsCheckBox->setChecked(m_closeGaps);
    vLayout->addWidget(closeGapsCheckBox);

    connect(closeGapsCheckBox, &QCheckBox::stateChanged, [this, closeGapsCheckBox]() {
        m_closeGaps = closeGapsCheckBox->isChecked();
        updateKelpPaintings();
    });

    // The largest gap between facing nodes that a new edge bridges, as a factor of the padding.
    auto* maxGapSpinBox = new QDoubleSpinBox();
    maxGapSpinBox->setRange(0, 100);
    maxGapSpinBox->setDecimals(1);
    maxGapSpinBox->setSingleStep(0.5);
    maxGapSpinBox->setValue(m_maxGapFactor);
    vLayout->addWidget(maxGapSpinBox);

    connect(maxGapSpinBox, &QDoubleSpinBox::editingFinished, [this, maxGapSpinBox]() {
        if (maxGapSpinBox->value() == m_maxGapFactor) return;
        m_maxGapFactor = maxGapSpinBox->value();
        updateKelpPaintings();
    });

    connect(paddingSlider, &DoubleSlider::valueChanged, [this](double v) {
        m_padding = v;
        update();
    });

    connect(smoothingSlider, &DoubleSlider::valueChanged, [this](double v) {
        m_smoothing = v;
        updateKelpPaintings();
    });

    connect(scalingSlider, &DoubleSlider::valueChanged, [this](double v) {
        m_scale = v;
        updateKelpPaintings();
    });

    // A new font size scales all lengths in the drawings (see fontScale), including the padding and smoothing.
    // The text sizes are measured when the text objects are made, so the file is read again.
    connect(fontSizeSpinBox, &QSpinBox::editingFinished, [this, fontSizeSpinBox, paddingSlider, smoothingSlider]() {
        if (fontSizeSpinBox->value() == TextObject::defaultFont.pixelSize) return;
        double oldScale = fontScale();
        TextObject::defaultFont.pixelSize = fontSizeSpinBox->value();
        double ratio = fontScale() / oldScale;
        m_padding *= ratio;
        m_smoothing *= ratio;
        for (auto [slider, value] : {std::pair{paddingSlider, m_padding}, std::pair{smoothingSlider, m_smoothing}}) {
            slider->blockSignals(true);
            slider->setMinimum(1 * fontScale());
            slider->setMaximum(20 * fontScale());
            slider->setValue(value);
            slider->blockSignals(false);
        }
        if (!m_filePath.empty()) m_ssRead = readSetSystemCSV(m_filePath).sortedOnSetSize();
        update();
    });

    connect(seedSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), [this, seedSpinBox]() {
        m_seed = seedSpinBox->value();
        update();
    });

    vLayout->addWidget(new QLabel("Set colours"));
    m_setColorsArea = new QScrollArea();
    m_setColorsArea->setWidgetResizable(true);
    m_setColorsArea->setMaximumHeight(250);
    vLayout->addWidget(m_setColorsArea);


    update();
}

int main(int argc, char* argv[]) {
	QApplication app(argc, argv);
	Frontend demo;
	demo.show();
	app.exec();
}
