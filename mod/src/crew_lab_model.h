#pragma once
#include "owners.h"
#include <array>
#include <cstdint>
#include <string>

// Development build only. No pointer to live game state crosses this boundary.
namespace crewlab {
struct Config {
    bool join = false, paused = false;
    int latencyMs = 0;
};
struct Controls {
    std::array<Config, 3> config{};
    bool overrideRules = false;
    owners::Table rules;
};
struct Design {
    uint64_t revision = 0, layout = 0, geometry = 0, ground = 0;
    double width = 0, bank = 0;
    std::string code;
};
struct Host {
    std::string status;
    Design design;
    owners::Table rules;
    std::string rulesSource = "Lab defaults";
};
struct Guest {
    std::string status = "Offline";
    bool connected = false, ready = false, hasRules = false, hasSurvey = false;
    Design design;
    owners::Table rules;
    uint64_t receivedBytes = 0;
};
}
