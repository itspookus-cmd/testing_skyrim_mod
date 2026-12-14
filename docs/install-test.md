# Aether Inventory diagnostic — Skyrim Steam 1.6.1170

Requires SKSE 2.2.6 and AE Address Library. Install the Actions artifact ZIP in MO2 or Vortex, enable it, launch SKSE, load a save, open and close inventory, then open the console. Look for `Aether: inventory opened` with equipped hand form IDs. The mod makes no equipment writes. Disable the mod if crashes occur. Do not install until a successful Windows build exists.


## Character View (Phase 6)

Also requires Show Player In Inventory, Menu Studio and FLICK (FUCK). Copy `AetherInventory.ini` beside the DLL in `Data/SKSE/Plugins`. Open the inventory and use Menu Studio's "Aether: Character / Inventory" action to toggle the view. Follow the checklist in `docs/destiny-screen.md` and send `AetherInventory.log` with screenshots.
