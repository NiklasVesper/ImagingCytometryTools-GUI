#include "compensation.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace ict {

static std::vector<std::string> splitTokens(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == ',' || c == '\t' || c == ' ' || c == ';') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
        } else cur += c;
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

static bool isNumericRow(const std::vector<std::string>& tok) {
    if (tok.empty()) return false;
    for (const auto& t : tok) {
        try { std::stod(t); } catch (...) { return false; }
    }
    return true;
}

Matrix Compensation::loadSpilloverMatrix(const std::string& path, std::vector<std::string>* channelNames) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Compensation: cannot open " + path);
    std::vector<std::vector<std::string>> lines;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto tok = splitTokens(line);
        if (!tok.empty()) lines.push_back(tok);
    }
    if (lines.empty()) throw std::runtime_error("Compensation: empty matrix file " + path);

    std::size_t start = 0;
    if (!isNumericRow(lines.front())) {
        if (channelNames) *channelNames = lines.front();
        start = 1;
    }
    const std::size_t n = lines.size() - start;
    Matrix S(n, n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& tok = lines[start + i];
        if (tok.size() < n) throw std::runtime_error("Compensation: ragged matrix in " + path);
        for (std::size_t j = 0; j < n; ++j) S(i, j) = std::stod(tok[j]);
    }
    return S;
}

ImageStack Compensation::apply(const ImageStack& measured, const Matrix& spillover) {
    ImageStack out = measured;
    applyInPlace(out, spillover);
    return out;
}

ImageStack Compensation::applyInPlace(ImageStack& measured, const Matrix& spillover) {
    const std::size_t n = spillover.rows();
    if (measured.channels.size() != n)
        throw std::invalid_argument("Compensation: channel count does not match spillover matrix");
    const Matrix inv = Matrix::inverse(spillover);
    const std::size_t npix = static_cast<std::size_t>(measured.width) * measured.height;
    std::vector<double> m(n), t(n);
    for (std::size_t p = 0; p < npix; ++p) {
        for (std::size_t c = 0; c < n; ++c) m[c] = measured.channels[c].pixels[p];
        t = Matrix::multiply(inv, m);
        for (std::size_t c = 0; c < n; ++c)
            measured.channels[c].pixels[p] = static_cast<float>(t[c] > 0.0 ? t[c] : 0.0);
    }
    return measured;
}

} // namespace ict
