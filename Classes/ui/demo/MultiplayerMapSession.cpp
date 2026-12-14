#include "ui/demo/MultiplayerMapSession.h"

#include <algorithm>

namespace frontend::ui::demo {

MultiplayerMapSession& MultiplayerMapSession::instance() {
    static MultiplayerMapSession session;
    return session;
}

MultiplayerMapSession::MultiplayerMapSession()
    : nodes_{
          {"node_1", "起点", MapNodeType::Start, 0, 3, {"node_2"}},
          {"node_2", "普通战斗", MapNodeType::Battle, 1, 3, {"node_3", "node_4"}},
          {"node_3", "普通战斗", MapNodeType::Battle, 2, 2, {"node_5"}},
          {"node_4", "未知事件", MapNodeType::Unknown, 2, 4, {"node_6"}},
          {"node_5", "营火", MapNodeType::Rest, 3, 2, {"node_7"}},
          {"node_6", "宝箱", MapNodeType::Treasure, 3, 4, {"node_7"}},
          {"node_7", "Boss", MapNodeType::Boss, 4, 3, {}},
      } {}

void MultiplayerMapSession::reset() {
    started_ = false;
    currentNodeId_.clear();
    completedNodeIds_.clear();
    playerSelections_.fill("");
}

void MultiplayerMapSession::beginRunAtStart() {
    if (!started_) {
        reset();
        started_ = true;
    }
    currentNodeId_ = "node_1";
    completeNode("node_1");
    clearPlayerSelections();
}

void MultiplayerMapSession::beginRunAtFirstBattle() {
    if (!started_) {
        reset();
        started_ = true;
        completeNode("node_1");
    }
    currentNodeId_ = "node_2";
}

void MultiplayerMapSession::completeCurrentNode() {
    if (started_ && !currentNodeId_.empty()) {
        completeNode(currentNodeId_);
        clearPlayerSelections();
    }
}

bool MultiplayerMapSession::selectNode(const std::string& nodeId) {
    if (!isAvailable(nodeId)) {
        return false;
    }
    currentNodeId_ = nodeId;
    clearPlayerSelections();
    return true;
}

bool MultiplayerMapSession::selectNodeForPlayer(
    int playerIndex,
    const std::string& nodeId) {
    if (playerIndex < 0 || playerIndex >= 2 || !isAvailable(nodeId)) {
        return false;
    }
    playerSelections_[static_cast<std::size_t>(playerIndex)] = nodeId;
    return true;
}

void MultiplayerMapSession::clearPlayerSelections() {
    playerSelections_.fill("");
}

bool MultiplayerMapSession::hasStarted() const {
    return started_;
}

bool MultiplayerMapSession::hasConsensus() const {
    return !playerSelections_[0].empty() &&
           playerSelections_[0] == playerSelections_[1] &&
           isAvailable(playerSelections_[0]);
}

bool MultiplayerMapSession::isCompleted(const std::string& nodeId) const {
    return std::find(
               completedNodeIds_.begin(), completedNodeIds_.end(), nodeId) !=
           completedNodeIds_.end();
}

bool MultiplayerMapSession::isAvailable(const std::string& nodeId) const {
    const MapNodeData* current = findNode(currentNodeId_);
    return current && isCompleted(currentNodeId_) &&
           std::find(
               current->nextNodeIds.begin(),
               current->nextNodeIds.end(),
               nodeId) != current->nextNodeIds.end();
}

const std::string& MultiplayerMapSession::currentNodeId() const {
    return currentNodeId_;
}

const std::string& MultiplayerMapSession::consensusNodeId() const {
    static const std::string empty;
    return hasConsensus() ? playerSelections_[0] : empty;
}

const std::string& MultiplayerMapSession::selectionForPlayer(
    int playerIndex) const {
    static const std::string empty;
    if (playerIndex < 0 || playerIndex >= 2) {
        return empty;
    }
    return playerSelections_[static_cast<std::size_t>(playerIndex)];
}

const std::vector<MapNodeData>& MultiplayerMapSession::nodes() const {
    return nodes_;
}

const MapNodeData* MultiplayerMapSession::findNode(
    const std::string& nodeId) const {
    auto node = std::find_if(
        nodes_.begin(), nodes_.end(), [&nodeId](const auto& item) {
            return item.id == nodeId;
        });
    return node == nodes_.end() ? nullptr : &*node;
}

std::vector<const MapNodeData*>
MultiplayerMapSession::availableNodes() const {
    const MapNodeData* current = findNode(currentNodeId_);
    std::vector<const MapNodeData*> result;
    if (!current || !isCompleted(currentNodeId_)) {
        return result;
    }
    for (const auto& nextId : current->nextNodeIds) {
        if (const auto* next = findNode(nextId)) {
            result.push_back(next);
        }
    }
    return result;
}

void MultiplayerMapSession::completeNode(const std::string& nodeId) {
    if (!isCompleted(nodeId)) {
        completedNodeIds_.push_back(nodeId);
    }
}

}  // namespace frontend::ui::demo
