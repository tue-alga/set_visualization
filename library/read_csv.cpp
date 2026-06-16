#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cctype>

#include "read_csv.h"

namespace cartocrow::set_visualization {
static std::vector<std::string> parseCsvRow(const std::string& line) {
    std::vector<std::string> result;
    std::string cur;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];

        if (c == '"') {
            inQuotes = !inQuotes;
        }
        else if (c == ',' && !inQuotes) {
            result.push_back(cur);
            cur.clear();
        }
        else {
            cur += c;
        }
    }
    result.push_back(cur);

    return result;
}

static std::string trim(std::string s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

SetSystem<TextObject, TextObject>
readSetSystemCSV(const std::filesystem::path& path)
{
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open file");

    SetSystem<TextObject, TextObject> sys;

    std::string line;

    if (!std::getline(in, line))
        throw std::runtime_error("Empty CSV");

    auto header = parseCsvRow(line);

    std::vector<size_t> setHandles;

    for (size_t j = 1; j < header.size(); ++j) {
        setHandles.push_back(sys.addSet({ trim(header[j]) }));
    }

    while (std::getline(in, line)) {
        if (line.empty()) continue;

        auto row = parseCsvRow(line);
        if (row.empty()) continue;

        std::string elementName = trim(row[0]);
        auto eh = sys.addElement({ elementName });

        // memberships
        for (size_t j = 1; j < row.size() && j <= setHandles.size(); ++j) {
            if (!row[j].empty() && row[j][0] == '1') {
                sys.addElementToSet(eh, setHandles[j - 1]);
            }
        }
    }

    return sys;
}
}