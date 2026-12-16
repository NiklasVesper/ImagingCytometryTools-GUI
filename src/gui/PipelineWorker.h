#pragma once
#include "pipeline.h"
#include <QObject>
#include <QThread>
#include <atomic>

// Runs the ict::PipelineRunner on a worker thread and forwards progress/log
// to the GUI thread via Qt signals.
class PipelineWorker : public QObject {
    Q_OBJECT
public:
    PipelineWorker(ict::PipelineContext ctx, std::vector<ict::PipelineStep> steps, std::size_t fromIndex)
        : ctx_(std::move(ctx)), steps_(std::move(steps)), fromIndex_(fromIndex) {}

    std::atomic<bool> cancel{false};

public slots:
    void start() {
        ict::PipelineRunner runner(steps_);
        runner.run(ctx_, fromIndex_,
            [this](double f, const std::string& msg) { emit progress(f, QString::fromStdString(msg)); },
            [this](std::size_t i, const std::string& title, bool started) {
                emit stepChanged((int)i, QString::fromStdString(title), started);
            },
            cancel);
        emit finished();
    }

signals:
    void progress(double fraction, const QString& message);
    void stepChanged(int index, const QString& title, bool started);
    void finished();

private:
    ict::PipelineContext ctx_;
    std::vector<ict::PipelineStep> steps_;
    std::size_t fromIndex_;
};
