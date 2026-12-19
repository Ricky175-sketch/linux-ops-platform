#include "collectors/ProcReader.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <system_error>

#include "util/FileUtil.hpp"

namespace lops::collectors {

ProcReader::ProcReader(std::string root) : root_(std::move(root)) {
    while (!root_.empty() && root_.back() == '/')
        root_.pop_back();
}

std::string ProcReader::path(std::string_view rel) const {
    std::string p = root_;
    p += '/';
    p += rel;
    return p;
}

bool ProcReader::read(std::string_view rel, std::string& out) const {
    return util::readFile(path(rel), out);
}

std::vector<int> ProcReader::listPids() const {
    std::vector<int> pids;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(root_, ec), end; !ec && it != end;
         it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (name.empty())
            continue;
        if (!std::all_of(name.begin(), name.end(),
                         [](unsigned char c) { return std::isdigit(c) != 0; }))
            continue;
        pids.push_back(std::atoi(name.c_str()));
    }
    std::sort(pids.begin(), pids.end());
    return pids;
}

std::unordered_map<std::string, std::uint64_t> parseKiloByteFile(const std::string& content) {
    std::unordered_map<std::string, std::uint64_t> result;
    std::size_t pos = 0;
    while (pos < content.size()) {
        std::size_t eol = content.find('\n', pos);
        if (eol == std::string::npos)
            eol = content.size();
        std::string_view line(content.data() + pos, eol - pos);
        pos = eol + 1;

        const std::size_t colon = line.find(':');
        if (colon == std::string_view::npos)
            continue;
        const std::string key(util::trim(line.substr(0, colon)));
        const auto fields = util::splitFields(line.substr(colon + 1));
        if (fields.empty())
            continue;

        std::uint64_t value = 0;
        try {
            value = std::stoull(std::string(fields[0]));
        } catch (const std::exception&) {
            continue;
        }
        // meminfo 中的单位是 kB，换算为字节
        result[key] = value * 1024;
    }
    return result;
}

}  // namespace lops::collectors
