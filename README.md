# TX Fantasy RPG Demo

UE5.8 C++ single-player RPG foundation. The first stage keeps the game fully local, while the module boundaries and stable IDs leave room for a future MMO server.

## Modules

- `GameProtocol`: shared enums and data structs for configs, inventory, equipment, quests, saves, and future server DTOs.
- `GameCore`: gameplay systems: attributes, combat, skills, inventory, equipment, quests, NPC, monster AI, config, save, and debug commands.
- `GameClient`: player character, camera, Enhanced Input, controller, game mode, and placeholder HUD.

## MMO client business framework

The client now has a transport-independent business spine under
`Source/GameClient/MMO/Runtime` and `Source/GameClient/MMO/ViewModel`:

- `UMMOClientBusinessSubsystem`: session phases/epoch and same-phase context
  changes, feature lifecycle, coherent scoped resets, async operations, and
  timeout/cancel/error state;
- `UMMOClientCommandSubsystem`: typed command handlers for interchangeable
  online and standalone adapters;
- `UMMOClientEventRouterSubsystem`: epoch-checked event-to-reducer routing;
- `UMMOClientFeature`: configurable extension point with dependencies and
  Account/Character/World scope;
- `UMMOClientViewModel` and `UMMOClientViewModelSubsystem`: long-lived reactive
  UI models with load/error/pending-operation state.

Existing MMO intents now require a registered command handler. Local validation
can no longer return success while silently dropping the request. See
[`Docs/MMOClientBusinessFramework.md`](Docs/MMOClientBusinessFramework.md) for
the feature integration contract.

## Run

Open `tx.uproject` with `D:\ue\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe`.

The default map is UE's engine `OpenWorld` template. In local preview mode,
`ARPGGameMode` spawns:

- one player character
- one NPC offering `quest_kill_wolf_001`
- one quest monster using `monster_wolf_001`
- one animated Skeleton using `monster_skeleton_001`
- one animated Slime using `monster_slime_001`

The local preview monsters are removed automatically when an authoritative MMO
character/world state becomes active. Server-projected monsters remain owned by
the MMO presentation path.

The project enables UE5.8's experimental `MCPClientToolset` and `ToolsetRegistry` plugins so the editor can connect to configured MCP servers. The project also sets `t.MaxFPS=60` for game/editor startup.

## Controls

- `WASD`: move
- Mouse: look
- `Space`: jump
- `Left Shift`: sprint
- `Q`: qinggong placeholder dash
- Left mouse: basic attack
- `1`: 炫炎
- `2`: 听雨
- `3`: 流风
- `E`: interact with nearby NPC
- `P`: toggle the skill panel

## Debug Commands

- `rpg.AddExp 100`
- `rpg.AddItem item_potion_small 3`
- `rpg.SpawnMonster monster_skeleton_001`
- `rpg.CastSkill skill_tianhui_xuanyan`
- `rpg.CaptureHud`
- `rpg.Teleport X Y Z`
- `rpg.PrintAttributes`
- `rpg.PrintQuests`
- `rpg.PrintMonsterState`
- `rpg.ReloadConfig`
- `rpg.Save`
- `rpg.Load`
- `rpg.ClearSave`

## Skill Icons

Skill source images live in `D:\ueDemo\tx\photo`. They are imported into `/Game/Placeholder/SkillIcons` with `Tools/ImportSkillIcons.py`, and `Config/GameData/SkillConfig.json` stores each skill's `IconTexturePath`.

The bottom-center action bar shows slots `1` through `0`. The first three slots
use the configured skill icons and update their cooldown mask, remaining seconds,
resource availability, and ready-state border at runtime.
The HUD frame, skill icons, and imported monsters are explicitly included in the
project's cook directories so a packaged build does not depend on editor-only
asset discovery.

## Monster Assets

The project uses the CC0 Quaternius Animated Monster Pack for its first imported
monster set. Skeleton, Slime, Dragon, and Bat source FBX files and animations are
imported under `/Game/GameClient/Monsters/Quaternius`. Skeleton and Slime are
currently connected to the ground AI and combat loop; Dragon and Bat are retained
for the later flying-AI pass.

- Repeatable importer: `Tools/ImportQuaterniusMonsters.py`
- Bounds/asset verifier: `Tools/VerifyQuaterniusMonsterAssets.py`
- Source and license record: `Docs/ThirdPartyAssets/QuaterniusAnimatedMonsterPack.md`

## Verification

Build:

```powershell
& 'D:\ue\UE_5.8\Engine\Build\BatchFiles\Build.bat' txEditor Win64 Development -Project='D:\ueDemo\tx\tx.uproject' -WaitMutex
```

Headless startup smoke test:

```powershell
& 'D:\ue\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' 'D:\ueDemo\tx\tx.uproject' /Game/Maps/NewMap -game -NullRHI -ExecCmds='Quit' -unattended -nop4 -nosplash
```

## Current Limits

- The player/target unit frames use editable `WBP_PlayerStatusFrame` and
  `WBP_TargetStatusFrame` Widget Blueprints over one shared C++ logic class. The
  resource bars are assembled from native rounded UMG brushes and do not depend
  on a stretched full-frame texture. The skill action bar and skill panel are
  native UMG widgets.
- The `1/2/3` skill loop in this milestone is a verified Standalone/local-preview
  loop. In an authoritative NAS session the bar is deliberately disabled rather
  than predicting damage: the legacy server accepts a private `u8 skillindex`,
  while its current UE SkillBook projection exposes only numeric `SkillId` and no
  verified quick-slot mapping. That protocol projection must be added on both
  sides before online casting can be enabled safely.
- The editor and game default map is the project-owned `/Game/Maps/NewMap`.
- AI uses simple Tick/Timer logic, not Behavior Tree.
- Concrete login, character selection and gameplay protocol adapters are still
  pending server business definitions; their client lifecycle and extension
  points are in place.
