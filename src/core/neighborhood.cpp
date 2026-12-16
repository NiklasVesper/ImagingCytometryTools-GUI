#include "neighborhood.h"
#include "csv.h"

#include <cmath>
#include <stdexcept>

namespace ict {

Neighborhood::Result Neighborhood::compute(const std::vector<std::pair<float, float>>& centroids, double radius) {
    Result r;
    r.centroids = centroids;
    const double r2 = radius * radius;
    r.neighbors.resize(centroids.size());
    for (std::size_t i = 0; i < centroids.size(); ++i) {
        for (std::size_t j = 0; j < centroids.size(); ++j) {
            if (i == j) continue;
            const double dx = centroids[i].first - centroids[j].first;
            const double dy = centroids[i].second - centroids[j].second;
            if (dx * dx + dy * dy <= r2)
                r.neighbors[i].push_back(static_cast<int32_t>(j + 1)); // 1-based label
        }
    }
    return r;
}

void Neighborhood::writeCsv(const std::string& path, const Result& r,
                            const std::vector<std::string>& extraHeader,
                            const std::vector<std::vector<std::string>>& extraColumns) {
    std::vector<CsvRow> rows;
    CsvRow header = { "cell_label", "centroid_x", "centroid_y", "neighbor_labels", "neighbor_count" };
    for (const auto& h : extraHeader) header.push_back(h);
    rows.push_back(header);
    for (std::size_t i = 0; i < r.centroids.size(); ++i) {
        std::string labels;
        for (std::size_t k = 0; k < r.neighbors[i].size(); ++k) {
            if (k) labels += ';';
            labels += std::to_string(r.neighbors[i][k]);
        }
        CsvRow row = {
            std::to_string(i + 1),
            std::to_string(r.centroids[i].first),
            std::to_string(r.centroids[i].second),
            labels,
            std::to_string(r.neighbors[i].size())
        };
        if (!extraColumns.empty() && i < extraColumns.size())
            for (const auto& v : extraColumns[i]) row.push_back(v);
        rows.push_back(std::move(row));
    }
    Csv::write(path, rows);
}

} // namespace ict
