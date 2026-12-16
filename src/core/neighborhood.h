#pragma once
#include "image.h"
#include "segmentation.h"
#include <string>
#include <vector>

namespace ict {

// Neighborhood analysis: for every cell, list the neighbouring cell labels
// whose centroids lie within `radius` pixels (mirrors run_generate_neighborhood
// with use_own_neighborhood_radius = [true, distance]).
class Neighborhood {
public:
    struct Result {
        // neighbors[i] = labels of cells within radius of cell i (1-based labels)
        std::vector<std::vector<int32_t>> neighbors;
        std::vector<std::pair<float, float>> centroids;
    };

    static Result compute(const std::vector<std::pair<float, float>>& centroids, double radius);

    // Append neighborhood columns to a per-cell CSV table and write it.
    static void writeCsv(const std::string& path, const Result& r,
                         const std::vector<std::string>& extraHeader = {},
                         const std::vector<std::vector<std::string>>& extraColumns = {});
};

} // namespace ict
