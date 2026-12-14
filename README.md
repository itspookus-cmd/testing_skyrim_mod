# Aether Inventory — Destiny-inspired Skyrim character screen

**Status:** prototype. In the inventory, a Menu Studio action toggles a Destiny-style *Character View*: the live player (Show Player In Inventory + Menu Studio) framed by rarity-coloured loadout tiles, stats, header and footer drawn through FLICK. Read-only so far: nothing is equipped from this view. See `docs/destiny-screen.md`.

A Skyrim Special Edition / Anniversary Edition experiment: an equipment screen with a centered live player, left-side weapon slots, right-side apparel slots, a subdued studio background, item inspection and controller-friendly navigation. Visual references are design inspiration; no Destiny assets are included.

## Technology choices

- **CommonLibSSE-NG + SKSE:** native bridge to player equipment, inventory, menu lifecycle, and gamepad input.
- **Skyrim Scaleform / SWF:** candidate shipping interface, preserving native UI navigation. A separate prototype may use ImGui through SKSE Menu Framework for fast iteration; it is not yet part of this build.
- **Show Player In Inventory:** investigate as the camera/character preview foundation; do not assume a stable public integration API.
- **Menu Studio:** investigate for key/fill/rim lighting and studio backdrop. Check compatibility with the installed version of Show Player In Inventory before enabling; recent releases include conflicting compatibility notices.
- **SkyUI and I4/I5:** potential item/category metadata integrations, not bundled or mandatory for this skeleton.

## Build (Windows)

Requirements: Visual Studio 2022 C++ build tools, CMake 3.21+, Ninja, Git, and a vcpkg checkout. Set `VCPKG_ROOT` to that checkout. Use the developer PowerShell / x64 tools environment:

```powershell
$env:VCPKG_ROOT = "C:\\dev\\vcpkg"
cmake --preset release
cmake --build build/release
```

The CommonLibSSE-NG vcpkg registry uses pinned baselines in `vcpkg-configuration.json`. The build emits `AetherInventory.dll`; it is a **logging-only SKSE skeleton**, not a playable inventory replacement. See `docs/architecture.md` and `docs/roadmap.md`.

## GitHub Actions and caching

- The **fast** job runs CMake configuration-independent checks on Ubuntu on every push/PR.
- The **Windows DLL** job runs manually (`workflow_dispatch`) while dependencies and runtime compatibility are being established; it is intentionally **not** run for each edit.
- Actions caches downloaded vcpkg archives and compiled vcpkg packages using an OS/toolchain/dependency-baseline key. Cache restores can reduce repeat builds, but the first build is cold; host/compiler upgrades may invalidate caches.
- GitHub Actions artifacts package the DLL for inspection if a Windows build succeeds. This has **not** been compiled or game-tested here.

## Compatibility policy

Initially target Skyrim SE/AE **Windows x64** using the CommonLibSSE-NG abstraction. Actual Skyrim executable, SKSE, Address Library, and preview-mod versions must be validated in-game. Do not claim LE/VR support. Prioritize runtime-specific safeguards and user-configurable input.
