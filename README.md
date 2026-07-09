# TX Fantasy RPG Demo

UE5.8 C++ single-player RPG foundation. The first stage keeps the game fully local, while the module boundaries and stable IDs leave room for a future MMO server.

## Modules

- `GameProtocol`: shared enums and data structs for configs, inventory, equipment, quests, saves, and future server DTOs.
- `GameCore`: gameplay systems: attributes, combat, skills, inventory, equipment, quests, NPC, monster AI, config, save, and debug commands.
- `GameClient`: player character, camera, Enhanced Input, controller, game mode, and placeholder HUD.

## Run

Open `tx.uproject` with `D:\ue\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe`.

The default map is UE's engine `OpenWorld` template. `ARPGGameMode` spawns:

- one player character
- one NPC offering `quest_kill_wolf_001`
- one monster using `monster_wolf_001`

The player and NPC use UE's built-in tutorial character mesh from `/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP`. The monster uses the engine `Sphere` basic shape as a clear placeholder.

The project enables UE5.8's experimental `MCPClientToolset` and `ToolsetRegistry` plugins so the editor can connect to configured MCP servers. The project also sets `t.MaxFPS=60` for game/editor startup.

## Controls

- `WASD`: move
- Mouse: look
- `Space`: jump
- `Left Shift`: sprint
- `Q`: qinggong placeholder dash
- Left mouse: basic attack
- `1`: 三阳真火诀
- `2`: 道生火
- `3`: 仙心弈剑诀
- `E`: interact with nearby NPC
- `P`: toggle the skill panel

## Debug Commands

- `rpg.AddExp 100`
- `rpg.AddItem item_potion_small 3`
- `rpg.SpawnMonster monster_wolf_001`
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

## Verification

Build:

```powershell
& 'D:\ue\UE_5.8\Engine\Build\BatchFiles\Build.bat' txEditor Win64 Development -Project='D:\ueDemo\tx\tx.uproject' -WaitMutex
```

Headless startup smoke test:

```powershell
& 'D:\ue\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' 'D:\ueDemo\tx\tx.uproject' /Engine/Maps/Templates/OpenWorld -game -NullRHI -ExecCmds='Quit' -unattended -nop4 -nosplash
```

## Current Limits

- UI is a simple C++ HUD, not final UMG screens.
- Maps and art are placeholders; project-owned `.umap` files are still a next step.
- AI uses simple Tick/Timer logic, not Behavior Tree.
- MMO server, accounts, gateway, map server, combat server, and network authority are intentionally not implemented.
