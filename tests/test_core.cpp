// Dependency-free unit tests for the ictcore library (no Qt, no libtiff, no ONNX).
#include "csv.h"
#include "compensation.h"
#include "clustering.h"
#include "galleries.h"
#include "neighborhood.h"
#include "phenotyping.h"
#include "segmentation.h"
#include "subcellular.h"
#include "tiling.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace ict;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ \
    << "  " #cond "\n"; ++failures; } } while (0)

static void testMatrixInverse() {
    Matrix S(2, 2);
    S(0, 0) = 1.0; S(0, 1) = 0.2;
    S(1, 0) = 0.1; S(1, 1) = 1.0;
    Matrix inv = Matrix::inverse(S);
    Matrix I = Matrix::multiply(S, inv);
    CHECK(std::abs(I(0, 0) - 1.0) < 1e-9);
    CHECK(std::abs(I(1, 1) - 1.0) < 1e-9);
    CHECK(std::abs(I(0, 1)) < 1e-9);
    CHECK(std::abs(I(1, 0)) < 1e-9);
}

static void testCompensation() {
    // 2 channels, known spillover: ch0 = 1.0*t0 + 0.5*t1, ch1 = 0.0*t0 + 1.0*t1
    Matrix S(2, 2);
    S(0, 0) = 1.0; S(0, 1) = 0.5;
    S(1, 0) = 0.0; S(1, 1) = 1.0;
    ImageStack img;
    img.width = 2; img.height = 1;
    img.channelNames = { "A", "B" };
    Channel a, b;
    a.width = b.width = 2; a.height = b.height = 1;
    a.pixels = { 3.0f, 5.0f };  // measured
    b.pixels = { 2.0f, 4.0f };
    img.channels = { a, b };
    Compensation::applyInPlace(img, S);
    // true t0 = m0 - 0.5*m1, t1 = m1
    CHECK(std::abs(img.channels[0].pixels[0] - 2.0f) < 1e-4);
    CHECK(std::abs(img.channels[0].pixels[1] - 3.0f) < 1e-4);
    CHECK(std::abs(img.channels[1].pixels[0] - 2.0f) < 1e-4);
}

static void testCompensationFile() {
    const fs::path tmp = fs::temp_directory_path() / "ict_test_spill.txt";
    {
        std::ofstream o(tmp);
        o << "ch1\tch2\n1.0\t0.1\n0.2\t1.0\n";
    }
    std::vector<std::string> names;
    Matrix S = Compensation::loadSpilloverMatrix(tmp.string(), &names);
    CHECK(S.rows() == 2 && S.cols() == 2);
    CHECK(names.size() == 2 && names[0] == "ch1");
    CHECK(std::abs(S(0, 1) - 0.1) < 1e-12);
    fs::remove(tmp);
}

static void testTiling() {
    auto tiles = Tiling::computeTiles(10, 6, 4);
    // expect 3 x 2 grid: (0,0,4,4) (4,0,4,4) (8,0,2,4) ...
    CHECK(tiles.size() == 6);
    CHECK(tiles[0].width == 4 && tiles[0].height == 4);
    CHECK(tiles[2].width == 2); // right edge remainder
    auto one = Tiling::splitIfNeeded(100, 100, 600000);
    CHECK(one.size() == 1);
    auto many = Tiling::splitIfNeeded(2000, 2000, 600000, 4);
    CHECK(many.size() >= 4);
    // crop roundtrip
    Channel c; c.width = 4; c.height = 4;
    c.pixels.resize(16);
    for (int i = 0; i < 16; ++i) c.pixels[i] = (float)i;
    auto t = Tiling::crop(c, { 1, 1, 2, 2 });
    CHECK(t.width == 2 && t.at(0, 0) == 5.0f && t.at(1, 1) == 10.0f);
}

static void testSegmentationPost() {
    LabelImage cell; cell.width = 5; cell.height = 5; cell.labels.assign(25, 0);
    // label 1: 2x2 block at (1,1); label 2: single pixel at (4,4)
    cell.at(1, 1) = 1; cell.at(2, 1) = 1; cell.at(1, 2) = 1; cell.at(2, 2) = 1;
    cell.at(4, 4) = 2;
    LabelImage nuc = cell; // nucleus == cell -> cytoplasm empty
    auto cyto = deriveCytoplasm(cell, nuc);
    int zero = 0; for (auto v : cyto.labels) if (v == 0) ++zero;
    CHECK(zero == 25); // nucleus == cell everywhere -> cytoplasm empty
    auto outlines = extractOutlines(cell);
    CHECK(outlines.size() == 2);
    CHECK(outlines[0].label == 1 && outlines[0].points.size() == 4);
    auto cents = computeCentroids(cell);
    CHECK(cents.size() == 2);
    CHECK(std::abs(cents[0].first - 1.5f) < 1e-6);
    CHECK(std::abs(cents[1].first - 4.0f) < 1e-6);
}

static void testNeighborhood() {
    std::vector<std::pair<float, float>> c = { {0, 0}, {3, 0}, {100, 100} };
    auto r = Neighborhood::compute(c, 5.0);
    CHECK(r.neighbors[0].size() == 1 && r.neighbors[0][0] == 2);
    CHECK(r.neighbors[1].size() == 1 && r.neighbors[1][0] == 1);
    CHECK(r.neighbors[2].empty());
}

