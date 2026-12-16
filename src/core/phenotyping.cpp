#include "phenotyping.h"

#include <stdexcept>

namespace ict {

std::vector<Phenotyping::Rule> Phenotyping::loadRules(const std::string& path) {
    const Csv::Table t = Csv::readTable(path);
    std::vector<Rule> rules;
    std::string current;
    for (const auto& row : t.rows) {
        const std::string pheno = row.at(static_cast<std::size_t>(t.column("phenotype")));
        Gate g;
        g.channel = row.at(static_cast<std::size_t>(t.column("channel")));
        g.threshold = std::stod(row.at(static_cast<std::size_t>(t.column("threshold"))));
        g.positive = row.at(static_cast<std::size_t>(t.column("positive"))) == "1" ||
                     row.at(static_cast<std::size_t>(t.column("positive"))) == "true";
        if (pheno != current || rules.empty()) {
            rules.push_back({ pheno, {} });
            current = pheno;
        }
        rules.back().gates.push_back(g);
    }
    return rules;
}

std::vector<std::string> Phenotyping::assign(const Csv::Table& table, const std::vector<Rule>& rules) {
    std::vector<std::string> out;
    out.reserve(table.rows.size());
    for (std::size_t ri = 0; ri < table.rows.size(); ++ri) {
        const auto& row = table.rows[ri];
        std::string assigned = "unassigned";
        for (const auto& rule : rules) {
            bool ok = true;
            for (const auto& g : rule.gates) {
                double v = 0.0;
                try { v = std::stod(table.cell(ri, g.channel + "_cell")); }
                catch (...) {
                    try { v = std::stod(row.at(static_cast<std::size_t>(table.column(g.channel)))); }
                    catch (...) { ok = false; break; }
                }
                const bool pos = v > g.threshold;
                if (pos != g.positive) { ok = false; break; }
            }
            if (ok) { assigned = rule.phenotype; break; }
        }
        out.push_back(assigned);
    }
    return out;
}

void Phenotyping::writeCsv(const std::string& path, const Csv::Table& table,
                           const std::vector<std::string>& phenotypes) {
    std::vector<CsvRow> rows;
    CsvRow header = table.header;
    header.push_back("phenotype");
    rows.push_back(header);
    for (std::size_t i = 0; i < table.rows.size(); ++i) {
        CsvRow row = table.rows[i];
        row.push_back(i < phenotypes.size() ? phenotypes[i] : "unassigned");
        rows.push_back(std::move(row));
    }
    Csv::write(path, rows);
}

} // namespace ict
