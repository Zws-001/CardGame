#pragma once

#include <filesystem>
#include <functional>
#include <vector>
#include <nlohmann/json.hpp>

namespace cardgame::replay {
class CooperativeHistory {
public:
    using Json = nlohmann::json;
    // The local host chooses a viewer. The file itself contains both players' actions.
    using Observer = std::function<void(const Json& chapter, const Json& battle, const Json& events)>;

    using StepObserver = std::function<void(const Json& chapter, const Json& battle, const Json& events, const Json& action)>;
    void playSteps(const std::string& id, std::uint32_t viewer, const StepObserver&) const;

    explicit CooperativeHistory(std::filesystem::path directory) : directory_(std::move(directory)) {}
    std::string save(const Json& recording, const Json& finalChapter) const;
    std::vector<Json> list() const;
    void rename(const std::string& id, const std::string& name) const;
    void play(const std::string& id, std::uint32_t viewer, const Observer& observer = {}) const;

private:
    std::filesystem::path entry(const std::string& id) const;
    std::filesystem::path directory_;
};
}
