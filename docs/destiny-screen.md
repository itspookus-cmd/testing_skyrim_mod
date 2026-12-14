# Destiny-style character screen (Phase 6)

The target look is the user's reference mockup: a live, centred Dragonborn framed by
square loadout tiles, a slim identity header and a footer, in the style of Destiny's
character screen. Nothing from Destiny is shipped; glyphs come from FLICK's bundled
game-icons.net font and item art is rendered from the player's own Skyrim models.

## How it is drawn

| Layer | Owner |
| --- | --- |
| Studio backdrop and lighting | Menu Studio |
| Live player and camera framing | Show Player In Inventory, optional FLICK camera session (`Camera.cpp`) |
| Everything else on the reference | `Screen.cpp`, a FLICK overlay window |

`Screen.cpp` draws in screen space through FLICK's ImGui layer. All geometry uses the
reference's 941-pixel-tall frame, scaled by `u = screenHeight / 941`. Equipment columns
are anchored to the screen centre (where the character stands); header items anchor to
the left/right edges, so 16:9, 16:10 and 21:9 all keep the character clear.

If FLICK is not installed, the old Scaleform tiles (`EquipmentUI.cpp`) are used instead.

## Screen anatomy

- **Header:** wolf medallion, player name, `RACE / LEVEL n`, XP progress bar towards the
  next level, tab strip with CHARACTER lit, settings cog. Tabs are decorative for now.
- **Left column:** shout/power diamond, then RIGHT HAND, BOW, AMMO, DAGGER, LEFT HAND.
- **Right column:** HEAD, CHEST, HANDS, FEET, AMULET, RING.
- **Stats:** ARMOR rating in gold, then current health, magicka and stamina. Refreshed
  four times a second while the screen is open, along with gold and carry weight.
- **Banner:** `[Screen] Title` from the INI (default `DRAGONBORN`); empty hides it.
- **Footer:** carry weight, gold, and hints for the actions that actually work here.

### Slots

| Slot | Contents |
| --- | --- |
| Shout / power | Selected shout or power (diamond emblem). |
| Right hand | Equipped right-hand weapon, spell, staff or torch. |
| Bow | Equipped bow/crossbow, else the strongest **favourited** one, shown dimmed as *Stowed*. |
| Ammo | Equipped arrows/bolts. |
| Dagger | Equipped dagger (either hand), else the strongest favourited dagger (*Stowed*). |
| Left hand | Equipped left-hand item or shield; crossed out when a two-handed item is held. |

### Rarity tiers

| Tier | Colour | Rule |
| --- | --- | --- |
| Exotic | gold | `DaedricArtifact` keyword, or enchanted and `MagicDisallowEnchanting` (uniques such as Dawnbreaker); master spells; shouts |
| Legendary | purple | any other enchanted weapon/armour (base or player enchantment); expert spells; powers |
| Rare | blue | base value ≥ 400 (glass, ebony, daedric…); arrows with damage ≥ 16; adept spells |
| Uncommon | green | base value ≥ 100 (steel plate, elven…); arrows with damage ≥ 10; apprentice spells |
| Common | grey | everything else |

These are heuristics over vanilla data; mods that add keywords or rebalance values move
items between tiers.

## Input

- Arrow keys / d-pad move the gold selection brackets; left/right swaps columns.
- Moving the mouse over a tile selects it.
- While the screen is open, keys that act on the hidden inventory list (E, R, F, T,
  Enter; gamepad A, X, Y) are swallowed so nothing is equipped or dropped unseen.
- Esc / B closes the inventory as usual.

Input arrives through FLICK's `IWindow::OnAsyncInput`. **Unverified in game:** whether a
consumed event is withheld from the InventoryMenu. If arrows still scroll the hidden list
or E still equips, that guard does not hold and must move to an input hook.

## INI

```ini
[Layout]
Tile=0.104   ; tile side, fraction of screen height
Gap=0.0085
Left=0.47    ; screen centre to the inner edge of each column
Right=0.47
Top=0.187    ; top of the armour column; weapons are bottom-aligned with it

[Screen]
Title=DRAGONBORN
Header=1
Footer=1
```

## In-game checklist

1. Open inventory, toggle Character View from Menu Studio's action. The screen fades in.
2. Compare the ARMOR figure with SkyUI's own (toggle back). It is computed as
   `CalcArmorRating() + DamageResist`; if it differs, note both values.
3. Arrow keys / d-pad move the brackets; hover selects; names show beside the selection.
4. Press E and R in Character View: nothing should be equipped or dropped.
5. Drink a potion via a hotkey or take damage: health updates within a second.
6. Close with Esc and reopen: plain inventory restored, no overlay left behind.
7. Check `AetherInventory.log` for `Aether screen: receiving input` and the equipment dump.
8. Try 16:9 and an ultrawide resolution if available.

## Known gaps

- Tabs, Equip / Favorite / Inspect actions from the mockup are not implemented yet; the
  footer lists only working actions.
- Header/banner use the game font rather than the reference's serif display face.
- Spells and shouts have no 3D model, so their tiles show a large glyph instead of art.
