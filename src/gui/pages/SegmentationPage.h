#pragma once
#include "PageBase.h"

class QLineEdit;
class QCheckBox;

// Segmentation page: Cellpose runs inside this app via ONNX Runtime, replacing
// the external CellProfiler step. Nuclear model, cellular model, channel
// selection and diameter are configured here.
class SegmentationPage : public StagePage {
    Q_OBJECT
public:
    explicit SegmentationPage(ict::PipelineContext& ctx, QWidget* parent = nullptr);
private:
    QLineEdit* nuclearChannel_;
    QLineEdit* cellularChannels_;
    QLineEdit* nuclearModel_;
    QLineEdit* cellularModel_;
    QLineEdit* diameter_;
    QLineEdit* nucleusMask_;
    QLineEdit* cellMask_;
    QCheckBox* useGpu_;
};
