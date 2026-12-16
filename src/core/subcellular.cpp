#include "subcellular.h"
#include "csv.h"

#include <stdexcept>

namespace ict {

std::vector<Subcellular::CellStats> Subcellular::compute(const ImageStack& img, const SegmentationResult& seg) {
    const std::size_t nCh = img.channels.size();
    const int maxL = seg.cell.maxLabel();
    std::vector<CellStats> out(static_cast<std::size_t>(maxL) + 1);
    for (int l = 1; l <= maxL; ++l) {
        auto& s = out[l];
        s.label = l;
        s.nucleusMean.assign(nCh, 0.0);
        s.cytoplasmMean.assign(nCh, 0.0);
        s.cellMean.assign(nCh, 0.0);
        s.ncRatio.assign(nCh, 0.0);
    }
    for (int y = 0; y < img.height; ++y)
        for (int x = 0; x < img.width; ++x) {
            const int32_t cl = seg.cell.at(x, y);
            if (cl <= 0) continue;
            auto& s = out[cl];
            s.area += 1.0;
            const bool isNuc = seg.nucleus.at(x, y) != 0;
            const bool isCyto = seg.cytoplasm.at(x, y) != 0;
            if (isNuc) s.nucleusArea += 1.0;
            if (isCyto) s.cytoplasmArea += 1.0;
            for (std::size_t c = 0; c < nCh; ++c) {
                const double v = img.channels[c].at(x, y);
                s.cellMean[c] += v;
                if (isNuc) s.nucleusMean[c] += v;
                if (isCyto) s.cytoplasmMean[c] += v;
            }
        }
    for (int l = 1; l <= maxL; ++l) {
        auto& s = out[l];
        for (std::size_t c = 0; c < nCh; ++c) {
            if (s.area > 0) s.cellMean[c] /= s.area;
            if (s.nucleusArea > 0) s.nucleusMean[c] /= s.nucleusArea;
            if (s.cytoplasmArea > 0) s.cytoplasmMean[c] /= s.cytoplasmArea;
            s.ncRatio[c] = s.cytoplasmMean[c] > 0.0 ? s.nucleusMean[c] / s.cytoplasmMean[c] : 0.0;
        }
    }
    out.erase(out.begin());
    return out;
}

void Subcellular::writeCsv(const std::string& path, const ImageStack& img, const std::vector<CellStats>& stats) {
    const std::size_t nCh = img.channels.size();
    std::vector<CsvRow> rows;
    CsvRow header = { "cell_label", "area", "nucleus_area", "cytoplasm_area" };
    for (std::size_t c = 0; c < nCh; ++c) {
        const std::string n = c < img.channelNames.size() ? img.channelNames[c] : ("ch" + std::to_string(c));
        header.push_back(n + "_nucleus");
        header.push_back(n + "_cytoplasm");
        header.push_back(n + "_cell");
        header.push_back(n + "_NCratio");
    }
    rows.push_back(header);
    for (const auto& s : stats) {
        CsvRow row = { std::to_string(s.label), std::to_string(s.area),
                       std::to_string(s.nucleusArea), std::to_string(s.cytoplasmArea) };
        for (std::size_t c = 0; c < nCh; ++c) {
            row.push_back(std::to_string(s.nucleusMean[c]));
            row.push_back(std::to_string(s.cytoplasmMean[c]));
            row.push_back(std::to_string(s.cellMean[c]));
            row.push_back(std::to_string(s.ncRatio[c]));
        }
        rows.push_back(std::move(row));
    }
    Csv::write(path, rows);
}

} // namespace ict
