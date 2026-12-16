#pragma once
#include "image.h"
#include <string>
#include <vector>

namespace ict {

// Replicates the pre-CellProfiler preparation of the original pipeline:
// per-acquisition folders and splitting of large images into tiles so the
// segmentation step can process them one by one.
class Tiling {
public:
    struct Tile { int x0, y0, width, height; };

    // Split a w x h image into tiles of at most maxSide pixels each.
    static std::vector<Tile> computeTiles(int width, int height, int maxSide);

    // Split when the total pixel count exceeds imageSizeThreshold
    // (mirrors split_images_for_CellProfiler, default 600000 px).
    static std::vector<Tile> splitIfNeeded(int width, int height, long imageSizeThreshold, int cropCount = 4);

    // Extract a tile from a channel.
    static Channel crop(const Channel& src, const Tile& t);

    // Extract a tile from a full stack (all channels).
    static ImageStack cropStack(const ImageStack& src, const Tile& t);

    // Write per-channel 16-bit TIFF/PGM images of a stack into a folder,
    // one file per channel named <base>_<channel>.tif (mirrors
    // generate_images_from_IMC_data). Returns the written file paths.
    static std::vector<std::string> writeChannelImages(const ImageStack& img, const std::string& outDir,
                                                       const std::string& baseName);
};

} // namespace ict
