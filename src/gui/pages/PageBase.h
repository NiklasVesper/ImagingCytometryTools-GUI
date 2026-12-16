#pragma once
#include "pipeline.h"
#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QHBoxLayout>
#include <QFileDialog>

// Small helper: a labeled line edit with a browse button.
inline QWidget* makePathRow(QWidget* parent, const QString& label, QLineEdit** out,
                            bool folder, const QString& filter = QString()) {
    auto* row = new QHBoxLayout();
    auto* le = new QLineEdit(parent);
    auto* btn = new QPushButton("Browse...", parent);
    row->addWidget(new QLabel(label, parent));
    row->addWidget(le, 1);
    row->addWidget(btn);
    QObject::connect(btn, &QPushButton::clicked, parent, [le, folder, filter]() {
        const QString p = folder
            ? QFileDialog::getExistingDirectory(le, "Select folder")
            : QFileDialog::getOpenFileName(le, "Select file", QString(), filter);
        if (!p.isEmpty()) le->setText(p);
    });
    if (out) *out = le;
    auto* w = new QWidget(parent);
    w->setLayout(row);
    return w;
}

// Base class for the three stage pages: holds a reference to the shared
// pipeline context so widgets write parameters where PipelineRunner reads them.
class StagePage : public QWidget {
    Q_OBJECT
public:
    explicit StagePage(ict::PipelineContext& ctx, QWidget* parent = nullptr)
        : QWidget(parent), ctx_(ctx) {}
protected:
    ict::PipelineContext& ctx_;
};
