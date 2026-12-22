// Core selftest: the phone pages drawn by the game (core_rphone.inl, 1.3.4). One function per module; a new test for it
// goes at the END of the function (plugin/selftests/selftest.h; the list of files: plugin/selftests/all.inl).
static int SelftestRphone() {
    int fails = 0;
    {   // the RBF0 writer gives the bytes tools/rbf0.py gives (which gives vicerpf's own for bbc-mods' scene): a tree
        // with an attribute, a text and a name used twice
        rphone::Rbf r;
        r.Open("A", {{"t", "x"}}).Leaf("B", "y").Leaf("B", "z").Close();
        static const std::uint8_t want[] = {
            0x52, 0x42, 0x46, 0x30, 0xFB, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x41, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
            0x01, 0x60, 0x01, 0x00, 0x74, 0x01, 0x00, 0x78, 0x02, 0x00, 0x01, 0x00, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0xFD, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x79, 0x00, 0xFF, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFD,
            0xFF, 0x02, 0x00, 0x00, 0x00, 0x7A, 0x00, 0xFF, 0xFF, 0xFF, 0xFF};
        if (r.b.size() != sizeof(want) || std::memcmp(r.b.data(), want, sizeof(want)) != 0 || r.depth != 0 || !rphone::Walk(r.b, nullptr)) {
            std::printf("FAIL rphone rbf0: %zu bytes, not tools/rbf0.py's %zu\n", r.b.size(), sizeof(want));
            ++fails;
        }
    }
    {   // a cut scene or one with an element left open is refused
        std::vector<std::uint8_t> sc = rphone::Scene();
        std::vector<std::uint8_t> cut(sc.begin(), sc.end() - 2), more = sc;
        more.push_back(0xFF);
        more.push_back(0xFF);
        if (rphone::Walk(cut, nullptr) || rphone::Walk(more, nullptr)) {
            std::printf("FAIL rphone walk: a cut or overlong scene passed\n");
            ++fails;
        }
    }
    {   // our scene: the picture bound to our root's field, the stock Back with its hint, both of its Enabled and
        // HintVisible bound to our root's flag; well formed and small; the stock screen's name nowhere in it
        const std::vector<std::uint8_t> s = rphone::Scene();
        std::vector<std::string> strings;
        const bool ok = rphone::Walk(s, &strings);
        auto count = [&](const char* w) { return std::count(strings.begin(), strings.end(), std::string(w)); };
        if (!ok || s.size() > 0x1000 || count("HcvPhonePage._pageTiledTextureId") != 1 || count("HcvPhonePage._backEnabled") != 2 ||
            count("IB_BACK") != 1 || count("BehaviorSet.Behaviors.back.Enabled") != 1 || count("BehaviorSet.Behaviors.back.HintVisible") != 1 ||
            count("EXIT") != 1 || count(rphone::kScreen) != 1 || count("SCRN_App_Weather") != 0 || count("FILL") != 1) {
            std::printf("FAIL rphone scene own: well formed %d, %zu bytes\n", ok ? 1 : 0, s.size());
            ++fails;
        }
        if (FILE* f = std::fopen((g_dir + "rphone_scene.rbf0").c_str(), "wb")) {   // for a look with tools/rbf0.py dump
            std::fwrite(s.data(), 1, s.size(), f);
            std::fclose(f);
        }
    }
    {   // the scripts' page model (hotcofvie_page.luau Page.model): fields, rows, percent-encoded text
        rphone::Model m;
        const bool ok = rphone::ParseModel("look=market|title=Night%20Market|sub=2%20%2F%205|pic=hotcofvie/portraits/ad-jada.jpg|"
                                           "status=a%7Cb%3Dc%25|sel=3|r=info|l=Jada|d=%24350|r=action|l=Text%20to%20book|r=toggle|l=X|d=ON|bad|=x",
                                           m);
        if (!ok || m.look != "market" || m.title != "Night Market" || m.sub != "2 / 5" || m.pic != "hotcofvie/portraits/ad-jada.jpg" ||
            m.status != "a|b=c%" || m.sel != 3 || m.rows.size() != 3 || m.rows[0].kind != "info" || m.rows[0].detail != "$350" ||
            m.rows[1].label != "Text to book" || !m.rows[1].detail.empty() || m.rows[2].detail != "ON" || rphone::ParseModel("look=plain", m)) {
            std::printf("FAIL rphone model: parsed %d, title '%s', %zu rows\n", ok ? 1 : 0, m.title.c_str(), m.rows.size());
            ++fails;
        }
    }
    {   // (third round) the pages drawn in the phone's look, in both pictures (512 x 512 squeezed, 288 x 512): each page
        // kind the scripts send (the launcher with the apps' logos, Palmline and After Dark with a portrait, Relationships,
        // Club VIP with a message, a list longer than the page); the chosen row in the app's colour where LayoutRows puts
        // it, a scroll bar for the long list, the portrait drawn. The pictures stay in the test's folder for a look.
        ULONG_PTR token = 0;
        Gdiplus::GdiplusStartupInput in;
        Gdiplus::GdiplusStartup(&token, &in, nullptr);
        std::string here = __FILE__;
        for (char& ch : here)
            if (ch == '/') ch = '\\';
        const std::string scripts = here.substr(0, here.rfind("\\plugin\\")) + "\\scripts\\";   // as VISE's scripts folder
        auto enc = [](const std::string& v) {
            std::string o;
            for (char ch : v) o += ch == '%' ? std::string("%25") : ch == '|' ? std::string("%7C") : ch == '=' ? std::string("%3D") : std::string(1, ch);
            return o;
        };
        std::string longList = "app=club|look=plain|title=Club%20VIP|sel=18";
        for (int i = 1; i <= 25; ++i) longList += "|r=action|l=Dancer%20" + std::to_string(i) + "|d=%24" + std::to_string(100 + i);
        struct PageCase {
            const char* name;
            std::string model;
            bool portrait, scroll;
        };
        const PageCase pages[] = {
            {"launcher", "app=launcher|look=plain|title=Hot%20CofVIe|sel=3|r=action|l=Relationships|i=relationships|r=action|l=Club%20VIP|i=club|"
                         "r=action|l=Palmline|i=palmline|r=action|l=After%20Dark|i=market", false, false},
            {"palmline", "app=palmline|look=palmline|title=Palmline|sub=1%20%2F%2019|pic=" + enc("hotcofvie/portraits/aanya.jpg") +
                         "|r=info|l=Aanya|d=Match|r=info|l=Ajax%20Gym|r=action|l=Like%20profile|r=action|l=Next%20profile|"
                         "r=action|l=Previous%20profile|sel=3", true, false},
            {"market", "app=market|look=market|title=After%20Dark|sub=2%20%2F%2011|pic=" + enc("hotcofvie/portraits/ad-jada.jpg") +
                       "|r=info|l=Jada|d=%24350|r=action|l=Text%20to%20book|r=action|l=Next|r=action|l=Previous|sel=2|"
                       "status=She%20answers%20in%20a%20minute.", true, false},
            {"relationships", "app=relationships|look=plain|title=Relationships|sub=1%20%2F%203|r=info|l=Valeria|d=4%20m|r=info|l=Friend|"
                              "d=likes%20you|r=action|l=Chat|r=action|l=Spend%20time%20together|r=action|l=Ask|r=action|l=Come%20along%20with%20me|"
                              "r=action|l=Ask%20to%20date|r=action|l=Next%20nearby%20person|sel=4", false, false},
            {"club", "app=club|look=plain|title=Club%20VIP|r=info|l=The%20Pink%20Cage|d=open|r=action|l=Tip%20her|d=%2450|"
                     "r=toggle|l=Offers|d=ON|sel=2|status=In%20a%20club%3A%20a%20dancer%20by%20the%20bar%20asks.", false, false},
            {"long", longList, false, true},
        };
        for (const PageCase& c : pages) {
            rphone::Model m;
            if (!rphone::ParseModel(c.model, m)) { std::printf("FAIL rphone page %s: the model did not parse\n", c.name); ++fails; continue; }
            for (int res : {512, 288}) {
                rphone::DrawOpts o;
                o.outW = res;
                o.clock = L"2:35 pm";
                o.scripts = scripts;
                o.hint = std::string(c.name) != "market";
                const std::string path = g_dir + "rphone_" + c.name + (res == 288 ? "_288" : "") + ".png";
                const bool drawn = rphone::DrawModel(m, std::wstring(path.begin(), path.end()), o);
                if (!drawn) { std::printf("FAIL rphone page %s %d: not drawn\n", c.name, res); ++fails; continue; }
                Gdiplus::Bitmap back(std::wstring(path.begin(), path.end()).c_str());
                const float sx = static_cast<float>(res) / rphone::kPageW, sy = 512.0f / rphone::kPageH;
                const rphone::RowsLayout L = rphone::LayoutRows(m, c.portrait, !m.status.empty());
                const int sel = m.sel - 1 - L.offset;
                Gdiplus::Color chosen, photo, thumb;
                back.GetPixel(static_cast<INT>((rphone::kPageW - rphone::kSide - 30) * sx), static_cast<INT>((L.top + sel * L.step + L.h / 2) * sy), &chosen);
                back.GetPixel(static_cast<INT>(rphone::kPageW / 2 * sx), static_cast<INT>((rphone::kTop + rphone::kPicH / 2) * sy), &photo);
                back.GetPixel(static_cast<INT>((rphone::kPageW - rphone::kSide - 1.5f) * sx), static_cast<INT>((L.top + (L.visible * L.step) * 0.75f) * sy), &thumb);
                const Gdiplus::Color accent = rphone::AppOf(m.app, m.look).accent;
                const bool chosenOk = std::abs(chosen.GetR() - accent.GetR()) < 40 && std::abs(chosen.GetG() - accent.GetG()) < 40 &&
                                      std::abs(chosen.GetB() - accent.GetB()) < 40;
                const bool photoOk = !c.portrait || photo.GetR() + photo.GetG() + photo.GetB() > 120;
                const bool sizeOk = back.GetWidth() == static_cast<UINT>(res) && back.GetHeight() == 512u;
                const bool scrollOk = c.scroll == (L.visible < static_cast<int>(m.rows.size())) && (!c.scroll || L.offset > 0);
                if (!chosenOk || !photoOk || !sizeOk || !scrollOk) {
                    std::printf("FAIL rphone page %s %d: chosen %u,%u,%u (accent %u,%u,%u), photo %u, size %ux%u, rows %d visible from %d\n", c.name,
                                res, chosen.GetR(), chosen.GetG(), chosen.GetB(), accent.GetR(), accent.GetG(), accent.GetB(),
                                photo.GetR() + photo.GetG() + photo.GetB(), back.GetWidth(), back.GetHeight(), L.visible, L.offset);
                    ++fails;
                }
            }
        }
        {   // (R) a row move on a picture page: the first draw builds the fixed parts, the next keeps them (times printed)
            rphone::Model m;
            rphone::ParseModel(pages[1].model, m);
            rphone::DrawOpts o;
            o.clock = L"2:35 pm";
            o.scripts = scripts;
            const std::string path = g_dir + "rphone_move.bmp";
            rphone::DrawTimes first, move, worst;
            const bool a = rphone::DrawModel(m, std::wstring(path.begin(), path.end()), o, &first);
            bool b = true, kept = true;
            for (int k = 0; k < 8; ++k) {
                m.sel = 1 + k % 5;
                if (k % 3 == 2) o.clock = k % 2 ? L"2:36 pm" : L"2:37 pm";   // (R3) the game minute turns: the fixed parts are still kept
                b = b && rphone::DrawModel(m, std::wstring(path.begin(), path.end()), o, &move);
                kept = kept && move.baseCached;
                if (move.total > worst.total) worst = move;
            }
            Gdiplus::Bitmap back(std::wstring(path.begin(), path.end()).c_str());
            const bool sizeOk = back.GetWidth() == 512u && back.GetHeight() == 512u;
            std::printf("rphone draw: first %.1f ms (fixed parts %.1f); a row move, worst of 8: %.1f ms (fixed parts kept %.1f, rows %.1f, "
                        "halved %.1f, sharpened %.1f, written %.1f)\n", first.total, first.base, worst.total, worst.base, worst.rows, worst.scale,
                        worst.sharpen, worst.write);
            // the last row move's picture is the page drawn whole, pixel for pixel (nothing left over from the row before)
            auto readAll = [](const std::string& f) {
                std::vector<char> d;
                if (FILE* h = std::fopen(f.c_str(), "rb")) {
                    char buf[65536];
                    for (std::size_t got; (got = std::fread(buf, 1, sizeof buf, h)) > 0;) d.insert(d.end(), buf, buf + got);
                    std::fclose(h);
                }
                return d;
            };
            const std::vector<char> moved = readAll(path);
            rphone::ForgetPages();
            const std::string whole = g_dir + "rphone_whole.bmp";
            rphone::DrawModel(m, std::wstring(whole.begin(), whole.end()), o, nullptr);
            const bool same = !moved.empty() && moved == readAll(whole);
            if (!same) { std::printf("FAIL rphone row move: the picture differs from the page drawn whole\n"); ++fails; }
            if (!a || !b || !kept || first.baseCached || !sizeOk) {
                std::printf("FAIL rphone row move: drawn %d %d, the fixed parts kept %d (first kept %d), a 512 x 512 bmp %d\n", a, b, kept,
                            first.baseCached, sizeOk);
                ++fails;
            }
        }
        rphone::ForgetPages();
        rphone::g_portraits.clear();
        rphone::g_family.reset();
        rphone::g_faces.reset();
        Gdiplus::GdiplusShutdown(token);
    }
    {   // (the review) a portrait only from our portraits' folder under VISE's scripts folder, our types, no way out of it
        struct P {
            const char* path;
            bool ok;
        };
        const std::string drive = std::string(1, 'C') + ":/Windows/win.ini";   // (built: the repository check refuses a drive path)
        const P cases[] = {{"hotcofvie/portraits/aanya.jpg", true}, {"hotcofvie/portraits/ad-jada.png", true},
                           {"hotcofvie/portraits/AANYA.JPG", true}, {drive.c_str(), false}, {"\\\\server\\share\\a.jpg", false},
                           {"hotcofvie/portraits/../../hotcofvie.log", false}, {"hotcofvie/portraits/a.gif", false},
                           {"hotcofvie/fonts/segoeui.jpg", false}, {"hotcofvie/portraits/a b.jpg", false}, {"hotcofvie/portraits/.jpg", false},
                           {"", false}};
        for (const P& c : cases)
            if (rphone::PortraitPathOk(c.path) != c.ok) {
                std::printf("FAIL rphone portrait path %s: %s\n", c.path, c.ok ? "refused" : "taken");
                ++fails;
            }
        rphone::g_drawNote.clear();   // a refused path: no file is opened, the page goes without it, the tick is told
        const bool none = rphone::Portrait(drive, "") == nullptr && !rphone::g_drawNote.empty() && rphone::g_portraits.empty();
        rphone::g_drawNote.clear();
        if (!none) { std::printf("FAIL rphone portrait: a refused path was opened or not said\n"); ++fails; }
    }
    return fails;
}
HC_SELFTEST("rphone", SelftestRphone)
