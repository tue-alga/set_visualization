#include "frontend.h"

#include "library/comed.h"
#include "library/set_system.h"
#include "library/text_object.h"
#include "library/read_csv.h"

#include <cartocrow/renderer/painting_renderer.h>

#include <iostream>

#include <QComboBox>
#include <QDockWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QApplication>
#include <QSpinBox>

using namespace cartocrow;
using namespace cartocrow::set_visualization;

void Frontend::updateZoneSetSystem() {
    auto zs = m_ss.zones();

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
}

void Frontend::update() {
    m_renderer->clear();

    updateZoneSetSystem();

    auto cur = m_layoutCB->currentText();
    if (cur == "Element graph KK") {
        run(m_ss, ::runKamadaKawai, cur.toStdString());
    } else if (cur == "Zone graph KK") {
        run(m_ss_zone, ::runKamadaKawai, cur.toStdString());
    } else if (cur == "Zone graph orthogonal") {
        run(m_ss_zone, ::runOrthogonal, cur.toStdString());
    } else {
        std::cerr << "Unknown layout!" << std::endl;
    }
}

Frontend::Frontend() : m_ss(readSetSystemCSV("data/magic.csv"))  {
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

    connect(loadFileButton, &QPushButton::clicked, [this, loadFileButton]() {
        QString startDir = ".";
        std::filesystem::path filePath = QFileDialog::getOpenFileName(this, tr("Select input file"), startDir, tr("CSV (*.csv)")).toStdString();
        if (filePath == "") return;
        m_ss = readSetSystemCSV(filePath);
        update();

        std::stringstream ss;
        ss << "Load file (" << filePath.filename().string() << ")";
        loadFileButton->setText(QString::fromStdString(ss.str()));
    });

    m_layoutCB = new QComboBox();
    m_layoutCB->addItem("Zone graph orthogonal");
    m_layoutCB->addItem("Zone graph KK");
    m_layoutCB->addItem("Element graph KK");
    
    vLayout->addWidget(m_layoutCB);

    connect(m_layoutCB, &QComboBox::currentTextChanged, [this]() {
        update();
    });

    auto seedSpinBox = new QSpinBox();
    seedSpinBox->setValue(0);
    seedSpinBox->setMinimum(0);
    seedSpinBox->setMaximum(100);
    vLayout->addWidget(seedSpinBox);

    connect(seedSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), [this, seedSpinBox]() {
        m_seed = seedSpinBox->value();
        update();
    });

    update();
}

int main(int argc, char* argv[]) {
	QApplication app(argc, argv);
	Frontend demo;
	demo.show();
	app.exec();
}
