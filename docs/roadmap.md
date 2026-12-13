# Roadmap

- [x] Research current SKSE/CommonLibSSE-NG and menu preview options.
- [x] Create minimal C++ project and dependency manifest.
- [x] Add fast validation workflow and manual cached Windows build.
- [ ] Confirm first Windows DLL build in Actions (first run may uncover toolchain or registry issues).
- [ ] Test plugin loading and runtime versions with SKSE logs.
- [ ] Prove live character preview with selected camera/menu stack.
- [ ] Implement visible SWF shell with left / middle / right responsive layout.
- [ ] Read real equipment and inventory data; show icon and stats fallback.
- [ ] Implement safe equip/unequip flow, item comparisons, controller and keyboard navigation.
- [ ] Integrate lighting/backdrop; test scene, camera and UI mod interoperability.
- [ ] Package SKSE DLL and SWF assets in mod-manager-friendly Data layout.

## Acceptance criteria for first in-game milestone

Open the prototype, see the actual dressed Dragonborn centered, navigate static slot tiles on both sides with a controller or mouse, close the screen and restore the original view and input state without crashing. No item mutation is required in this milestone.
