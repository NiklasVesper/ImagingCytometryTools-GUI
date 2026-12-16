#include "PostprocessingPage.h"
#include <QFormLayout>
#include <QGroupBox>
#include <QVBoxLayout>

PostprocessingPage::PostprocessingPage(ict::PipelineContext& ctx, QWidget* parent)
    : StagePage(ctx, parent) {
    auto* layout = new QVBoxLayout(this);

    auto* nbBox = new QGroupBox("6. Neighborhood analysis", this);
    auto* nbForm = new QFormLayout(nbBox);
    radius_ = new QLineEdit("5", this);
    nbForm->addRow("Neighborhood radius (px):", radius_);
    connect(radius_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["neighborhood_radius"] = t.toStdString();
    });
    layout->addWidget(nbBox);

    auto* phBox = new QGroupBox("7. Phenotyping (cell types and states)", this);
    auto* phLayout = new QVBoxLayout(phBox);
    phLayout->addWidget(makePathRow(this, "Phenotype rules CSV:", &rulesFile_, false,
                                    "CSV (*.csv);;All (*)"));
    connect(rulesFile_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["phenotype_rules"] = t.toStdString();
    });
    layout->addWidget(phBox);

    auto* clBox = new QGroupBox("8. Clustering", this);
    auto* clForm = new QFormLayout(clBox);
    clusters_ = new QLineEdit("8", this);
    clForm->addRow("Number of clusters (k):", clusters_);
    connect(clusters_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["clusters"] = t.toStdString();
    });
    layout->addWidget(clBox);

    auto* galBox = new QGroupBox("9. Image galleries", this);
    auto* galForm = new QFormLayout(galBox);
    cropSize_ = new QLineEdit("40", this);
    galForm->addRow("Crop size (px):", cropSize_);
    connect(cropSize_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["crop_size"] = t.toStdString();
    });
    layout->addWidget(galBox);

    layout->addStretch(1);
}
