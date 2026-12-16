#include "clustering.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>

namespace ict {

Clustering::Result Clustering::kmeans(const Csv::Table& table, const std::vector<std::string>& columns,
                                       int k, int maxIter, unsigned seed) {
    if (table.rows.empty()) throw std::invalid_argument("kmeans: empty table");
    if (k <= 0) throw std::invalid_argument("kmeans: k must be positive");
    const std::size_t n = table.rows.size();

    std::vector<std::size_t> colIdx;
    if (columns.empty()) {
        for (std::size_t c = 0; c < table.header.size(); ++c) {
            bool numeric = true;
            for (const auto& row : table.rows) {
                try { std::stod(row.at(c)); } catch (...) { numeric = false; break; }
            }
            if (numeric) colIdx.push_back(c);
        }
    } else {
        for (const auto& name : columns) colIdx.push_back(static_cast<std::size_t>(table.column(name)));
    }
    const std::size_t d = colIdx.size();
    if (d == 0) throw std::invalid_argument("kmeans: no numeric columns");

    std::vector<Vector> X(n, Vector(d));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < d; ++j)
            X[i][j] = std::stod(table.rows[i][colIdx[j]]);

    // k-means++ seeding
    std::mt19937 rng(seed);
    Result r;
    r.centers.push_back(X[std::uniform_int_distribution<std::size_t>(0, n - 1)(rng)]);
    while ((int)r.centers.size() < k) {
        std::vector<double> dist(n, 1e300);
        for (std::size_t i = 0; i < n; ++i)
            for (const auto& c : r.centers) {
                double dd = 0;
                for (std::size_t j = 0; j < d; ++j) dd += (X[i][j] - c[j]) * (X[i][j] - c[j]);
                dist[i] = std::min(dist[i], dd);
            }
        std::discrete_distribution<std::size_t> pick(dist.begin(), dist.end());
        r.centers.push_back(X[pick(rng)]);
    }

    r.labels.assign(n, 0);
    for (int iter = 0; iter < maxIter; ++iter) {
        bool changed = false;
        for (std::size_t i = 0; i < n; ++i) {
            int best = 0; double bd = 1e300;
            for (int c = 0; c < k; ++c) {
                double dd = 0;
                for (std::size_t j = 0; j < d; ++j) dd += (X[i][j] - r.centers[c][j]) * (X[i][j] - r.centers[c][j]);
                if (dd < bd) { bd = dd; best = c; }
            }
            if (r.labels[i] != best) { r.labels[i] = best; changed = true; }
        }
        std::vector<Vector> newCenters(k, Vector(d, 0.0));
        std::vector<int> count(k, 0);
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < d; ++j) newCenters[r.labels[i]][j] += X[i][j];
            count[r.labels[i]]++;
        }
        for (int c = 0; c < k; ++c)
            if (count[c] > 0)
                for (std::size_t j = 0; j < d; ++j) newCenters[c][j] /= count[c];
            else newCenters[c] = r.centers[c];
        r.centers = newCenters;
        if (!changed && iter > 0) break;
    }
    r.inertia = 0.0;
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < d; ++j)
            r.inertia += (X[i][j] - r.centers[r.labels[i]][j]) * (X[i][j] - r.centers[r.labels[i]][j]);
    return r;
}

void Clustering::writeCsv(const std::string& path, const Csv::Table& table, const Result& r) {
    std::vector<CsvRow> rows;
    CsvRow header = table.header;
    header.push_back("cluster");
    rows.push_back(header);
    for (std::size_t i = 0; i < table.rows.size(); ++i) {
        CsvRow row = table.rows[i];
        row.push_back(std::to_string(i < r.labels.size() ? r.labels[i] : -1));
        rows.push_back(std::move(row));
    }
    Csv::write(path, rows);
}

} // namespace ict
