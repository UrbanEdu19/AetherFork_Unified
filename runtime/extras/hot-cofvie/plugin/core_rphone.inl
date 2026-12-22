// Part of hotcofvie_core.cpp. The phone pages drawn BY THE GAME on the phone's screen (1.3.4, feature/phone-native), the
// owner's wish of 2026-12-16 ("we don't want an overlay, we want the game to render our stuff on the phone's screen").
// Behind the scripts' saved option (`script phone native on`, off by default); nothing here runs until the scripts ask.
// The plan, its sources and the experiment: DESIGN-phone-native.md in the workspace; the research build (the probe, the
// scene dumps, the swap of any screen, the other bindings, the test pages, the transitions watch) is research/phone-native.
//
// How: the phone's app screens are scene files the game reads (RBF0, tools/rbf0.py). The host hooks the scene reader
// (hotcofvie_host.cpp, RbfReaderDetour, through VISE's register_hook) and, armed by `rphone open` from OUR home tile,
// hands the game OUR scene for one read of the stock Weather app's screen within 3 s, then opens that app by the game's
// own transition (the trick of bbc-mods custom-radio, fxceless, GPL-3.0-or-later: src/phone_screen.rs,
// assets/phone_player_screen.xml). Our scene is a black page with one full-screen picture bound to a UI data-model root
// of our own that the host registers (HcvPhonePage, after bbc-mods' own root); the game draws it in the handset like
// any app screen. The picture is the scripts' page (`rphone model ...`), drawn here with GDI+ on a worker thread (never
// in the tick), loaded through VISE's picture path (picture_load: the asset override that already draws our tile's
// icon) and set in the root, which tells the UI. Back on the launcher leaves by the game's exit_app.
// Nothing here touches the adult check, the bookings or the profiles; the overlay pages are the fallback.
void BridgeAppend(const char* key, const std::string& text);   // core_commands.inl: a text for the VISE scripts

namespace rphone {

// ---------------------------------------------------------------- RBF0, written as tools/rbf0.py writes it
// (that writer gives vicerpf's own bytes for bbc-mods' scene, byte for byte: checked 2026-12-16)
struct Rbf {
    std::vector<std::uint8_t> b;
    std::map<std::string, std::uint16_t> names;
    int depth = 0;
    Rbf() { Put("RBF0\xFB\xFF\x01\x00", 8); }
    void Put(const void* p, std::size_t n) {
        const auto* c = static_cast<const std::uint8_t*>(p);
        b.insert(b.end(), c, c + n);
    }
    void U16(std::uint16_t v) { Put(&v, 2); }
    void U32(std::uint32_t v) { Put(&v, 4); }
    void Name(const std::string& s, std::uint16_t flag) {
        auto it = names.find(s);
        if (it != names.end()) { U16(static_cast<std::uint16_t>(it->second | flag)); return; }
        const auto idx = static_cast<std::uint16_t>(names.size());
        names[s] = idx;
        U16(static_cast<std::uint16_t>(idx | flag));
        U16(static_cast<std::uint16_t>(s.size()));
        Put(s.data(), s.size());
    }
    Rbf& Open(const std::string& name, std::initializer_list<std::pair<const char*, const char*>> attrs = {}) {
        Name(name, 0);
        U32(0);
        U16(static_cast<std::uint16_t>(attrs.size()));
        for (const auto& kv : attrs) {
            Name(kv.first, 0x6000);
            const std::size_t n = std::strlen(kv.second);
            U16(static_cast<std::uint16_t>(n));
            Put(kv.second, n);
        }
        ++depth;
        return *this;
    }
    Rbf& Text(const std::string& s) {
        U16(0xFFFD);
        U32(static_cast<std::uint32_t>(s.size() + 1));
        Put(s.c_str(), s.size() + 1);
        return *this;
    }
    Rbf& Close() {
        U16(0xFFFF);
        --depth;
        return *this;
    }
    Rbf& Leaf(const std::string& name, const std::string& text) { return Open(name).Text(text).Close(); }
};


constexpr const char* kScreen = "SCRN_HotCofVIe_Page";
constexpr const char* kOwnKey = "HcvPhonePage._pageTiledTextureId";   // the host's root (hotcofvie_host.cpp, RpRootData)
constexpr const char* kOwnBack = "HcvPhonePage._backEnabled";

void Stretch(Rbf& r) {
    r.Open("LayoutParams");
    r.Leaf("widthContentMode", "CONTENT_MODE_AUTO").Leaf("heightContentMode", "CONTENT_MODE_AUTO");
    r.Leaf("horizontalAlignment", "HALIGN_STRETCH").Leaf("verticalAlignment", "VALIGN_STRETCH");
    r.Close();
}

// Our scene: a black page (bbc-mods' player screen without its picture binding and its four player prompts), one
// stretched picture bound to our root's field (the host's HcvPhonePage), and Back as the stock Weather screen has it
// (EXIT on the CELLPHONE channel, the HashParameters VISF lists as the game's own, mods/intimacy/src/phone.rs:342-352;
// HintText IB_BACK: the game's own "Back" hint), its Enabled and HintVisible bound to HcvPhonePage._backEnabled, as the
// stock notification centre binds its Back to UiHomeScreenApp._enableInputs: off while our scripts drive the page (their
// Back goes up a page), on when they do not (a call came, the page was left), so the game's Back always leads out.
std::vector<std::uint8_t> Scene() {
    Rbf r;
    r.Open("UIScreen");
    Stretch(r);
    r.Open("BehaviorSet").Open("Behaviors").Open("Item", {{"type", "uiScreenHotkeyBehavior"}});
    r.Leaf("Name", "back");
    r.Open("ScriptEventOp").Leaf("EventChannel", "CELLPHONE").Leaf("HashParameter", "EXIT").Close();
    r.Leaf("HintText", "IB_BACK");
    r.Leaf("Message", "rage__fwuiInputMessageBack");
    r.Close().Close().Close();
    r.Open("BindingSet").Open("LinkRequests");
    for (const char* member : {"BehaviorSet.Behaviors.back.Enabled", "BehaviorSet.Behaviors.back.HintVisible"}) {
        r.Open("Item");
        r.Open("MemberPath").Leaf("PathType", "PATH_LOCAL").Leaf("Path", member).Close();
        r.Open("BindingSetup").Leaf("PathType", "PATH_ABSOLUTE").Leaf("Path", kOwnBack).Close();
        r.Close();
    }
    r.Close().Close();
    r.Leaf("Name", kScreen);
    r.Open("Children");
    r.Open("Item", {{"type", "UIRectangle"}});
    Stretch(r);
    r.Leaf("Name", "RECT_HotCofVIe_Black").Leaf("Color", "COLOR_BLACK");
    r.Close();
    r.Open("Item", {{"type", "UIImage"}});
    Stretch(r);
    r.Open("BindingSet").Open("LinkRequests").Open("Item");
    r.Open("MemberPath").Leaf("PathType", "PATH_LOCAL").Leaf("Path", "TiledTextureId").Close();
    r.Open("BindingSetup").Leaf("PathType", "PATH_ABSOLUTE").Leaf("Path", kOwnKey).Close();
    r.Leaf("LinkAttributes", "OPTIONAL_LINK");
    r.Close().Close().Close();
    r.Open("SpecializedLayoutParams", {{"type", "rage__fwuiStretchParams"}}).Leaf("Stretch", "FILL").Close();
    r.Leaf("Name", "IMG_HotCofVIe_Page");
    r.Close();
    r.Close();   // Children
    r.Leaf("InputContextType", "PHONE_HOME");
    r.Open("Screen").Leaf("ID", "phone_app_hotcofvie").Close();
    r.Close();   // UIScreen
    return r.b;
}

// Walks an RBF0 token stream (the selftest's check of what Scene writes): true when every element closes and the
// root closes at the last byte; `strings` gets every name and text in order.
bool Walk(const std::vector<std::uint8_t>& d, std::vector<std::string>* strings) {
    if (d.size() < 10 || std::memcmp(d.data(), "RBF0\xFB\xFF\x01\x00", 8) != 0) return false;
    std::size_t p = 8;
    std::vector<std::string> names;
    int depth = 0;
    auto u16 = [&](std::uint16_t& v) { if (p + 2 > d.size()) return false; std::memcpy(&v, &d[p], 2); p += 2; return true; };
    auto name = [&](std::uint16_t flag, std::string& out) {
        std::uint16_t t = 0;
        if (!u16(t) || (t & 0xF000) != flag) return false;
        const std::size_t idx = t & 0x0FFF;
        if (idx == names.size()) {
            std::uint16_t n = 0;
            if (!u16(n) || p + n > d.size()) return false;
            names.emplace_back(reinterpret_cast<const char*>(&d[p]), n);
            p += n;
        }
        if (idx >= names.size()) return false;
        out = names[idx];
        return true;
    };
    while (p < d.size()) {
        if (p + 2 > d.size()) return false;
        std::uint16_t t = 0;
        std::memcpy(&t, &d[p], 2);
        if (t == 0xFFFF) {
            p += 2;
            if (--depth == 0) return p == d.size();
            if (depth < 0) return false;
            continue;
        }
        if (t == 0xFFFD) {
            p += 2;
            std::uint32_t n = 0;
            if (p + 4 > d.size()) return false;
            std::memcpy(&n, &d[p], 4);
            p += 4;
            if (n == 0 || p + n > d.size() || d[p + n - 1] != 0) return false;
            if (strings) strings->emplace_back(reinterpret_cast<const char*>(&d[p]));
            p += n;
            continue;
        }
        std::string el;
        if (!name(0, el)) return false;
        if (strings) strings->push_back(el);
        std::uint16_t z0 = 0, z1 = 0, count = 0;
        if (!u16(z0) || !u16(z1) || !u16(count)) return false;
        for (std::uint16_t i = 0; i < count; ++i) {
            std::string k;
            std::uint16_t n = 0;
            if (!name(0x6000, k) || !u16(n) || p + n > d.size()) return false;
            if (strings) strings->push_back(k + "=" + std::string(reinterpret_cast<const char*>(&d[p]), n));
            p += n;
        }
        ++depth;
    }
    return false;
}


// ---------------------------------------------------------------- the PNG encoder (GDI+), for VISE's picture_load
bool PngClsid(CLSID& out) {
    UINT n = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&n, &size);
    if (!size) return false;
    std::vector<std::uint8_t> buf(size);
    auto* enc = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(n, size, enc);
    for (UINT i = 0; i < n; ++i)
        if (std::wcscmp(enc[i].MimeType, L"image/png") == 0) { out = enc[i].Clsid; return true; }
    return false;
}

