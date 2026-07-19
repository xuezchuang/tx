# AGENTS.md

## Project Direction

- This workspace is the Unreal Engine client project at `D:\ue\tx`.
- The MMO server project is `https://github.com/xuezchuang/server_mmorpg.git`.
- The finished server is intended to run on the user's NAS and act as the authoritative MMO backend for this UE project.
- Treat the NAS as the deployment target, not as a place for experimental client code. Keep the UE client and server repo separate unless the user explicitly asks to vendor or mirror files.

## Current UE Layout

- `Source/GameProtocol`: shared gameplay types and protocol-facing structs. Keep network DTOs, message ids, enum definitions, and schema-adjacent declarations here when the UE client needs them.
- `Source/GameCore`: gameplay systems that should stay usable without transport details, such as attributes, combat, inventory, equipment, quests, monsters, config loading, and saves.
- `Source/GameClient`: UE-only presentation, input, HUD, player controller, and client-side connection glue.
- `Config/GameData`: JSON gameplay config currently used by the UE side. The MMO server should either read the same data shape or generate a matching server copy so combat, item, monster, skill, and quest rules do not drift.

## Source Art Organization

- Keep editable/original art under `SourceArt`; do not leave project resources scattered under `photo`, temporary folders, or unrelated feature directories.
- Keep source art separate from imported Unreal assets. Import finalized UI assets into the matching hierarchy under `Content/GameClient/UI`.
- Store skill UI source art under `SourceArt/UI/Skills/<Faction>/<SkillSchool>/`. Use `Icons` for individual skill icons and `References` for screenshots or layout references.
- Use stable descriptive filenames with a two-digit display/order prefix instead of temporary names such as `2-1.png`.
- The current Yijian faction (`奕剑`) skill-school folders are:
  - `SourceArt/UI/Skills/Yijian/Yujianshu`: 御剑术; the current seven icons belong here.
  - `SourceArt/UI/Skills/Yijian/TianhuiYunwujian`: 天回云舞剑; place future supplied icons here.
  - `SourceArt/UI/Skills/Yijian/XianxinYijianjue`: 仙心奕剑诀; place future supplied icons here.
- When new faction or skill-school art is supplied, extend the same hierarchy rather than creating another top-level resource folder.

## Blueprint Editing and Native MCP

- Any change to an Unreal Engine Blueprint asset must be performed through the native Unreal Engine MCP connected to the running editor.
- Do not modify Blueprints by directly editing `.uasset` files, by using filesystem or binary patching, by substituting another MCP, or by using editor scripts, Python, commandlets, UI automation, or generated replacement assets as a workaround.
- Before starting a Blueprint change, verify that the native MCP is connected and that the required Blueprint operations are available.
- If the native MCP is disconnected, unavailable, missing a required operation, or returns a connection/tool error, notify the user immediately and stop the Blueprint-changing portion of the task. Do not silently retry through a different mechanism or claim the change was completed.
- If the native MCP fails after partial work, report exactly which Blueprint changes were confirmed and which remain incomplete before waiting for the user to restore the connection or provide direction.
- Read-only inspection through other tools is allowed when useful, but it must not mutate, resave, compile, or replace a Blueprint asset.

## Server Ownership Rules

- `server_mmorpg` is the authoritative server. It owns account/session state, character persistence, combat validation, inventory changes, quest progress, monster spawning, drops, and anti-cheat checks.
- The UE client may predict or animate, but final gameplay state must come from the server.
- Do not trust client-submitted damage, item rewards, quest completion, currency, experience, or position corrections without server validation.
- Prefer explicit request/response and event messages over ad hoc strings. Version protocol messages so old packaged clients fail gracefully.
- Keep protocol fields compatible with `Source/GameProtocol/RPGTypes.h` unless intentionally migrating both client and server.

## Connection Plan

- Local server repo location: keep `server_mmorpg` outside this UE client folder at `D:\ue\server_mmorpg`.
- UE client connection code should live under `Source/GameClient`, preferably a small network subsystem/client wrapper, while shared message definitions stay in `GameProtocol`.
- Endpoint config should be data-driven, not hard-coded. Use project config, command line, or environment variables.
- Implemented environment overrides:
  - `MMO_SERVER_HOST`: local development or an SSH tunnel can use `127.0.0.1`; NAS/LAN deployment should use the reachable NAS address.
  - `MMO_LOGIN_PORT`: LoginServer TCP port.
  - `MMO_GATE_PORT`: GateServer TCP port.
  - `MMO_LEGACY_SAFE_CODE`: required only for the legacy security handshake; supply it at runtime and never commit it to config or source.
