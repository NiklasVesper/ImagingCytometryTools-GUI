#pragma once
#include "image.h"
#include "segmentation.h"
#include <string>
#include <vector>

namespace ict {

// Subcellular localization (the ISO algorithm): per cell and per channel,
// mean intensity inside the nucleus, the cytoplasm and the whole cell, plus
// the nucleus/cytoplasm ratio (mirrors run_generate_subcellular_localization).
class Subcellular {
public:
    struct CellStats {
        int32_t label = 0;
        std::vector<double> nucleusMean;    // per channel
        std::vector<double> cytoplasmMean;  // per channel
        std::vector<double> cellMean;       // per channel
        std::vector<double> ncRatio;        // per channel
        double area = 0, nucleusArea = 0, cytoplasmArea = 0;
    };

    static std::vector<CellStats> compute(const ImageStack& img, const SegmentationResult& seg);

    static void writeCsv(const std::string& path, const ImageStack& img, const std::vector<CellStats>& stats);
};

} // namespace ict
