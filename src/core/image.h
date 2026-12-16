#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ict {

// A single 2D grayscale channel.
struct Channel {
    int width = 0, height = 0;
    std::vector<float> pixels; // row-major, width*height

    float& at(int x, int y) { return pixels[static_cast<std::size_t>(y) * width + x]; }
    float  at(int x, int y) const { return pixels[static_cast<std::size_t>(y) * width + x]; }
};

// A multi-channel image (e.g. one IMC acquisition field of view).
struct ImageStack {
    int width = 0, height = 0;
    std::vector<std::string> channelNames;
    std::vector<Channel> channels;
};

// Label image produced by segmentation (0 = background).
struct LabelImage {
    int width = 0, height = 0;
    std::vector<int32_t> labels;
    int32_t& at(int x, int y) { return labels[static_cast<std::size_t>(y) * width + x]; }
    int32_t  at(int x, int y) const { return labels[static_cast<std::size_t>(y) * width + x]; }
    int maxLabel() const;
};

// Image IO. TIFF support is compiled in when ICT_WITH_TIFF is defined;
// otherwise only raw float dumps (.f32raw + .txt header) are available,
// which keeps the core testable without external libraries.
class ImageIO {
public:
    static ImageStack readStack(const std::string& path);          // .tif/.tiff (multi-page) or .f32stack
    static void writeStack(const std::string& path, const ImageStack& img);
    static LabelImage readLabels(const std::string& path);         // .tif or .i32raw
    static void writeLabels(const std::string& path, const LabelImage& labels);
    static void writeGrayPgm(const std::string& path, const Channel& ch, float vmin, float vmax);
};

} // namespace ict
