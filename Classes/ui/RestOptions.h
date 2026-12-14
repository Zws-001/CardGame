#pragma once

#include <algorithm>
#include <string>
#include <vector>

namespace frontend {
inline bool hasHatchRelic(const std::vector<std::string>& relicIds) {
    return std::any_of(relicIds.begin(), relicIds.end(), [](const std::string& id) {
        return id.find("egg") != std::string::npos || id.find("hatch") != std::string::npos;
    });
}
}
