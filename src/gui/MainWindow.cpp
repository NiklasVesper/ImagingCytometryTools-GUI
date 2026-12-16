#include "MainWindow.h"
#include "pages/PreprocessingPage.h"
#include "pages/SegmentationPage.h"
#include "pages/PostprocessingPage.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("ImagingCytometryTools - GUI");
    resize(1200, 800);

    steps_ = ict::defaultPipeline();

    auto* central = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(central);

    auto* splitter = new QSplitter(Qt::Horizontal, central);

    stepTree_ = new QTreeWidget(splitter);
    stepTree_->setHeaderLabel("Pipeline steps");
    stepTree_->header()->setStretchLastSection(true);
    buildPipelineTree();
    connect(stepTree_, &QTreeWidget::itemClicked, this, &MainWindow::onStepSelected);

    pages_ = new QStackedWidget(splitter);
    auto* pre = new PreprocessingPage(ctx_, this);
    auto* seg = new SegmentationPage(ctx_, this);
    auto* post = new PostprocessingPage(ctx_, this);
    pages_->addWidget(pre);   // index 0
    pages_->addWidget(seg);   // index 1
    pages_->addWidget(post);  // index 2
    splitter->setSizes({ 320, 880 });

    mainLayout->addWidget(splitter, 1);

    auto* bottom = new QHBoxLayout();
    runAllBtn_ = new QPushButton("Run all", central);
    runFromBtn_ = new QPushButton("Run from selected step", central);
    cancelBtn_ = new QPushButton("Cancel", central);
    cancelBtn_->setEnabled(false);
    progressBar_ = new QProgressBar(central);
    progressBar_->setRange(0, 100);
    statusLabel_ = new QLabel("Idle", central);
    bottom->addWidget(runAllBtn_);
    bottom->addWidget(runFromBtn_);
    bottom->addWidget(cancelBtn_);
    bottom->addWidget(progressBar_, 1);
    bottom->addWidget(statusLabel_);
    mainLayout->addLayout(bottom);

    logView_ = new QTextEdit(central);
    logView_->setReadOnly(true);
    logView_->setMaximumHeight(160);
    mainLayout->addWidget(logView_);

    setCentralWidget(central);

    connect(runAllBtn_, &QPushButton::clicked, this, &MainWindow::onRunAll);
    connect(runFromBtn_, &QPushButton::clicked, this, &MainWindow::onRunFromSelected);
    connect(cancelBtn_, &QPushButton::clicked, this, &MainWindow::onCancel);

    log("Ready. Select a pipeline step on the left.");
}

void MainWindow::buildPipelineTree() {
    stepTree_->clear();
    QMap<QString, QTreeWidgetItem*> stages;
    for (const auto& s : steps_) {
        const QString stage = QString::fromStdString(s.stage);
        if (!stages.contains(stage)) {
            auto* top = new QTreeWidgetItem(stepTree_, QStringList(stage));
            top->setFlags(top->flags() & ~Qt::ItemIsSelectable);
            stages[stage] = top;
        }
        auto* item = new QTreeWidgetItem(stages[stage], QStringList(QString::fromStdString(s.title)));
        item->setData(0, Qt::UserRole, QVariant::fromValue((qulonglong)std::distance(
            steps_.data(), &s)));
    }
    stepTree_->expandAll();
}

void MainWindow::onStepSelected(QTreeWidgetItem* item, int) {
    const QVariant v = item->data(0, Qt::UserRole);
    if (!v.isValid()) return;
    const auto idx = (std::size_t)v.value<qulonglong>();
    const auto& step = steps_[idx];
    if (step.stage == "preprocessing") pages_->setCurrentIndex(0);
    else if (step.stage == "segmentation") pages_->setCurrentIndex(1);
    else pages_->setCurrentIndex(2);
    log("Selected: " + QString::fromStdString(step.title));
}

void MainWindow::collectParams() {
    // Pages write into ctx_.params directly via their widgets.
    ctx_.params["image_size_threshold"] = ctx_.params.count("image_size_threshold")
        ? ctx_.params["image_size_threshold"] : "600000";
}

void MainWindow::startWorker(std::size_t fromIndex) {
    collectParams();
    if (ctx_.dataDirectory.empty()) {
        QMessageBox::warning(this, "Missing input", "Please choose a data directory first.");
        return;
    }
    if (ctx_.outputDirectory.empty())
        ctx_.outputDirectory = ctx_.dataDirectory + "_ict_output";

    worker_ = new PipelineWorker(ctx_, steps_, fromIndex);
    worker_->moveToThread(&workerThread_);
    connect(&workerThread_, &QThread::finished, worker_, &QObject::deleteLater);
    connect(worker_, &PipelineWorker::progress, this, &MainWindow::onProgress);
    connect(worker_, &PipelineWorker::stepChanged, this, &MainWindow::onStepChanged);
    connect(worker_, &PipelineWorker::finished, this, &MainWindow::onWorkerFinished);
    connect(this, &MainWindow::destroyed, &workerThread_, &QThread::quit);
    workerThread_.start();
    QMetaObject::invokeMethod(worker_, "start", Qt::QueuedConnection);

    runAllBtn_->setEnabled(false);
    runFromBtn_->setEnabled(false);
    cancelBtn_->setEnabled(true);
    statusLabel_->setText("Running...");
}

void MainWindow::onRunAll() { startWorker(0); }

void MainWindow::onRunFromSelected() {
    auto* item = stepTree_->currentItem();
    if (!item || !item->data(0, Qt::UserRole).isValid()) {
        QMessageBox::information(this, "Run from step", "Select a step in the tree first.");
        return;
    }
    startWorker((std::size_t)item->data(0, Qt::UserRole).value<qulonglong>());
}

void MainWindow::onCancel() {
    if (worker_) worker_->cancel.store(true);
    statusLabel_->setText("Cancelling...");
}

void MainWindow::onProgress(double fraction, const QString& message) {
    if (fraction >= 0.0) progressBar_->setValue((int)(fraction * 100));
    if (!message.isEmpty()) log(message);
}

void MainWindow::onStepChanged(int index, const QString& title, bool started) {
    log(QString("%1 %2").arg(started ? "▶" : "■").arg(title));
    if (stepTree_->topLevelItemCount() > 0) {
        // highlight current step
        for (int s = 0; s < stepTree_->topLevelItemCount(); ++s) {
            auto* stage = stepTree_->topLevelItem(s);
            for (int i = 0; i < stage->childCount(); ++i) {
                auto* child = stage->child(i);
                const auto idx = (std::size_t)child->data(0, Qt::UserRole).value<qulonglong>();
                child->setBackground(0, idx == (std::size_t)index && started
                    ? QColor(200, 230, 255) : QBrush());
            }
        }
    }
}

void MainWindow::onWorkerFinished() {
    runAllBtn_->setEnabled(true);
    runFromBtn_->setEnabled(true);
    cancelBtn_->setEnabled(false);
    statusLabel_->setText("Idle");
    progressBar_->setValue(100);
    log("Pipeline finished.");
    workerThread_.quit();
    workerThread_.wait();
    worker_ = nullptr;
}

void MainWindow::log(const QString& msg) {
    logView_->append(msg);
}
