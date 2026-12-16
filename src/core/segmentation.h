#pragma once
#include "image.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ict {

// One closed outline of a segmented object (boundary pixel coordinates).
struct Outline {
    int32_t label = 0;
    std::vector<std::pair<int, int>> points; // (x, y) boundary pixels, clockwise
};

struct SegmentationParams {
    // Channel selection (names as in the stack, or "0","1",... indices).
    std::string nuclearChannel;   // e.g. "DNA1" / "DAPI"
    std::string cellularChannels; // comma separated channel names for the cell model input
    std::string nuclearModelPath; // Cellpose model exported to ONNX (e.g. cyto3 -> nucleus variant)
    std::string cellularModelPath;
    float cellDiameter = 30.0f;   // Cellpose diameter parameter
    float flowThreshold = 0.4f;
    bool useGpu = false;
};

struct SegmentationResult {
    LabelImage nucleus;    // nuclear segmentation
    LabelImage cell;       // cellular segmentation
    LabelImage cytoplasm;  // cell minus nucleus (the "IdentifyTertiaryObjects" step)
    std::vector<Outline> cellOutlines;
    std::vector<Outline> nucleusOutlines;
    std::vector<std::pair<float, float>> cellCentroids;    // (x, y) per label
    std::vector<std::pair<float, float>> nucleusCentroids;
};

using ProgressCallback = std::function<void(double fraction, const std::string& message)>;

// Segmentation backend interface. The GUI talks only to this, which is what
// makes segmentation part of the single interface instead of CellProfiler.
class ISegmenter {
public:
    virtual ~ISegmenter() = default;
    virtual SegmentationResult segment(const ImageStack& img, const SegmentationParams& params,
                                       ProgressCallback progress) = 0;
    virtual std::string backendName() const = 0;
};

// Runs Cellpose models through ONNX Runtime (models exported once from Python:
//   python -m cellpose --export_onnx ...). Compiled in when ICT_WITH_ONNX.
class OnnxCellposeSegmenter : public ISegmenter {
public:
    SegmentationResult segment(const ImageStack& img, const SegmentationParams& params,
                               ProgressCallback progress) override;
    std::string backendName() const override { return "ONNX Runtime (Cellpose)"; }
};

// Fallback / test backend: loads precomputed nuclear and cellular label images
// from disk (e.g. exported from CellProfiler once) and derives cytoplasm.
class ExternalMaskSegmenter : public ISegmenter {
public:
    ExternalMaskSegmenter(std::string nucleusLabelPath, std::string cellLabelPath)
        : nucleusPath_(std::move(nucleusLabelPath)), cellPath_(std::move(cellLabelPath)) {}
    SegmentationResult segment(const ImageStack& img, const SegmentationParams& params,
                               ProgressCallback progress) override;
    std::string backendName() const override { return "External label masks"; }
private:
    std::string nucleusPath_, cellPath_;
};

// Post-processing helpers shared by all backends.
LabelImage deriveCytoplasm(const LabelImage& cell, const LabelImage& nucleus);
std::vector<Outline> extractOutlines(const LabelImage& labels);
std::vector<std::pair<float, float>> computeCentroids(const LabelImage& labels);

} // namespace ict
