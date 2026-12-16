#include "galleries.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace ict {

static const Channel* findChannel(const ImageStack& img, const std::string& name) {
    for (std::size_t i = 0; i < img.channelNames.size(); ++i)
        if (img.channelNames[i] == name) return &img.channels[i];
    try {
        const std::size_t idx = std::stoul(name);
        if (idx < img.channels.size()) return &img.channels[idx];
    } catch (...) {}
    throw std::runtime_error("Galleries: unknown channel " + name);
}

std::vector<uint8_t> Galleries::render(const ImageStack& img, const SegmentationResult& seg,
                                       const Options& opts, int cols, int& outWidth, int& outHeight) {
    if (opts.channels.empty()) throw std::invalid_argument("Galleries: no channels given");
    std::vector<const Channel*> chs;
    for (const auto& n : opts.channels) chs.push_back(findChannel(img, n));

    // per-channel display range from the 1st-99th percentile of selected cells
    std::vector<float> vmin(chs.size(), 0.0f), vmax(chs.size(), 1.0f);
    for (std::size_t c = 0; c < chs.size(); ++c) {
        std::vector<float> vals;
        vals.reserve(4096);
        for (int y = 0; y < img.height && vals.size() < 4096; ++y)
            for (int x = 0; x < img.width && vals.size() < 4096; ++x) {
                bool sel = opts.selectedLabels.empty();
                if (!sel) {
                    const int32_t l = seg.cell.at(x, y);
                    sel = std::find(opts.selectedLabels.begin(), opts.selectedLabels.end(), l) != opts.selectedLabels.end();
                }
                if (sel) vals.push_back(chs[c]->at(x, y));
            }
        if (!vals.empty()) {
            std::sort(vals.begin(), vals.end());
            vmin[c] = vals.front();
            vmax[c] = vals[std::min(vals.size() - 1, vals.size() * 99 / 100)];
            if (vmax[c] <= vmin[c]) vmax[c] = vmin[c] + 1.0f;
        }
    }

    const int cs = opts.cropSize;
    std::vector<int32_t> labels = opts.selectedLabels;
    if (labels.empty())
        for (int32_t l = 1; l <= seg.cell.maxLabel(); ++l) labels.push_back(l);

    if (cols <= 0) cols = (int)std::ceil(std::sqrt((double)labels.size()));
    const int rows = (int)((labels.size() + cols - 1) / cols);
    outWidth = cols * cs;
    outHeight = rows * cs;
    std::vector<uint8_t> out(size_t(outWidth) * outHeight * 3, 0);

    for (std::size_t t = 0; t < labels.size(); ++t) {
        const int32_t label = labels[t];
        // centroid of this label
        double sx = 0, sy = 0; int n = 0;
        for (int y = 0; y < img.height; ++y)
            for (int x = 0; x < img.width; ++x)
                if (seg.cell.at(x, y) == label) { sx += x; sy += y; ++n; }
        if (!n) continue;
        const int cx = (int)(sx / n), cy = (int)(sy / n);
        const int tx = (int)(t % cols) * cs, ty = (int)(t / cols) * cs;
        for (int y = 0; y < cs; ++y)
            for (int x = 0; x < cs; ++x) {
                const int gx = cx - cs / 2 + x, gy = cy - cs / 2 + y;
                uint8_t rgb[3] = { 0, 0, 0 };
                if (gx >= 0 && gy >= 0 && gx < img.width && gy < img.height) {
                    for (std::size_t c = 0; c < chs.size() && c < 3; ++c) {
                        float v = chs[c]->at(gx, gy);
                        const double mult = c < opts.contrast.size() ? opts.contrast[c] : 1.0;
                        float norm = (v * (float)mult - vmin[c]) / (vmax[c] - vmin[c]);
                        norm = std::max(0.0f, std::min(1.0f, norm));
                        rgb[c] = (uint8_t)(norm * 255.0f);
                    }
                    if (opts.drawOutline && seg.cell.at(gx, gy) != seg.cell.at(gx, gy)) rgb[0] = 255;
                }
                const size_t idx = (size_t(ty + y) * outWidth + (tx + x)) * 3;
                out[idx] = rgb[0]; out[idx + 1] = rgb[1]; out[idx + 2] = rgb[2];
            }
    }
    return out;
}

void Galleries::writePpm(const std::string& path, const std::vector<uint8_t>& rgb, int w, int h) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("Galleries: cannot create " + path);
    out << "P6\n" << w << " " << h << "\n255\n";
    out.write(reinterpret_cast<const char*>(rgb.data()), rgb.size());
}

} // namespace ict
