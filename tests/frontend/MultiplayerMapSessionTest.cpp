#include <cassert>

#include "ui/BattleRoomInfo.h"
#include "ui/demo/MultiplayerMapSession.h"

int main() {
    using frontend::ui::battleRoomPresentation;
    using frontend::ui::demo::MultiplayerMapSession;
    using frontend::ui::demo::MapNodeType;

    assert(battleRoomPresentation(MapNodeType::Battle).assetId ==
           "map_monster");
    assert(battleRoomPresentation(MapNodeType::Elite).assetId ==
           "map_elite");
    assert(battleRoomPresentation(MapNodeType::Boss).assetId ==
           "map_chest_boss");
    assert(battleRoomPresentation(MapNodeType::Rest).assetId ==
           "map_rest");
    assert(battleRoomPresentation(MapNodeType::Treasure).assetId ==
           "map_chest");
    assert(battleRoomPresentation(MapNodeType::Shop).assetId ==
           "map_shop");
    assert(battleRoomPresentation(MapNodeType::Unknown).assetId ==
           "map_unknown");

    auto& map = MultiplayerMapSession::instance();
    map.reset();
    assert(!map.hasStarted());

    map.beginRunAtStart();
    assert(map.hasStarted());
    assert(map.currentNodeId() == "node_1");
    assert(map.availableNodes().size() == 1);
    assert(map.availableNodes().front()->id == "node_2");

    assert(map.selectNodeForPlayer(0, "node_2"));
    assert(map.selectNodeForPlayer(1, "node_2"));
    assert(map.hasConsensus());
    assert(map.selectNode("node_2"));
    assert(map.findNode(map.currentNodeId())->type ==
           frontend::ui::demo::MapNodeType::Battle);
    assert(map.findNode(map.currentNodeId())->row == 1);

    map.completeCurrentNode();
    const auto branch = map.availableNodes();
    assert(branch.size() == 2);
    assert(map.isAvailable("node_3"));
    assert(map.isAvailable("node_4"));
    assert(map.findNode("node_3")->type ==
           frontend::ui::demo::MapNodeType::Battle);
    assert(map.findNode("node_4")->type ==
           frontend::ui::demo::MapNodeType::Unknown);

    assert(!map.hasConsensus());
    assert(map.selectNodeForPlayer(0, "node_3"));
    assert(!map.hasConsensus());
    assert(map.selectNodeForPlayer(1, "node_3"));
    assert(map.hasConsensus());
    assert(map.consensusNodeId() == "node_3");

    assert(!map.selectNode("node_5"));
    assert(map.selectNode("node_3"));
    assert(map.currentNodeId() == "node_3");
    assert(map.availableNodes().empty());

    map.completeCurrentNode();
    const auto next = map.availableNodes();
    assert(next.size() == 1);
    assert(next.front()->id == "node_5");
    return 0;
}
