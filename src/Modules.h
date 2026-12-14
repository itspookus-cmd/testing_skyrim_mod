#pragma once
#include "PCH.h"
namespace Aether {
struct Entry { const char* title; RE::TESForm* item; std::string displayName; };
struct EquipmentState { Entry weapons[2]; Entry armor[6]; bool twoHanded; };
EquipmentState ReadEquipment(RE::PlayerCharacter* player);
const char* ItemName(RE::TESForm* item);
void DrawEquipment(RE::PlayerCharacter* player);
bool PreviewAvailable();
bool SuppressPreview(bool hidden);
void RegisterToggle(void (*callback)());
void InstallObserver();
struct LayoutSettings {
    double tile = 0.108, gap = 0.018, left = 0.47, right = 0.47, top = 0.12;
    float zoom = 0.82f, cameraX = 0.0f, cameraY = 0.0f;
    bool centerCamera = true;
};
const LayoutSettings& Layout();
void LoadLayout();
void InstallCamera();
void TickCamera(bool wanted, float interval);
void EndCamera();
void InstallArtwork();
void SetArtworkVisible(bool visible);
void ClearArtwork();
void QueueArtwork(RE::TESForm* item, double x, double y, double side);
}
