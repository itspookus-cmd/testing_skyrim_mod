#include "PCH.h"
#include "Modules.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>

namespace Aether {
namespace {
using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
using Inventory = RE::TESObjectREFR::InventoryItemMap;

bool IsRanged(const RE::TESObjectWEAP* weapon) { return weapon && (weapon->IsBow() || weapon->IsCrossbow()); }

Glyph WeaponGlyph(const RE::TESObjectWEAP* weapon)
{
    switch (weapon->GetWeaponType()) {
    case RE::WEAPON_TYPE::kOneHandDagger: return Glyph::kDagger;
    case RE::WEAPON_TYPE::kOneHandAxe: return Glyph::kAxe;
    case RE::WEAPON_TYPE::kOneHandMace: return Glyph::kMace;
    case RE::WEAPON_TYPE::kTwoHandSword: return Glyph::kGreatsword;
    case RE::WEAPON_TYPE::kTwoHandAxe: return Glyph::kAxe;
    case RE::WEAPON_TYPE::kBow: return Glyph::kBow;
    case RE::WEAPON_TYPE::kCrossbow: return Glyph::kCrossbow;
    case RE::WEAPON_TYPE::kStaff: return Glyph::kStaff;
    default: return Glyph::kSword;
    }
}

Glyph HandGlyph(RE::TESForm* item, Glyph fallback)
{
    if (!item) return fallback;
    if (auto* weapon = item->As<RE::TESObjectWEAP>()) return WeaponGlyph(weapon);
    if (item->Is(RE::FormType::Spell) || item->Is(RE::FormType::Scroll)) return Glyph::kSpell;
    if (item->Is(RE::FormType::Armor)) return Glyph::kShield;
    if (item->Is(RE::FormType::Light)) return Glyph::kTorch;
    return fallback;
}

// Tiers, cheapest test first:
//  exotic    - Daedric artifacts, or enchanted gear that forbids disenchanting (uniques)
//  legendary - any other enchanted weapon/armour (base or player enchantment)
//  rare / uncommon / common - by base gold value (glass/ebony and up, steel/elven and up, rest)
// Spells are tiered by the skill level of their strongest effect; shouts are exotic.
Rarity GearRarity(RE::TESForm* item, bool enchanted)
{
    const auto* keywords = item->As<RE::BGSKeywordForm>();
    const bool artifact = keywords && keywords->HasKeywordString("DaedricArtifact");
    const bool unique = keywords && keywords->HasKeywordString("MagicDisallowEnchanting");
    if (artifact || (unique && enchanted)) return Rarity::kExotic;
    if (enchanted) return Rarity::kLegendary;
    const auto value = item->GetGoldValue();
    if (value >= 400) return Rarity::kRare;
    if (value >= 100) return Rarity::kUncommon;
    return Rarity::kCommon;
}

Rarity SpellRarity(RE::MagicItem* spell)
{
    if (!spell) return Rarity::kCommon;
    const auto type = spell->GetSpellType();
    if (type == RE::MagicSystem::SpellType::kPower || type == RE::MagicSystem::SpellType::kLesserPower) return Rarity::kLegendary;
    const auto* effect = spell->GetCostliestEffectItem();
    const int skill = effect && effect->baseEffect ? effect->baseEffect->GetMinimumSkillLevel() : 0;
    if (skill >= 100) return Rarity::kExotic;
    if (skill >= 75) return Rarity::kLegendary;
    if (skill >= 50) return Rarity::kRare;
    if (skill >= 25) return Rarity::kUncommon;
    return Rarity::kCommon;
}

Rarity AmmoRarity(RE::TESAmmo* ammo, bool enchanted)
{
    if (enchanted) return Rarity::kLegendary;
    const float damage = ammo->GetRuntimeData().data.damage;
    if (damage >= 16.0f) return Rarity::kRare;
    if (damage >= 10.0f) return Rarity::kUncommon;
    return Rarity::kCommon;
}

bool BaseEnchanted(RE::TESForm* item)
{
    if (auto* weapon = item->As<RE::TESObjectWEAP>()) return weapon->formEnchanting != nullptr;
    if (auto* armor = item->As<RE::TESObjectARMO>()) return armor->formEnchanting != nullptr;
    return false;
}

// Instance details for an item the player owns: worn (or left-worn) extra list first.
struct Instance { std::string name; bool enchanted = false; bool found = false; };
Instance FindInstance(const Inventory& inventory, RE::TESForm* item, bool left, bool requireWorn)
{
    Instance result;
    auto* object = item ? item->As<RE::TESBoundObject>() : nullptr;
    if (!object) return result;
    auto it = inventory.find(object);
    if (it == inventory.end() || !it->second.second) return result;
    auto* data = it->second.second.get();
    result.found = true;
    result.enchanted = BaseEnchanted(item);
    if (!data->extraLists) return result;
    RE::ExtraDataList* chosen = nullptr;
    for (auto* extra : *data->extraLists) {
        if (!extra) continue;
        const bool worn = extra->HasType<RE::ExtraWorn>();
        const bool wornLeft = extra->HasType<RE::ExtraWornLeft>();
        const bool matches = object->Is(RE::FormType::Weapon) ? (left ? wornLeft : worn) : (worn || wornLeft);
        if (matches || (!requireWorn && extra->HasType<RE::ExtraHotkey>())) { chosen = extra; break; }
    }
    if (chosen) {
        if (const char* name = chosen->GetDisplayName(object); name && *name) result.name = name;
        if (chosen->HasType<RE::ExtraEnchantment>()) result.enchanted = true;
    }
    return result;
}

Entry MakeGear(const char* title, Glyph glyph, RE::TESForm* item, const Inventory& inventory, bool left)
{
    Entry entry{title, item};
    entry.glyph = glyph;
    entry.displayName = ItemName(item);
    if (!item) return entry;
    if (auto* spell = item->As<RE::MagicItem>(); spell && !item->Is(RE::FormType::Scroll)) {
        entry.rarity = SpellRarity(spell);
        return entry;
    }
    if (item->Is(RE::FormType::Shout)) { entry.rarity = Rarity::kExotic; return entry; }
    const auto instance = FindInstance(inventory, item, left, true);
    if (!instance.name.empty()) entry.displayName = instance.name;
    if (auto* ammo = item->As<RE::TESAmmo>()) entry.rarity = AmmoRarity(ammo, instance.enchanted);
    else if (item->Is(RE::FormType::Light)) entry.rarity = Rarity::kCommon;
    else entry.rarity = GearRarity(item, instance.enchanted);
    return entry;
}

// The strongest favourited weapon of a kind that is not already in hand: shown as stowed.
RE::TESObjectWEAP* FavouriteWeapon(const Inventory& inventory, bool (*accept)(const RE::TESObjectWEAP*))
{
    RE::TESObjectWEAP* best = nullptr;
    for (const auto& [object, pair] : inventory) {
        auto* weapon = object ? object->As<RE::TESObjectWEAP>() : nullptr;
        if (!weapon || !accept(weapon) || pair.first <= 0 || !pair.second || !pair.second->IsFavorited()) continue;
        if (!best || weapon->GetAttackDamage() > best->GetAttackDamage()) best = weapon;
    }
    return best;
}

// Raw reads of engine memory that depend on runtime-specific layouts. Each sits in a plain
// function (no objects needing unwinding) so MSVC's __try can turn a bad read into "unknown"
// instead of a crash to desktop.
bool TryLevelProgress(RE::PlayerCharacter* player, float* xp, float* threshold)
{
    __try {
        const auto* skills = player->GetInfoRuntimeData().skills;
        if (!skills || !skills->data) return false;
        *xp = skills->data->xp;
        *threshold = skills->data->levelThreshold;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool TryArmorRating(RE::PlayerCharacter* player, float* out)
{
    __try {
        *out = player->CalcArmorRating();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}

const char* ItemName(RE::TESForm* item)
{
    if (!item) return "Empty";
    const auto* name = item->GetName();
    return name && *name ? name : "Unnamed item";
}

EquipmentState ReadEquipment(RE::PlayerCharacter* player)
{
    EquipmentState result;
    if (!player) return result;
    auto* rightHand = player->GetEquippedObject(false);
    auto* leftHand = player->GetEquippedObject(true);
    if (!leftHand) leftHand = player->GetWornArmor(Slot::kShield);
    if (rightHand) {
        if (auto* weapon = rightHand->As<RE::TESObjectWEAP>()) {
            result.twoHanded = weapon->IsTwoHandedSword() || weapon->IsTwoHandedAxe() || IsRanged(weapon);
        } else if (auto* spell = rightHand->As<RE::SpellItem>()) {
            result.twoHanded = spell->IsTwoHanded();
        }
    }
    auto* head = player->GetWornArmor(Slot::kHead);
    if (!head) head = player->GetWornArmor(Slot::kHair);
    if (!head) head = player->GetWornArmor(Slot::kCirclet);
    if (!head) head = player->GetWornArmor(Slot::kLongHair);

    spdlog::info("Aether step: inventory scan");
    // One inventory pass covers instance names, enchantments and favourites.
    const auto inventory = player->GetInventory([](RE::TESBoundObject& object) {
        return object.IsWeapon() || object.IsArmor() || object.IsAmmo() || object.Is(RE::FormType::Light);
    });

    auto* rightWeapon = rightHand ? rightHand->As<RE::TESObjectWEAP>() : nullptr;
    auto* leftWeapon = leftHand ? leftHand->As<RE::TESObjectWEAP>() : nullptr;
    spdlog::info("Aether step: selected power");
    auto* power = player->GetActorRuntimeData().selectedPower;

    auto& l = result.left;
    l[kPower] = MakeGear("SHOUT", Glyph::kShout, power, inventory, false);
    if (power && !power->Is(RE::FormType::Shout)) l[kPower].title = "POWER";
    l[kRightHand] = MakeGear("RIGHT HAND", HandGlyph(rightHand, Glyph::kSword), rightHand, inventory, false);

    // Bow and dagger: the one in hand, else the strongest favourited one (stowed).
    RE::TESForm* bow = IsRanged(rightWeapon) ? rightWeapon : nullptr;
    const bool bowStowed = !bow;
    if (!bow) bow = FavouriteWeapon(inventory, [](const RE::TESObjectWEAP* w) { return IsRanged(w); });
    l[kBow] = MakeGear("BOW", Glyph::kBow, bow, inventory, false);
    if (bow) { l[kBow].glyph = HandGlyph(bow, Glyph::kBow); l[kBow].stowed = bowStowed; }
    if (bow && bowStowed) {
        // A stowed item has no worn extra list; take the favourited instance's name instead.
        const auto instance = FindInstance(inventory, bow, false, false);
        if (!instance.name.empty()) l[kBow].displayName = instance.name;
    }

    l[kAmmo] = MakeGear("AMMO", Glyph::kAmmo, player->GetCurrentAmmo(), inventory, false);

    RE::TESForm* dagger = nullptr;
    bool daggerLeft = false;
    if (rightWeapon && rightWeapon->IsOneHandedDagger()) dagger = rightWeapon;
    else if (leftWeapon && leftWeapon->IsOneHandedDagger()) { dagger = leftWeapon; daggerLeft = true; }
    const bool daggerStowed = !dagger;
    if (!dagger) dagger = FavouriteWeapon(inventory, [](const RE::TESObjectWEAP* w) { return w->IsOneHandedDagger(); });
    l[kDagger] = MakeGear("DAGGER", Glyph::kDagger, dagger, inventory, daggerLeft);
    l[kDagger].stowed = dagger && daggerStowed;
    if (dagger && daggerStowed) {
        const auto instance = FindInstance(inventory, dagger, false, false);
        if (!instance.name.empty()) l[kDagger].displayName = instance.name;
    }

    if (result.twoHanded) {
        l[kLeftHand] = Entry{"LEFT HAND"};
        l[kLeftHand].glyph = HandGlyph(rightHand, Glyph::kSword);
        l[kLeftHand].occupied = true;
        l[kLeftHand].displayName = "Two-handed";
    } else {
        l[kLeftHand] = MakeGear("LEFT HAND", HandGlyph(leftHand, Glyph::kShield), leftHand, inventory, true);
    }

    auto& r = result.right;
    r[0] = MakeGear("HEAD", Glyph::kHead, head, inventory, false);
    r[1] = MakeGear("CHEST", Glyph::kChest, player->GetWornArmor(Slot::kBody), inventory, false);
    r[2] = MakeGear("HANDS", Glyph::kHands, player->GetWornArmor(Slot::kHands), inventory, false);
    r[3] = MakeGear("FEET", Glyph::kFeet, player->GetWornArmor(Slot::kFeet), inventory, false);
    r[4] = MakeGear("AMULET", Glyph::kAmulet, player->GetWornArmor(Slot::kAmulet), inventory, false);
    r[5] = MakeGear("RING", Glyph::kRing, player->GetWornArmor(Slot::kRing), inventory, false);

    for (const auto* column : {&result.left, &result.right})
        for (const auto& entry : *column)
            spdlog::info("Equipment {}: {} ({:08X}) rarity={} stowed={}", entry.title, entry.displayName,
                entry.item ? entry.item->GetFormID() : 0u, static_cast<int>(entry.rarity), entry.stowed);
    return result;
}

Vitals ReadVitals(RE::PlayerCharacter* player)
{
    Vitals v;
    if (!player) return v;
    auto* av = player->AsActorValueOwner();
    auto round = [](float value) { return static_cast<int>(std::lround(std::max(0.0f, value))); };
    // Gear rating (skill and perks applied) plus magical armour such as Oakflesh.
    // Verify against SkyUI's own armour figure in game; see docs/destiny-screen.md.
    spdlog::info("Aether step: armour rating");
    float rating = 0.0f;
    if (!TryArmorRating(player, &rating) || !std::isfinite(rating) || rating < 0.0f || rating > 100000.0f) {
        spdlog::warn("Aether: armour rating unreadable on this runtime; showing magical armour only");
        rating = 0.0f;
    }
    v.armor = round(rating + av->GetActorValue(RE::ActorValue::kDamageResist));
    spdlog::info("Aether step: health, magicka, stamina, carry weight, gold");
    v.health = round(av->GetActorValue(RE::ActorValue::kHealth));
    v.magicka = round(av->GetActorValue(RE::ActorValue::kMagicka));
    v.stamina = round(av->GetActorValue(RE::ActorValue::kStamina));
    v.carry = round(av->GetActorValue(RE::ActorValue::kInventoryWeight));
    v.carryMax = round(av->GetActorValue(RE::ActorValue::kCarryWeight));
    v.gold = player->GetGoldAmount();
    return v;
}

Identity ReadIdentity(RE::PlayerCharacter* player)
{
    Identity id;
    if (!player) return id;
    id.name = ItemName(player);
    if (id.name == "Empty" || id.name == "Unnamed item") id.name = "Dragonborn";
    const auto* race = player->GetRace();
    id.race = race && race->GetName() && *race->GetName() ? race->GetName() : "";
    id.level = player->GetLevel();
    spdlog::info("Aether step: level progress");
    float xp = 0.0f, threshold = 0.0f;
    if (TryLevelProgress(player, &xp, &threshold) && std::isfinite(xp) && std::isfinite(threshold) &&
        threshold > 0.0f && threshold < 1.0e7f) {
        id.xp = std::clamp(xp / threshold, 0.0f, 1.0f);
    } else {
        spdlog::warn("Aether: level progress unreadable on this runtime; XP bar left empty");
    }
    return id;
}
}
