#pragma once

#include "common/BattleContracts.h"
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace cardgame::replay {

enum class Failure { None, VersionMismatch, InitializationMismatch,
                     CommandRejected, RevisionMismatch, StateMismatch };

struct CheckResult {
    Failure failure;
    std::size_t verifiedSteps;
};

// Use the types in the project's shared battle headers as template arguments.
template<class BattleConfig, class PlayCardCommand, class EndTurnCommand>
class BattleReplay {
public:
    using Action = std::variant<PlayCardCommand, EndTurnCommand, std::string, PotionCommand>;

    struct Step {
        Action action;
        std::uint64_t revision;
        std::string stateDigest;
    };

    BattleReplay(BattleConfig config, std::string rulesVersion,
                 std::string contentVersion, std::uint64_t initialRevision,
                 std::string initialDigest)
        : config_(std::move(config)), rulesVersion_(std::move(rulesVersion)),
          contentVersion_(std::move(contentVersion)), initialRevision_(initialRevision),
          initialDigest_(std::move(initialDigest)) {}

    template<class CommandResult>
    bool record(const PlayCardCommand& command, const CommandResult& result,
                std::string digest) {
        if (!result.success) return false;
        append(command, result.revision, std::move(digest));
        return true;
    }

    template<class CommandResult>
    bool record(const EndTurnCommand& command, const CommandResult& result,
                std::string digest) {
        if (!result.success) return false;
        append(command, result.revision, std::move(digest));
        return true;
    }

    template<class CommandResult>
    bool record(const PotionCommand& command, const CommandResult& result, std::string digest) {
        if (!result.success) return false;
        append(command,result.revision,std::move(digest));
        return true;
    }

    void recordAbort(std::string reason, std::uint64_t revision, std::string digest) {
        append(std::move(reason), revision, std::move(digest));
        aborted_ = true;
    }

    const BattleConfig& config() const { return config_; }
    const std::vector<Step>& steps() const { return steps_; }

    // Pass a fresh engine. Digest must read canonical authoritative state.
    template<class Engine, class Digest>
    CheckResult verify(Engine& engine, const std::string& rulesVersion,
                       const std::string& contentVersion, Digest digest) const {
        if (rulesVersion != rulesVersion_ || contentVersion != contentVersion_)
            return {Failure::VersionMismatch, 0};

        engine.initialize(config_);
        if (engine.getRevision() != initialRevision_ || digest(engine) != initialDigest_)
            return {Failure::InitializationMismatch, 0};

        std::size_t verified = 0;
        for (const auto& step : steps_) {
            if (!apply(engine, step.action))
                return {Failure::CommandRejected, verified};
            if (engine.getRevision() != step.revision)
                return {Failure::RevisionMismatch, verified};
            if (digest(engine) != step.stateDigest)
                return {Failure::StateMismatch, verified};
            ++verified;
        }
        return {Failure::None, verified};
    }

private:
    void append(Action action, std::uint64_t revision, std::string digest) {
        if (aborted_)
            throw std::logic_error("Cannot record another action after abort");
        steps_.push_back({std::move(action), revision, std::move(digest)});
    }

    template<class Engine>
    static bool apply(Engine& engine, const Action& action) {
        if (const auto* command = std::get_if<PlayCardCommand>(&action))
            return engine.playCard(*command).success;
        if (const auto* command = std::get_if<EndTurnCommand>(&action))
            return engine.endTurn(*command).success;
        if (const auto* command=std::get_if<PotionCommand>(&action))
            return engine.usePotion(*command).success;
        engine.abortBattle(std::get<std::string>(action));
        return true;
    }

    BattleConfig config_;
    std::string rulesVersion_;
    std::string contentVersion_;
    std::uint64_t initialRevision_;
    std::string initialDigest_;
    std::vector<Step> steps_;
    bool aborted_ = false;
};

} // namespace cardgame::replay
