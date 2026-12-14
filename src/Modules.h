#pragma once
#include "PCH.h"
namespace Aether {
struct Entry { const char* title; RE::TESForm* item; };
struct EquipmentState { Entry weapons[2]; Entry armor[6]; bool twoHanded; };
EquipmentState ReadEquipment(RE::PlayerCharacter* player);
const char* ItemName(RE::TESForm* item);
void DrawEquipment(RE::PlayerCharacter* player);
bool PreviewAvailable();
bool SuppressPreview(bool hidden);
void RegisterToggle(void (*callback)());
void InstallObserver();
void InstallCamera();
void TickCamera(bool wanted, float interval);
void EndCamera();
}
