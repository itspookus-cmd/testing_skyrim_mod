# Architecture and integration boundaries

## Layout

```
[ top: identity / level / currency / menu tabs ]
[ weapons: primary / secondary / bow ]  [ live character ]  [ helmet / gauntlets / chest / boots / jewelry ]
[ item details / stats and compare tooltip ]             [ optional stats / carry weight ]
```

The central actor must be a **real game model**, not a screenshot or pre-render. Planned implementation tracks menu-open/close lifecycle, temporarily adjusts camera/player facing, and restores camera/controls on all exit paths (including loading screens and combat). Avoid spawning a clone in the first iteration.

## Modules (planned)

1. **Menu host:** opens/closes custom Scaleform SWF or controlled inventory replacement; focus, events, cursor/controller.
2. **Equipment bridge:** read-only item/equipment snapshots, typed slot schema, icon metadata.
3. **Player preview:** camera placement and optional studio treatment; first prototype may rely on Show Player In Inventory/Menu Studio compatibility.
4. **Equip actions:** staged only after reliable UI/snapshot iteration; verify slot restrictions, left/right hand, dual wield, shields, two-handed weapons, armor rings and enchanted variants.
5. **Settings/compatibility:** fallback when other UI mods hook InventoryMenu, no assumed ownership of SkyUI/other menu SWFs.

## Data contract sketch

```json
{
  "name": "Dragonborn",
  "level": 1,
  "carryWeight": { "current": 0, "max": 300 },
  "slots": {
    "primary": null, "secondary": null, "ranged": null,
    "head": null, "body": null, "hands": null, "feet": null,
    "ring": null, "amulet": null
  }
}
```

This is a proposed schema, not a supported runtime API.

## Risk register

- A live preview in an independent menu differs substantially from a HUD overlay. Confirm render/camera behavior in game before investing in art.
- Custom Scaleform SWFs and SkyUI inventory replacement can conflict with other SWF replacers.
- Game runtime changes break native hooks; use Address Library and test supported runtime versions.
- Menu Studio and Show Player In Inventory version compatibility is currently a moving target; pin a tested combination.
- Item icons require fallbacks for mod-added equipment; avoid embedding copyrighted Destiny art.


## Proven visual integration (December 2026 playtest)

User screenshots confirm a centered, live, armored player on a studio backdrop in InventoryMenu, with a different over-the-shoulder/quarter-turn shot in MagicMenu. This is existing Show Player In Inventory + Menu Studio behavior, **not yet Aether's custom UI**. The right-hand rotating armor/spell preview remains SkyUI's existing item model, and must be treated separately from the center character.

Upstream inspection: https://github.com/maartenharms/menu-studio
- README: Menu Studio supplies staged background and lighting on top of Show Player In Inventory (SPII), rather than owning the player camera.
- src/Studio.cpp: Scene::OnCamera() responds to FUCK::CameraEventListener; camera framing is handled externally.
- src/Settings.h: InventoryMenu and MagicMenu are independent scene keys, allowing per-menu studio enablement/config.
- src/SettingsUI.cpp: UI uses FUCK::DrawCameraSettings and references SPII's bShowInventory/bShowMagic controls.
- src/PublicApi.cpp: old shot/pan camera API calls are explicitly no-ops because SPII owns the camera.

**Implementation rule:** Do not force a new player yaw or override camera each inventory tick; don't assume the MagicMenu pose originates in Menu Studio. Preserve SPII's own per-menu camera pose unless verified otherwise. Prefer treating InventoryMenu and MagicMenu separately in UI layout. Avoid touching Menu Studio's background yaw: it rotates the background only, not necessarily the player. Protect screen-space layout with a generously centered character-safe region; do not attach UI to camera yaw. Any custom camera framing must be opt-in, event-driven and fully reversible on exit. Verify with screenshots against both menu types.

Reference URLs: https://github.com/maartenharms/menu-studio/blob/main/src/Studio.cpp and https://github.com/maartenharms/menu-studio/blob/main/src/PublicApi.cpp
