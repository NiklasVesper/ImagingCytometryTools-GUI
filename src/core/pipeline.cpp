#include "pipeline.h"
#include "compensation.h"
#include "clustering.h"
#include "galleries.h"
#include "neighborhood.h"
#include "phenotyping.h"
#include "subcellular.h"
#include "tiling.h"

#include <filesystem>
#include <memory>
#include <stdexcept>

namespace ict {

namespace fs = std::filesystem;

static std::string outDir(PipelineContext& ctx, const std::string& name) {
    const fs::path p = fs::path(ctx.outputDirectory) / name;
    fs::create_directories(p);
    return p.string();
}

std::vector<PipelineStep> defaultPipeline() {
    std::vector<PipelineStep> steps;

    steps.push_back({ "compensation", "1. Spillover compensation (IMC)", "preprocessing",
        [](PipelineContext& ctx, ProgressCallback progress) {
            const std::string spill = ctx.params.at("spillover_matrix");
            if (progress) progress(0.0, "Loading spillover matrix");
            const Matrix S = Compensation::loadSpilloverMatrix(spill);
            // Compensate every stack in the data directory.
            std::size_t done = 0, total = 0;
            for (const auto& e : fs::directory_iterator(ctx.dataDirectory))
                if (e.path().extension() == ".f32stack" || e.path().extension() == ".tif") ++total;
            for (const auto& e : fs::directory_iterator(ctx.dataDirectory)) {
                const auto ext = e.path().extension();
                if (ext != ".f32stack" && ext != ".tif" && ext != ".tiff") continue;
                if (progress) progress((double)done / total, "Compensating " + e.path().filename().string());
                ImageStack img = ImageIO::readStack(e.path().string());
                Compensation::applyInPlace(img, S);
                ImageIO::writeStack((fs::path(outDir(ctx, "compensated")) / e.path().filename()).string(), img);
                ++done;
            }
            if (progress) progress(1.0, "Done");
        }});

    steps.push_back({ "image_generation", "2. Generate channel images", "preprocessing",
        [](PipelineContext& ctx, ProgressCallback progress) {
            const fs::path src = fs::path(ctx.outputDirectory) / "compensated";
            const fs::path dir = src.empty() ? fs::path(ctx.dataDirectory) : src;
            std::size_t done = 0, total = 0;
            for (const auto& e : fs::directory_iterator(dir))
                if (e.path().extension() == ".f32stack" || e.path().extension() == ".tif") ++total;
            for (const auto& e : fs::directory_iterator(dir)) {
                const auto ext = e.path().extension();
                if (ext != ".f32stack" && ext != ".tif" && ext != ".tiff") continue;
                if (progress) progress((double)done / total, "Writing " + e.path().filename().string());
                ImageStack img = ImageIO::readStack(e.path().string());
                Tiling::writeChannelImages(img, outDir(ctx, "channel_images"), e.path().stem().string());
                ++done;
            }
            if (progress) progress(1.0, "Done");
        }});

    steps.push_back({ "tiling", "3. Split images for segmentation", "preprocessing",
        [](PipelineContext& ctx, ProgressCallback progress) {
            const long threshold = std::stol(ctx.params.count("image_size_threshold") ? ctx.params.at("image_size_threshold") : "600000");
            const fs::path dir = fs::path(ctx.outputDirectory) / "channel_images";
            const fs::path out = outDir(ctx, "tiles");
            std::size_t done = 0, total = 0;
            for (const auto& e : fs::directory_iterator(dir)) if (e.path().extension() == ".f32stack") ++total;
            for (const auto& e : fs::directory_iterator(dir)) {
                if (e.path().extension() != ".f32stack") continue;
                if (progress) progress((double)done / total, "Tiling " + e.path().filename().string());
                ImageStack img = ImageIO::readStack(e.path().string());
                for (const auto& t : Tiling::splitIfNeeded(img.width, img.height, threshold))
                    ImageIO::writeStack((out / (e.path().stem().string() + "_tile_" +
                                         std::to_string(t.x0) + "_" + std::to_string(t.y0) + ".f32stack")).string(),
                                        Tiling::cropStack(img, t));
                ++done;
            }
            if (progress) progress(1.0, "Done");
        }});

    steps.push_back({ "segmentation", "4. Segmentation (Cellpose, in-app)", "segmentation",
        [](PipelineContext& ctx, ProgressCallback progress) {
            SegmentationParams p;
            p.nuclearChannel = ctx.params.at("nuclear_channel");
            p.cellularChannels = ctx.params.count("cellular_channels") ? ctx.params.at("cellular_channels") : "";
            p.nuclearModelPath = ctx.params.at("nuclear_model");
            p.cellularModelPath = ctx.params.at("cellular_model");
            p.cellDiameter = std::stof(ctx.params.count("cell_diameter") ? ctx.params.at("cell_diameter") : "30");
            p.useGpu = ctx.params.count("use_gpu") && ctx.params.at("use_gpu") == "1";

            std::unique_ptr<ISegmenter> seg;
            if (!p.nuclearModelPath.empty() && p.nuclearModelPath != "external")
                seg = std::make_unique<OnnxCellposeSegmenter>();
            else
                seg = std::make_unique<ExternalMaskSegmenter>(ctx.params.at("nucleus_mask"), ctx.params.at("cell_mask"));

            const fs::path dir = fs::path(ctx.outputDirectory) / "channel_images";
            std::size_t done = 0, total = 0;
            for (const auto& e : fs::directory_iterator(dir)) if (e.path().extension() == ".f32stack") ++total;
            for (const auto& e : fs::directory_iterator(dir)) {
                if (e.path().extension() != ".f32stack") continue;
                if (progress) progress((double)done / total, "Segmenting " + e.path().filename().string());
                ImageStack img = ImageIO::readStack(e.path().string());
                ctx.lastSegmentation = seg->segment(img, p, nullptr);
                ctx.lastImage = img;
                ImageIO::writeLabels((fs::path(outDir(ctx, "segmentation")) /
                                      (e.path().stem().string() + "_cell.tif")).string(), ctx.lastSegmentation.cell);
                ImageIO::writeLabels((fs::path(ctx.outputDirectory) / "segmentation" /
                                      (e.path().stem().string() + "_nucleus.tif")).string(), ctx.lastSegmentation.nucleus);
                ++done;
            }
            if (progress) progress(1.0, "Done");
        }});

    steps.push_back({ "subcellular", "5. Subcellular localization (ISO)", "postprocessing",
        [](PipelineContext& ctx, ProgressCallback progress) {
            if (progress) progress(0.0, "Computing per-cell region intensities");
            auto stats = Subcellular::compute(ctx.lastImage, ctx.lastSegmentation);
            Subcellular::writeCsv(outDir(ctx, "subcellular") + "/subcellular_information.csv",
                                  ctx.lastImage, stats);
            if (progress) progress(1.0, "Done");
        }});

    steps.push_back({ "neighborhood", "6. Neighborhood analysis", "postprocessing",
        [](PipelineContext& ctx, ProgressCallback progress) {
            const double radius = std::stod(ctx.params.count("neighborhood_radius") ? ctx.params.at("neighborhood_radius") : "5");
            if (progress) progress(0.0, "Computing neighborhoods (radius " + std::to_string(radius) + ")");
            auto r = Neighborhood::compute(ctx.lastSegmentation.cellCentroids, radius);
            Neighborhood::writeCsv(outDir(ctx, "neighborhood") + "/neighborhood_" + std::to_string((int)radius) + ".csv", r);
            if (progress) progress(1.0, "Done");
        }});

    steps.push_back({ "phenotyping", "7. Assign cell types and states", "postprocessing",
        [](PipelineContext& ctx, ProgressCallback progress) {
            if (progress) progress(0.0, "Gating cells into phenotypes");
            const auto rules = Phenotyping::loadRules(ctx.params.at("phenotype_rules"));
            const Csv::Table t = Csv::readTable(fs::path(ctx.outputDirectory) / "subcellular" / "subcellular_information.csv");
            const auto pheno = Phenotyping::assign(t, rules);
            Phenotyping::writeCsv(outDir(ctx, "phenotypes") + "/phenotypes.csv", t, pheno);
            if (progress) progress(1.0, "Done");
        }});

    steps.push_back({ "clustering", "8. Clustering", "postprocessing",
        [](PipelineContext& ctx, ProgressCallback progress) {
            const int k = std::stoi(ctx.params.count("clusters") ? ctx.params.at("clusters") : "8");
            if (progress) progress(0.0, "k-means with k=" + std::to_string(k));
            const Csv::Table t = Csv::readTable(fs::path(ctx.outputDirectory) / "subcellular" / "subcellular_information.csv");
            const auto r = Clustering::kmeans(t, {}, k);
            Clustering::writeCsv(outDir(ctx, "clustering") + "/clusters.csv", t, r);
            if (progress) progress(1.0, "Done");
        }});

    steps.push_back({ "galleries", "9. Image galleries", "postprocessing",
        [](PipelineContext& ctx, ProgressCallback progress) {
            if (progress) progress(0.0, "Rendering gallery montage");
            Galleries::Options o;
            o.channels = { "0", "1", "2" };
            o.cropSize = std::stoi(ctx.params.count("crop_size") ? ctx.params.at("crop_size") : "40");
            int w = 0, h = 0;
            auto rgb = Galleries::render(ctx.lastImage, ctx.lastSegmentation, o, 8, w, h);
            Galleries::writePpm(outDir(ctx, "galleries") + "/gallery.ppm", rgb, w, h);
            if (progress) progress(1.0, "Done");
        }});

    return steps;
}

std::size_t PipelineRunner::run(PipelineContext& ctx, std::size_t fromIndex,
                                ProgressCallback progress,
                                std::function<void(std::size_t, const std::string&, bool)> onStep,
                                std::atomic<bool>& cancel) {
    for (std::size_t i = fromIndex; i < steps_.size(); ++i) {
        if (cancel.load()) return i;
        if (onStep) onStep(i, steps_[i].title, true);
        try {
            steps_[i].run(ctx, progress);
        } catch (const std::exception& e) {
            if (onStep) onStep(i, std::string(steps_[i].title) + " FAILED: " + e.what(), false);
            return i;
        }
        if (onStep) onStep(i, steps_[i].title, false);
    }
    return steps_.size();
}

} // namespace ict
