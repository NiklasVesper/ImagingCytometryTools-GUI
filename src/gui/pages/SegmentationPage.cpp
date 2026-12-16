#include "SegmentationPage.h"
#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QVBoxLayout>

SegmentationPage::SegmentationPage(ict::PipelineContext& ctx, QWidget* parent)
    : StagePage(ctx, parent) {
    auto* layout = new QVBoxLayout(this);

    auto* onnxBox = new QGroupBox("Cellpose via ONNX Runtime (in-app segmentation)", this);
    auto* form = new QFormLayout(onnxBox);

    nuclearChannel_ = new QLineEdit("0", this);
    form->addRow("Nuclear channel (name or index):", nuclearChannel_);
    connect(nuclearChannel_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["nuclear_channel"] = t.toStdString();
    });

    cellularChannels_ = new QLineEdit("", this);
    cellularChannels_->setPlaceholderText("comma separated, e.g. CD45,PanCK (empty = same as nuclear)");
    form->addRow("Cellular channels:", cellularChannels_);
    connect(cellularChannels_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["cellular_channels"] = t.toStdString();
    });

    auto* nucModelRow = makePathRow(this, "Nuclear model (.onnx):", &nuclearModel_, false,
                                    "ONNX models (*.onnx);;All (*)");
    form->addRow(nucModelRow);
    connect(nuclearModel_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["nuclear_model"] = t.toStdString();
    });

    auto* cellModelRow = makePathRow(this, "Cellular model (.onnx):", &cellularModel_, false,
                                     "ONNX models (*.onnx);;All (*)");
    form->addRow(cellModelRow);
    connect(cellularModel_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["cellular_model"] = t.toStdString();
    });

    diameter_ = new QLineEdit("30", this);
    form->addRow("Cell diameter (px):", diameter_);
    connect(diameter_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["cell_diameter"] = t.toStdString();
    });

    useGpu_ = new QCheckBox("Use GPU (CUDA)", this);
    form->addRow(useGpu_);
    connect(useGpu_, &QCheckBox::toggled, this, [this](bool on) {
        ctx_.params["use_gpu"] = on ? "1" : "0";
    });
    layout->addWidget(onnxBox);

    auto* extBox = new QGroupBox("Fallback: external label masks (e.g. exported once from CellProfiler)", this);
    auto* extLayout = new QVBoxLayout(extBox);
    extLayout->addWidget(makePathRow(this, "Nucleus mask (.tif):", &nucleusMask_, false,
                                     "TIFF (*.tif *.tiff);;All (*)"));
    extLayout->addWidget(makePathRow(this, "Cell mask (.tif):", &cellMask_, false,
                                     "TIFF (*.tif *.tiff);;All (*)"));
    connect(nucleusMask_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["nucleus_mask"] = t.toStdString();
        if (!t.isEmpty()) ctx_.params["nuclear_model"] = "external";
    });
    connect(cellMask_, &QLineEdit::textChanged, this, [this](const QString& t) {
        ctx_.params["cell_mask"] = t.toStdString();
    });
    layout->addWidget(extBox);

    auto* hint = new QLabel(
        "Cytoplasm is derived automatically as cell minus nucleus "
        "(replaces CellProfiler's IdentifyTertiaryObjects).", this);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addStretch(1);
}