// The test page #n: the Palmline look (hotcofvie_page.luau's colours), a white frame on the very edge and a coloured
// square in each corner (red left top, green right top, blue right bottom, yellow left bottom: is it all there, the
// right way up?), the title, "#n" and the time (does it change while the app is open?), four rows with the n-th one
// chosen (what a page's selection would look like), and the binding at the foot.

// ---------------------------------------------------------------- the real pages: the scripts' page model, drawn here
// The scripts (hotcofvie_page.luau, Page.model) send what their page drawer draws, one message a change:
//   rphone model app=<launcher|relationships|club|palmline|market>|look=<plain|palmline|market>|title=..|sub=..
//                |pic=<path under VISE's scripts folder>|status=..|sel=<n>|r=<kind>|l=<label>|d=<detail>|i=<app>|r=...
// (each value percent-encoded; an r= starts a row; i= a row's round logo: the launcher's rows).
// (third round, the lead: "bring it close to the game's own apps") The look is the stock phone's, measured in the screens
// the probe saved (SCRN_App_Weather, SCRN_HomeScreen_Notification_Center: a 864 x 1536 page, side margins 28-32, a top
// row of 128-130 for the status line and the header, the bottom 40-100 left to the game's prompts) and seen on the
// home screen (rounded translucent cards, white type, round icons, a dark pill): a status line with the game's clock,
// a header with the app's own colour and round logo, cards for the rows (the chosen one in the app's colour), a scroll
// bar when the list is longer than the page, and the foot left to the game's own Back hint when that shows. Drawn in
// page units (288 x 512, the screen's 9:16) at twice the picture's size, then scaled down and lightly sharpened.
// The picture: 288 x 512, or (the default) 512 x 512 squeezed: the phone draws into a 512 x 512 target for its 9:16
// screen (VISE re-deep phone-3d-apps "Path B"), so a 512-wide picture meets it texel for texel across the width
// (VISE answers pictures up to 512 a side).
struct Row {
    std::string kind, label, detail, icon;
};
struct Model {
    std::string app, look = "plain", title, sub, pic, status;
    int sel = 0;
    std::vector<Row> rows;
};

