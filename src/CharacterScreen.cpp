#include "PCH.h"
#include "Modules.h"

namespace Aether {
namespace {
using V = RE::GFxValue;
constexpr const char* kPaths[] = {
    "_root.Menu_mc.inventoryLists", "_root.Menu_mc.itemCardFadeHolder",
    "_root.Menu_mc.bottomBar"
};
bool characterView = false;
float refreshTimer = 0.0f;
std::array<bool, 3> savedVisible{};
void RestoreInventory()
{
    if (!characterView) return;
    auto* ui = RE::UI::GetSingleton();
    if (ui) {
    auto menu = ui->GetMenu<RE::InventoryMenu>();
    if (menu && menu->uiMovie) {
        for (std::size_t i = 0; i < 3; ++i) {
            V target;
            if (menu->uiMovie->GetVariable(&target, kPaths[i]) && target.IsDisplayObject())
                target.SetMember("_visible", V(savedVisible[i]));
        }
        V clip;
        if (menu->uiMovie->GetVariable(&clip, "_root.aetherEquipment"))
            clip.SetMember("_visible", V(false));
    }
    }
    CloseScreen();
    EndCamera();
    SuppressPreview(false);
    characterView = false;
    spdlog::info("Aether: inventory view restored");
}
void ToggleView()
{
    spdlog::info("Aether step: toggle requested (characterView={})", characterView);
    auto* ui = RE::UI::GetSingleton();
    if (!ui || !ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME)) return;
    if (characterView) { RestoreInventory(); return; }
    auto menu = ui->GetMenu<RE::InventoryMenu>();
    if (!menu || !menu->uiMovie || !PreviewAvailable()) return;
    std::array<V, 3> targets;
    for (std::size_t i = 0; i < 3; ++i) {
        V visible;
        if (!menu->uiMovie->GetVariable(&targets[i], kPaths[i]) ||
            !targets[i].IsDisplayObject() ||
            !targets[i].GetMember("_visible", &visible) || !visible.IsBool()) {
            spdlog::warn("Aether: cannot snapshot {}", kPaths[i]);
            return;
        }
        savedVisible[i] = visible.GetBool();
    }
    LoadLayout();
    auto* player = RE::PlayerCharacter::GetSingleton();
    // FLICK present: the full character screen is drawn as an overlay. Otherwise fall back
    // to the plain Scaleform tiles inside the inventory movie.
    const bool overlay = ScreenAvailable() && Layout().overlay;
    V clip;
    if (!overlay) {
        DrawEquipment(player);
        if (!menu->uiMovie->GetVariable(&clip, "_root.aetherEquipment") || !clip.IsDisplayObject()) return;
    }
    if (!SuppressPreview(true)) {
        if (!overlay) clip.SetMember("_visible", V(false));
        return;
    }
    characterView = true;
    for (auto& target : targets) {
        if (!target.SetMember("_visible", V(false))) {
            RestoreInventory();
            return;
        }
    }
    if (overlay) OpenScreen(player);
    else clip.SetMember("_visible", V(true));
    refreshTimer = 0.0f;
    spdlog::info("Aether: character view enabled (overlay={})", overlay);
}
void RequestToggle()
{
    SKSE::GetTaskInterface()->AddUITask([] { ToggleView(); });
}
struct MovieHook {
    static void Run(RE::InventoryMenu* menu, float interval, std::uint32_t time) {
        original(menu, interval, time);
        TickCamera(characterView, interval);
        // Health/magicka/stamina, gold and carry weight can change while the screen is up.
        if (characterView && (refreshTimer += interval) >= 0.25f) {
            refreshTimer = 0.0f;
            RefreshScreen(RE::PlayerCharacter::GetSingleton());
        }
    }
    static inline REL::Relocation<decltype(Run)> original;
    static void Install() {
        REL::Relocation<std::uintptr_t> table{RE::VTABLE_InventoryMenu[0]};
        original = table.write_vfunc(0x5, Run);
    }
};
class InventoryObserver final : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
public:
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event,
        RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
    {
        if (event) { spdlog::info("Menu {} opening={}", event->menuName.c_str(), event->opening); }
        if (event && event->menuName == RE::InventoryMenu::MENU_NAME && event->opening) {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* console = RE::ConsoleLog::GetSingleton();
            if (player) {
                auto* right = player->GetEquippedObject(false);
                auto* left = player->GetEquippedObject(true);
                RegisterToggle(RequestToggle);
                spdlog::info("Inventory opened: right={:08X} left={:08X}", right ? right->GetFormID() : 0u, left ? left->GetFormID() : 0u);
                if (console) console->Print("Aether: inventory opened | right=%08X left=%08X",
                    right ? right->GetFormID() : 0u, left ? left->GetFormID() : 0u);
            }
        }
        if (event && event->menuName == RE::InventoryMenu::MENU_NAME && !event->opening) {
            RestoreInventory();
        }
        return RE::BSEventNotifyControl::kContinue;
    }
};
InventoryObserver observer;
}
void InstallObserver() { InstallCamera(); InstallScreen(); MovieHook::Install(); if (auto* ui = RE::UI::GetSingleton()) { ui->AddEventSink<RE::MenuOpenCloseEvent>(&observer); spdlog::info("Menu event sink registered"); } }

}
