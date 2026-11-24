#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cctype>
#include <utility>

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
        else if ((c == ',' || c == ';') && !inQuotes) {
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

std::pair<std::string, std::string> splitDataUrl(const std::string& dataUrl) {
    std::string format;
    std::string base64;

    // Expected pattern: data:image/<format>;base64,<data>
    const std::string prefix = "data:image/";
    const std::string separator = ";base64,";

    size_t formatStart = dataUrl.find(prefix);
    if (formatStart == std::string::npos) {
        return { "", "" };
    }
    formatStart += prefix.length();

    size_t formatEnd = dataUrl.find(separator, formatStart);
    if (formatEnd == std::string::npos) {
        return { "", "" };
    }

    format = dataUrl.substr(formatStart, formatEnd - formatStart);

    size_t dataStart = formatEnd + separator.length();
    base64 = dataUrl.substr(dataStart);

    return { format, base64 };
}

SetSystem<DrawableObject, TextObject>
readSetSystemCSV(const std::filesystem::path& path)
{
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open file");

    using SS = SetSystem<DrawableObject, TextObject>;
    SS sys;

    std::string line;

    if (!std::getline(in, line))
        throw std::runtime_error("Empty CSV");

    auto header = parseCsvRow(line);

    std::vector<typename SS::Set_handle> setHandles;

    for (size_t j = 1; j < header.size(); ++j) {
        setHandles.push_back(sys.addSet(std::make_shared<TextObject>(trim(header[j]), true)));
    }

    while (std::getline(in, line)) {
        if (line.empty()) continue;

        auto row = parseCsvRow(line);
        if (row.empty()) continue;

        std::string elementName = trim(row[0]);

        if (elementName.substr(0, 5) == "data:") {
            auto [format, base64] = splitDataUrl(elementName);
            sys.addElement(std::make_shared<Base64ImageObject>(base64, format));
        } else {
            sys.addElement(std::make_shared<TextObject>(elementName));
        }
        auto eh = sys.elementHandles().back();

        // memberships
        for (size_t j = 1; j < row.size() && j <= setHandles.size(); ++j) {
            if (!row[j].empty() && row[j][0] == '1') {
                sys.addElementToSet(eh, setHandles[j - 1]);
            }
        }
    }

    return sys;
}

SetSystem<DrawableObject, TextObject>
withSetLabels(const SetSystem<DrawableObject, TextObject>& ss)
{
    using SS = SetSystem<DrawableObject, TextObject>;
    SS result;

    std::vector<typename SS::Element_handle> elementHandles;
    for (const auto& elmnt : ss.elements()) {
        elementHandles.push_back(result.addElement(elmnt));
    }
    std::vector<typename SS::Set_handle> setHandles;
    for (const auto& set : ss.sets()) {
        setHandles.push_back(result.addSet(set));
    }
    for (const auto& eh : ss.elementHandles()) {
        for (const auto& sh : ss.setsOf(eh)) {
            result.addElementToSet(elementHandles[eh.index], setHandles[sh.index]);
        }
    }

    for (const auto& sh : setHandles) {
        auto label = result.addElement(std::make_shared<SetLabelObject>(sh->text()));
        result.addElementToSet(label, sh);
    }

    return result;
}

SetSystem<DrawableObject, TextObject>
readSetSystemCSVImages(const std::filesystem::path& path)
{
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open file");

    using SS = SetSystem<DrawableObject, TextObject>;
    SS sys;

    std::string line;

    if (!std::getline(in, line))
        throw std::runtime_error("Empty CSV");

    auto header = parseCsvRow(line);

    std::vector<typename SS::Set_handle> setHandles;

    for (size_t j = 1; j < header.size(); ++j) {
        setHandles.push_back(sys.addSet(std::make_shared<TextObject>(trim(header[j]))));
    }

    while (std::getline(in, line)) {
        if (line.empty()) continue;

        auto row = parseCsvRow(line);
        if (row.empty()) continue;

        std::string dataUrl = trim(row[0]);
        auto [format, base64] = splitDataUrl(dataUrl);
        auto eh = sys.addElement(std::make_shared<Base64ImageObject>(base64, format));

        for (size_t j = 1; j < row.size() && j <= setHandles.size(); ++j) {
            if (!row[j].empty() && row[j][0] == '1') {
                sys.addElementToSet(eh, setHandles[j - 1]);
            }
        }
    }

    return sys;
}
}