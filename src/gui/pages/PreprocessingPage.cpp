#include "PreprocessingPage.h"
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QVBoxLayout>

PreprocessingPage::PreprocessingPage(ict::PipelineContext& ctx, QWidget* parent)
    : StagePage(ctx, parent) {
    auto* layout = new QVBoxLayout(this);

    auto* dataBox = new QGroupBox("Input / output", this);
    auto* dataLayout = new QVBoxLayout(dataBox);
    dataLayout->addWidget(makePathRow(this, "Data folder:", &dataDir_, true));
    dataLayout->addWidget(makePathRow(this, "Output folder:", &outDir_, true));
    connect(dataDir_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.dataDirectory = t.toStdString();
    });
    connect(outDir_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.outputDirectory = t.toStdString();
    });
    layout->addWidget(dataBox);

    auto* compBox = new QGroupBox("1. Spillover compensation (IMC)", this);
    auto* compLayout = new QVBoxLayout(compBox);
    compLayout->addWidget(makePathRow(this, "Spillover matrix:", &spilloverFile_, false,
                                      "Text files (*.txt *.csv);;All (*)"));
    connect(spilloverFile_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["spillover_matrix"] = t.toStdString();
    });
    layout->addWidget(compBox);

    auto* tileBox = new QGroupBox("3. Image splitting", this);
    auto* tileForm = new QFormLayout(tileBox);
    tileThreshold_ = new QLineEdit("600000", this);
    tileForm->addRow("Image size threshold (px):", tileThreshold_);
    connect(tileThreshold_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["image_size_threshold"] = t.toStdString();
    });
    layout->addWidget(tileBox);

    layout->addStretch(1);
}