- Implemented UE config section:

```ini
[/Script/GameClient.MMOClientSettings]
ServerHost=snowsome.com
LoginPort=15000
GatePort=14060
LegacyInitialRCode=130
LegacyProtocolVersion=20180408
```

## Authoritative Linux Server Record

These values identify the currently running authoritative `server_mmorpg` instance.

- SSH command/alias: `ssh nas-com`
- SSH endpoint: `root@snowsome.com:22340`
- Remote hostname: `snow2`
- Server deploy path: `/root/server_mmorpg`
- Server repository: `https://github.com/xuezchuang/server_mmorpg.git`
- Systemd unit: `server_mmorpg.service`; it is enabled and active. The unit runs `/usr/bin/env bash /root/server_mmorpg/restart.sh` with `/root/server_mmorpg` as its working directory.
- `/root/server_mmorpg` is a deployed source/build tree without Git metadata. Do not assume `git pull` works there; compare and synchronize from the local Git working copy, preserve runtime configuration/logs and the deployment-specific `restart.sh`, and restart the service only after build and compatibility checks pass.
- Active server process ports: DB `11000`, Center `12000`, Game `13000`, Gate TCP `14060`, Login `15000`.
- Public TCP reachability from the development machine was verified for `snowsome.com:14060` and `snowsome.com:15000` on 2026-07-10.
- Active runtime settings come from `bin/config/*.conf`. In particular, `bin/config/config_login.conf` sets Login `15000`; older `bin/login_config/config_server.xml` copies still say `15001` and must not be treated as runtime truth.
- Database/storage path: MySQL on the server at `127.0.0.1:3306`; data is owned by the server's MySQL service.
- WSL host `home` and the Alibaba Cloud ECS may contain old source or deployment copies, but they are not the active authoritative runtime. Do not deploy there unless the user explicitly changes the target.
- Backup path/schedule: TODO

## Network Reference

- `D:\ue\MMOARPG\Plugins` is the approved reference implementation for UE network communication. Its TCP path was previously tested and should be reused where it is sound.
- Reuse the proven connection, receive/send, framing, heartbeat, and UE integration pieces selectively; inspect and adapt them instead of copying the unfinished plugin wholesale.
- The authoritative server source controls packet framing, message ids, enum values, field types, serialization, and validation. Reference-plugin protocol structs must be changed to match the server, never treated as a second source of truth.
- After importing or changing network code, re-verify TCP connect, partial/sticky packet handling, reconnect, heartbeat, and at least one request/response round trip against the active server.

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

- Work on the server in `D:\ue\server_mmorpg` (then synchronize it to `/root/server_mmorpg` on `nas-com`) and on UE client integration in this repo.
- Treat gameplay data, network contracts, and persisted fields as cross-repository changes. A change to message ids, packet layouts, enum values, DTO fields, serialization, database fields, or shared gameplay config must update the server and UE client in the same task.
- Do not mark a cross-repository change complete after changing only one side. Verify the server build/tests, UE build/tests, and an actual compatibility round trip before deployment.
- Keep `Config/GameData` and the server's corresponding config/schema synchronized whenever either side changes; prefer a generator or shared schema once the format stabilizes.
- When adding a new gameplay feature, update in this order:
  1. Shared protocol/schema.
  2. Authoritative server logic and persistence.
  3. UE client request/event handling.
  4. UI/animation feedback.
  5. Integration test or manual connection checklist.
- Before marking NAS deployment done, verify:
  - server starts after NAS reboot or service restart;
  - health endpoint responds from LAN;
  - UE editor can connect to the NAS endpoint;
  - at least login/session, character load, movement/position sync, combat, inventory, and quest state round-trip correctly;
  - logs and save data persist outside the container/application binary directory.

## Open Questions For The User

- Should the currently reachable public Gate/Login ports remain public, or be restricted before real accounts are used?
- Is UDP/KCP required in the first client milestone, or should the first integration use GateServer TCP only?
- What backup path and schedule should protect the server database and character data?
