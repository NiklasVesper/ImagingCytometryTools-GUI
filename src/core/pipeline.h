#pragma once
#include "segmentation.h"
#include <atomic>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ict {

// One step of the analysis pipeline. `params` is a flat string map so the GUI
// can bind widgets generically. Steps run in order; each receives the shared
// PipelineContext (working directory, intermediate results).
struct PipelineContext {
    std::string dataDirectory;                 // folder with the input data
    std::string outputDirectory;               // root for all outputs
    std::map<std::string, std::string> params; // flat parameter store
    SegmentationResult lastSegmentation;       // shared between steps
    ImageStack lastImage;
};

using StepFn = std::function<void(PipelineContext&, ProgressCallback)>;

struct PipelineStep {
    std::string id;      // e.g. "compensation", "segmentation", "neighborhood"
    std::string title;   // shown in the GUI
    std::string stage;   // "preprocessing" | "segmentation" | "postprocessing"
    StepFn run;
};

// The full pipeline, in the same order as the original main.py.
std::vector<PipelineStep> defaultPipeline();

class PipelineRunner {
public:
    PipelineRunner(std::vector<PipelineStep> steps) : steps_(std::move(steps)) {}

    // Runs steps from `fromIndex` to the end. `onStep` fires when a step
    // starts/finishes; `progress` receives per-step progress. Cancel via the
    // atomic flag. Returns the index of the first failed step or steps_.size().
    std::size_t run(PipelineContext& ctx, std::size_t fromIndex,
                    ProgressCallback progress,
                    std::function<void(std::size_t, const std::string&, bool)> onStep,
                    std::atomic<bool>& cancel);

    const std::vector<PipelineStep>& steps() const { return steps_; }

private:
    std::vector<PipelineStep> steps_;
};

} // namespace ict
