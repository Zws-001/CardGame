# Core integration

This checkout layers the local `core-0.4` / `map-0.9` random-card-reward build over main at `7cda695`, which includes network branch `96c0c04`.

- Pass a default-constructed `NetworkBattleBackend` as the fourth argument to `NetworkHost`. Successful battle starts choose a fresh seed, available through `lastBattleSeed()`. Pass an explicit seed for a deterministic test or replay. Use `relay-yard` for `START_BATTLE_REQ.encounterId`.
- The room currently accepts `ironclad` and `silent`. The adapter keeps those wire IDs and maps them to the existing first and second prototype loadouts. The room supplies authenticated player IDs and nicknames.
- The network dispatcher owns request deduplication and routing. The adapter calls `BattleEngine` and projects one snapshot and filtered event list per viewer. The independent `HostBattleSession` remains available to standalone Core tests.
- Gameplay is loaded from `data/cardgame.json`. The JSON used in this adapter is network output. Frontend wiring and formal gameplay data remain separate.

```cpp
auto battle = std::make_shared<NetworkBattleBackend>();
auto host = std::make_shared<NetworkHost>(io, std::move(room), callback, battle);
```

`CoreNetworkFlowTest` includes a host and guest connected through loopback TCP with the actual backend. The existing fixture flows remain registered.

