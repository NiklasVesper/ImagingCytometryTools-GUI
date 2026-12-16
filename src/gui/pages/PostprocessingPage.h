#pragma once
#include "PageBase.h"

class QLineEdit;

class PostprocessingPage : public StagePage {
    Q_OBJECT
public:
    explicit PostprocessingPage(ict::PipelineContext& ctx, QWidget* parent = nullptr);
private:
    QLineEdit* radius_;
    QLineEdit* rulesFile_;
    QLineEdit* clusters_;
    QLineEdit* cropSize_;
};
