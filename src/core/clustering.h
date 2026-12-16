#pragma once
#include "csv.h"
#include "matrix.h"
#include <string>
#include <vector>

namespace ict {

// Clustering of cells by marker expression (replaces the PhenoGraph-based
// run_clustering with a dependency-free k-means; PhenoGraph-style community
// detection can be layered on later). Operates on a per-cell CSV table.
class Clustering {
public:
    struct Result {
        std::vector<int> labels;   // cluster per row
        std::vector<Vector> centers;
        double inertia = 0.0;
    };

    // k-means over the given columns (defaults to all numeric columns).
    static Result kmeans(const Csv::Table& table, const std::vector<std::string>& columns,
                         int k, int maxIter = 100, unsigned seed = 42);

    static void writeCsv(const std::string& path, const Csv::Table& table, const Result& r);
};

} // namespace ict
