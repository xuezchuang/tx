# AGENTS.md

## Project Direction

- This workspace is the Unreal Engine client project at `D:\ueDemo\tx`.
- The MMO server project is `https://github.com/xuezchuang/server_mmorpg.git`.
- The finished server is intended to run on the user's NAS and act as the authoritative MMO backend for this UE project.
- Treat the NAS as the deployment target, not as a place for experimental client code. Keep the UE client and server repo separate unless the user explicitly asks to vendor or mirror files.

## Current UE Layout

- `Source/GameProtocol`: shared gameplay types and protocol-facing structs. Keep network DTOs, message ids, enum definitions, and schema-adjacent declarations here when the UE client needs them.
- `Source/GameCore`: gameplay systems that should stay usable without transport details, such as attributes, combat, inventory, equipment, quests, monsters, config loading, and saves.
- `Source/GameClient`: UE-only presentation, input, HUD, player controller, and client-side connection glue.
- `Config/GameData`: JSON gameplay config currently used by the UE side. The MMO server should either read the same data shape or generate a matching server copy so combat, item, monster, skill, and quest rules do not drift.

## Server Ownership Rules

- `server_mmorpg` is the authoritative server. It owns account/session state, character persistence, combat validation, inventory changes, quest progress, monster spawning, drops, and anti-cheat checks.
- The UE client may predict or animate, but final gameplay state must come from the server.
- Do not trust client-submitted damage, item rewards, quest completion, currency, experience, or position corrections without server validation.
- Prefer explicit request/response and event messages over ad hoc strings. Version protocol messages so old packaged clients fail gracefully.
- Keep protocol fields compatible with `Source/GameProtocol/RPGTypes.h` unless intentionally migrating both client and server.

## Connection Plan

- Local server repo location: clone or keep `server_mmorpg` outside this UE client folder, for example `D:\ueDemo\server_mmorpg`.
- UE client connection code should live under `Source/GameClient`, preferably a small network subsystem/client wrapper, while shared message definitions stay in `GameProtocol`.
- Endpoint config should be data-driven, not hard-coded. Use project config, command line, or environment variables.
- Recommended config keys:
  - `MMO_SERVER_HOST`: local dev can be `127.0.0.1`; NAS/LAN deployment should use the NAS LAN IP or DNS name.
  - `MMO_SERVER_PORT`: gameplay gateway port.
  - `MMO_HTTP_PORT`: optional login, health, or admin HTTP port.
  - `MMO_USE_TLS`: enable for public internet exposure; LAN-only dev can be false.
- Recommended UE config section once implemented:

```ini
[/Script/GameClient.MMOClientSettings]
ServerHost=127.0.0.1
ServerPort=7777
HttpPort=8080
bUseTLS=false
```

## NAS Deployment Record

These values are from the local SSH config entry `nas_direct`.

- NAS host/IP: `192.168.30.101`
- NAS SSH user: `root`
- NAS SSH alias: `nas_direct`
- NAS deploy path: `/root/server_mmorpg`
- Server repo on NAS: `https://github.com/xuezchuang/server_mmorpg.git`
- Runtime style: current repo uses native Linux CMake binaries plus `restart.sh`; add a systemd unit once startup is stable.
- Public/LAN game endpoint: `192.168.30.101:14060` for GateServer TCP, plus `192.168.30.101:14100` if UDP/KCP gateway is enabled.
- Public/LAN login endpoint: `192.168.30.101:15000` or `192.168.30.101:15001`, depending on which login config the UE client implements.
- Internal service ports: DB `11000`, Center `12000`, Game `13000`, Gate `14060`, UDP gate `14100`, Login `15000`/`15001`.
- Database/storage path: MySQL on NAS localhost `127.0.0.1:3306`; data is owned by the NAS MySQL service.
- Backup path/schedule: TODO

## Server Implementation Expectations

- Provide a single gateway entry for UE clients, plus health checks for deployment verification.
- Bind to `0.0.0.0` inside NAS/container runtime; expose only the required mapped ports.
- Store secrets in environment variables or NAS secret/config management. Never commit `.env`, passwords, tokens, private IP notes, or SSH keys.
- Add graceful shutdown so character state and world snapshots are flushed before the NAS stops or restarts the service.
- Add structured logs with session id, account id, character id, map/world id, and request id where useful.
- Add persistence migrations or clearly versioned storage files before storing live character data.
- Keep server simulation authoritative and deterministic enough for debugging: fixed tick where practical, server timestamps on state changes, and reproducible combat calculations.
- Add admin/debug commands carefully. They must be gated and disabled or authenticated outside local development.

## Development Workflow

- Work on the server in the `server_mmorpg` repo and on UE client integration in this repo.
- When adding a new gameplay feature, update in this order:
  1. Shared protocol/schema.
  2. Authoritative server logic and persistence.
  3. UE client request/event handling.
  4. UI/animation feedback.
  5. Integration test or manual connection checklist.
- Keep `Config/GameData` and server config synchronized. If duplication becomes painful, create a generator instead of maintaining two hand-edited copies.
- Before marking NAS deployment done, verify:
  - server starts after NAS reboot or service restart;
  - health endpoint responds from LAN;
  - UE editor can connect to the NAS endpoint;
  - at least login/session, character load, movement/position sync, combat, inventory, and quest state round-trip correctly;
  - logs and save data persist outside the container/application binary directory.

## Open Questions For The User

- What is the NAS LAN IP or DNS name?
- What SSH user and deployment path should be used?
- Should the server be LAN-only or reachable over the public internet?
- What protocol does `server_mmorpg` already use or prefer: TCP, WebSocket, UDP, HTTP, or a mix?
- What database/storage should run on the NAS?
