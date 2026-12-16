#pragma once
#include "csv.h"
#include <string>
#include <vector>

namespace ict {

// Phenotyping: assign each cell a cell type / state from marker gating rules
// (mirrors run_assign_cell_types_and_states). A rule maps a phenotype name to
// a set of (channel, threshold, positive) gates.
class Phenotyping {
public:
    struct Gate { std::string channel; double threshold; bool positive; };
    struct Rule { std::string phenotype; std::vector<Gate> gates; };

    // Load rules from a CSV file with header:
    //   phenotype,channel,threshold,positive
    static std::vector<Rule> loadRules(const std::string& path);

    // Apply rules to a per-cell measurement table (as produced by Subcellular)
    // and return phenotype per row. First matching rule wins; "unassigned" otherwise.
    static std::vector<std::string> assign(const Csv::Table& table, const std::vector<Rule>& rules);

    static void writeCsv(const std::string& path, const Csv::Table& table,
                         const std::vector<std::string>& phenotypes);
};

} // namespace ict