static void testSubcellular() {
    ImageStack img; img.width = 4; img.height = 1;
    img.channelNames = { "M" };
    Channel m; m.width = 4; m.height = 1; m.pixels = { 1, 2, 3, 4 };
    img.channels = { m };
    SegmentationResult seg;
    seg.cell.width = seg.nucleus.width = seg.cytoplasm.width = 4;
    seg.cell.height = seg.nucleus.height = seg.cytoplasm.height = 1;
    seg.cell.labels = { 1, 1, 1, 1 };
    seg.nucleus.labels = { 1, 0, 0, 0 };
    seg.cytoplasm.labels = { 0, 1, 1, 1 };
    auto stats = Subcellular::compute(img, seg);
    CHECK(stats.size() == 1);
    CHECK(std::abs(stats[0].nucleusMean[0] - 1.0) < 1e-9);
    CHECK(std::abs(stats[0].cytoplasmMean[0] - 3.0) < 1e-9); // (2+3+4)/3
    CHECK(std::abs(stats[0].cellMean[0] - 2.5) < 1e-9);
    CHECK(std::abs(stats[0].ncRatio[0] - 1.0 / 3.0) < 1e-9);
}

static void testPhenotypingAndClustering() {
    const fs::path tmp = fs::temp_directory_path() / "ict_test_cells.csv";
    {
        std::ofstream o(tmp);
        o << "cell_label,CD8_cell,CD20_cell\n1,5,0\n2,0,7\n3,6,0\n4,0,8\n";
    }
    const Csv::Table t = Csv::readTable(tmp.string());
    std::vector<Phenotyping::Rule> rules = {
        { "CD8+",  { { "CD8",  1.0, true } } },
        { "CD20+", { { "CD20", 1.0, true } } },
    };
    auto ph = Phenotyping::assign(t, rules);
    CHECK(ph.size() == 4);
    CHECK(ph[0] == "CD8+" && ph[1] == "CD20+" && ph[2] == "CD8+" && ph[3] == "CD20+");

    auto r = Clustering::kmeans(t, { "CD8_cell", "CD20_cell" }, 2, 100, 42);
    CHECK(r.labels.size() == 4);
    CHECK(r.labels[0] == r.labels[2]); // the two CD8+ cells together
    CHECK(r.labels[1] == r.labels[3]); // the two CD20+ cells together
    CHECK(r.labels[0] != r.labels[1]);
    fs::remove(tmp);
}

static void testCsvRoundtrip() {
    const fs::path tmp = fs::temp_directory_path() / "ict_test.csv";
    std::vector<CsvRow> rows = { { "a", "b", "c" }, { "1", "2,5", "say \"hi\"" } };
    Csv::write(tmp.string(), rows);
    auto back = Csv::read(tmp.string());
    CHECK(back.size() == 2);
    CHECK(back[1][1] == "2,5");
    CHECK(back[1][2] == "say \"hi\"");
    fs::remove(tmp);
}

static void testImageRawRoundtrip() {
    const fs::path tmp = fs::temp_directory_path() / "ict_test.f32stack";
    ImageStack img; img.width = 3; img.height = 2;
    img.channelNames = { "x", "y" };
    Channel a, b;
    a.width = b.width = 3; a.height = b.height = 2;
    a.pixels = { 1, 2, 3, 4, 5, 6 };
    b.pixels = { 6, 5, 4, 3, 2, 1 };
    img.channels = { a, b };
    ImageIO::writeStack(tmp.string(), img);
    auto back = ImageIO::readStack(tmp.string());
    CHECK(back.width == 3 && back.height == 2);
    CHECK(back.channelNames.size() == 2 && back.channelNames[0] == "x");
    CHECK(back.channels[0].pixels[5] == 6.0f);
    CHECK(back.channels[1].pixels[0] == 6.0f);
    fs::remove(tmp);
}

static void testGallery() {
    ImageStack img; img.width = 8; img.height = 8;
    img.channelNames = { "r", "g" };
    Channel c0, c1;
    c0.width = c1.width = 8; c0.height = c1.height = 8;
    c0.pixels.resize(64);
    for (int i = 0; i < 64; ++i) c0.pixels[i] = (float)i;
    c1.pixels.assign(64, 0.0f);
    img.channels = { c0, c1 };
    SegmentationResult seg;
    seg.cell.width = seg.nucleus.width = seg.cytoplasm.width = 8;
    seg.cell.height = seg.nucleus.height = seg.cytoplasm.height = 8;
    seg.cell.labels.assign(64, 1);
    seg.nucleus.labels.assign(64, 0);
    seg.cytoplasm.labels = seg.cell.labels;
    Galleries::Options o;
    o.channels = { "r", "g" };
    o.cropSize = 8;
    int w = 0, h = 0;
    auto rgb = Galleries::render(img, seg, o, 1, w, h);
    CHECK(w == 8 && h == 8);
    CHECK(rgb.size() == 8u * 8u * 3u);
    uint8_t maxR = 0, maxG = 0;
    for (size_t i = 0; i < rgb.size(); i += 3) {
        maxR = std::max(maxR, rgb[i]);
        maxG = std::max(maxG, rgb[i + 1]);
    }
    CHECK(maxR > 200); // red channel bright
    CHECK(maxG < 50);  // green channel dark
}

int main() {
    testMatrixInverse();
    testCompensation();
    testCompensationFile();
    testTiling();
    testSegmentationPost();
    testNeighborhood();
    testSubcellular();
    testPhenotypingAndClustering();
    testCsvRoundtrip();
    testImageRawRoundtrip();
    testGallery();
    if (failures == 0) std::cout << "ALL TESTS PASSED\n";
    else std::cout << failures << " FAILURES\n";
    return failures ? 1 : 0;
}
