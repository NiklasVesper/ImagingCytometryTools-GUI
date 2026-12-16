#pragma once
#include "PipelineWorker.h"
#include "pipeline.h"
#include <QMainWindow>
#include <QProgressBar>
#include <QSplitter>
#include <QTextEdit>
#include <QTreeWidget>
#include <memory>

class QStackedWidget;
class QPushButton;
class QLabel;

// Main window: pipeline step tree on the left, parameter page in the center,
// log + progress at the bottom. One singular interface for the whole analysis,
// including segmentation (no external CellProfiler needed).
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(QWidget* parent = nullptr);

private slots:
    void onStepSelected(QTreeWidgetItem* item, int column);
    void onRunAll();
    void onRunFromSelected();
    void onCancel();
    void onProgress(double fraction, const QString& message);
    void onStepChanged(int index, const QString& title, bool started);
    void onWorkerFinished();
    void log(const QString& msg);

private:
    void buildPipelineTree();
    void startWorker(std::size_t fromIndex);
    void collectParams();

    QTreeWidget* stepTree_;
    QStackedWidget* pages_;
    QTextEdit* logView_;
    QProgressBar* progressBar_;
    QPushButton* runAllBtn_;
    QPushButton* runFromBtn_;
    QPushButton* cancelBtn_;
    QLabel* statusLabel_;

    std::vector<ict::PipelineStep> steps_;
    ict::PipelineContext ctx_;
    QThread workerThread_;
    PipelineWorker* worker_ = nullptr;
};
