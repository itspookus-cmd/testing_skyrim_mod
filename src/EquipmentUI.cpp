#include "PCH.h"
#include "Modules.h"
#include <algorithm>

namespace Aether {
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

}
using V = RE::GFxValue;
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
    const auto& layout = Layout();
    const double h = height * layout.tile;
    const double w = h;
    const double left = std::max<double>(frame.left, frame.left + width * 0.5 - height * layout.left - w);
    const double right = std::min<double>(frame.right - w, frame.left + width * 0.5 + height * layout.right);
    const double y = frame.top + height * layout.top;
    const double gap = height * layout.gap;
    const auto equipment = ReadEquipment(player);
    const auto& weapons = equipment.weapons;
    const auto& armor = equipment.armor;
    const bool twoHanded = equipment.twoHanded;
    ClearArtwork();
    int depth = 1;
    auto draw = [&](const Entry& entry, double x, double yy) {
        QueueArtwork(entry.item, x, yy, w);
        const double bdr = w / 40.0;
        Rect(clip, x, yy, w, h, 0xFFFFFF, 100);
        Rect(clip, x+bdr, yy+bdr, w-2*bdr, h-2*bdr, 0x12121F, 100);
        Rect(clip, x+2*bdr, yy+2*bdr, w-4*bdr, h-4*bdr, 0x1A1A29, 100);
        const auto a = std::string("slot") + std::to_string(depth);
        Label(clip, a.c_str(), depth++, x+2*w/40, yy+2*w/40, w-4*w/40, h/2-2*w/40, entry.title, 12, 0xB5A17A);
        const auto b = std::string("item") + std::to_string(depth);
        Label(clip, b.c_str(), depth++, x+2*w/40, yy+h/2, w-4*w/40, h/2-2*w/40, (twoHanded && std::string_view(entry.title) == "TWO-HANDED") ? "Occupied" : entry.displayName.c_str(), 14, 0xFFFFFF);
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

}
