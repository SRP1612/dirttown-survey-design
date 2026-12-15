#pragma once
#include <sstream>
#include <string>

namespace colour_locks {
inline std::string Serialize(unsigned mask) {
    std::string out = "locks-v1\n";
    for (int i = 0; i < 8; ++i) if (mask & (1u << i)) out += std::to_string(i) + "\n";
    return out;
}
inline unsigned Parse(const std::string& text) {
    std::istringstream in(text); std::string line;
    if (!std::getline(in, line)) return 0;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != "locks-v1") return 0;
    unsigned mask = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() == 1 && line[0] >= '0' && line[0] <= '7') mask |= 1u << (line[0] - '0');
    }
    return mask;
}
}
