#include "PCH.h"
#include <spdlog/sinks/basic_file_sink.h>
#include <Windows.h>

namespace {

using V = RE::GFxValue;

void Rect(V& clip, double x, double y, double w, double h, double color, double alpha)
{
    clip.Invoke("beginFill", std::array<V, 2>{V(color), V(alpha)});
    clip.Invoke("moveTo", std::array<V, 2>{V(x), V(y)});
    clip.Invoke("lineTo", std::array<V, 2>{V(x+w), V(y)});
    clip.Invoke("lineTo", std::array<V, 2>{V(x+w), V(y+h)});
    clip.Invoke("lineTo", std::array<V, 2>{V(x), V(y+h)});
    clip.Invoke("lineTo", std::array<V, 2>{V(x), V(y)});
    clip.Invoke("endFill");
}

void Label(V& clip, const char* id, int depth, double x, double y,
           double w, double h, const char* value, double size, double color)
{
    std::array<V, 6> args{V(id), V(depth), V(x), V(y), V(w), V(h)};
    if (!clip.Invoke("createTextField", nullptr, args.data(), args.size())) return;
    V field;
    if (!clip.GetMember(id, &field) || !field.IsDisplayObject()) return;
    field.SetMember("selectable", V(false));
    field.SetMember("embedFonts", V(true));
    std::string escaped;
    for (const char ch : std::string_view(value)) {
        switch (ch) {
        case '&': escaped += "&amp;"; break;
        case '<': escaped += "&lt;"; break;
        case '>': escaped += "&gt;"; break;
        default: escaped += ch; break;
        }
    }
    const auto html = std::string("<font face='$EverywhereMediumFont' size='") +
        std::to_string(static_cast<int>(size)) + "'>" + escaped + "</font>";
    field.SetMember("html", V(true));
    field.SetMember("htmlText", V(html.c_str()));
    field.SetMember("textColor", V(color));
    // Use a plain text field, with HTML formatting only for the numeric font size.
    // The item name remains plain text; no markup is accepted from game forms.
    field.SetMember("wordWrap", V(false));

}

const char* ItemName(RE::TESForm* item)
{
    if (!item) return "Empty";
    const auto* name = item->GetName();
    return name && *name ? name : "Unnamed item";
}

void DrawEquipment(RE::PlayerCharacter* player)
{
    auto* ui = RE::UI::GetSingleton();
    if (!ui || !player) return;
    auto menu = ui->GetMenu<RE::InventoryMenu>();
    if (!menu || !menu->uiMovie) return;
    auto* movie = menu->uiMovie.get();
    V root;
    if (!movie->GetVariable(&root, "_root") || !root.IsDisplayObject()) {
        spdlog::warn("Equipment overlay: root unavailable");
        return;
    }
    V old;
    if (root.GetMember("aetherEquipment", &old) && old.IsDisplayObject()) {
        old.Invoke("removeMovieClip");
    }
    V clip;
    const std::array<V, 2> clipArgs{V("aetherEquipment"), V(28750)};
    if (!root.Invoke("createEmptyMovieClip", &clip, clipArgs.data(), clipArgs.size()) ||
        (!clip.IsDisplayObject() && !root.GetMember("aetherEquipment", &clip)) ||
        !clip.IsDisplayObject()) {
        spdlog::warn("Equipment overlay: create clip failed");
        return;
    }
    clip.SetMember("enabled", V(false));
    const auto frame = movie->GetVisibleFrameRect();
    const double width = frame.right - frame.left;
    const double height = frame.bottom - frame.top;
    if (width < 100 || height < 100) {
        clip.Invoke("removeMovieClip");
        return;
    }
    // Narrow strips beside the character; leave existing inventory controls intact.
    const double h = height * 0.108;
    const double w = h;
    const double left = frame.left + width * 0.5 - height * 0.47 - w;
    const double right = frame.left + width * 0.5 + height * 0.47;
    const double y = frame.top + height * 0.12;
    const double gap = height * 0.018;
    using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
    struct Entry { const char* title; RE::TESForm* item; };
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
    const Entry weapons[] = {
        {"RIGHT HAND", rightHand},
        {twoHanded ? "TWO-HANDED" : "LEFT HAND", twoHanded ? nullptr : leftHand}
    };
    const Entry armor[] = {
        {"HEAD", head},
        {"CHEST", player->GetWornArmor(Slot::kBody)},
        {"HANDS", player->GetWornArmor(Slot::kHands)},
        {"FEET", player->GetWornArmor(Slot::kFeet)},
        {"AMULET", player->GetWornArmor(Slot::kAmulet)},
        {"RING", player->GetWornArmor(Slot::kRing)}
    };
    int depth = 1;
    auto draw = [&](const Entry& entry, double x, double yy) {
        const double bdr = w / 40.0;
        Rect(clip, x, yy, w, h, 0xFFFFFF, 100);
        Rect(clip, x+bdr, yy+bdr, w-2*bdr, h-2*bdr, 0x12121F, 100);
        Rect(clip, x+2*bdr, yy+2*bdr, w-4*bdr, h-4*bdr, 0x1A1A29, 100);
        const auto a = std::string("slot") + std::to_string(depth);
        Label(clip, a.c_str(), depth++, x+2*w/40, yy+2*w/40, w-4*w/40, h/2-2*w/40, entry.title, 12, 0xB5A17A);
        const auto b = std::string("item") + std::to_string(depth);
        Label(clip, b.c_str(), depth++, x+2*w/40, yy+h/2, w-4*w/40, h/2-2*w/40, (twoHanded && std::string_view(entry.title) == "TWO-HANDED") ? "Occupied" : ItemName(entry.item), 14, 0xFFFFFF);
    };
    for (int i=0; i<2; ++i) draw(weapons[i], left, y+i*(h+gap));
    for (int i=0; i<6; ++i) draw(armor[i], right, y+i*(h+gap));
    // Probe only: do not hide controls until a reversible input mode exists.
    for (const char* path : {"_root.inventoryLists", "_root.Menu_mc.inventoryLists",
         "_root.Menu_mc.itemCardFadeHolder", "_root.Menu_mc.bottomBar",
         "_root.itemCardFadeHolder", "_root.bottomBar"}) {
        V target;
        if (movie->GetVariable(&target, path) && target.IsDisplayObject())
            spdlog::info("Character view candidate: {}", path);
    }
    spdlog::info("Equipment overlay created; stage {}x{}", width, height);
}
// Menu Studio exports are optional; never hide SkyUI without a working toggle.
constexpr const char* kOwner = "AetherInventory.CharacterView";
constexpr const char* kPaths[] = {
    "_root.Menu_mc.inventoryLists", "_root.Menu_mc.itemCardFadeHolder",
    "_root.Menu_mc.bottomBar"
};
bool characterView = false;
std::array<bool, 3> savedVisible{};
using SuppressFn = bool (*)(const char*, bool);
using RegisterFn = bool (*)(const char*, const char*, const char*, void (*)());
using MenusFn = bool (*)(const char*, const char*);
using UnregisterFn = bool (*)(const char*);
template<class T> T StudioExport(const char* name)
{
    auto module = ::GetModuleHandleW(L"MenuStudio.dll");
    return module ? reinterpret_cast<T>(::GetProcAddress(module, name)) : nullptr;
}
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
    if (auto suppress = StudioExport<SuppressFn>("MenuStudio_SetItemPreviewSuppressed"))
        suppress(kOwner, false);
    characterView = false;
    spdlog::info("Aether: inventory view restored");
}
void ToggleView()
{
    auto* ui = RE::UI::GetSingleton();
    if (!ui || !ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME)) return;
    if (characterView) { RestoreInventory(); return; }
    auto menu = ui->GetMenu<RE::InventoryMenu>();
    auto suppress = StudioExport<SuppressFn>("MenuStudio_SetItemPreviewSuppressed");
    if (!menu || !menu->uiMovie || !suppress) return;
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
    DrawEquipment(RE::PlayerCharacter::GetSingleton());
    V clip;
    if (!menu->uiMovie->GetVariable(&clip, "_root.aetherEquipment") || !clip.IsDisplayObject()) return;
    if (!suppress(kOwner, true)) { clip.SetMember("_visible", V(false)); return; }
    characterView = true;
    for (auto& target : targets) {
        if (!target.SetMember("_visible", V(false))) {
            RestoreInventory();
            return;
        }
    }
    clip.SetMember("_visible", V(true));
    spdlog::info("Aether: character view enabled");
}
void RequestToggle()
{
    SKSE::GetTaskInterface()->AddUITask([] { ToggleView(); });
}
void RegisterToggle()
{
    auto reg = StudioExport<RegisterFn>("MenuStudio_RegisterAction");
    auto menus = StudioExport<MenusFn>("MenuStudio_SetActionMenus");
    auto unreg = StudioExport<UnregisterFn>("MenuStudio_UnregisterAction");
    auto suppress = StudioExport<SuppressFn>("MenuStudio_SetItemPreviewSuppressed");
    if (!reg || !menus || !unreg || !suppress) {
        spdlog::warn("Aether: Menu Studio toggle API unavailable");
        return;
    }
    if (!reg(kOwner, "Aether: Character / Inventory", "", RequestToggle)) return;
    if (!menus(kOwner, "InventoryMenu")) { unreg(kOwner); return; }
    spdlog::info("Aether: Menu Studio toggle registered");
}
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
                RegisterToggle();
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

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);
    if (auto path = SKSE::log::log_directory()) {
        *path /= "AetherInventory.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        spdlog::set_default_logger(std::make_shared<spdlog::logger>("Aether", sink));
        spdlog::flush_on(spdlog::level::info);
    }
    spdlog::info("Aether diagnostic loaded");
    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
        spdlog::info("SKSE message {}", message->type);
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            if (auto* ui = RE::UI::GetSingleton()) {
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&observer);
                spdlog::info("Menu event sink registered");
            }
            if (auto* console = RE::ConsoleLog::GetSingleton()) {
                console->Print("Aether Inventory: diagnostic loaded");
            }
        }
    });
    return true;
}
