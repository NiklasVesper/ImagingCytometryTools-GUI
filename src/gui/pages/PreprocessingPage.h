#pragma once
#include "PageBase.h"

class QLineEdit;
class QCheckBox;

class PreprocessingPage : public StagePage {
    Q_OBJECT
public:
    explicit PreprocessingPage(ict::PipelineContext& ctx, QWidget* parent = nullptr);
private:
    QLineEdit* dataDir_;
    QLineEdit* outDir_;
    QLineEdit* spilloverFile_;
    QLineEdit* tileThreshold_;
};
