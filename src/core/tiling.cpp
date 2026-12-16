#include "tiling.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>

namespace ict {

std::vector<Tiling::Tile> Tiling::computeTiles(int width, int height, int maxSide) {
    if (width <= 0 || height <= 0) throw std::invalid_argument("computeTiles: bad size");
    if (maxSide <= 0) return { {0, 0, width, height} };
    std::vector<Tile> tiles;
    for (int y = 0; y < height; y += maxSide)
        for (int x = 0; x < width; x += maxSide)
            tiles.push_back({ x, y, std::min(maxSide, width - x), std::min(maxSide, height - y) });
    return tiles;
}

std::vector<Tiling::Tile> Tiling::splitIfNeeded(int width, int height, long imageSizeThreshold, int cropCount) {
    const long total = static_cast<long>(width) * height;
    if (total <= imageSizeThreshold) return { {0, 0, width, height} };
    // Split into roughly cropCount tiles arranged as near-square as possible.
    const int cols = static_cast<int>(std::ceil(std::sqrt(cropCount * static_cast<double>(width) / height)));
    const int rows = static_cast<int>(std::ceil(cropCount / static_cast<double>(cols)));
    const int tw = static_cast<int>(std::ceil(static_cast<double>(width) / cols));
    const int th = static_cast<int>(std::ceil(static_cast<double>(height) / rows));
    return computeTiles(width, height, std::max({tw, th, 1}));
}

Channel Tiling::crop(const Channel& src, const Tile& t) {
    Channel out;
    out.width = t.width;
    out.height = t.height;
    out.pixels.resize(static_cast<std::size_t>(t.width) * t.height);
    for (int y = 0; y < t.height; ++y)
        for (int x = 0; x < t.width; ++x)
            out.at(x, y) = src.at(t.x0 + x, t.y0 + y);
    return out;
}

ImageStack Tiling::cropStack(const ImageStack& src, const Tile& t) {
    ImageStack out;
    out.width = t.width;
    out.height = t.height;
    out.channelNames = src.channelNames;
    out.channels.reserve(src.channels.size());
    for (const auto& ch : src.channels) out.channels.push_back(crop(ch, t));
    return out;
}

std::vector<std::string> Tiling::writeChannelImages(const ImageStack& img, const std::string& outDir,
                                                    const std::string& baseName) {
    std::filesystem::create_directories(outDir);
    std::vector<std::string> written;
    for (std::size_t c = 0; c < img.channels.size(); ++c) {
        std::string name = baseName + "_" + (c < img.channelNames.size() ? img.channelNames[c] : std::to_string(c));
        std::string path = (std::filesystem::path(outDir) / (name + ".f32stack.tmp")).string();
        // Write as raw single-channel stack; the GUI converts to TIFF when libtiff is present.
        ImageStack single;
        single.width = img.width;
        single.height = img.height;
        single.channelNames = { img.channelNames.empty() ? std::to_string(c) : img.channelNames[c] };
        single.channels = { img.channels[c] };
        ImageIO::writeStack(path, single);
        std::filesystem::rename(path, (std::filesystem::path(outDir) / (name + ".f32stack")).string());
        written.push_back((std::filesystem::path(outDir) / (name + ".f32stack")).string());
    }
    return written;
}

} // namespace ict
