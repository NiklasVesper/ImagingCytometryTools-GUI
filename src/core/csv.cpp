#include "csv.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace ict {

static std::vector<std::string> parseLine(const std::string& line) {
    std::vector<std::string> out;
    std::string field;
    bool inQuotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') { field += '"'; ++i; }
                else inQuotes = false;
            } else field += c;
        } else {
            if (c == '"') inQuotes = true;
            else if (c == ',') { out.push_back(field); field.clear(); }
            else field += c;
        }
    }
    out.push_back(field);
    return out;
}

std::vector<CsvRow> Csv::read(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Csv::read: cannot open " + path);
    std::vector<CsvRow> rows;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        rows.push_back(parseLine(line));
    }
    return rows;
}

static std::string quote(const std::string& f) {
    if (f.find_first_of(",\"\n\r") == std::string::npos) return f;
    std::string out = "\"";
    for (char c : f) { if (c == '"') out += "\"\""; else out += c; }
    out += '"';
    return out;
}

void Csv::write(const std::string& path, const std::vector<CsvRow>& rows) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("Csv::write: cannot open " + path);
    for (const auto& row : rows) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (i) out << ',';
            out << quote(row[i]);
        }
        out << '\n';
    }
}

int Csv::Table::column(const std::string& name) const {
    for (std::size_t i = 0; i < header.size(); ++i)
        if (header[i] == name) return static_cast<int>(i);
    throw std::runtime_error("Csv::Table: no column '" + name + "'");
}

std::string Csv::Table::cell(std::size_t row, const std::string& col) const {
    const int c = column(col);
    return rows.at(row).at(static_cast<std::size_t>(c));
}

Csv::Table Csv::readTable(const std::string& path) {
    auto rows = read(path);
    if (rows.empty()) throw std::runtime_error("Csv::readTable: empty file " + path);
    Table t;
    t.header = rows.front();
    t.rows.assign(rows.begin() + 1, rows.end());
    return t;
}

} // namespace ict