std::string Unpercent(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(s[i + 2]))) {
            out += static_cast<char>(std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

// The model's text (see above) to a Model; false when it says nothing a page needs (no title).
bool ParseModel(const std::string& text, Model& m) {
    m = Model{};
    std::size_t at = 0;
    while (at <= text.size()) {
        std::size_t bar = text.find('|', at);
        if (bar == std::string::npos) bar = text.size();
        const std::string field = text.substr(at, bar - at);
        at = bar + 1;
        const std::size_t eq = field.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = field.substr(0, eq), v = Unpercent(field.substr(eq + 1));
        if (k == "app") m.app = v;
        else if (k == "look") m.look = v;
        else if (k == "title") m.title = v;
        else if (k == "sub") m.sub = v;
        else if (k == "pic") m.pic = v;
        else if (k == "status") m.status = v;
        else if (k == "sel") m.sel = std::atoi(v.c_str());
        else if (k == "r" && m.rows.size() < 60) m.rows.push_back(Row{v, "", "", ""});
        else if (k == "l" && !m.rows.empty()) m.rows.back().label = v;
        else if (k == "d" && !m.rows.empty()) m.rows.back().detail = v;
        else if (k == "i" && !m.rows.empty()) m.rows.back().icon = v;
    }
    return !m.title.empty();
}

std::wstring Wide(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

// The faces: setup's copies under VISE's scripts folder (hotcofvie\fonts\, the faces the overlay draws), else Windows'
// own Segoe UI. Kept for the core's life; the portraits too (a copy in memory: the file is not held).
std::unique_ptr<Gdiplus::PrivateFontCollection> g_faces;
std::unique_ptr<Gdiplus::FontFamily> g_family;
std::map<std::string, std::unique_ptr<Gdiplus::Bitmap>> g_portraits;

// (the review, 2026-12-16) Family and Portrait run on the drawer thread only (ShowModel's): VISE's scripts folder is
// handed in (read on the game thread), nothing of the host or the game is called here, and nothing is logged (a portrait
// left out is said by the tick from g_drawNote).
std::string g_drawNote;
Gdiplus::FontFamily* Family(const std::string& scripts) {
    if (g_family) return g_family.get();
    g_faces = std::make_unique<Gdiplus::PrivateFontCollection>();
    const std::string dir = scripts + "hotcofvie\\fonts\\";
    g_faces->AddFontFile(Wide(dir + "segoeui.ttf").c_str());
    g_faces->AddFontFile(Wide(dir + "segoeuib.ttf").c_str());
    if (g_faces->GetFamilyCount() > 0) {   // both files are one family (Segoe UI, regular and bold)
        Gdiplus::FontFamily found;
        int got = 0;
        g_faces->GetFamilies(1, &found, &got);
        if (got == 1) {
            WCHAR name[LF_FACESIZE] = {};
            found.GetFamilyName(name);
            g_family = std::make_unique<Gdiplus::FontFamily>(name, g_faces.get());
        }
    }
    if (!g_family || !g_family->IsAvailable()) g_family = std::make_unique<Gdiplus::FontFamily>(L"Segoe UI");
    return g_family.get();
}

// A portrait's path as the scripts send it: relative to VISE's scripts folder, in our portraits' folder, no "..", no drive
// or share, our portraits' types only (hotcofvie/portraits/<name>.jpg or .png); anything else: the page goes without it
bool PortraitPathOk(const std::string& rel) {
    static const std::string kDir = "hotcofvie/portraits/";
    if (rel.size() <= kDir.size() + 4 || rel.size() > 160 || rel.compare(0, kDir.size(), kDir) != 0 || rel.find("..") != std::string::npos)
        return false;
    for (char ch : rel)
        if (!(std::isalnum(static_cast<unsigned char>(ch)) || ch == '/' || ch == '_' || ch == '-' || ch == '.')) return false;
    std::string ext = rel.substr(rel.size() - 4);
    for (char& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return ext == ".jpg" || ext == ".png";
}

Gdiplus::Bitmap* Portrait(const std::string& rel, const std::string& scripts) {
    if (rel.empty()) return nullptr;
    if (!PortraitPathOk(rel)) {
        g_drawNote = "the portrait \"" + rel.substr(0, 80) + "\" is not one of ours (hotcofvie/portraits/<name>.jpg): left out";
        return nullptr;
    }
    auto it = g_portraits.find(rel);
    if (it != g_portraits.end()) return it->second.get();
    std::string path = scripts + rel;
    for (char& ch : path)
        if (ch == '/') ch = '\\';
    std::unique_ptr<Gdiplus::Bitmap> copy;
    {
        Gdiplus::Bitmap file(Wide(path).c_str());
        if (file.GetLastStatus() == Gdiplus::Ok && file.GetWidth() > 0 && file.GetWidth() <= 4096 && file.GetHeight() <= 4096) {
            copy = std::make_unique<Gdiplus::Bitmap>(static_cast<INT>(file.GetWidth()), static_cast<INT>(file.GetHeight()), PixelFormat32bppARGB);
            Gdiplus::Graphics g(copy.get());
            g.DrawImage(&file, 0, 0, static_cast<INT>(file.GetWidth()), static_cast<INT>(file.GetHeight()));
        }
    }
    if (!copy) g_drawNote = "the portrait " + rel + " did not load: the page goes without it";
    if (g_portraits.size() > 48) g_portraits.clear();
    Gdiplus::Bitmap* raw = copy.get();
    g_portraits[rel] = std::move(copy);
    return raw;
}

void RoundRect(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r) {
    const float d = r * 2;
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}

// Each app's own colours (its header and logo: the round icons tools/make_phone_icons.py draws for the tiles, top and
// bottom colour, and the letter) and the chosen row's colour
struct AppLook {
    Gdiplus::Color top, bottom, accent;
    wchar_t letter;
};
AppLook AppOf(const std::string& app, const std::string& look) {
    if (app == "palmline" || (app.empty() && look == "palmline"))
        return {Gdiplus::Color(255, 240, 96, 120), Gdiplus::Color(255, 186, 40, 96), Gdiplus::Color(255, 251, 157, 195), L'P'};
    if (app == "market" || (app.empty() && look == "market"))
        return {Gdiplus::Color(255, 112, 64, 176), Gdiplus::Color(255, 44, 22, 88), Gdiplus::Color(255, 178, 140, 255), L'A'};
    if (app == "relationships") return {Gdiplus::Color(255, 226, 104, 150), Gdiplus::Color(255, 150, 44, 110), Gdiplus::Color(255, 246, 160, 200), L'R'};
    if (app == "club") return {Gdiplus::Color(255, 214, 170, 70), Gdiplus::Color(255, 140, 90, 30), Gdiplus::Color(255, 246, 206, 120), L'C'};
    return {Gdiplus::Color(255, 232, 150, 40), Gdiplus::Color(255, 196, 88, 24), Gdiplus::Color(255, 250, 190, 110), L'H'};   // the launcher
}

Gdiplus::Color Mix(Gdiplus::Color a, Gdiplus::Color b, float t, BYTE alpha = 255) {
    auto m = [t](BYTE x, BYTE y) { return static_cast<BYTE>(x + (y - x) * t); };
    return Gdiplus::Color(alpha, m(a.GetR(), b.GetR()), m(a.GetG(), b.GetG()), m(a.GetB(), b.GetB()));
}

// A round logo: the app's two colours top to bottom, a bold white letter (as the tiles' icons)
void Logo(Gdiplus::Graphics& g, Gdiplus::FontFamily* fam, const AppLook& a, float cx, float cy, float d) {
    Gdiplus::LinearGradientBrush fill(Gdiplus::PointF(cx, cy - d / 2), Gdiplus::PointF(cx, cy + d / 2), a.top, a.bottom);
    g.FillEllipse(&fill, cx - d / 2, cy - d / 2, d, d);
    Gdiplus::Font f(fam, d * 0.56f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::StringFormat c;
    c.SetAlignment(Gdiplus::StringAlignmentCenter);
    c.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::SolidBrush white(Gdiplus::Color(255, 250, 246, 240));
    const wchar_t s[2] = {a.letter, 0};
    g.DrawString(s, -1, &f, Gdiplus::RectF(cx - d / 2, cy - d / 2 + d * 0.03f, d, d), &c, &white);
}

// The page's layout in page units (288 x 512): the selftest reads it too
constexpr float kPageW = 288.0f, kPageH = 512.0f, kSide = 10.0f;   // the stock side margin (28-32 of 864)
constexpr float kStatusH = 20.0f, kHeaderY = 22.0f, kHeaderH = 46.0f, kTop = 74.0f;
constexpr float kFoot = 476.0f;           // below: the game's own prompt line (the stock pages leave 40-100 of 1536)
constexpr float kRowH = 30.0f, kRowGap = 5.0f, kIconRowH = 42.0f, kPicH = 196.0f;

struct DrawOpts {
    int outW = 512, outH = 512;   // 512 x 512 (squeezed) or 288 x 512
    bool hint = true;             // our own hint at the foot (not when the game's Back hint shows)
    std::wstring clock;           // the status line's time ("2:35 pm"), "" for none
    std::string scripts;          // VISE's scripts folder (the faces and the portraits under it), "" for none
    float sharpen = 0.45f;
};

// Where row i of n would be drawn (page units), and how many fit: for the drawing and the selftest
struct RowsLayout {
    float top = kTop, step = kRowH + kRowGap, h = kRowH;
    int visible = 0, offset = 0;
};
// (R) The page's message card: its height (page units) for its text, two to five lines of about 44 characters
// (Club VIP's help was cut at two); the rows keep clear of it
constexpr int kMsgMaxLines = 5;
int MessageLines(const std::string& text) {
    const int n = static_cast<int>(text.size());
    return std::clamp((n + 43) / 44, 2, kMsgMaxLines);
}
float MessageHeight(const std::string& text) { return 10.0f + 13.0f * static_cast<float>(MessageLines(text)); }

RowsLayout LayoutRows(const Model& m, bool hasPicture, bool hasStatus) {
    RowsLayout L;
    const bool icons = std::any_of(m.rows.begin(), m.rows.end(), [](const Row& r) { return !r.icon.empty(); });
    L.h = icons ? kIconRowH : kRowH;
    L.step = L.h + kRowGap;
    L.top = hasPicture ? kTop + kPicH + 8.0f : kTop;
    const float bottom = kFoot - (hasStatus ? MessageHeight(m.status) + 8.0f : 0.0f);
    L.visible = std::max(1, static_cast<int>((bottom - L.top + kRowGap) / L.step));
    const int n = static_cast<int>(m.rows.size()), sel = m.sel - 1;
    if (n > L.visible && sel >= 0) {   // the chosen row in view, with one row of context below it when there is one
        L.offset = std::clamp(sel - L.visible + 2, 0, n - L.visible);
        if (sel < L.offset) L.offset = sel;
    }
    return L;
}


// (1.3.4, R) Where a page's time goes (ms), for the slow line and the selftest
struct DrawTimes {
    double base = 0, rows = 0, scale = 0, sharpen = 0, write = 0, total = 0;
    bool baseCached = false;
};
double MsSince(const LARGE_INTEGER& t0) {
    LARGE_INTEGER f{}, t1{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t1);
    return f.QuadPart > 0 ? static_cast<double>(t1.QuadPart - t0.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart) : 0.0;
}

// The page's pictures between draws (the drawer thread's alone): the fixed parts (the background, the clock, the
// header, the portrait) at twice the picture's size, drawn once per page; and the last whole page with its model, so a
// row move redraws only the two rows whose choice changed over it (R: 27 of 131 draws were over 40 ms). Raw buffers
// (GDI+'s 32bpp ARGB: B, G, R, A bytes), copied with memcpy; GDI+ draws into them through a Bitmap over the buffer.
std::vector<std::uint8_t> g_baseBuf, g_lastBuf;
std::string g_baseKey;
Model g_lastModel;
bool g_lastValid = false, g_lastHint = false;
std::wstring g_lastClock;   // the clock on the last page (R3: drawn over the fixed parts, not kept in them)
int g_lastOffset = -1, g_bufW = 0, g_bufH = 0;
void ForgetPages() {
    g_baseBuf.clear(), g_lastBuf.clear(), g_baseKey.clear(), g_lastValid = false;
}

void DrawBase(Gdiplus::Graphics& g, const Model& m, const DrawOpts& o, Gdiplus::FontFamily* fam, const AppLook& look, bool& hasPicture) {
    const Gdiplus::Color white(255, 250, 247, 250), muted(255, 196, 190, 204);
    const Gdiplus::Color deep(255, 14, 13, 20);   // the background: the app's colour at the top, fading to the phone's near black
    Gdiplus::LinearGradientBrush bg(Gdiplus::PointF(0, 0), Gdiplus::PointF(0, kPageH), Mix(look.bottom, deep, 0.55f), deep);
    g.FillRectangle(&bg, 0.0f, 0.0f, kPageW, kPageH);
    Gdiplus::LinearGradientBrush band(Gdiplus::PointF(0, 0), Gdiplus::PointF(0, kTop + 10), Mix(look.top, look.bottom, 0.35f, 210),
                                      Gdiplus::Color(0, look.bottom.GetR(), look.bottom.GetG(), look.bottom.GetB()));
    g.FillRectangle(&band, 0.0f, 0.0f, kPageW, kTop + 10);
    Gdiplus::SolidBrush whiteB(white), mutedB(muted);
    Gdiplus::StringFormat one;
    one.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    one.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    one.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::StringFormat right;
    right.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    right.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    right.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    right.SetAlignment(Gdiplus::StringAlignmentFar);
    // (the clock is not a fixed part: it changes every game minute, a few real seconds: DrawClock, over the kept parts)
    // the header: the app's round logo, its name, the count
    Logo(g, fam, look, kSide + 15, kHeaderY + kHeaderH / 2, 30);
    Gdiplus::Font titleF(fam, 18.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel), subF(fam, 11.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    const float subW = m.sub.empty() ? 0.0f : 70.0f;
    g.DrawString(Wide(m.title).c_str(), -1, &titleF, Gdiplus::RectF(kSide + 36, kHeaderY, kPageW - 2 * kSide - 40 - subW, kHeaderH), &one, &whiteB);
    if (!m.sub.empty())
        g.DrawString(Wide(m.sub).c_str(), -1, &subF, Gdiplus::RectF(kPageW - kSide - 4 - subW, kHeaderY, subW, kHeaderH), &right, &mutedB);
    // the portrait: a card the full width, the photo filling it (cropped at the sides, as the stock pictures fill)
    hasPicture = false;
    if (Gdiplus::Bitmap* pic = Portrait(m.pic, o.scripts)) {
        hasPicture = true;
        Gdiplus::GraphicsPath frame;
        RoundRect(frame, kSide, kTop, kPageW - 2 * kSide, kPicH, 12);
        g.SetClip(&frame);
        const float fw = kPageW - 2 * kSide, fh = kPicH;
        const float pw = static_cast<float>(pic->GetWidth()), ph = static_cast<float>(pic->GetHeight());
        const float scale = std::max(fw / pw, fh / ph);   // cover the card
        const float dw = pw * scale, dh = ph * scale;
        g.DrawImage(pic, Gdiplus::RectF(kSide + (fw - dw) / 2, kTop + (fh - dh) * 0.25f, dw, dh));
        g.ResetClip();
    }
}

// Twice the picture's size down to it: each pixel the mean of its 2 x 2 (the supersampling's own filter, fast);
// bottomUp: the rows written last to first (a BMP's own order)
void Halve(const std::uint8_t* big, int W, int H, std::uint8_t* out, bool bottomUp = false) {   // W, H: the small picture's
    const std::size_t bigStride = static_cast<std::size_t>(W) * 8;
    for (int y = 0; y < H; ++y) {
        const std::uint8_t* a = big + static_cast<std::size_t>(2 * y) * bigStride;
        const std::uint8_t* b = a + bigStride;
        std::uint8_t* o = out + static_cast<std::size_t>(bottomUp ? H - 1 - y : y) * W * 4;
        for (int x = 0; x < W; ++x, a += 8, b += 8, o += 4)
            for (int c = 0; c < 4; ++c) o[c] = static_cast<std::uint8_t>((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) >> 2);
    }
}

// The light unsharp mask (a 3 x 3 box blur subtracted: the downscale's softness off the type), in integers, in place:
// the box's sums from column sums of the three rows (kept as they were), so a pixel costs a few additions
void SharpenRaw(std::uint8_t* px, int W, int H, float amount) {
    if (amount <= 0.0f || W < 3 || H < 3) return;
    const int k = static_cast<int>(amount * 256.0f + 0.5f);
    const std::size_t S = static_cast<std::size_t>(W) * 4;
    std::vector<std::uint8_t> prev(px, px + S), cur(px + S, px + 2 * S);   // the rows above and here, as they were
    std::vector<int> col(static_cast<std::size_t>(W) * 3);
    for (int y = 1; y + 1 < H; ++y) {
        const std::uint8_t* next = px + static_cast<std::size_t>(y + 1) * S;   // not written yet
        for (int x = 0; x < W; ++x)
            for (int c = 0; c < 3; ++c) col[static_cast<std::size_t>(x) * 3 + c] = prev[x * 4 + c] + cur[x * 4 + c] + next[x * 4 + c];
        std::uint8_t* row = px + static_cast<std::size_t>(y) * S;
        for (int x = 1; x + 1 < W; ++x)
            for (int c = 0; c < 3; ++c) {
                const int sum = col[static_cast<std::size_t>(x - 1) * 3 + c] + col[static_cast<std::size_t>(x) * 3 + c] + col[static_cast<std::size_t>(x + 1) * 3 + c];
                const int v = cur[x * 4 + c];
                const int out = v + ((v * 9 - sum) * k) / (9 * 256);
                row[x * 4 + c] = static_cast<std::uint8_t>(out < 0 ? 0 : out > 255 ? 255 : out);
            }
        prev.swap(cur);
        std::memcpy(cur.data(), next, S);
    }
}

// A 32-bit BMP's file: its two headers, then the picture's rows bottom-up (Halve(..., true) writes them so); -> where
// the rows start
std::size_t BmpFile(std::vector<std::uint8_t>& file, int W, int H) {
    const DWORD row = static_cast<DWORD>(W) * 4, size = row * static_cast<DWORD>(H);
    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    fh.bfType = 0x4D42, fh.bfOffBits = sizeof(fh) + sizeof(ih), fh.bfSize = fh.bfOffBits + size;
    ih.biSize = sizeof(ih), ih.biWidth = W, ih.biHeight = H, ih.biPlanes = 1, ih.biBitCount = 32, ih.biCompression = BI_RGB, ih.biSizeImage = size;
    file.resize(fh.bfSize);
    std::memcpy(file.data(), &fh, sizeof(fh));
    std::memcpy(file.data() + sizeof(fh), &ih, sizeof(ih));
    return fh.bfOffBits;
}
bool WriteWhole(const std::wstring& path, const std::vector<std::uint8_t>& file) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    const bool ok = WriteFile(f, file.data(), static_cast<DWORD>(file.size()), &wrote, nullptr) && wrote == file.size();
    CloseHandle(f);
    return ok;
}

bool SameRows(const Model& a, const Model& b) {
    if (a.rows.size() != b.rows.size() || a.status != b.status) return false;
    for (std::size_t i = 0; i < a.rows.size(); ++i)
        if (a.rows[i].kind != b.rows[i].kind || a.rows[i].label != b.rows[i].label || a.rows[i].detail != b.rows[i].detail || a.rows[i].icon != b.rows[i].icon)
            return false;
    return true;
}

void DrawMessage(Gdiplus::Graphics& g, Gdiplus::FontFamily* fam, const std::string& text, Gdiplus::Brush& ink, Gdiplus::Brush& dark);   // below

// The rows (all, or only rows `only1` and `only2`), and with `chrome` the scroll bar, the message and the hint
void DrawRowsTo(Gdiplus::Graphics& g, const Model& m, const RowsLayout& L, Gdiplus::FontFamily* fam, const AppLook& look, bool hint, int only1,
                int only2, bool chrome) {
    const Gdiplus::Color white(255, 250, 247, 250), muted(255, 196, 190, 204), ink(255, 24, 20, 30);
    Gdiplus::SolidBrush whiteB(white), mutedB(muted), inkB(ink), accentB(look.accent), card(Gdiplus::Color(46, 255, 255, 255)),
        cardDim(Gdiplus::Color(22, 255, 255, 255)), dark(Gdiplus::Color(170, 10, 10, 14)), thumb(Gdiplus::Color(150, 255, 255, 255));
    Gdiplus::StringFormat one;   // one line, cut with an ellipsis, centred in its box's height
    one.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    one.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    one.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::StringFormat right;
    right.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    right.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    right.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    right.SetAlignment(Gdiplus::StringAlignmentFar);
    Gdiplus::Font rowF(fam, 12.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel), rowBold(fam, 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel),
        bigRow(fam, 14.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel), detailF(fam, 11.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    const int n = static_cast<int>(m.rows.size());
    for (int i = L.offset; i < n && i < L.offset + L.visible; ++i) {
        if (only1 >= 0 && i != only1 && i != only2) continue;
        const Row& r = m.rows[static_cast<std::size_t>(i)];
        const float y = L.top + static_cast<float>(i - L.offset) * L.step;
        const bool info = r.kind == "info" || r.kind == "header";
        const bool chosen = i + 1 == m.sel && !info;
        Gdiplus::GraphicsPath box;
        RoundRect(box, kSide, y, kPageW - 2 * kSide - 6, L.h, 9);
        g.FillPath(chosen ? static_cast<Gdiplus::Brush*>(&accentB) : info ? static_cast<Gdiplus::Brush*>(&cardDim) : static_cast<Gdiplus::Brush*>(&card), &box);
        float x = kSide + 10;
        if (!r.icon.empty()) {
            Logo(g, fam, AppOf(r.icon, ""), kSide + 8 + 13, y + L.h / 2, 26);
            x = kSide + 8 + 26 + 10;
        }
        const float detailW = r.detail.empty() ? 0.0f : 96.0f;
        Gdiplus::Brush* text = chosen ? static_cast<Gdiplus::Brush*>(&inkB) : info ? static_cast<Gdiplus::Brush*>(&mutedB) : static_cast<Gdiplus::Brush*>(&whiteB);
        const Gdiplus::Font* f = !r.icon.empty() ? &bigRow : chosen ? &rowBold : &rowF;
        g.DrawString(Wide(r.label).c_str(), -1, f, Gdiplus::RectF(x, y, kPageW - kSide - 16 - x - detailW, L.h), &one, text);
        if (!r.detail.empty())
            g.DrawString(Wide(r.detail).c_str(), -1, &detailF, Gdiplus::RectF(kPageW - kSide - 16 - detailW, y, detailW, L.h), &right,
                         chosen ? static_cast<Gdiplus::Brush*>(&inkB) : static_cast<Gdiplus::Brush*>(&mutedB));
    }
    if (!chrome) return;
    if (n > L.visible) {   // the scroll bar: where the visible rows are in the list
        const float trackTop = L.top, trackH = L.visible * L.step - kRowGap;
        const float th = std::max(14.0f, trackH * static_cast<float>(L.visible) / static_cast<float>(n));
        const float ty = trackTop + (trackH - th) * static_cast<float>(L.offset) / static_cast<float>(n - L.visible);
        Gdiplus::GraphicsPath bar;
        RoundRect(bar, kPageW - kSide - 3, ty, 3, th, 1.5f);
        g.FillPath(&thumb, &bar);
    }
    if (!m.status.empty()) DrawMessage(g, fam, m.status, whiteB, dark);   // the page's message, fitted (R: Club VIP's was cut)
    if (hint) {   // the foot: a short hint in a dark pill (the game's own prompts say Select and Back: R)
        Gdiplus::Font hintF(fam, 9.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        const wchar_t* words = L"Up / Down to choose";
        Gdiplus::RectF measured;
        g.MeasureString(words, -1, &hintF, Gdiplus::PointF(0, 0), &measured);
        const float w = measured.Width + 18, x = (kPageW - w) / 2, y = kFoot + 8;
        Gdiplus::GraphicsPath pill;
        RoundRect(pill, x, y, w, 20, 10);
        g.FillPath(&dark, &pill);
        Gdiplus::StringFormat c;
        c.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
        c.SetAlignment(Gdiplus::StringAlignmentCenter);
        c.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(words, -1, &hintF, Gdiplus::RectF(x, y, w, 20), &c, &mutedB);
    }
}

// The status line's clock, as the home screen's (drawn over the fixed parts each time it changes: not kept in them)
void DrawClock(Gdiplus::Graphics& g, Gdiplus::FontFamily* fam, const std::wstring& clock) {
    if (clock.empty()) return;
    Gdiplus::SolidBrush whiteB(Gdiplus::Color(255, 250, 247, 250));
    Gdiplus::StringFormat one;
    one.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    one.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::Font statusF(fam, 10.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    g.DrawString(clock.c_str(), -1, &statusF, Gdiplus::RectF(kSide + 2, 2, 120, kStatusH - 2), &one, &whiteB);
}

// The page's message (a meetup's, an answer, Club VIP's help): a dark card above the foot sized for its text
void DrawMessage(Gdiplus::Graphics& g, Gdiplus::FontFamily* fam, const std::string& text, Gdiplus::Brush& ink, Gdiplus::Brush& dark) {
    const float h = MessageHeight(text), y = kFoot - 4.0f - h;
    Gdiplus::GraphicsPath msg;
    RoundRect(msg, kSide, y, kPageW - 2 * kSide, h, 10);
    g.FillPath(&dark, &msg);
    Gdiplus::Font msgF(fam, MessageLines(text) >= 4 ? 10.0f : 10.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::StringFormat wrap;
    wrap.SetTrimming(Gdiplus::StringTrimmingEllipsisWord);
    wrap.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(Wide(text).c_str(), -1, &msgF, Gdiplus::RectF(kSide + 8, y + 2, kPageW - 2 * kSide - 16, h - 4), &wrap, &ink);
}

void SetupGraphics(Gdiplus::Graphics& g, int bigW, int bigH) {
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.ScaleTransform(bigW / kPageW, bigH / kPageH);   // page units; squeezed across in the 512 x 512 picture
}

// The page into `path`: a .bmp (written by hand: about a millisecond; VISE decodes PNG, JPEG and BMP through WIC) or a
// .png (the selftest's pictures). A row move over the last page redraws only the rows whose choice changed.
bool DrawModel(const Model& m, const std::wstring& path, const DrawOpts& o = DrawOpts{}, DrawTimes* times = nullptr) {
    DrawTimes t;
    LARGE_INTEGER t0{}, tp{};
    QueryPerformanceCounter(&t0);
    const bool bmp = path.size() > 4 && _wcsicmp(path.c_str() + path.size() - 4, L".bmp") == 0;
    const int bigW = o.outW * 2, bigH = o.outH * 2;
    const std::size_t bytes = static_cast<std::size_t>(bigW) * bigH * 4;
    const AppLook look = AppOf(m.app, m.look);
    Gdiplus::FontFamily* fam = Family(o.scripts);
    QueryPerformanceCounter(&tp);
    // (R3, the lead's look: every move redrew them) the clock is not in the key: it changes every few real seconds
    const std::string key = m.app + "|" + m.look + "|" + m.title + "|" + m.sub + "|" + m.pic + "|" + std::to_string(o.outW) + "x" + std::to_string(o.outH);
    bool hasPicture = !m.pic.empty();
    if (g_baseKey != key || g_bufW != bigW || g_bufH != bigH || g_baseBuf.size() != bytes) {
        g_baseBuf.assign(bytes, 0);
        g_bufW = bigW, g_bufH = bigH, g_lastValid = false;
        Gdiplus::Bitmap base(bigW, bigH, bigW * 4, PixelFormat32bppARGB, g_baseBuf.data());
        Gdiplus::Graphics g(&base);
        SetupGraphics(g, bigW, bigH);
        DrawBase(g, m, o, fam, look, hasPicture);
        g_baseKey = key;
    } else {
        t.baseCached = true;
        hasPicture = !m.pic.empty() && g_portraits.count(m.pic) && g_portraits[m.pic];
    }
    const RowsLayout L = LayoutRows(m, hasPicture, !m.status.empty());
    // a row move: the same page, rows and layout, another choice: only the two rows over the last page
    const bool move = g_lastValid && t.baseCached && g_lastHint == o.hint && g_lastOffset == L.offset && g_lastBuf.size() == bytes &&
                      SameRows(g_lastModel, m) && g_lastModel.sel != m.sel;
    const bool clockChanged = !move || o.clock != g_lastClock;
    if (!move) g_lastBuf = g_baseBuf;   // a whole page: from the fixed parts (a row move draws into the last page as it is)
    std::vector<std::uint8_t>& big = g_lastBuf;
    t.base = MsSince(tp);
    QueryPerformanceCounter(&tp);
    {
        Gdiplus::Bitmap page(bigW, bigH, bigW * 4, PixelFormat32bppARGB, big.data());
        Gdiplus::Graphics g(&page);
        SetupGraphics(g, bigW, bigH);
        if (move) {
            const float sx = bigW / kPageW, sy = bigH / kPageH;
            const int x1 = static_cast<int>((kPageW - kSide - 4.5f) * sx);   // left of the scroll bar
            for (int i : {g_lastModel.sel - 1, m.sel - 1}) {   // each row's band back to the fixed parts, then the row
                if (i < L.offset || i >= L.offset + L.visible) continue;
                const float y = L.top + static_cast<float>(i - L.offset) * L.step;
                const int y0 = std::max(0, static_cast<int>(y * sy) - 2), y1 = std::min(bigH, static_cast<int>((y + L.h) * sy) + 3);
                for (int yy = y0; yy < y1; ++yy)
                    std::memcpy(big.data() + static_cast<std::size_t>(yy) * bigW * 4, g_baseBuf.data() + static_cast<std::size_t>(yy) * bigW * 4,
                                static_cast<std::size_t>(x1) * 4);
            }
            DrawRowsTo(g, m, L, fam, look, o.hint, g_lastModel.sel - 1, m.sel - 1, false);
            if (clockChanged) {   // its band back to the fixed parts, then the new time
                const int y1 = std::min(bigH, static_cast<int>(kStatusH * sy) + 2), x1c = std::min(bigW, static_cast<int>((kSide + 124.0f) * sx));
                for (int yy = 0; yy < y1; ++yy)
                    std::memcpy(big.data() + static_cast<std::size_t>(yy) * bigW * 4, g_baseBuf.data() + static_cast<std::size_t>(yy) * bigW * 4,
                                static_cast<std::size_t>(x1c) * 4);
            }
        } else {
            DrawRowsTo(g, m, L, fam, look, o.hint, -1, -1, true);
        }
        if (clockChanged) DrawClock(g, fam, o.clock);
    }
    g_lastModel = m, g_lastValid = true, g_lastHint = o.hint, g_lastOffset = L.offset, g_lastClock = o.clock;
    t.rows = MsSince(tp);
    QueryPerformanceCounter(&tp);
    std::vector<std::uint8_t> file, out;
    std::uint8_t* px = nullptr;
    if (bmp) px = file.data() + 0, px = (BmpFile(file, o.outW, o.outH), file.data() + sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER));
    else out.resize(static_cast<std::size_t>(o.outW) * o.outH * 4), px = out.data();
    Halve(big.data(), o.outW, o.outH, px, bmp);
    t.scale = MsSince(tp);
    QueryPerformanceCounter(&tp);
    SharpenRaw(px, o.outW, o.outH, o.sharpen);
    t.sharpen = MsSince(tp);
    QueryPerformanceCounter(&tp);
    bool ok = false;
    if (bmp) {
        ok = WriteWhole(path, file);
    } else {
        CLSID png;
        Gdiplus::Bitmap picture(o.outW, o.outH, o.outW * 4, PixelFormat32bppARGB, out.data());
        ok = PngClsid(png) && picture.Save(path.c_str(), &png, nullptr) == Gdiplus::Ok;
    }
    t.write = MsSince(tp);
    t.total = MsSince(t0);
    if (times) *times = t;
    return ok;
}


// ---------------------------------------------------------------- state and the host's parts
constexpr int kSlots = 4;   // pictures turned over: a new key each page (the UI keeps what it loaded for a key)
constexpr std::uint32_t kToWeather = 0x532EF6F4u, kExitApp = 0xF3D4D121u;   // joaat "to_app_weather", "exit_app"
constexpr const char* kWeather = "SCRN_App_Weather";
constexpr double kSlowDrawMs = 8.0;    // (R) a page DRAWN slower than this (without the file's write) says so in the log, with its
constexpr double kSlowWriteMs = 25.0;  // phases (the lead's target); the write (the disk's, often its virus scan's) only past this
struct State {
    std::uint64_t keys[kSlots] = {};
    int next = 0, pages = 0;
    bool native = false;          // `rphone native on`: the root asked for, the hook on
    bool shown = false;           // our screen is up (opened by `rphone open`)
    DWORD openAt = 0;
    long swapsAtOpen = 0, faultsSeen = 0;
    Model model;
    bool haveModel = false;
    std::string modelText;        // the model as the scripts sent it (kept across a core reload)
    bool suspended = false;       // a call took the phone while our page was up (`rphone suspend`)
    bool backOn = true;           // the scene's own Back (and its hint) live: then no hint of ours at the foot
    bool scriptCall = false;      // the scripts' word (`rphone call ringing|idle`): the handset rings (its state 15),
                                  // which VISE's call state did not show on the lead's run (2026-12-16)
    long draws = 0, slow = 0, failed = 0;   // pages drawn, of them slower than kSlowDrawMs, and not drawn
};
State g_rp;
bool g_rpLoaded = false;

// The pictures VISE holds for us outlive a core (a rebuild loads a new one): the keys are kept in the host's store, so
// the next core releases them before it loads a slot again (VISE answers a second load of a loaded path with the old
// picture's key, not the new page). Its own store name: the research build's record has another shape.
struct Kept {
    std::uint64_t keys[kSlots];
    int next, pages, native, shown, suspended, backOn;
};
constexpr const char* kKeptName = "rphone_v2";
void Load() {
    if (g_rpLoaded || !g_host) return;
    g_rpLoaded = true;
    Kept k{};
    if (g_host->state_get(kKeptName, &k, sizeof(k)) != static_cast<int>(sizeof(k))) return;
    std::memcpy(g_rp.keys, k.keys, sizeof(k.keys));
    g_rp.next = (k.next % kSlots + kSlots) % kSlots;
    g_rp.pages = k.pages;
    g_rp.native = k.native != 0;
    g_rp.shown = k.shown != 0;   // a page up when the core was rebuilt: it goes on
    g_rp.suspended = k.suspended != 0;
    g_rp.backOn = k.backOn != 0;
    const int n = g_host->state_get("rphone_model", nullptr, 0);
    if (n > 0 && n < 64 * 1024) {
        std::string text(static_cast<std::size_t>(n), '\0');
        g_host->state_get("rphone_model", text.data(), n);
        Model m;
        if (ParseModel(text, m)) {
            g_rp.model = std::move(m);
            g_rp.modelText = text;
            g_rp.haveModel = true;
        }
    }
}
void Save() {
    if (!g_host || !g_rpLoaded) return;
    Kept k{};
    std::memcpy(k.keys, g_rp.keys, sizeof(k.keys));
    k.next = g_rp.next, k.pages = g_rp.pages, k.native = g_rp.native, k.shown = g_rp.shown, k.suspended = g_rp.suspended,
    k.backOn = g_rp.backOn;
    g_host->state_set(kKeptName, &k, sizeof(k));
    g_host->state_set("rphone_model", g_rp.modelText.data(), static_cast<int>(g_rp.modelText.size()));
}

bool HostHas() {
    return g_host && g_host->size >= offsetof(wardrobe_host, vise_scripts) + sizeof(void*) && g_host->rphone_hook &&
           g_host->rphone_arm && g_host->rphone_state && g_host->gameui && g_host->vise_scripts;
}
bool HostHasRoot() {   // the root and the transition
    return HostHas() && g_host->size >= offsetof(wardrobe_host, rphone_transition) + sizeof(void*) && g_host->rphone_root &&
           g_host->rphone_transition;
}
int RootState() { return HostHasRoot() ? g_host->rphone_root(3, 0, -1) : 0; }

// VISE's game UI table as the host has it, and its size (append-only: a field is there when the table reaches past it)
std::uint32_t g_uiSize = 0;
const vise_gameui_api_v1* Ui() {
    if (!HostHas()) return nullptr;
    std::uint32_t size = 0;
    const auto* t = static_cast<const vise_gameui_api_v1*>(g_host->gameui(&size));
    g_uiSize = t && t->ctx ? size : 0;
    return g_uiSize ? t : nullptr;
}
template <class F>
bool UiHas(const vise_gameui_api_v1* t, F vise_gameui_api_v1::*field) {
    if (!t) return false;
    const std::size_t end = static_cast<std::size_t>(reinterpret_cast<const char*>(&(t->*field)) - reinterpret_cast<const char*>(t)) + sizeof(F);
    return g_uiSize >= end && t->*field != nullptr;
}

const char* St(vise_status_t s) { return vise_status_name(s); }

std::string HostLine() {
    char line[1024] = {};
    if (HostHas()) g_host->rphone_state(line, sizeof(line));
    return line;
}
long HostCount(const char* what) {   // a counter from the host's state line ("swaps 3", "faults 0")
    const std::string line = HostLine(), key = std::string(what) + " ";
    const std::size_t at = line.find(key);
    return at == std::string::npos ? -1 : std::atol(line.c_str() + at + key.size());
}

// 1 when the phone's home object is there (VISE: the phone is up), 0 when not, -1 when VISE cannot say
int PhoneOpen() {
    const vise_gameui_api_v1* ui = Ui();
    if (!ui || !UiHas(ui, &vise_gameui_api_v1::phone_is_open)) return -1;
    std::int32_t open = 0;
    return ui->phone_is_open(ui->ctx, &open) == VISE_OK ? (open ? 1 : 0) : -1;
}

// 1 while one of the game's calls rings or is on (VISE's call screen state, or the scripts' word), 0 when not, -1 when
// VISE cannot say
int CallUp() {
    const vise_gameui_api_v1* ui = Ui();
    if (!ui || !UiHas(ui, &vise_gameui_api_v1::phone_call_state)) return -1;
    vise_gameui_phone_call_info_t info{};
    info.size = sizeof(info);
    if (ui->phone_call_state(ui->ctx, &info) != VISE_OK) return g_rp.scriptCall ? 1 : -1;
    return g_rp.scriptCall || info.state == VISE_GAMEUI_PHONE_CALL_RINGING || info.state == VISE_GAMEUI_PHONE_CALL_CONNECTED || info.is_on_call
               ? 1 : 0;
}

// The phone home object's address, as VISE logs it once at registration ("game ui phone: home registered home=<address>",
// VISE core/src/game_ui.cpp:5117): read from the tail of vise.log, only for `rphone where` (once after a call), never
// in the tick. 0 when not found.
std::uintptr_t ViseLogHome() {
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    char path[MAX_PATH] = {};
    const DWORD len = core ? GetModuleFileNameA(core, path, MAX_PATH) : 0;
    std::string file(path, len);
    file = file.substr(0, file.find_last_of("\\/") + 1) + "vise.log";
    HANDLE f = CreateFileA(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER size{};
    GetFileSizeEx(f, &size);
    const LONGLONG want = size.QuadPart < 256 * 1024 ? size.QuadPart : 256 * 1024;
    LARGE_INTEGER from{};
    from.QuadPart = size.QuadPart - want;
    SetFilePointerEx(f, from, nullptr, FILE_BEGIN);
    std::string tail(static_cast<std::size_t>(want), '\0');
    DWORD got = 0;
    ::ReadFile(f, tail.data(), static_cast<DWORD>(want), &got, nullptr);   // Windows' (the core has a ReadFile of its own)
    CloseHandle(f);
    tail.resize(got);
    const std::string mark = "game ui phone: home registered home=";
    const std::size_t at = tail.rfind(mark);
    if (at == std::string::npos) return 0;
    return static_cast<std::uintptr_t>(std::strtoull(tail.c_str() + at + mark.size(), nullptr, 16));
}

// The home object's _enableInputs (+0x40): 1 on the home grid, 0 while an app screen is up (VISE re-deep
// phone-3d-apps; the notification centre binds its Back and Select to it); -1 when the home cannot be read
int HomeInputs() {
    if (PhoneOpen() != 1) return -1;
    const std::uintptr_t home = ViseLogHome();
    std::uint8_t v = 0;
    if (!home || !ReadOk(reinterpret_cast<const void*>(home + 0x40), &v, 1) || v > 1) return -1;
    return v;
}

// The scene's own Back (EXIT, the game's IB_BACK hint) on or off, through the root's flag
void SetBack(bool on) {
    g_rp.backOn = on;
    if (HostHasRoot()) g_host->rphone_root(2, 0, on ? 1 : 0);
}

// The game's clock for the status line ("2:35 pm", as the home screen's); "" when it cannot be read
std::wstring GameClock() {
    if (!hcv::api()) return L"";
    std::uint64_t h[4] = {}, mi[4] = {};
    if (!Call("GET_CLOCK_HOURS", {}, h) || !Call("GET_CLOCK_MINUTES", {}, mi)) return L"";
    const int hh = static_cast<int>(static_cast<std::int32_t>(h[0])), mm = static_cast<int>(static_cast<std::int32_t>(mi[0]));
    if (hh < 0 || hh > 23 || mm < 0 || mm > 59) return L"";
    wchar_t buf[16];
    std::swprintf(buf, 16, L"%d:%02d %ls", hh % 12 == 0 ? 12 : hh % 12, mm, hh < 12 ? L"am" : L"pm");
    return buf;
}

// ---------------------------------------------------------------- the page drawn off the game thread
// GDI+ draws a page in 15 to 31 ms and writes its PNG: never in the tick (the review of 2026-12-16). One drawer thread
// at a time; while it runs it alone touches the faces, the family and the portraits cache (Family, Portrait). The tick
// picks and releases the picture slot first, hands the drawer a copy of the page, and when it is done loads the picture
// and sets it in our root (DrawTick); a model that comes meanwhile waits, and only the newest is drawn next.
struct DrawJob {
    Model m;
    DrawOpts o;
    std::wstring path;
    std::string rel, name;
    int slot = -1, n = 0;
    std::string freed, note;   // note: what the drawer left out (a portrait), said by the tick
    bool ok = false;
    double ms = 0.0;
    DrawTimes times;           // (R) where it went
};
DrawJob g_job;
std::thread g_drawer;
std::atomic<int> g_drawState{0};   // 0 idle, 1 drawing, 2 drawn (the tick loads it)
bool g_drawAgain = false;           // a newer model came while one was drawn

void DrawRun() {   // the drawer thread: nothing of the game, no log
    LARGE_INTEGER f{}, t0{}, t1{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t0);
    g_drawNote.clear();
    g_job.ok = DrawModel(g_job.m, g_job.path, g_job.o, &g_job.times);
    g_job.note = g_drawNote;
    QueryPerformanceCounter(&t1);
    g_job.ms = f.QuadPart > 0 ? static_cast<double>(t1.QuadPart - t0.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart) : 0.0;
    g_drawState.store(2, std::memory_order_release);
}

// The scripts' page into the phone: the slot, then the drawer (a draw running: the newest model after it)
void ShowModel() {
    if (!g_rp.haveModel) return;
    if (g_drawState.load(std::memory_order_acquire) != 0) {
        g_drawAgain = true;
        return;
    }
    const vise_gameui_api_v1* ui = Ui();
    if (!ui || !UiHas(ui, &vise_gameui_api_v1::picture_load) || !UiHas(ui, &vise_gameui_api_v1::picture_release)) {
        ++g_rp.failed;
        Log("rphone model: no VISE game UI table (or no pictures) from the host: not drawn");
        return;
    }
    int slot = -1;
    std::string freed;
    for (int k = 0; k < kSlots && slot < 0; ++k) {   // a free slot (the one the game no longer holds)
        const int s = (g_rp.next + k) % kSlots;
        if (!g_rp.keys[s]) { slot = s; break; }
        const vise_status_t r = ui->picture_release(ui->ctx, g_rp.keys[s]);
        freed += std::string(freed.empty() ? "" : ", ") + "slot " + std::to_string(s) + " " + St(r);
        if (r == VISE_OK || r == VISE_ERR_NOT_FOUND) { g_rp.keys[s] = 0; slot = s; }
    }
    if (slot < 0) {
        ++g_rp.failed;
        Log("rphone model: every picture slot is still held by the game (%s): not drawn", freed.c_str());
        return;
    }
    g_rp.next = (slot + 1) % kSlots;
    const std::string scripts = g_host->vise_scripts();
    const std::string dir = scripts + "hotcofvie\\pages\\";
    CreateDirectoryA((scripts + "hotcofvie\\").c_str(), nullptr);
    CreateDirectoryA(dir.c_str(), nullptr);
    g_job = DrawJob{};
    g_job.m = g_rp.model;
    g_job.o.outW = 512, g_job.o.outH = 512;
    g_job.o.hint = !g_rp.backOn;   // the game's own Back hint shows when the scene's Back is live
    g_job.o.clock = GameClock();
    g_job.o.scripts = scripts;
    g_job.slot = slot, g_job.n = ++g_rp.pages, g_job.freed = freed;
    const std::string file = "page_" + std::to_string(slot) + ".bmp";   // (R) BMP: written in about a millisecond
    g_job.path = Wide(dir + file);
    g_job.rel = "hotcofvie/pages/" + file;
    g_job.name = "hcv_page_" + std::to_string(slot);
    if (g_drawer.joinable()) g_drawer.join();   // the last drawer has finished (the state was idle)
    g_drawState.store(1, std::memory_order_release);
    try {
        g_drawer = std::thread(DrawRun);
    } catch (...) {
        g_drawState.store(0);
        ++g_rp.failed;
        Log("rphone model: no drawer thread could be started: not drawn");
    }
}

std::string ShowKey(std::uint64_t key) {
    if (!HostHasRoot()) return "not shown: this host has no root";
    const int r = g_host->rphone_root(2, key, -1);
    return r == 1 ? "set and told" : r == 0 ? "kept (the root registers when the phone reads a screen)" : "set, the notify FAILED";
}

// Once a frame: a page drawn: loaded and set in our root (only while our screen is up), and the next one when one waits
void DrawTick() {
    if (g_drawState.load(std::memory_order_acquire) != 2) return;
    if (g_drawer.joinable()) g_drawer.join();
    g_drawState.store(0, std::memory_order_release);
    ++g_rp.draws;
    static std::string lastNote;   // a page left without its portrait: said once, not at every redraw of that page
    if (!g_job.note.empty() && g_job.note != lastNote) Log("rphone model #%d: %s", g_job.n, g_job.note.c_str());
    lastNote = g_job.note;
    const bool slow = g_job.times.total - g_job.times.write > kSlowDrawMs || g_job.times.write > kSlowWriteMs;
    if (slow) ++g_rp.slow;
    if (!g_job.ok) {
        ++g_rp.failed;
        Log("rphone model #%d: the page could not be drawn into %s", g_job.n, g_job.rel.c_str());
    } else if (g_rp.shown) {
        const vise_gameui_api_v1* ui = Ui();
        std::uint64_t key = 0;
        const vise_status_t ls = ui && UiHas(ui, &vise_gameui_api_v1::picture_load) ? ui->picture_load(ui->ctx, g_job.rel.c_str(), g_job.name.c_str(), &key)
                                                                                   : VISE_ERR_UNAVAILABLE;
        if (ls != VISE_OK || !key) {
            ++g_rp.failed;
            Log("rphone model #%d: picture_load %s: %s (released before: %s)", g_job.n, g_job.rel.c_str(), St(ls),
                g_job.freed.empty() ? "-" : g_job.freed.c_str());
        } else {
            g_rp.keys[g_job.slot] = key;
            const std::string shown = ShowKey(key);
            if (slow || shown != "set and told") {
                const DrawTimes& tm = g_job.times;
                Log("rphone model #%d: drawn in %.1f ms%s (the fixed parts %.1f%s, the rows %.1f, halved %.1f, sharpened %.1f, written %.1f; on the "
                    "drawer thread), key 0x%016llX %s", g_job.n, g_job.ms, slow ? " (slow)" : "", tm.base, tm.baseCached ? " kept" : " drawn", tm.rows,
                    tm.scale, tm.sharpen, tm.write, static_cast<unsigned long long>(key), shown.c_str());
            }
        }
    }
    if (g_drawAgain) {
        g_drawAgain = false;
        if (g_rp.shown) ShowModel();
    }
}

// ---------------------------------------------------------------- the native pages: on, open, close
void Off(const char* why) {
    g_rp.native = false;
    g_rp.shown = false;
    g_rp.suspended = false;
    if (!HostHas()) return;
    SetBack(true);   // the scene's own Back live again (the root itself stays)
    g_host->rphone_arm(0, nullptr, 0, nullptr, 0);
    const int st = g_host->rphone_hook(0);
    Log("rphone: off (%s): the scene reader %s; %s", why, st == 0 ? "unhooked" : "still hooked, passing everything on", HostLine().c_str());
}

bool HookOn() {
    const int st = g_host->rphone_hook(1);
    if (st != 0) Log("rphone: the scene reader is not hooked (%s): nothing armed", St(static_cast<vise_status_t>(st)));
    return st == 0;
}

// `rphone native on`: the hook on (passing everything on until `open` arms one read), the root asked for. It registers
// when the game next reads a UI scene (pulling the phone up does), on that thread.
void NativeOn() {
    if (!HostHasRoot()) { Log("rphone native: this host has no phone pages (an older hotcofvie.asi): the pages stay on the overlay"); return; }
    if (!HookOn()) return;
    g_host->rphone_arm(3, nullptr, 0, nullptr, 0);
    const int st = g_host->rphone_root(1, 0, -1);
    g_rp.native = true;
    g_rp.faultsSeen = HostCount("faults");
    const std::string said = st == 2 ? std::string("registered")
                             : st == 1 ? std::string("asked: it registers when the phone next reads a screen (pull the phone up)")
                                       : "state " + std::to_string(st) + " (" + HostLine() + ")";
    Log("rphone native: on; root %s", said.c_str());
}

// `rphone open` (the scripts, from OUR home tile's callback only): our screen in the stock Weather app's place, for one
// read within 3 s (the host's window), then the Weather app opened by the game's own transition. Answers "rphone open:
// ok" or "rphone open: no (...)" (the scripts then show the overlay page as before). The real Weather tile stays Weather.
void Open() {
    if (!g_rp.native || !HostHasRoot()) { Log("rphone open: no (native is off)"); return; }
    if (RootState() != 2) {
        Log("rphone open: no (the root is not registered: %s)", HostLine().c_str());
        return;
    }
    if (CallUp() == 1) { Log("rphone open: no (a call rings or is on: nothing armed)"); return; }   // never armed under a call
    if (PhoneOpen() == 0) { Log("rphone open: no (the phone is away)"); return; }
    const std::vector<std::uint8_t> scene = Scene();
    if (scene.size() > 0x1000 || !Walk(scene, nullptr)) { Log("rphone open: no (our scene is not well formed)"); return; }
    g_rp.suspended = false;
    SetBack(false);   // our scripts drive: the scene's own Back off
    g_rp.shown = true;
    if (g_rp.haveModel) ShowModel();   // the page's picture (drawn off the tick: set in the root when it is ready)
    g_host->rphone_arm(3, scene.data(), static_cast<int>(scene.size()), kWeather, 1);
    g_rp.swapsAtOpen = HostCount("swaps");
    const int t = g_host->rphone_transition(kToWeather);
    if (t != 1) {
        g_host->rphone_arm(3, nullptr, 0, nullptr, 0);
        g_rp.shown = false;
        SetBack(true);
        Log("rphone open: no (the game's transition to the Weather app: %s)", t == 0 ? "refused" : t == -1 ? "not this build" : "faulted");
        return;
    }
    g_rp.openAt = GetTickCount();
    Log("rphone open: ok (%zu bytes armed once for %s, the transition accepted)", scene.size(), kWeather);
}

// `rphone exit` (the scripts: Back on the launcher): the app closed by the game's own transition; `rphone closed`
// (the phone away, a lost open, native off): only our state, and the scene's own Back live again. `exit` leaves the
// scene's Back off and only asks exit_app (the scripts hold the phone's controls a moment longer, so the key's release
// reaches nothing: on the lead's run Back turned on in the same moment took the same press and put the phone away).
void Close(bool transition, const char* why) {
    const bool was = g_rp.shown;
    g_rp.shown = false;
    g_rp.suspended = false;
    g_rp.openAt = 0;
    if (!transition) SetBack(true);
    g_host->rphone_arm(g_rp.native ? 3 : 0, nullptr, 0, nullptr, 0);
    if (transition && was && HostHasRoot()) {
        const int t = g_host->rphone_transition(kExitApp);
        Log("rphone exit (%s): exit_app %s", why, t == 1 ? "accepted" : t == 0 ? "refused" : "not available");
    } else {
        Log("rphone closed (%s)", why);
    }
}

void Command(const std::string& arg) {
    Load();
    std::istringstream in(arg);
    std::string sub, a1;
    in >> sub >> a1;
    if (!HostHas()) {
        Log("rphone: this host has no phone pages (an older hotcofvie.asi): the pages stay on the overlay");
        return;
    }
    if (sub.empty() || sub == "status") {   // read only
        int held = 0;
        for (std::uint64_t k : g_rp.keys) held += k ? 1 : 0;
        Log("rphone: native %s, shown %s%s; pages drawn %ld (slow %ld), not drawn %ld; picture slots %d of %d held; root %s; host: %s%s",
            g_rp.native ? "on" : "off", g_rp.shown ? "yes" : "no", g_rp.suspended ? " (waiting under a call)" : "", g_rp.draws, g_rp.slow,
            g_rp.failed, held, kSlots, HostHasRoot() ? "API there" : "API NOT there", HostLine().c_str(),
            CallUp() == 1 ? "; a call is ringing (or on)" : "");
        return;
    }
    if (sub == "native") {
        if (a1 == "off") Off("native off");
        else if (a1 == "on") NativeOn();
        else Log("rphone native on|off");
        return;
    }
    if (sub == "open") { Open(); return; }
    if (sub == "exit") { Close(true, "Back on the launcher"); return; }
    if (sub == "closed") { Close(false, a1.empty() ? "the scripts" : a1.c_str()); return; }
    if (sub == "where") {   // what the scripts ask after a call: is our screen (an app screen) still up?
        const int call = CallUp();
        Log("rphone where: shown %d, suspended %d, phone %d, call %d, home inputs %d%s", g_rp.shown ? 1 : 0, g_rp.suspended ? 1 : 0,
            PhoneOpen(), call, HomeInputs(), call == 1 ? "; a call is ringing (or on): wait before pressing keys" : "");
        return;
    }
    if (sub == "call") {   // the scripts: the handset rings (its state 15) or not
        const bool ringing = a1 == "ringing";
        if (ringing != g_rp.scriptCall) Log("rphone call: %s", ringing ? "a call is ringing (the handset's state 15)" : "no call");
        g_rp.scriptCall = ringing;
        return;
    }
    if (sub == "suspend") {   // a call took the phone with our page up: the scripts stop driving; the screen stays
        if (g_rp.shown) {
            g_rp.shown = false;
            g_rp.suspended = true;
            Log("rphone suspend (%s): our page waits under the call", a1.empty() ? "a call" : a1.c_str());
        }
        return;
    }
    if (sub == "resume") {   // the call over, our screen still up (the scripts asked `where`): driving again
        if (g_rp.suspended) {
            g_rp.suspended = false;
            g_rp.shown = true;
            Log("rphone resume: our page again");
            ShowModel();
        }
        return;
    }
#ifdef HOTCOFVIE_DEV
    if (sub == "testcall") {   // (dev builds, R) a ringing call on the phone (VISE's call_show): our page must wait under it
        static std::uint32_t callId = 0;
        const vise_gameui_api_v1* ui = Ui();
        if (!ui || !UiHas(ui, &vise_gameui_api_v1::phone_call_show) || !UiHas(ui, &vise_gameui_api_v1::phone_call_end)) {
            Log("rphone testcall: VISE has no call screen here");
            return;
        }
        if (a1 == "end") {
            Log("rphone testcall end %u: %s", callId, callId ? St(ui->phone_call_end(ui->ctx, callId)) : "no call");
            callId = 0;
            return;
        }
        const vise_status_t st = ui->phone_call_show(ui->ctx, "Test call", "", 0, 0, VISE_GAMEUI_PHONE_CALL_RINGING, &callId);
        Log("rphone testcall: %s (id %u; `rphone testcall end` ends it)", St(st), callId);
        return;
    }
#endif
    if (sub == "model") {
        const std::size_t at = arg.find("model");
        const std::string text = at == std::string::npos ? "" : Trim(arg.substr(at + 5));
        Model m;
        if (text.size() > 16 * 1024 || !ParseModel(text, m)) { Log("rphone model: no title (or too long): nothing drawn"); return; }
        g_rp.model = std::move(m);
        g_rp.haveModel = true;
        g_rp.modelText = text;
        if (g_rp.shown) ShowModel();
        return;
    }
    Log("rphone status | native on|off | open | exit | closed [why] | where | call ringing|idle | suspend [why] | resume | model <...>");
}

// Once a frame (core_frame.inl): a page drawn, an open that never reached the screen, a fault in the host's hook
void Tick() {
    if (!g_rpLoaded) return;
    DrawTick();
    const DWORD now = GetTickCount();
    if (g_rp.shown && g_rp.openAt && static_cast<LONG>(now - g_rp.openAt) > 3000) {
        g_rp.openAt = 0;
        if (HostCount("swaps") <= g_rp.swapsAtOpen) {
            Log("rphone open: the Weather screen was not read within 3 s: disarmed (the page goes on the overlay)");
            Close(false, "no swap");
            ::BridgeAppend("bridge_script", "phone native lost");   // the scripts show the overlay page instead
        }
    }
    if (g_rp.native && HostHas()) {
        static DWORD faultAt = 0;
        if (static_cast<LONG>(now - faultAt) > 1000) {
            faultAt = now;
            const long faults = HostCount("faults");
            if (faults > g_rp.faultsSeen && g_rp.faultsSeen >= 0) {
                g_rp.faultsSeen = faults;
                Off("a fault in the scene reader's hook");
            }
        }
    }
}

// The core unloading (a rebuild): the drawer finished first, the picture keys to the host's store, the faces and
// portraits let go (before GDI+ stops); the host's hook, root and arming stay as they are (the host owns them; the
// scripts' `rphone native on|off` in the next core carries on).
void Shutdown() {
    if (g_drawer.joinable()) g_drawer.join();
    g_drawState.store(0);
    Save();
    ForgetPages();
    g_portraits.clear();
    g_family.reset();
    g_faces.reset();
}

}  // namespace rphone
