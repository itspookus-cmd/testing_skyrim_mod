#include "PCH.h"
#include "Modules.h"

namespace Aether {
const char* ItemName(RE::TESForm* item)
{
    if (!item) return "Empty";
    const auto* name = item->GetName();
    return name && *name ? name : "Unnamed item";
}

EquipmentState ReadEquipment(RE::PlayerCharacter* player)
{
    using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
    auto* rightHand = player->GetEquippedObject(false);
    auto* leftHand = player->GetEquippedObject(true);
    if (!leftHand) leftHand = player->GetWornArmor(Slot::kShield);
    bool twoHanded = false;
    if (rightHand) {
        if (auto* weapon = rightHand->As<RE::TESObjectWEAP>()) {
            twoHanded = weapon->IsTwoHandedSword() || weapon->IsTwoHandedAxe() ||
                        weapon->IsBow() || weapon->IsCrossbow();
        } else if (auto* spell = rightHand->As<RE::SpellItem>()) {
            twoHanded = spell->IsTwoHanded();
        }
    }
    auto* head = player->GetWornArmor(Slot::kHead);
    if (!head) head = player->GetWornArmor(Slot::kHair);
    if (!head) head = player->GetWornArmor(Slot::kCirclet);
    if (!head) head = player->GetWornArmor(Slot::kLongHair);
    EquipmentState result{{
        {"RIGHT HAND", rightHand},
        {twoHanded ? "TWO-HANDED" : "LEFT HAND", twoHanded ? nullptr : leftHand}
    }, {
        {"HEAD", head},
        {"CHEST", player->GetWornArmor(Slot::kBody)},
        {"HANDS", player->GetWornArmor(Slot::kHands)},
        {"FEET", player->GetWornArmor(Slot::kFeet)},
        {"AMULET", player->GetWornArmor(Slot::kAmulet)},
        {"RING", player->GetWornArmor(Slot::kRing)}
    }, twoHanded};
    // Resolve names from worn instances, not just the base form. Never retain extra-list pointers.
    auto inventory = player->GetInventory([&](RE::TESBoundObject& object) {
        for (const auto& entry : result.weapons) if (entry.item == &object) return true;
        for (const auto& entry : result.armor) if (entry.item == &object) return true;
        return false;
    });
    auto resolve = [&](Entry& slot, bool left) {
        slot.displayName = ItemName(slot.item);
        if (!slot.item) return;
        auto* object = slot.item->As<RE::TESBoundObject>();
        if (!object) return;
        auto it = inventory.find(object);
        if (it == inventory.end() || !it->second.second || !it->second.second->extraLists) return;
        for (auto* extra : *it->second.second->extraLists) {
            if (!extra) continue;
            const bool worn = extra->HasType<RE::ExtraWorn>();
            const bool wornLeft = extra->HasType<RE::ExtraWornLeft>();
            const bool matches = object->Is(RE::FormType::Weapon) ? (left ? wornLeft : worn) : (worn || wornLeft);
            if (!matches) continue;
            if (const char* name = extra->GetDisplayName(object); name && *name) slot.displayName = name;
            break;
        }
    };
    resolve(result.weapons[0], false);
    resolve(result.weapons[1], true);
    for (auto& entry : result.armor) resolve(entry, false);
    for (const auto& entry : result.weapons) spdlog::info("Equipment {}: {} ({:08X})", entry.title, entry.displayName, entry.item ? entry.item->GetFormID() : 0u);
    for (const auto& entry : result.armor) spdlog::info("Equipment {}: {} ({:08X})", entry.title, entry.displayName, entry.item ? entry.item->GetFormID() : 0u);
    return result;
}

}
