#pragma once

#include <array>
#include <string>
#include <vector>

namespace frontend::ui::demo {

enum class MapNodeType {
    Start,
    Battle,
    Elite,
    Shop,
    Unknown,
    Rest,
    Treasure,
    Boss,
};

struct MapNodeData {
    std::string id;
    std::string name;
    MapNodeType type = MapNodeType::Battle;
    int row = 0;
    int column = 0;
    std::vector<std::string> nextNodeIds;
};

class MultiplayerMapSession {
public:
    static MultiplayerMapSession& instance();

    void reset();
    void beginRunAtStart();
    void beginRunAtFirstBattle();
    void completeCurrentNode();
    bool selectNode(const std::string& nodeId);
    bool selectNodeForPlayer(int playerIndex, const std::string& nodeId);
    void clearPlayerSelections();

    bool hasStarted() const;
    bool hasConsensus() const;
    bool isCompleted(const std::string& nodeId) const;
    bool isAvailable(const std::string& nodeId) const;
    const std::string& currentNodeId() const;
    const std::string& consensusNodeId() const;
    const std::string& selectionForPlayer(int playerIndex) const;
    const std::vector<MapNodeData>& nodes() const;
    const MapNodeData* findNode(const std::string& nodeId) const;
    std::vector<const MapNodeData*> availableNodes() const;

private:
    MultiplayerMapSession();
    void completeNode(const std::string& nodeId);

    bool started_ = false;
    std::string currentNodeId_;
    std::vector<std::string> completedNodeIds_;
    std::array<std::string, 2> playerSelections_;
    std::vector<MapNodeData> nodes_;
};

}  // namespace frontend::ui::demo
