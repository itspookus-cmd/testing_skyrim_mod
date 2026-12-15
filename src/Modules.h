#pragma once
#include "PCH.h"
#include <array>
#include <string>

namespace Aether {
// Destiny-style tiers, derived from Skyrim data (see Equipment.cpp for the rules).
enum class Rarity : std::uint8_t { kEmpty, kCommon, kUncommon, kRare, kLegendary, kExotic };
// Small type glyph drawn in a tile's top-left corner.
enum class Glyph : std::uint8_t {
    kSword, kGreatsword, kAxe, kMace, kBow, kCrossbow, kAmmo, kDagger, kSpell, kStaff,
    kShield, kTorch, kHead, kChest, kHands, kFeet, kAmulet, kRing, kShout
};

struct Entry {
    const char* title = "";          // slot label, e.g. "RIGHT HAND"
    RE::TESForm* item = nullptr;     // game thread only; never hand to the renderer
    std::string displayName;         // instance name (tempered/renamed/enchanted)
    Rarity rarity = Rarity::kEmpty;
    Glyph glyph = Glyph::kSword;
    bool stowed = false;             // owned and favourited, but not currently equipped
    bool occupied = false;           // left hand blocked by a two-handed item
};

// Left column: shout/power, right hand, bow, ammo, dagger, left hand.
// Right column: head, chest, hands, feet, amulet, ring.
struct EquipmentState {
    std::array<Entry, 6> left;
    std::array<Entry, 6> right;
    bool twoHanded = false;
};
enum LeftSlot { kPower, kRightHand, kBow, kAmmo, kDagger, kLeftHand };

struct Vitals {
    int armor = 0, health = 0, magicka = 0, stamina = 0;
    int carry = 0, carryMax = 0, gold = 0;
};
struct Identity {
    std::string name, race;
    int level = 1;
    float xp = 0.0f;  // progress towards next level, 0..1
};

EquipmentState ReadEquipment(RE::PlayerCharacter* player);
Vitals ReadVitals(RE::PlayerCharacter* player);
Identity ReadIdentity(RE::PlayerCharacter* player);
const char* ItemName(RE::TESForm* item);

// Scaleform fallback tiles, used only when FLICK is not installed.
void DrawEquipment(RE::PlayerCharacter* player);

bool PreviewAvailable();
bool SuppressPreview(bool hidden);
void RegisterToggle(void (*callback)());
void InstallObserver();

struct LayoutSettings {
    double tile = 0.104, gap = 0.0085, left = 0.47, right = 0.47, top = 0.187;
    float zoom = 0.82f, cameraX = 0.0f, cameraY = 0.0f;
    bool centerCamera = true;
    std::string title = "DRAGONBORN";
    bool header = true, footer = true;
    bool overlay = true;   // [Screen] Overlay: 0 forces the plain Scaleform tiles
    bool artwork = true;   // [Screen] Artwork: 0 skips rendering item models
};
const LayoutSettings& Layout();
void LoadLayout();

void InstallCamera();
void TickCamera(bool wanted, float interval);
void EndCamera();

// Item artwork: renders a model to a cached PNG through FLICK. Returns the PNG path,
// or an empty string when the item has no model or FLICK is missing.
bool ArtworkAvailable();
std::string RequestArtwork(RE::TESForm* item);
bool ArtworkReady(const std::string& path);

// FLICK-rendered character screen (header, tiles, stats, banner, footer).
bool ScreenAvailable();
void InstallScreen();
void OpenScreen(RE::PlayerCharacter* player);
void RefreshScreen(RE::PlayerCharacter* player);  // vitals only; cheap
void CloseScreen();
}
