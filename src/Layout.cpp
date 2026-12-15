#include "PCH.h"
#include "Modules.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>

namespace Aether {
namespace {
LayoutSettings settings;
constexpr wchar_t path[] = L".\\Data\\SKSE\\Plugins\\AetherInventory.ini";
double Read(const wchar_t* section, const wchar_t* key, double fallback, double lo, double hi) {
    wchar_t buffer[64]{};
    if (!GetPrivateProfileStringW(section, key, L"", buffer, 64, path)) return fallback;
    wchar_t* end = nullptr;
    const double value = std::wcstod(buffer, &end);
    if (end == buffer || *end != L'\0' || !std::isfinite(value)) return fallback;
    return std::clamp(value, lo, hi);
}
std::string ReadText(const char* section, const char* key, const std::string& fallback) {
    char buffer[128]{};
    const char sentinel[] = "\x01";
    GetPrivateProfileStringA(section, key, sentinel, buffer, sizeof(buffer), ".\\Data\\SKSE\\Plugins\\AetherInventory.ini");
    if (std::string_view(buffer) == sentinel) return fallback;
    std::string text(buffer);
    // Keep to printable ASCII: the title is drawn with the game font, char by char.
    std::erase_if(text, [](char ch) { return ch < 0x20 || ch > 0x7E; });
    return text;
}
}
const LayoutSettings& Layout() { return settings; }
void LoadLayout() {
    LayoutSettings v;
    v.tile = Read(L"Layout", L"Tile", v.tile, 0.05, 0.14);
    v.gap = Read(L"Layout", L"Gap", v.gap, 0.0, 0.04);
    v.left = Read(L"Layout", L"Left", v.left, 0.12, 0.65);
    v.right = Read(L"Layout", L"Right", v.right, 0.12, 0.65);
    v.top = Read(L"Layout", L"Top", v.top, 0.02, 0.30);
    v.tile = std::min(v.tile, (0.96 - v.top - 5 * v.gap) / 6);
    v.title = ReadText("Screen", "Title", v.title);
    v.header = Read(L"Screen", L"Header", 1, 0, 1) != 0;
    v.footer = Read(L"Screen", L"Footer", 1, 0, 1) != 0;
    v.overlay = Read(L"Screen", L"Overlay", 1, 0, 1) != 0;
    v.artwork = Read(L"Screen", L"Artwork", 1, 0, 1) != 0;
    v.centerCamera = Read(L"Camera", L"Enabled", 1, 0, 1) != 0;
    v.zoom = static_cast<float>(Read(L"Camera", L"Zoom", v.zoom, 0.30, 0.98));
    v.cameraX = static_cast<float>(Read(L"Camera", L"X", v.cameraX, -0.5, 0.5));
    v.cameraY = static_cast<float>(Read(L"Camera", L"Y", v.cameraY, -0.5, 0.5));
    settings = v;
    spdlog::info("Aether layout: tile={} gap={} left={} right={} top={} zoom={} title='{}' overlay={} artwork={}", v.tile, v.gap, v.left, v.right, v.top, v.zoom, v.title, v.overlay, v.artwork);
}
}
