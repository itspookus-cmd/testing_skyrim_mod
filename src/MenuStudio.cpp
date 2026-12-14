#include "PCH.h"
#include "Modules.h"
#include <Windows.h>
namespace Aether {
namespace {
constexpr const char* kOwner = "AetherInventory.CharacterView";
using SuppressFn = bool (*)(const char*, bool);
using RegisterFn = bool (*)(const char*, const char*, const char*, void (*)());
using MenusFn = bool (*)(const char*, const char*);
using UnregisterFn = bool (*)(const char*);
template<class T> T StudioExport(const char* name)
{
    auto module = ::GetModuleHandleW(L"MenuStudio.dll");
    return module ? reinterpret_cast<T>(::GetProcAddress(module, name)) : nullptr;
}
}
bool PreviewAvailable() { return StudioExport<SuppressFn>("MenuStudio_SetItemPreviewSuppressed") != nullptr; }
bool SuppressPreview(bool hidden) { auto fn = StudioExport<SuppressFn>("MenuStudio_SetItemPreviewSuppressed"); return fn && fn(kOwner, hidden); }
void RegisterToggle(void (*callback)())
{
    auto reg = StudioExport<RegisterFn>("MenuStudio_RegisterAction");
    auto menus = StudioExport<MenusFn>("MenuStudio_SetActionMenus");
    auto unreg = StudioExport<UnregisterFn>("MenuStudio_UnregisterAction");
    auto suppress = StudioExport<SuppressFn>("MenuStudio_SetItemPreviewSuppressed");
    if (!reg || !menus || !unreg || !suppress) {
        spdlog::warn("Aether: Menu Studio toggle API unavailable");
        return;
    }
    if (!reg(kOwner, "Aether: Character / Inventory", "", callback)) return;
    if (!menus(kOwner, "InventoryMenu")) { unreg(kOwner); return; }
    spdlog::info("Aether: Menu Studio toggle registered");
}
}
