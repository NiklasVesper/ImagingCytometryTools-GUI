#pragma once
#include "image.h"
#include "segmentation.h"
#include <string>
#include <vector>

namespace ict {

// Image galleries: render a montage of per-cell crops (mirrors
// run_generate_image_galleries). Each selected cell contributes one tile
// showing up to three channels as an RGB composite with the cell outline.
class Galleries {
public:
    struct Options {
        std::vector<std::string> channels; // up to 3 channel names -> R,G,B
        std::vector<double> contrast;      // per-channel contrast multiplier
        int cropSize = 40;
        std::vector<int32_t> selectedLabels; // empty = all cells
        bool drawOutline = true;
    };

    // Render the montage to a PPM (P6) image and return it as RGB bytes.
    // cols = tiles per row.
    static std::vector<uint8_t> render(const ImageStack& img, const SegmentationResult& seg,
                                       const Options& opts, int cols,
                                       int& outWidth, int& outHeight);

    static void writePpm(const std::string& path, const std::vector<uint8_t>& rgb, int w, int h);
};

} // namespace ict
