# SnowToolsets

`SnowToolsets` is an organizational folder for independent Unreal Editor plugins. It is not an umbrella plugin and does not run a second MCP server.

Each child directory owns one focused capability that supplements a gap in Unreal Engine's official Toolset Registry or Model Context Protocol plugins. Add a new sibling plugin only when a real unsupported domain appears; do not add empty placeholder plugins or a shared core module preemptively.

## Current plugins

- `SnowUMGToolset`: offscreen Widget Blueprint Designer preview rendering and PNG export. It registers:
  - `SnowUMGToolset.SnowUMGTools.RenderWidgetBlueprintPreview` for structured Toolset Registry calls.
  - `snow_render_widget_blueprint_preview` on the same official MCP server when the caller needs a native MCP image content block.

## Conventions

- Name domain plugins `Snow<Domain>Toolset` and keep their modules editor-only unless runtime behavior is explicitly required.
- Prefer a Toolset Registry function for ordinary JSON-compatible operations.
- Register a direct `IModelContextProtocolTool` only when the official Toolset adapter cannot represent the required result, such as image content.
- Keep Blueprint asset changes on the repository's native Unreal MCP path. Toolsets must not patch `.uasset` files or introduce alternate Blueprint mutation routes.
- Put generated files below the project `Saved` directory unless a future tool has an explicit, reviewed reason to write elsewhere.
