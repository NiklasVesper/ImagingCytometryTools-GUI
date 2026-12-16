#pragma once
#include <string>
#include <vector>

namespace ict {

using CsvRow = std::vector<std::string>;

// Simple CSV reader/writer (RFC-4180 style quoting, comma separator).
class Csv {
public:
    static std::vector<CsvRow> read(const std::string& path);
    static void write(const std::string& path, const std::vector<CsvRow>& rows);

    // Convenience: read a file with a header row into column-name -> index map.
    struct Table {
        CsvRow header;
        std::vector<CsvRow> rows;
        int column(const std::string& name) const;
        std::string cell(std::size_t row, const std::string& col) const;
    };
    static Table readTable(const std::string& path);
};

} // namespace ict
