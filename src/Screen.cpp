#include "PCH.h"
#include "Modules.h"
#include <Windows.h>
#include "FlickCompat.h"
#include "FUCK_API.h"
#include "IconsGameIcons.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>

// The Destiny-inspired character screen, drawn through FLICK's overlay on top of the
// InventoryMenu while Aether's character view is active. All geometry is expressed in
// "design pixels" of a 941-pixel-tall reference frame and scaled by u = height / 941,
// with the equipment columns anchored to the screen centre (where SPII frames the player).
//
// Threading: the game thread builds a Model snapshot (plain strings and numbers, never
// form pointers); the render thread copies it under a lock each frame and draws it.
namespace Aether {
namespace {
struct SlotView {
    std::string title, name, art;
    Rarity rarity = Rarity::kEmpty;
    Glyph glyph = Glyph::kSword;
    bool stowed = false, occupied = false;
};
struct Model {
    Identity id;
    Vitals vitals;
    std::array<SlotView, 12> slots;  // 0-5 left column, 6-11 right column
    std::string title;
    bool header = true, footer = true;
    double tile = 0.104, gap = 0.0085, left = 0.47, right = 0.47, top = 0.187;
};

std::mutex mutex;
Model model;
std::atomic_bool visible{false};
std::atomic_int framesLogged{0};
std::atomic_int selected{kRightHand};
bool available = false;
constexpr int kSlots = 12;

// ---------------------------------------------------------------- colours
ImVec4 Hex(std::uint32_t rgb, float a = 1.0f)
{
    return {((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, a};
}
ImVec4 Fade(ImVec4 c, float a) { c.w *= a; return c; }
ImVec4 Mix(const ImVec4& a, const ImVec4& b, float t)
{
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
}

const ImVec4 kInk = Hex(0xEEF1F3);         // primary text
const ImVec4 kMuted = Hex(0xC3CAD1);       // labels
const ImVec4 kDim = Hex(0x8E99A3);         // tertiary text
const ImVec4 kGold = Hex(0xE6C477);        // selection, armour value
const ImVec4 kGoldName = Hex(0xE3C27A);    // selected item name
const ImVec4 kBand = Hex(0x070B10, 0.80f); // header / footer bands
const ImVec4 kRule = Hex(0x9FB3C0, 0.38f); // hairlines
const ImVec4 kTeal = Hex(0x4CC6DC);        // XP, emblem accents
const ImVec4 kFrame = Hex(0xDCE1E6, 0.95f);

struct Tier { ImVec4 top, bottom; };
Tier TierColours(Rarity r)
{
    switch (r) {
    case Rarity::kCommon: return {Hex(0x6C7077), Hex(0x3A3E44)};
    case Rarity::kUncommon: return {Hex(0x3F7B50), Hex(0x1E3B27)};
    case Rarity::kRare: return {Hex(0x56779F), Hex(0x283952)};
    case Rarity::kLegendary: return {Hex(0x6B4588), Hex(0x2C1A3A)};
    case Rarity::kExotic: return {Hex(0xD9B352), Hex(0x86601E)};
    default: return {Hex(0x161C24, 0.78f), Hex(0x0C1016, 0.78f)};
    }
}

const char* GlyphIcon(Glyph g)
{
    switch (g) {
    case Glyph::kSword: return ICON_GI_BROADSWORD;
    case Glyph::kGreatsword: return ICON_GI_RELIC_BLADE;
    case Glyph::kAxe: return ICON_GI_BATTLE_AXE;
    case Glyph::kMace: return ICON_GI_FLANGED_MACE;
    case Glyph::kBow: return ICON_GI_BOW_ARROW;
    case Glyph::kCrossbow: return ICON_GI_CROSSBOW;
    case Glyph::kAmmo: return ICON_GI_ARROW_CLUSTER;
    case Glyph::kDagger: return ICON_GI_PLAIN_DAGGER;
    case Glyph::kSpell: return ICON_GI_MAGIC_SWIRL;
    case Glyph::kStaff: return ICON_GI_WIZARD_STAFF;
    case Glyph::kShield: return ICON_GI_CHECKED_SHIELD;
    case Glyph::kTorch: return ICON_GI_TORCH;
    case Glyph::kHead: return ICON_GI_VISORED_HELM;
    case Glyph::kChest: return ICON_GI_BREASTPLATE;
    case Glyph::kHands: return ICON_GI_GAUNTLET;
    case Glyph::kFeet: return ICON_GI_BOOTS;
    case Glyph::kAmulet: return ICON_GI_EMERALD_NECKLACE;
    case Glyph::kRing: return ICON_GI_DIAMOND_RING;
    case Glyph::kShout: return ICON_GI_SONIC_SHOUT;
    }
    return ICON_GI_BROADSWORD;
}

// ---------------------------------------------------------------- drawing helpers
ImVec2 P(float x, float y) { return {x, y}; }

void Rect(float x0, float y0, float x1, float y1, const ImVec4& c) { FUCK::DrawRectFilled(P(x0, y0), P(x1, y1), c); }
void Frame(float x0, float y0, float x1, float y1, const ImVec4& c, float t) { FUCK::DrawRect(P(x0, y0), P(x1, y1), c, 0.0f, t); }
void Line(float x0, float y0, float x1, float y1, const ImVec4& c, float t) { FUCK::DrawLine(P(x0, y0), P(x1, y1), c, t); }

// Vertical gradient as stacked bands (FLICK exposes no multi-colour fill).
void Gradient(float x0, float y0, float x1, float y1, const ImVec4& top, const ImVec4& bottom, int bands = 14)
{
    const float h = (y1 - y0) / bands;
    for (int i = 0; i < bands; ++i) {
        const float t = (i + 0.5f) / bands;
        Rect(x0, y0 + h * i, x1, y0 + h * (i + 1) + 0.5f, Mix(top, bottom, t));
    }
}
// Horizontal fade from transparent at both ends to `c` in the middle.
void HBand(float x0, float y0, float x1, float y1, const ImVec4& c, float edge, int bands = 10)
{
    const float w = edge / bands;
    for (int i = 0; i < bands; ++i) {
        const float a = (i + 0.5f) / bands;
        Rect(x0 + w * i, y0, x0 + w * (i + 1), y1, Fade(c, a));
        Rect(x1 - w * (i + 1), y0, x1 - w * i, y1, Fade(c, a));
    }
    Rect(x0 + edge, y0, x1 - edge, y1, c);
}
void Diamond(float cx, float cy, float r, const ImVec4& c, bool filled, float t = 1.0f)
{
    const ImVec2 a{cx, cy - r}, b{cx + r, cy}, d{cx, cy + r}, e{cx - r, cy};
    if (filled) FUCK::DrawQuadFilled(a, b, d, e, c);
    else FUCK::DrawQuad(a, b, d, e, c, t);
}

enum class Face { kLight, kMedium, kBold, kIcons };
ImFont* FontFor(Face f)
{
    switch (f) {
    case Face::kLight: return FUCK::GetFont(FUCK::Font::kLight);
    case Face::kBold: return FUCK::GetFont(FUCK::Font::kBold);
    case Face::kIcons: return FUCK::GetFont(FUCK::Font::kGameIcons);
    default: return FUCK::GetFont(FUCK::Font::kMedium);
    }
}
struct FontScope {
    FontScope(Face f, float px) { FUCK::PushFont(FontFor(f), px); }
    ~FontScope() { FUCK::PopFont(); }
};

void Put(float x, float y, const char* text, const ImVec4& c)
{
    FUCK::SetCursorScreenPos(P(x, y));
    FUCK::TextColored(c, "%s", text);
}
// Width of text drawn with extra letter spacing.
float SpacedWidth(std::string_view text, float tracking)
{
    float w = 0.0f;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch[2]{text[i], 0};
        w += FUCK::CalcTextSize(ch).x + (i + 1 < text.size() ? tracking : 0.0f);
    }
    return w;
}
// align: 0 left, 0.5 centre, 1 right of x.
void Spaced(float x, float y, std::string_view text, const ImVec4& c, float tracking, float align = 0.0f)
{
    x -= SpacedWidth(text, tracking) * align;
    for (const char ch : text) {
        const char s[2]{ch, 0};
        Put(x, y, s, c);
        x += FUCK::CalcTextSize(s).x + tracking;
    }
}
void Aligned(float x, float y, const std::string& text, const ImVec4& c, float align)
{
    Put(x - FUCK::CalcTextSize(text.c_str()).x * align, y, text.c_str(), c);
}
// Trims to fit `maxWidth`, adding "..." when cut.
std::string Fit(const std::string& text, float maxWidth)
{
    if (maxWidth <= 0.0f) return {};
    if (FUCK::CalcTextSize(text.c_str()).x <= maxWidth) return text;
    std::string cut = text;
    while (!cut.empty() && FUCK::CalcTextSize((cut + "...").c_str()).x > maxWidth) cut.pop_back();
    return cut.empty() ? std::string() : cut + "...";
}
void Icon(float cx, float cy, const char* glyph, float px, const ImVec4& c)
{
    FontScope f(Face::kIcons, px);
    const auto size = FUCK::CalcTextSize(glyph);
    Put(cx - size.x * 0.5f, cy - size.y * 0.5f, glyph, c);
}
std::string Upper(std::string s)
{
    for (auto& ch : s) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    return s;
}
std::string Thousands(int value)
{
    std::string digits = std::to_string(std::abs(value)), out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return value < 0 ? "-" + out : out;
}

// ---------------------------------------------------------------- tiles
struct Box { float x0, y0, x1, y1; bool Contains(ImVec2 p) const { return p.x >= x0 && p.x < x1 && p.y >= y0 && p.y < y1; } };

class Artwork {
    std::map<std::string, FUCK::Image> images;
public:
    ImTextureID Get(const std::string& path)
    {
        if (path.empty() || !ArtworkReady(path)) return static_cast<ImTextureID>(0);
        auto it = images.find(path);
        if (it == images.end()) {
            FUCK::ImageRequest req;
            req.path = path.c_str();
            it = images.emplace(path, FUCK::Image::Request(req)).first;
        }
        return it->second.IsReady() ? it->second.GetID() : static_cast<ImTextureID>(0);
    }
};

void Brackets(const Box& b, float off, float arm, float t, const ImVec4& c)
{
    const float x0 = b.x0 - off, y0 = b.y0 - off, x1 = b.x1 + off, y1 = b.y1 + off;
    Line(x0, y0, x0 + arm, y0, c, t); Line(x0, y0, x0, y0 + arm, c, t);
    Line(x1, y0, x1 - arm, y0, c, t); Line(x1, y0, x1, y0 + arm, c, t);
    Line(x0, y1, x0 + arm, y1, c, t); Line(x0, y1, x0, y1 - arm, c, t);
    Line(x1, y1, x1 - arm, y1, c, t); Line(x1, y1, x1, y1 - arm, c, t);
}

void DrawTile(const Box& b, const SlotView& s, bool isSelected, float u, Artwork& art)
{
    const float side = b.x1 - b.x0;
    const bool empty = s.rarity == Rarity::kEmpty;
    const float alpha = s.stowed ? 0.55f : 1.0f;
    const auto tier = TierColours(s.rarity);
    Gradient(b.x0, b.y0, b.x1, b.y1, Fade(tier.top, alpha), Fade(tier.bottom, alpha));
    if (!empty) {
        // Soft light behind the artwork, as on the reference tiles.
        const float cx = (b.x0 + b.x1) * 0.5f, cy = (b.y0 + b.y1) * 0.5f;
        for (int i = 4; i >= 1; --i)
            FUCK::DrawCircleFilled(P(cx, cy), side * 0.11f * i, Hex(0xFFFFFF, 0.025f * alpha), 32);
    }
    const auto tex = empty ? static_cast<ImTextureID>(0) : art.Get(s.art);
    if (tex) {
        const float inset = side * 0.06f;
        FUCK::AddImage(tex, P(b.x0 + inset, b.y0 + inset), P(b.x1 - inset, b.y1 - inset), P(0, 0), P(1, 1), ImVec4(1, 1, 1, alpha));
    } else {
        // No model (spells, shouts), still rendering, or an empty slot: a large glyph.
        const float a = empty ? 0.16f : 0.85f * alpha;
        Icon((b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, GlyphIcon(s.glyph), side * 0.48f, Fade(kInk, a));
    }
    if (s.occupied) Line(b.x0 + side * 0.18f, b.y1 - side * 0.18f, b.x1 - side * 0.18f, b.y0 + side * 0.18f, Fade(kMuted, 0.35f), 1.5f * u);
    // Frame: bright outer edge, dark inner hairline.
    Frame(b.x0, b.y0, b.x1, b.y1, empty ? Fade(kFrame, 0.30f) : Fade(kFrame, alpha), 2.2f * u);
    if (!empty) Frame(b.x0 + 2.5f * u, b.y0 + 2.5f * u, b.x1 - 2.5f * u, b.y1 - 2.5f * u, Hex(0x000000, 0.35f), 1.0f * u);
    if (!empty) Icon(b.x0 + 13.0f * u, b.y0 + 13.0f * u, GlyphIcon(s.glyph), 15.0f * u, Fade(kInk, 0.92f * alpha));
    if (isSelected) {
        Frame(b.x0 - 3.0f * u, b.y0 - 3.0f * u, b.x1 + 3.0f * u, b.y1 + 3.0f * u, Fade(kGold, 0.35f), 1.0f * u);
        Brackets(b, 7.0f * u, 16.0f * u, 2.6f * u, kGold);
    }
}

// Label beside a tile: slot title only, or item name over title when selected.
void DrawLabel(const Box& b, const SlotView& s, bool isSelected, bool leftSide, float u, float limit)
{
    const float x = leftSide ? b.x0 - 19.0f * u : b.x1 + 23.0f * u;
    const float align = leftSide ? 1.0f : 0.0f;
    const float cy = (b.y0 + b.y1) * 0.5f;
    const float room = leftSide ? x - limit : limit - x;
    std::string title = s.title;
    if (s.stowed) title += "  -  STOWED";
    if (isSelected && s.rarity != Rarity::kEmpty) {
        {
            FontScope f(Face::kMedium, 23.0f * u);
            Aligned(x, cy - 25.0f * u, Fit(s.name, room), kGoldName, align);
        }
        FontScope f(Face::kLight, 14.5f * u);
        Spaced(x, cy + 3.0f * u, title, kMuted, 2.6f * u, align);
        return;
    }
    if (isSelected && s.occupied) {
        {
            FontScope f(Face::kMedium, 20.0f * u);
            Aligned(x, cy - 23.0f * u, "Two-handed grip", kDim, align);
        }
        FontScope f(Face::kLight, 14.5f * u);
        Spaced(x, cy + 3.0f * u, title, kMuted, 2.6f * u, align);
        return;
    }
    FontScope f(Face::kLight, 15.5f * u);
    Spaced(x, cy - 9.0f * u, title, isSelected ? kInk : Fade(kMuted, s.rarity == Rarity::kEmpty ? 0.6f : 1.0f), 3.0f * u, align);
}

// The shout/power emblem above the weapon column.
void DrawEmblem(float cx, float cy, float r, const SlotView& s, bool isSelected, float u)
{
    const bool empty = s.rarity == Rarity::kEmpty;
    Diamond(cx, cy, r * 1.22f, Hex(0x9FD8E0, 0.25f), false, 1.0f * u);
    FUCK::DrawCircle(P(cx, cy), r * 1.02f, Hex(0x9FD8E0, 0.16f), 48, 1.0f * u);
    for (const float dx : {-1.0f, 1.0f}) Diamond(cx + dx * r * 1.22f, cy, 4.0f * u, Hex(0xBFE3EA, 0.7f), false, 1.0f * u);
    Diamond(cx, cy - r * 1.22f, 4.0f * u, Hex(0xBFE3EA, 0.7f), false, 1.0f * u);
    Diamond(cx, cy + r * 1.22f, 4.0f * u, Hex(0xBFE3EA, 0.7f), false, 1.0f * u);
    // Filled diamond, teal gradient approximated by nested diamonds.
    const ImVec4 outer = empty ? Hex(0x14232A, 0.85f) : Hex(0x1B5E66);
    const ImVec4 inner = empty ? Hex(0x1A2C33, 0.85f) : Hex(0x58B7BF);
    for (int i = 0; i < 10; ++i) Diamond(cx, cy, r * (1.0f - i * 0.085f), Mix(outer, inner, i / 9.0f), true);
    Diamond(cx, cy, r, Hex(0xE6F4F6, empty ? 0.3f : 0.95f), false, 2.2f * u);
    Diamond(cx, cy, r - 5.0f * u, Hex(0xE6F4F6, 0.35f), false, 1.0f * u);
    Icon(cx, cy, empty ? ICON_GI_SPIKED_DRAGON_HEAD : GlyphIcon(s.glyph), r * 0.95f, Hex(0xF2FBFC, empty ? 0.25f : 0.95f));
    if (isSelected) {
        Diamond(cx, cy, r + 8.0f * u, kGold, false, 2.4f * u);
    }
}

void DrawHeader(const Model& m, float W, float u)
{
    const float h = 88.0f * u;
    Rect(0, 0, W, h, kBand);
    for (int i = 0; i < 8; ++i) Rect(0, h + i * 3.0f * u, W, h + (i + 1) * 3.0f * u, Hex(0x070B10, 0.30f * (1.0f - i / 8.0f)));
    Line(0, h, W, h, kRule, 1.4f * u);
    // Emblem medallion.
    const float ex = 142.0f * u, ey = 46.0f * u;
    FUCK::DrawCircleFilled(P(ex, ey), 36.0f * u, Hex(0x0B1218, 0.95f), 48);
    FUCK::DrawCircle(P(ex, ey), 36.0f * u, Hex(0xDDE4E8, 0.92f), 48, 2.2f * u);
    FUCK::DrawCircle(P(ex, ey), 31.0f * u, Hex(0xDDE4E8, 0.35f), 48, 1.0f * u);
    Icon(ex, ey, ICON_GI_WOLF_HEAD, 42.0f * u, Hex(0xE9EEF1));
    Line(210.0f * u, 16.0f * u, 210.0f * u, 72.0f * u, kRule, 1.2f * u);
    {
        FontScope f(Face::kBold, 34.0f * u);
        Put(240.0f * u, 4.0f * u, m.id.name.c_str(), kInk);
    }
    {
        FontScope f(Face::kLight, 15.0f * u);
        std::string line = Upper(m.id.race);
        line += (line.empty() ? "" : "   /   ");
        line += "LEVEL " + std::to_string(m.id.level);
        Spaced(240.0f * u, 41.0f * u, line, kMuted, 3.0f * u);
    }
    const float bx = 240.0f * u, by = 67.0f * u, bw = 274.0f * u, bh = 6.0f * u;
    Rect(bx, by, bx + bw, by + bh, Hex(0x0E151B, 0.95f));
    Rect(bx, by, bx + bw * m.id.xp, by + bh, kTeal);
    Frame(bx, by, bx + bw, by + bh, Hex(0x9FB3C0, 0.45f), 1.0f * u);

    // Tabs (static for now: only CHARACTER is live), gear and divider at the right edge.
    static constexpr const char* tabs[] = {"MAP", "SKILLS", "CHARACTER", "INVENTORY", "MAGIC", "JOURNAL"};
    const float gearX = W - 111.0f * u;
    Icon(gearX, 44.0f * u, ICON_GI_COG, 30.0f * u, kInk);
    Line(W - 156.0f * u, 16.0f * u, W - 156.0f * u, 72.0f * u, kRule, 1.2f * u);
    float x = W - 188.0f * u;
    for (int i = 5; i >= 0; --i) {
        const bool active = i == 2;
        FontScope f(active ? Face::kMedium : Face::kLight, 16.5f * u);
        const float tracking = 2.8f * u;
        const float w = SpacedWidth(tabs[i], tracking);
        x -= w;
        Spaced(x, 33.0f * u, tabs[i], active ? kInk : Hex(0xB9C2CA), tracking);
        if (active) Line(x - 12.0f * u, 83.0f * u, x + w + 12.0f * u, 83.0f * u, kInk, 2.6f * u);
        x -= 52.0f * u;
    }
}

void DrawFooter(const Model& m, float W, float H, float u, bool gamepad)
{
    const float y0 = H - 65.0f * u;
    for (int i = 0; i < 8; ++i) Rect(0, y0 - (i + 1) * 3.0f * u, W, y0 - i * 3.0f * u, Hex(0x070B10, 0.30f * (1.0f - i / 8.0f)));
    Rect(0, y0, W, H, kBand);
    Line(0, y0, W, y0, kRule, 1.4f * u);
    const float cy = y0 + 32.0f * u;
    Icon(76.0f * u, cy, ICON_GI_KNAPSACK, 26.0f * u, kInk);
    {
        FontScope f(Face::kMedium, 20.0f * u);
        const auto carry = std::to_string(m.vitals.carry) + " / " + std::to_string(m.vitals.carryMax);
        Put(102.0f * u, cy - 12.0f * u, carry.c_str(), m.vitals.carry > m.vitals.carryMax ? Hex(0xE0705F) : kInk);
        Line(225.0f * u, cy - 15.0f * u, 225.0f * u, cy + 15.0f * u, kRule, 1.2f * u);
        Icon(263.0f * u, cy, ICON_GI_TWO_COINS, 26.0f * u, kGold);
        Put(291.0f * u, cy - 12.0f * u, Thousands(m.vitals.gold).c_str(), kInk);
    }
    // Key hints: only actions this screen really performs.
    struct Hint { const char* key; const char* action; };
    const Hint hints[] = {
        {gamepad ? "D-PAD" : "ARROWS", "Select"},
        {gamepad ? "B" : "Esc", "Close"},
    };
    float x = W - 62.0f * u;
    for (int i = static_cast<int>(std::size(hints)) - 1; i >= 0; --i) {
        FontScope f(Face::kMedium, 18.0f * u);
        const float aw = FUCK::CalcTextSize(hints[i].action).x;
        x -= aw;
        Put(x, cy - 11.0f * u, hints[i].action, kInk);
        const float kw = FUCK::CalcTextSize(hints[i].key).x + 14.0f * u;
        x -= 10.0f * u + kw;
        Frame(x, cy - 13.0f * u, x + kw, cy + 13.0f * u, Hex(0xDCE1E6, 0.8f), 1.4f * u);
        Put(x + 7.0f * u, cy - 11.0f * u, hints[i].key, kInk);
        x -= 34.0f * u;
    }
}

void DrawStats(const Model& m, float sx, float top, float u)
{
    {
        FontScope f(Face::kLight, 19.0f * u);
        Spaced(sx - 51.0f * u, top + 14.0f * u, "ARMOR", kInk, 3.2f * u, 0.5f);
    }
    float numberLeft;
    {
        FontScope f(Face::kBold, 58.0f * u);
        const auto text = std::to_string(m.vitals.armor);
        numberLeft = sx - FUCK::CalcTextSize(text.c_str()).x;
        Put(numberLeft, top + 38.0f * u, text.c_str(), kGold);
    }
    Icon(numberLeft - 32.0f * u, top + 68.0f * u, ICON_GI_CHECKED_SHIELD, 38.0f * u, Hex(0xDDE4E8));
    Line(sx - 142.0f * u, top + 121.0f * u, sx, top + 121.0f * u, kRule, 1.2f * u);
    struct Row { const char* glyph; ImVec4 colour; int value; };
    const Row rows[] = {
        {ICON_GI_HEARTS, Hex(0xE0525C), m.vitals.health},
        {ICON_GI_SPARKLES, Hex(0x56B2EE), m.vitals.magicka},
        {ICON_GI_FOCUSED_LIGHTNING, Hex(0x5CD46C), m.vitals.stamina},
    };
    for (int i = 0; i < 3; ++i) {
        const float cy = top + (161.0f + 58.0f * i) * u;
        Icon(sx - 94.0f * u, cy, rows[i].glyph, 26.0f * u, rows[i].colour);
        FontScope f(Face::kMedium, 27.0f * u);
        Aligned(sx - 10.0f * u, cy - 16.0f * u, std::to_string(rows[i].value), kInk, 1.0f);
        if (i < 2) Line(sx - 112.0f * u, cy + 29.0f * u, sx, cy + 29.0f * u, Hex(0x9FB3C0, 0.22f), 1.0f * u);
    }
}

void DrawBanner(const std::string& title, float cx, float cy, float u)
{
    if (title.empty()) return;
    const float hw = 262.0f * u, hh = 22.0f * u;
    HBand(cx - hw, cy - hh, cx + hw, cy + hh, Hex(0x0E2C30, 0.78f), 90.0f * u);
    for (const float y : {cy - hh, cy + hh}) {
        HBand(cx - hw - 6.0f * u, y - 0.6f * u, cx + hw + 6.0f * u, y + 0.6f * u, Hex(0x8FC9CF, 0.65f), 120.0f * u);
    }
    for (const float dx : {-1.0f, 1.0f}) {
        Line(cx + dx * (hw - 20.0f * u), cy, cx + dx * (hw + 30.0f * u), cy, Hex(0x8FC9CF, 0.55f), 1.0f * u);
        Diamond(cx + dx * (hw - 4.0f * u), cy, 5.0f * u, Hex(0xBFE3EA, 0.85f), false, 1.2f * u);
    }
    FontScope f(Face::kLight, 25.0f * u);
    const auto text = Upper(title);
    const float tracking = 15.0f * u;
    Spaced(cx, cy - 15.0f * u, text, kInk, tracking, 0.5f);
}

class ScreenWindow final : public FUCK::IWindow {
    Artwork art;
    ImVec2 lastMouse{-1.0f, -1.0f};
    bool loggedInput = false;
public:
    const char* Id() const override { return "AetherCharacterScreen"; }
    const char* Title() const override { return "Aether Character Screen"; }
    bool IsOpen() const override { return visible.load(); }
    void SetOpen(bool open) override { if (!open) visible.store(false); }
    FUCK::WindowFlags GetFlags() const override
    {
        using F = FUCK::WindowFlags;
        return F::kNoDecoration | F::kNoBackground | F::kNoResize | F::kNoMove | F::kPassInputToGame |
               F::kCustomPosition | F::kIgnoreUserScale | F::kFadeInQuick | F::kNoFocusOnAppearing;
    }
    // Oversized by a margin on every side so ImGui's window-padding clip inset falls
    // off-screen; everything is drawn in absolute screen coordinates regardless.
    static constexpr float kBleed = 48.0f;
    ImVec2 GetDefaultPos() const override { return {-kBleed, -kBleed}; }
    ImVec2 GetDefaultSize() const override
    {
        const auto d = FUCK::GetDisplaySize();
        return {d.x + 2 * kBleed, d.y + 2 * kBleed};
    }

    // Arrow keys / d-pad move the selection. Item actions of the hidden inventory list are
    // swallowed so nothing is equipped or dropped from a list the player cannot see.
    bool OnAsyncInput(const void* event) override
    {
        if (!visible.load() || !event) return false;
        if (!loggedInput) { loggedInput = true; spdlog::info("Aether screen: receiving input"); }
        bool consume = false;
        for (auto* e = *static_cast<const RE::InputEvent* const*>(event); e; e = e->next) {
            if (e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) continue;
            const auto* button = e->AsButtonEvent();
            if (!button) continue;
            const auto code = button->GetIDCode();
            const auto device = button->GetDevice();
            int dx = 0, dy = 0;
            bool block = false;
            if (device == RE::INPUT_DEVICE::kKeyboard) {
                using K = RE::BSKeyboardDevice::Key;
                if (code == K::kUp) dy = -1; else if (code == K::kDown) dy = 1;
                else if (code == K::kLeft) dx = -1; else if (code == K::kRight) dx = 1;
                // E, R, F, T, Enter: equip, drop, favourite, charge, activate.
                block = code == K::kE || code == K::kR || code == K::kF || code == K::kT || code == K::kEnter;
            } else if (device == RE::INPUT_DEVICE::kGamepad) {
                using G = RE::BSWin32GamepadDevice::Key;
                if (code == G::kUp) dy = -1; else if (code == G::kDown) dy = 1;
                else if (code == G::kLeft) dx = -1; else if (code == G::kRight) dx = 1;
                block = code == G::kA || code == G::kX || code == G::kY;
            } else {
                continue;
            }
            if (dx || dy) {
                consume = true;
                if (button->IsDown()) Move(dx, dy);
            }
            consume = consume || block;
        }
        return consume;
    }

    static void Move(int dx, int dy)
    {
        int s = selected.load();
        int column = s / 6, row = s % 6;
        if (dx) column = std::clamp(column + dx, 0, 1);
        if (dy) row = std::clamp(row + dy, 0, 5);
        selected.store(column * 6 + row);
    }

    void Draw() override
    {
        if (!visible.load()) return;
        const bool logFrame = framesLogged.load() < 1;
        if (logFrame) spdlog::info("Aether step: first frame begins");
        DrawScreen();
        if (logFrame) { framesLogged.store(1); spdlog::info("Aether step: first frame done"); }
    }

    void DrawScreen()
    {
        Model m;
        {
            std::lock_guard lock(mutex);
            m = model;
        }
        const ImVec2 display = FUCK::GetDisplaySize();
        const float W = display.x, H = display.y;
        if (W < 320.0f || H < 240.0f) return;
        const float u = H / 941.0f;
        const float cx = W * 0.5f;

        const float tile = static_cast<float>(m.tile * H);
        const float pitch = tile + static_cast<float>(m.gap * H);
        const float rightX = cx + static_cast<float>(m.right * H);
        const float leftX = cx - static_cast<float>(m.left * H) - tile;
        const float rightTop = static_cast<float>(m.top * H);
        const float leftTop = rightTop + pitch;  // five weapon tiles, bottom-aligned with armour

        std::array<Box, kSlots> boxes{};
        const float emblemR = tile * 0.68f;
        const float emblemY = leftTop - tile * 0.94f;
        boxes[0] = {leftX + tile * 0.5f - emblemR, emblemY - emblemR, leftX + tile * 0.5f + emblemR, emblemY + emblemR};
        for (int i = 1; i < 6; ++i) {
            const float y = leftTop + (i - 1) * pitch;
            boxes[i] = {leftX, y, leftX + tile, y + tile};
        }
        for (int i = 0; i < 6; ++i) {
            const float y = rightTop + i * pitch;
            boxes[6 + i] = {rightX, y, rightX + tile, y + tile};
        }

        // Mouse hover selects, but only once the mouse has actually moved.
        const ImVec2 mouse = FUCK::GetMousePos();
        if (lastMouse.x >= 0.0f && (mouse.x != lastMouse.x || mouse.y != lastMouse.y)) {
            for (int i = 0; i < kSlots; ++i)
                if (boxes[i].Contains(mouse)) { selected.store(i); break; }
        }
        lastMouse = mouse;
        const int sel = std::clamp(selected.load(), 0, kSlots - 1);

        if (m.header) DrawHeader(m, W, u);
        if (m.footer) DrawFooter(m, W, H, u, FUCK::GetInputDevice() == FUCK::InputDevice::kGamepad);
        DrawBanner(m.title, cx, H * (761.0f / 941.0f), u);
        DrawStats(m, rightX - 41.0f * u, rightTop, u);

        DrawEmblem(leftX + tile * 0.5f, emblemY, emblemR, m.slots[0], sel == 0, u);
        if (sel == 0) DrawLabel(boxes[0], m.slots[0], true, true, u, 12.0f * u);
        for (int i = 1; i < kSlots; ++i) {
            DrawTile(boxes[i], m.slots[i], sel == i, u, art);
            const bool leftSide = i < 6;
            DrawLabel(boxes[i], m.slots[i], sel == i, leftSide, u, leftSide ? 12.0f * u : W - 12.0f * u);
        }
    }
};
ScreenWindow window;

SlotView View(const Entry& e)
{
    SlotView v;
    v.title = e.title;
    v.name = e.displayName;
    v.rarity = e.rarity;
    v.glyph = e.glyph;
    v.stowed = e.stowed;
    v.occupied = e.occupied;
    if (e.item && Layout().artwork) v.art = RequestArtwork(e.item);
    return v;
}
}

bool ScreenAvailable() { return available; }

void InstallScreen()
{
    available = FUCK::GetInterface() != nullptr;
    if (available) FUCK::RegisterWindow(&window);
    spdlog::info("Aether character screen available={}", available);
}

void OpenScreen(RE::PlayerCharacter* player)
{
    if (!available || !player) return;
    // Step markers: the log is flushed per line, so the last one shows where a crash happened.
    spdlog::info("Aether step: reading equipment");
    const auto equipment = ReadEquipment(player);
    Model next;
    spdlog::info("Aether step: reading identity");
    next.id = ReadIdentity(player);
    spdlog::info("Aether step: reading vitals");
    next.vitals = ReadVitals(player);
    spdlog::info("Aether step: requesting artwork (enabled={})", Layout().artwork);
    for (int i = 0; i < 6; ++i) {
        next.slots[i] = View(equipment.left[i]);
        next.slots[6 + i] = View(equipment.right[i]);
    }
    const auto& layout = Layout();
    next.title = layout.title;
    next.header = layout.header;
    next.footer = layout.footer;
    next.tile = layout.tile;
    next.gap = layout.gap;
    next.left = layout.left;
    next.right = layout.right;
    next.top = layout.top;
    {
        std::lock_guard lock(mutex);
        model = std::move(next);
    }
    selected.store(kRightHand);
    framesLogged = 0;
    visible.store(true);
    spdlog::info("Aether step: screen shown, waiting for first frame");
}

void RefreshScreen(RE::PlayerCharacter* player)
{
    if (!visible.load() || !player) return;
    const auto vitals = ReadVitals(player);
    std::lock_guard lock(mutex);
    model.vitals = vitals;
}

void CloseScreen() { visible.store(false); }
}
