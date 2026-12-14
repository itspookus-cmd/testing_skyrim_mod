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
    bool twoHanded = false;
    if (rightHand) {
        if (auto* weapon = rightHand->As<RE::TESObjectWEAP>()) {
            twoHanded = weapon->IsTwoHandedSword() || weapon->IsTwoHandedAxe() ||
                        weapon->IsBow() || weapon->IsCrossbow();
        }
    }
    auto* head = player->GetWornArmor(Slot::kHead);
    if (!head) head = player->GetWornArmor(Slot::kHair);
    if (!head) head = player->GetWornArmor(Slot::kCirclet);
    if (!head) head = player->GetWornArmor(Slot::kLongHair);
    return {{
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
}

}
