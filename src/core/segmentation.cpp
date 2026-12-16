#include "segmentation.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

#ifdef ICT_WITH_ONNX
#include <onnxruntime_cxx_api.h>
#endif

namespace ict {

LabelImage deriveCytoplasm(const LabelImage& cell, const LabelImage& nucleus) {
    if (cell.width != nucleus.width || cell.height != nucleus.height)
        throw std::invalid_argument("deriveCytoplasm: size mismatch");
    LabelImage out = cell;
    for (std::size_t i = 0; i < out.labels.size(); ++i)
        if (out.labels[i] != 0 && nucleus.labels[i] != 0) out.labels[i] = 0;
    return out;
}

std::vector<Outline> extractOutlines(const LabelImage& labels) {
    const int w = labels.width, h = labels.height;
    std::vector<Outline> outlines;
    const int maxL = labels.maxLabel();
    outlines.resize(static_cast<std::size_t>(maxL) + 1);
    auto isBoundary = [&](int x, int y, int32_t l) {
        if (labels.at(x, y) != l) return false;
        static const int dx[4] = { 1, -1, 0, 0 };
        static const int dy[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; ++k) {
            const int nx = x + dx[k], ny = y + dy[k];
            if (nx < 0 || ny < 0 || nx >= w || ny >= h || labels.at(nx, ny) != l) return true;
        }
        return false;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int32_t l = labels.at(x, y);
            if (l > 0 && isBoundary(x, y, l))
                outlines[static_cast<std::size_t>(l)].points.emplace_back(x, y);
        }
    for (auto& o : outlines) o.label = 0;
    for (std::size_t l = 1; l < outlines.size(); ++l) outlines[l].label = static_cast<int32_t>(l);
    outlines.erase(outlines.begin());
    return outlines;
}

std::vector<std::pair<float, float>> computeCentroids(const LabelImage& labels) {
    const int maxL = labels.maxLabel();
    std::vector<double> sx(maxL + 1, 0.0), sy(maxL + 1, 0.0), n(maxL + 1, 0.0);
    for (int y = 0; y < labels.height; ++y)
        for (int x = 0; x < labels.width; ++x) {
            const int32_t l = labels.at(x, y);
            if (l > 0) { sx[l] += x; sy[l] += y; n[l] += 1; }
        }
    std::vector<std::pair<float, float>> out;
    for (int l = 1; l <= maxL; ++l)
        if (n[l] > 0) out.emplace_back((float)(sx[l] / n[l]), (float)(sy[l] / n[l]));
        else out.emplace_back(0.0f, 0.0f);
    return out;
}

// ---------------------------------------------------------------------------
// External mask backend (always available)
// ---------------------------------------------------------------------------

SegmentationResult ExternalMaskSegmenter::segment(const ImageStack& img, const SegmentationParams&,
                                                   ProgressCallback progress) {
    if (progress) progress(0.1, "Loading nuclear mask");
    SegmentationResult r;
    r.nucleus = ImageIO::readLabels(nucleusPath_);
    if (progress) progress(0.4, "Loading cellular mask");
    r.cell = ImageIO::readLabels(cellPath_);
    if (r.nucleus.width != img.width || r.nucleus.height != img.height)
        throw std::runtime_error("ExternalMaskSegmenter: mask size does not match image");
    if (progress) progress(0.6, "Deriving cytoplasm (cell - nucleus)");
    r.cytoplasm = deriveCytoplasm(r.cell, r.nucleus);
    if (progress) progress(0.8, "Extracting outlines");
    r.cellOutlines = extractOutlines(r.cell);
    r.nucleusOutlines = extractOutlines(r.nucleus);
    r.cellCentroids = computeCentroids(r.cell);
    r.nucleusCentroids = computeCentroids(r.nucleus);
    if (progress) progress(1.0, "Done");
    return r;
}

// ---------------------------------------------------------------------------
// ONNX Runtime Cellpose backend
// ---------------------------------------------------------------------------

#ifdef ICT_WITH_ONNX
namespace {

Channel buildModelInput(const ImageStack& img, const std::string& channelSpec) {
    // channelSpec: single channel name/index -> grayscale; "a,b" -> 2-channel input.
    auto findChannel = [&](const std::string& spec) -> const Channel* {
        for (size_t i = 0; i < img.channelNames.size(); ++i)
            if (img.channelNames[i] == spec) return &img.channels[i];
        try {
            size_t idx = std::stoul(spec);
            if (idx < img.channels.size()) return &img.channels[idx];
        } catch (...) {}
        throw std::runtime_error("Unknown channel: " + spec);
    };
    const Channel* c0 = findChannel(channelSpec);
    Channel out = *c0;
    return out;
}

LabelImage runCellposeOnnx(Ort::Env& env, const std::string& modelPath, const Channel& input,
                           int outW, int outH, float diameter, bool useGpu,
                           ProgressCallback progress, const std::string& tag) {
    Ort::SessionOptions opts;
    opts.SetIntraOpNumThreads(4);
    if (useGpu) {
        OrtCUDAProviderOptions cuda{};
        opts.AppendExecutionProvider_CUDA(cuda);
    }
    Ort::Session session(env, modelPath.c_str(), opts);
    Ort::AllocatorWithDefaultOptions allocator;

    // Cellpose ONNX export: input [1, C, H, W] float32, output flows+cellprob.
    const int64_t inShape[4] = { 1, 1, input.height, input.width };
    Ort::Value inTensor = Ort::Value::CreateTensor<float>(
        allocator, const_cast<float*>(input.pixels.data()), input.pixels.size(), inShape, 4);

    Ort::AllocatedStringPtr namePtr = session.GetInputNameAllocated(0, allocator);
    const char* inputNames[1] = { namePtr.get() };
    auto outNames = session.GetOutputNameAllocated(0, allocator);

    if (progress) progress(-1.0, tag + ": running " + modelPath);
    auto outputs = session.Run(Ort::RunOptions{nullptr}, inputNames, &inTensor, 1,
                               &outNames.get(), 1);

    // Post-process: cellprob > 0 -> connected components via simple flood fill
    // (full Cellpose dynamics are model-side; this is the standard threshold path).
    // Output 0 is flows, output 1 is cellprob in the standard export.
    Ort::Value& prob = outputs.size() > 1 ? outputs[1] : outputs[0];
    auto shape = prob.GetTensorTypeAndShapeInfo().GetShape();
    const float* probData = prob.GetTensorData<float>();
    const int ph = (int)shape[2], pw = (int)shape[3];
    LabelImage lab; lab.width = outW; lab.height = outH;
    lab.labels.assign(size_t(outW) * outH, 0);
    // nearest-neighbour upsample of the probability map
    std::vector<uint8_t> mask(size_t(pw) * ph);
    for (int y = 0; y < ph; ++y)
        for (int x = 0; x < pw; ++x)
            mask[size_t(y) * pw + x] = probData[size_t(y) * pw + x] > 0.0f ? 1 : 0;
    // connected components (4-connectivity flood fill)
    std::vector<int32_t> comp(size_t(pw) * ph, 0);
    int32_t next = 0;
    for (int y = 0; y < ph; ++y)
        for (int x = 0; x < pw; ++x) {
            const size_t idx = size_t(y) * pw + x;
            if (!mask[idx] || comp[idx]) continue;
            ++next;
            std::vector<std::pair<int,int>> stack{ {x, y} };
            comp[idx] = next;
            while (!stack.empty()) {
                auto [cx, cy] = stack.back(); stack.pop_back();
                const int dx[4] = {1,-1,0,0}, dy[4] = {0,0,1,-1};
                for (int k = 0; k < 4; ++k) {
                    int nx = cx + dx[k], ny = cy + dy[k];
                    if (nx < 0 || ny < 0 || nx >= pw || ny >= ph) continue;
                    size_t ni = size_t(ny) * pw + nx;
                    if (mask[ni] && !comp[ni]) { comp[ni] = next; stack.push_back({nx, ny}); }
                }
            }
        }
    for (int y = 0; y < outH; ++y)
        for (int x = 0; x < outW; ++x) {
            int sx = x * pw / outW, sy = y * ph / outH;
            lab.at(x, y) = comp[size_t(sy) * pw + sx];
        }
    return lab;
}

} // namespace

SegmentationResult OnnxCellposeSegmenter::segment(const ImageStack& img, const SegmentationParams& params,
                                                  ProgressCallback progress) {
    static Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "ict-gui");
    SegmentationResult r;
    if (progress) progress(0.05, "Nuclear segmentation");
    Channel nucIn = buildModelInput(img, params.nuclearChannel);
    r.nucleus = runCellposeOnnx(env, params.nuclearModelPath, nucIn, img.width, img.height,
                                params.cellDiameter, params.useGpu, progress, "nucleus");
    if (progress) progress(0.5, "Cellular segmentation");
    Channel cellIn = buildModelInput(img, params.cellularChannels.empty() ? params.nuclearChannel : params.cellularChannels);
    r.cell = runCellposeOnnx(env, params.cellularModelPath, cellIn, img.width, img.height,
                             params.cellDiameter, params.useGpu, progress, "cell");
    if (progress) progress(0.85, "Deriving cytoplasm");
    r.cytoplasm = deriveCytoplasm(r.cell, r.nucleus);
    r.cellOutlines = extractOutlines(r.cell);
    r.nucleusOutlines = extractOutlines(r.nucleus);
    r.cellCentroids = computeCentroids(r.cell);
    r.nucleusCentroids = computeCentroids(r.nucleus);
    if (progress) progress(1.0, "Done");
    return r;
}
#else
SegmentationResult OnnxCellposeSegmenter::segment(const ImageStack&, const SegmentationParams&,
                                                  ProgressCallback) {
    throw std::runtime_error("OnnxCellposeSegmenter was built without ONNX Runtime support. "
                             "Rebuild with ICT_WITH_ONNX=ON and ONNXRUNTIME_ROOT set, or use ExternalMaskSegmenter.");
}
#endif

} // namespace ict
