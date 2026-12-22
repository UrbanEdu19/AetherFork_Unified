// Part of hotcofvie_core.cpp: test and research commands for cmd.txt (not needed to play): raw animation
// commands, native calls, positions, loaded dictionaries, and menu keys and state for testing without a keyboard.

// animloaded [text]: the dictionaries of anim_dictionaries.tsv (the mod folder) that are in memory now, whose name
// contains text; written to anim_loaded.txt. Checked 1500 a tick.
void LoadedAnims(const std::string& filter) {
    std::string text = ReadFile(g_dir + "anim_dictionaries.tsv");
    if (text.empty()) { Log("animloaded: anim_dictionaries.tsv is not in the mod folder"); return; }
    std::string f = Lower(filter), out;
    int checked = 0, loaded = 0;
    std::uint64_t r[4] = {};
    for (std::size_t i = 0; i < text.size();) {
        std::size_t j = text.find('\n', i);
        if (j == std::string::npos) j = text.size();
        std::string line = text.substr(i, j - i);
        i = j + 1;
        if (line.empty() || line[0] == '#') continue;
        std::string name = line.substr(0, line.find('\t'));
        if (!f.empty() && Lower(name).find(f) == std::string::npos) continue;
        r[0] = 0;
        Call("HAS_ANIM_DICT_LOADED", {static_cast<std::uint64_t>(NameHash(name))}, r);
        if (r[0] & 0xFF) {
            out += line + "\n";
            ++loaded;
        }
        if (++checked % 1500 == 0) hcv::wait(0);
    }
    std::FILE* fp = std::fopen((g_dir + "anim_loaded.txt").c_str(), "wb");
    if (fp) {
        std::fwrite(out.data(), 1, out.size(), fp);
        std::fclose(fp);
    }
    Log("animloaded: %d of %d dictionaries are loaded (anim_loaded.txt)", loaded, checked);
}

// Command-line options: loop=0|1 dur=ms rate= phase= blendin= blendout= origin +0xOFF=hex|q<hex64>|f<float>
std::vector<std::string> Words(const std::string& s) {
    std::vector<std::string> tok;
    for (std::size_t i = 0; i < s.size();) {
        std::size_t j = s.find(' ', i);
        if (j == std::string::npos) j = s.size();
        if (j > i) tok.push_back(s.substr(i, j - i));
        i = j + 1;
    }
    return tok;
}

bool ParseAnimOpt(const std::string& t, AnimOpts& o) {
    if (Lower(t) == "origin") { o.origin = true; return true; }
    std::size_t eq = t.find('=');
    if (eq == std::string::npos) return false;
    std::string k = Lower(t.substr(0, eq)), v = t.substr(eq + 1);
    float f = static_cast<float>(std::atof(v.c_str()));
    if (k == "loop") o.loop = std::atoi(v.c_str()) != 0;
    else if (k == "dur") o.dur = std::atoi(v.c_str());
    else if (k == "rate") o.rate = f;
    else if (k == "phase") o.phase = f;
    else if (k == "blendin") o.blendIn = f;
    else if (k == "blendout") o.blendOut = f;
    else if (k.rfind("+0x", 0) == 0) {
        std::size_t off = std::strtoul(k.c_str() + 3, nullptr, 16);
        if (!v.empty() && (v[0] == 'q' || v[0] == 'Q')) o.raw.push_back({off | kRaw64, std::strtoull(v.c_str() + 1, nullptr, 16)});
        else if (!v.empty() && (v[0] == 'f' || v[0] == 'F')) {
            float x = static_cast<float>(std::atof(v.c_str() + 1));
            std::uint32_t u;
            std::memcpy(&u, &x, 4);
            o.raw.push_back({off, u});
        } else o.raw.push_back({off, std::strtoul(v.c_str(), nullptr, 16)});
    } else return false;
    return true;
}

// anim <dict> <clip> [options]: on the menu's target.
void AnimCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 2) { Log("anim <dict> <clip> [loop=0|1 dur= rate= phase= blendin= blendout= origin +0xOFF=]"); return; }
    AnimOpts o;
    for (std::size_t i = 2; i < tok.size(); ++i)
        if (!ParseAnimOpt(tok[i], o)) Log("anim: %s?", tok[i].c_str());
    int ch = -1;
    PedKey ped = Target(ch);
    if (!ped.first) { Log("anim: no ped for %s", TargetTitle().c_str()); return; }
    std::uint32_t dict = NameHash(tok[0]), clip = NameHash(tok[1]);
    int st = PlaySolo(ped, dict, clip, o);
    hcv::wait(300);
    Log("anim: %s %08X/%08X: status %d, then %d; playing %d", TargetTitle().c_str(), dict, clip, st, AnimStatus(ped),
        PlayingAnim(ped, dict, clip) ? 1 : 0);
}

// anim2 <dict> <clipJason> <clipLucia> [dictl=<dict>] [face=<m>|side=<m>|same] [options]: a pair (player + partner).
void Anim2Command(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 3) { Log("anim2 <dict> <clipJason> <clipLucia> [dictl=] [face=m|side=m|same] [options]"); return; }
    AnimOpts o;
    std::uint32_t dictJ = NameHash(tok[0]), dictL = dictJ;
    int place = g_pairPlace == 0 ? 0 : g_pairPlace - 1;
    float dist = g_pairDist;
    for (std::size_t i = 3; i < tok.size(); ++i) {
        std::string l = Lower(tok[i]);
        if (l.rfind("dictl=", 0) == 0) dictL = NameHash(tok[i].substr(6));
        else if (l.rfind("face=", 0) == 0) { place = 0; dist = static_cast<float>(std::atof(l.c_str() + 5)); }
        else if (l.rfind("side=", 0) == 0) { place = 1; dist = static_cast<float>(std::atof(l.c_str() + 5)); }
        else if (l == "same" || l == "origin") place = 2;
        else if (!ParseAnimOpt(tok[i], o)) Log("anim2: %s?", tok[i].c_str());
    }
    PlayPair(dictJ, NameHash(tok[1]), dictL, NameHash(tok[2]), o, place, dist);
    hcv::wait(300);
    Log("anim2: after 300 ms: player status %d playing %d, partner status %d playing %d", AnimStatus(g_playing[0].ped),
        PlayingAnim(g_playing[0].ped, g_playing[0].dict, g_playing[0].clip) ? 1 : 0, AnimStatus(g_playing[1].ped),
        PlayingAnim(g_playing[1].ped, g_playing[1].dict, g_playing[1].clip) ? 1 : 0);
}

// ncall <NATIVE> [args]: lucia / jason / player = the ped (2 cells), f:<float>, else an integer (0x for hex).
void NcallCommand(const std::string& arg, bool asScript) {
    std::vector<std::string> tok = Words(arg);
    if (tok.empty()) { Log("ncall <NATIVE> [lucia|jason|player|f:<float>|<int>]..."); return; }
    std::vector<std::uint64_t> cells;
    for (std::size_t i = 1; i < tok.size(); ++i) {
        std::string l = Lower(tok[i]);
        if (l == "lucia" || l == "jason" || l == "player") {
            PedKey p = l == "player" ? PlayerPed() : StoryPed(l == "jason" ? 1 : 0);
            cells.push_back(p.first);
            cells.push_back(p.second);
        } else if (l == "pc:lucia" || l == "pc:jason") {
            std::uint64_t pc[4] = {};
            Call("VI_GET_PERSISTENT_CHARACTER", {kCharHash[l == "pc:jason" ? 1 : 0]}, pc);
            cells.push_back(pc[0]);
            cells.push_back(pc[1]);
        } else if (l.rfind("f:", 0) == 0) {
            cells.push_back(hcv_f2u(static_cast<float>(std::atof(l.c_str() + 2))));
        } else {
            cells.push_back(static_cast<std::uint64_t>(std::strtoll(l.c_str(), nullptr, 0)));
        }
    }
    std::uint64_t r[4] = {};
    if (asScript) {
        // as one of the game's scripts (for natives that need an owner, like entity creation)
        std::uint32_t id = 0;
        std::uintptr_t inst = OwningScript(&id);
        if (!inst) { Log("ncall!: no game script to borrow"); return; }
        struct Box {
            std::string name;
            std::vector<std::uint64_t>* cells;
            std::uint64_t* r;
            bool ok;
        } box{tok[0], &cells, r, false};
        AsScriptV(inst, [](void* c) { auto* b = static_cast<Box*>(c); b->ok = Call(b->name.c_str(), *b->cells, b->r); }, &box);
        if (!box.ok) { Log("ncall!: %s is not bound", tok[0].c_str()); return; }
        Log("ncall! (as script %u) %s -> %llX %llX (int %d)", id, arg.c_str(), static_cast<unsigned long long>(r[0]),
            static_cast<unsigned long long>(r[1]), static_cast<int>(r[0]));
        return;
    }
    if (!Call(tok[0].c_str(), cells, r)) { Log("ncall: %s is not bound", tok[0].c_str()); return; }
    Log("ncall %s -> %llX %llX (int %d, float %.3f)", arg.c_str(), static_cast<unsigned long long>(r[0]), static_cast<unsigned long long>(r[1]),
        static_cast<int>(r[0]), hcv_u2f(r[0]));
}

void PosCommand() {
    for (int c = 0; c < 2; ++c) {
        PedKey p = StoryPed(c);
        Vec3f v;
        float h = 0;
        if (PosOf(p, v, h)) Log("pos: %s at %.2f %.2f %.2f facing %.1f%s", kCharTitle[c], v.x, v.y, v.z, h, CharOf(PlayerPed()) == c ? " (player)" : "");
        else Log("pos: %s not found", kCharTitle[c]);
    }
}

// ---------------------------------------------------------------- loaded clip dictionaries and animation patches
// From a dictionary hash to the game's crClipDictionary in memory, read the way HAS_ANIM_DICT_LOADED (0x14446CCC0)
// and the streaming engine's IsLoaded (0x144DA2360) go, but with guarded reads only (the game's own helpers break
// or read through null when a step fails): the name alias (0x140311360: open table {hash, alias}), the store's map
// (u32 buckets, 12-byte entries {hash, slot, next}), the streaming index ((slot & 0x3FFFFF) + the store's base), the
// engine's loaded bits (engine +0x16850), the module whose range holds the index (16-byte table entries {module,
// end}, 0x144DA24E0), its local index (index - [module+8]) and the default GetPtr (0x144DA2450 -> 0x144DA24A0:
// bit in [module+0x60], entry [module+0x38] + local * [module+0x40], object = [entry]). Objects in memory have the
// file layout of tools/vi_anim.py and mandy's anim_clips.py, with absolute pointers.
constexpr std::uintptr_t kRvaAliasCount = 0x7BDF420, kRvaAliasTable = 0x7BDF428, kRvaStreamEngine = 0x764B240;
constexpr std::uintptr_t kRvaDictBuckets = 0xAB3CE88, kRvaDictBucketCount = 0xAB3CE90, kRvaDictEntries = 0xAB3CE78,
                         kRvaDictModuleBase = 0xAB3CE00, kRvaModuleTable = 0xABCD200, kRvaModuleCount = 0xABCD208,
                         kRvaDefaultGetPtr = 0x4DA2450;

bool DictCodeOk() {
    // the game's own instructions for every global, offset and step used below (this build's rip displacements)
    struct Code { std::uintptr_t rva; std::uint8_t b[12]; std::size_t n; };
    static const Code kCode[] = {
        {0x311366, {0x44, 0x8B, 0x0D, 0xB3, 0xE0, 0x8C, 0x07}, 7},             // alias count
        {0x311372, {0x48, 0x8B, 0x05, 0xAF, 0xE0, 0x8C, 0x07}, 7},             // alias table
        {0x3113C6, {0x42, 0x8B, 0x54, 0xC0, 0x04}, 5},                         // alias value at +4 of 8
        {0x446CCDF, {0x4C, 0x8B, 0x05, 0xA2, 0x01, 0x6D, 0x06}, 7},            // buckets
        {0x446CCEA, {0xF7, 0x35, 0xA0, 0x01, 0x6D, 0x06}, 6},                  // bucket count
        {0x446CCF9, {0x48, 0x8B, 0x05, 0x78, 0x01, 0x6D, 0x06}, 7},            // entries
        {0x446CD0A, {0x39, 0x0A, 0x74, 0x0A, 0x8B, 0x52, 0x08}, 7},            // {hash, slot, next}
        {0x446CD3F, {0x8B, 0x0D, 0xBB, 0x00, 0x6D, 0x06}, 6},                  // store base
        {0x4D9EDA0, {0x48, 0x8B, 0x05, 0x99, 0xC4, 0x8A, 0x02}, 7},            // streaming engine
        {0x4DA2381, {0x48, 0x8B, 0x80, 0x50, 0x68, 0x01, 0x00}, 7},            // loaded bits
        {0x4DA2395, {0x0F, 0xB7, 0x15, 0x6C, 0xAE, 0xE2, 0x05}, 7},            // module count
        {0x4DA239C, {0x48, 0x8B, 0x0D, 0x5D, 0xAE, 0xE2, 0x05}, 7},            // module table
        {0x4DA2510, {0x4C, 0x63, 0xD1, 0x49, 0xC1, 0xE2, 0x04, 0x46, 0x3B, 0x44, 0x10, 0x08}, 12},  // {module, end}
        {0x4DA2470, {0x44, 0x89, 0xC8, 0xF7, 0xD0, 0xA9, 0xFF, 0xFF, 0xFF, 0x0F}, 10},             // local index
        {0x4DA2450, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x47, 0x00, 0x00, 0x00}, 9},                    // default GetPtr
        {0x4DA24AE, {0x48, 0x8B, 0x51, 0x60}, 4},                                                   // slot bits
        {0x4DA24CB, {0x0F, 0xAF, 0x41, 0x40, 0x48, 0x03, 0x41, 0x38}, 8},                          // slot entry
    };
    for (const Code& c : kCode)
        if (!CodeIs(c.rva, c.b, c.n)) return false;
    return true;
}

template <class T> bool ReadAt(std::uintptr_t at, T& out) { return ReadOk(reinterpret_cast<const void*>(at), &out, sizeof(T)); }

// The loaded crClipDictionary of a dictionary hash; 0 if not loaded or anything does not check out. Reads only.
std::uintptr_t DictObject(std::uint32_t dictHash, std::string& why) {
    if (!DictCodeOk()) { why = "the lookup code is not this build's"; return 0; }
    std::uint32_t key = dictHash, na = 0;
    std::uint64_t alias = 0;
    if (ReadAt(g_base + kRvaAliasCount, na) && ReadAt(g_base + kRvaAliasTable, alias) && na && alias) {
        for (std::uint32_t i = dictHash & (na - 1), n = 0; n < na; i = (i + 1) & (na - 1), ++n) {
            std::uint32_t e[2] = {};
            if (!ReadOk(reinterpret_cast<const void*>(alias + 8ull * i), e, sizeof(e)) || !e[0]) break;
            if (e[0] == dictHash) { key = e[1]; break; }
        }
    }
    std::uint64_t buckets = 0, entries = 0;
    std::uint32_t nb = 0, base = 0;
    if (!ReadAt(g_base + kRvaDictBuckets, buckets) || !ReadAt(g_base + kRvaDictBucketCount, nb) ||
        !ReadAt(g_base + kRvaDictEntries, entries) || !ReadAt(g_base + kRvaDictModuleBase, base) || !nb) {
        why = "the dictionary map is not readable";
        return 0;
    }
    std::uint32_t idx = 0xFFFFFFFFu, slot = 0xFFFFFFFFu;
    ReadAt(buckets + 4ull * (key % nb), idx);
    for (int guard = 0; idx != 0xFFFFFFFFu && guard < 100000; ++guard) {
        std::uint32_t e[3] = {};
        if (!ReadOk(reinterpret_cast<const void*>(entries + 12ull * idx), e, sizeof(e))) break;
        if (e[0] == key) { slot = e[1]; break; }
        idx = e[2];
    }
    if (slot == 0xFFFFFFFFu || (slot & 0x3FFFFF) == 0x3FFFFF) { why = "no such dictionary"; return 0; }
    std::uint32_t strIndex = ((slot & 0x3FFFFF) + base) & 0x0FFFFFFF;
    std::uint64_t engine = 0, bits = 0;
    std::uint32_t word = 0;
    if (!ReadAt(g_base + kRvaStreamEngine, engine) || !ReadAt(engine + 0x16850, bits) || !ReadAt(bits + 4ull * (strIndex >> 5), word) ||
        !(word >> (strIndex & 31) & 1)) {
        why = "not loaded";
        return 0;
    }
    std::uint64_t table = 0, module = 0;
    std::uint16_t count = 0;
    if (!ReadAt(g_base + kRvaModuleTable, table) || !ReadAt(g_base + kRvaModuleCount, count)) { why = "no module table"; return 0; }
    for (std::uint16_t i = 0; i < count; ++i) {
        std::uint32_t end = 0;
        if (!ReadAt(table + 16ull * i + 8, end)) break;
        if (strIndex < end) { ReadAt(table + 16ull * i, module); break; }
    }
    std::uint32_t start = 0, size = 0;
    std::uint64_t vt = 0, getPtr = 0, slots = 0, slotBits = 0, obj = 0;
    std::uint8_t used = 0;
    if (!module || !ReadAt(module + 8, start) || strIndex < start || !ReadAt(module, vt) || !ReadAt(vt + 0x68, getPtr) ||
        getPtr != g_base + kRvaDefaultGetPtr) {
        why = "the streaming module does not check out";
        return 0;
    }
    std::uint32_t local = (strIndex - start) & 0x3FFFFF;
    if (!ReadAt(module + 0x60, slotBits) || !ReadAt(slotBits + (local >> 3), used) || !(used >> (local & 7) & 1) ||
        !ReadAt(module + 0x38, slots) || !ReadAt(module + 0x40, size) || !ReadAt(slots + std::uint64_t(local) * size, obj) || !obj) {
        why = "not in the module's pool";
        return 0;
    }
    std::uint32_t stored = 0;
    if (!ReadAt(obj + 0x68, stored) || (stored != dictHash && stored != key)) {
        why = "the object's name hash is not the dictionary's";
        return 0;
    }
    return obj;
}

// The clip with this hash in a dictionary object (clip map at +0x48: buckets, count; entries {key, clip, next}).
std::uintptr_t ClipObject(std::uintptr_t dict, std::uint32_t clipHash) {
    std::uint64_t buckets = 0;
    std::uint32_t nb = 0;
    if (!ReadAt(dict + 0x48, buckets) || !ReadAt(dict + 0x50, nb) || nb > 4096) return 0;
    for (std::uint32_t b = 0; b < nb; ++b) {
        std::uint64_t e = 0;
        ReadAt(buckets + 8ull * b, e);
        for (int guard = 0; e && guard < 4096; ++guard) {
            std::uint64_t key = 0, clip = 0, next = 0;
            if (!ReadAt(e, key) || !ReadAt(e + 8, clip) || !ReadAt(e + 16, next)) break;
            if (static_cast<std::uint32_t>(key) == clipHash) return clip;
            e = next;
        }
    }
    return 0;
}

// A clip's layers: {animation, start, end, rate} at +0x68 -> parts array -> first part's layers (0x38 bytes each).
std::vector<std::uintptr_t> ClipLayers(std::uintptr_t clip) {
    std::vector<std::uintptr_t> out;
    std::uint64_t parts = 0, layers = 0;
    std::uint16_t n = 0;
    if (!ReadAt(clip + 0x68, parts) || !parts || !ReadAt(parts, layers) || !ReadAt(parts + 8, n) || n > 64) return out;
    for (std::uint16_t i = 0; i < n; ++i) {
        std::uint64_t anim = 0;
        if (ReadAt(layers + 0x38ull * i, anim) && anim) out.push_back(anim);
    }
    return out;
}

std::uint32_t Crc32(const std::uint8_t* p, std::size_t n) {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

// The track list's crc32 (12-byte entries), as anim_patch.py writes it.
bool TrackCrc(std::uintptr_t anim, std::uint16_t& n, std::uint32_t& crc) {
    std::uint64_t tl = 0;
    if (!ReadAt(anim + 0x60, tl) || !ReadAt(anim + 0x68, n) || !tl || n > 4096) return false;
    std::vector<std::uint8_t> b(12u * n);
    if (!ReadOk(reinterpret_cast<const void*>(tl), b.data(), b.size())) return false;
    crc = Crc32(b.data(), b.size());
    return true;
}

// animinfo <dict> <clip>: the loaded clip's layers and their animations (read only).
void AnimInfo(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 2) { Log("animinfo <dict> <clip>"); return; }
    std::uint32_t dh = NameHash(tok[0]), ch = NameHash(tok[1]);
    if (!EnsureDict(dh)) { Log("animinfo: %08X did not load", dh); return; }
    std::string why;
    std::uintptr_t dict = DictObject(dh, why);
    if (!dict) { Log("animinfo: dictionary %08X: %s", dh, why.c_str()); return; }
    std::uintptr_t clip = ClipObject(dict, ch);
    Log("animinfo: dictionary %08X at %llX, clip %08X at %llX", dh, static_cast<unsigned long long>(dict), ch,
        static_cast<unsigned long long>(clip));
    if (!clip) return;
    std::vector<std::uintptr_t> layers = ClipLayers(clip);
    for (std::size_t i = 0; i < layers.size(); ++i) {
        std::uintptr_t a = layers[i];
        std::uint16_t frames = 0, fpb = 0, nseq = 0, ntr = 0;
        float dur = 0;
        std::uint32_t flags = 0, sig = 0, maxblk = 0, crc = 0;
        std::uint64_t vt = 0, seqs = 0;
        ReadAt(a, vt);
        ReadAt(a + 0x20, flags);
        ReadAt(a + 0x24, frames);
        ReadAt(a + 0x26, fpb);
        ReadAt(a + 0x28, dur);
        ReadAt(a + 0x2C, sig);
        ReadAt(a + 0x48, maxblk);
        ReadAt(a + 0x50, seqs);
        ReadAt(a + 0x58, nseq);
        TrackCrc(a, ntr, crc);
        Log("  layer %zu: animation %llX (+0 %llX) flags %X frames %u per block %u duration %.3f signature %08X largest block %u, "
            "%u blocks at %llX, %u tracks crc %08X",
            i, static_cast<unsigned long long>(a), static_cast<unsigned long long>(vt), flags, frames, fpb, dur, sig, maxblk, nseq,
            static_cast<unsigned long long>(seqs), ntr, crc);
    }
}

// Patches applied (animpatch), for animunpatch: where each layer animation was, our block array in it, and what it
// had (+0x26 frames per block, +0x50..+0x5F block array).
struct AnimPatchUndo {
    std::uint32_t dict, clip, layer;
    std::uintptr_t anim;
    std::uint64_t ours;
    std::uint16_t fpb;
    std::uint64_t seq[2];
};
std::vector<AnimPatchUndo> g_patchUndo;

// The animation of a layer of a loaded clip (0 if the dictionary is not loaded; never loads it).
std::uintptr_t LayerAnim(std::uint32_t dh, std::uint32_t ch, std::uint32_t layer, std::string& why) {
    std::uintptr_t dict = DictObject(dh, why);
    std::uintptr_t clip = dict ? ClipObject(dict, ch) : 0;
    if (!clip) {
        if (dict) why = "the clip is not in the dictionary";
        return 0;
    }
    std::vector<std::uintptr_t> layers = ClipLayers(clip);
    if (layer >= layers.size()) { why = "the clip has fewer layers"; return 0; }
    return layers[layer];
}

// Swaps an animation's block array (+0x50: pointer, count, capacity; one 16-byte exchange) and frames per block
// (+0x26) in the order that keeps a reader in between inside the array it sees: with more blocks the array goes in
// first, with fewer the block length. False (nothing changed) if +0x50 is not `expect`.
bool SwapBlocks(std::uintptr_t anim, const std::uint64_t want[2], const std::uint64_t expect[2], std::uint16_t fpb) {
    volatile LONG64* field = reinterpret_cast<volatile LONG64*>(anim + 0x50);
    volatile std::uint16_t* length = reinterpret_cast<volatile std::uint16_t*>(anim + 0x26);
    if ((reinterpret_cast<std::uintptr_t>(field) & 15) != 0) return false;
    bool moreBlocks = fpb < *length;
    std::uint16_t was = *length;
    if (!moreBlocks) *length = fpb;
    LONG64 cmp[2] = {static_cast<LONG64>(expect[0]), static_cast<LONG64>(expect[1])};
    if (!InterlockedCompareExchange128(field, static_cast<LONG64>(want[1]), static_cast<LONG64>(want[0]), cmp)) {
        if (!moreBlocks) *length = was;
        return false;
    }
    if (moreBlocks) *length = fpb;
    return true;
}

// animpatch <file.viap>: a patch from tools/anim_patch.py onto the loaded clip it names. Every layer is checked first
// (its track count and track-list crc, frames, and that no block is larger than the game's own largest at +0x48);
// then each layer animation gets the patch's blocks (in our memory, kept for the session) and frames per block.
// Frames, duration, tracks and +0x48 stay. Undo with animunpatch. `say`: the status line says so (the command only: a
// scene's own patches stay quiet, else every scene start showed it, 2026-12-13).
void AnimPatch(const std::string& arg, bool say = false) {
    std::string path = arg.find(':') != std::string::npos ? arg : g_dir + arg;
    std::string blob = ReadFile(path);
    auto u32 = [&](std::size_t at) { std::uint32_t v = 0; if (at + 4 <= blob.size()) std::memcpy(&v, blob.data() + at, 4); return v; };
    auto u16 = [&](std::size_t at) { std::uint16_t v = 0; if (at + 2 <= blob.size()) std::memcpy(&v, blob.data() + at, 2); return v; };
    if (blob.size() < 20 || blob.compare(0, 4, "VIAP") != 0 || u32(4) != 1) { Log("animpatch: %s is not a patch", path.c_str()); return; }
    std::uint32_t dh = u32(8), ch = u32(12), nl = u32(16);
    if (!EnsureDict(dh)) { Log("animpatch: dictionary %08X did not load", dh); return; }
    struct Plan { std::uint32_t layer; std::uintptr_t anim; std::uint16_t fpb; std::vector<std::pair<std::size_t, std::size_t>> blocks; };
    std::vector<Plan> plans;
    std::size_t at = 20, total = 0;
    for (std::uint32_t i = 0; i < nl && i < 64; ++i) {
        std::uint32_t li = u32(at), ntr = u32(at + 4), crc = u32(at + 8), largest = u32(at + 20), nblk = u32(at + 24);
        std::uint16_t frames = u16(at + 12), fpb = u16(at + 14);
        at += 28;
        std::string why;
        std::uintptr_t anim = LayerAnim(dh, ch, li, why);
        if (!anim) { Log("animpatch: clip %08X of %08X, layer %u: %s", ch, dh, li, why.c_str()); return; }
        for (const AnimPatchUndo& u : g_patchUndo) {
            std::uint64_t now = 0;
            if (u.anim == anim && ReadAt(anim + 0x50, now) && now == u.ours) {
                Log("animpatch: layer %u is patched already (animunpatch first)", li);
                return;
            }
        }
        std::uint16_t haveTracks = 0, haveFrames = 0, haveFpb = 0;
        std::uint32_t haveCrc = 0, haveLargest = 0;
        if (!TrackCrc(anim, haveTracks, haveCrc) || !ReadAt(anim + 0x24, haveFrames) || !ReadAt(anim + 0x26, haveFpb) ||
            !ReadAt(anim + 0x48, haveLargest) || haveTracks != ntr || haveCrc != crc || haveFrames != frames) {
            Log("animpatch: layer %u is not the patch's template (tracks %u/%u crc %08X/%08X frames %u/%u)", li, haveTracks, ntr,
                haveCrc, crc, haveFrames, frames);
            return;
        }
        if (largest > haveLargest || fpb < 1 || nblk == 0 || nblk > 4096) {
            Log("animpatch: layer %u: blocks up to %u bytes (the game's largest %u), %u frames per block, %u blocks", li, largest,
                haveLargest, fpb, nblk);
            return;
        }
        Plan p{li, anim, fpb, {}};
        for (std::uint32_t b = 0; b < nblk; ++b) {
            std::uint32_t size = u32(at);
            if (size > largest || at + 4 + size > blob.size()) { Log("animpatch: the patch is cut short or malformed"); return; }
            p.blocks.push_back({at + 4, size});
            total += (size + 15) / 16 * 16 + 16;
            at += 4 + size;
        }
        // block i starts at frame i * fpb and holds fpb + 1 frames (the game interpolates into the next block's first)
        if (frames > 1 && (static_cast<std::size_t>(frames) + fpb - 2) / fpb != nblk) {
            Log("animpatch: layer %u: %u blocks do not cover %u frames at %u per block", li, nblk, frames, fpb);
            return;
        }
        plans.push_back(std::move(p));
    }
    if (plans.empty()) { Log("animpatch: no layers in the patch"); return; }
    // our memory: blocks 16-aligned, then each layer's pointer array; slack at the end for readers that read ahead
    std::uint8_t* mem = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, total + 0x10000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!mem) { Log("animpatch: no memory"); return; }
    std::size_t used = 0, done = 0;
    for (Plan& p : plans) {
        std::vector<std::uint64_t> ptrs;
        for (const auto& b : p.blocks) {
            std::memcpy(mem + used, blob.data() + b.first, b.second);
            ptrs.push_back(reinterpret_cast<std::uint64_t>(mem + used));
            used += (b.second + 15) / 16 * 16;
        }
        std::uint64_t* array = reinterpret_cast<std::uint64_t*>(mem + used);
        std::memcpy(array, ptrs.data(), 8 * ptrs.size());
        used += (8 * ptrs.size() + 15) / 16 * 16;
        AnimPatchUndo undo{dh, ch, p.layer, p.anim, reinterpret_cast<std::uint64_t>(array), 0, {0, 0}};
        if (!ReadAt(p.anim + 0x26, undo.fpb) || !ReadAt(p.anim + 0x50, undo.seq[0]) || !ReadAt(p.anim + 0x58, undo.seq[1])) {
            Log("animpatch: layer %u is not readable", p.layer);
            break;
        }
        std::uint64_t want[2] = {undo.ours, (undo.seq[1] & ~0xFFFFFFFFull) | (static_cast<std::uint64_t>(ptrs.size()) << 16) | ptrs.size()};
        if (!SwapBlocks(p.anim, want, undo.seq, p.fpb)) { Log("animpatch: layer %u: its block array changed under us", p.layer); break; }
        g_patchUndo.push_back(undo);
        ++done;
        Log("animpatch: layer %u (animation %llX): %zu blocks, %u frames per block (was %u, %u blocks)", p.layer,
            static_cast<unsigned long long>(p.anim), ptrs.size(), p.fpb, undo.fpb, static_cast<unsigned>((undo.seq[1] >> 0) & 0xFFFF));
    }
    Log("animpatch: %zu of %zu layer(s) of clip %08X patched", done, plans.size(), ch);
    if (done && say) Status("Animation patched: play the clip to see it");
}

// A guarded write (research: poke); false if it faulted.
bool WriteOk(void* p, const void* src, std::size_t n) {
    __try {
        std::memcpy(p, src, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// "3f80 0000 ..." -> bytes (spaces ignored); false on an odd count or a non-hex digit.
bool HexBytes(const std::string& s, std::vector<std::uint8_t>& out) {
    std::string h;
    for (char ch : s)
        if (!std::isspace(static_cast<unsigned char>(ch))) h += ch;
    if (h.empty() || h.size() % 2) return false;
    for (std::size_t i = 0; i < h.size(); i += 2) {
        char* e = nullptr;
        std::string two = h.substr(i, 2);
        long v = std::strtol(two.c_str(), &e, 16);
        if (!e || *e) return false;
        out.push_back(static_cast<std::uint8_t>(v));
    }
    return true;
}

// Track renames (trackrename / RenameTracks), for animunpatch: the animation, its own track list (+0x60) and signature
// (+0x2C), and our copy.
struct TrackUndo {
    std::uint32_t dict, clip, layer;
    std::uintptr_t anim;
    std::uint64_t list, ours;
    std::uint32_t sig;
};
std::vector<TrackUndo> g_trackUndo;

// One rename: the track of (bone, type) is given to another bone.
struct TrackRename {
    std::uint32_t bone, type, to;
};

// Gives a layer animation our copy of its track list with some (bone, type) tracks given to other bones (e.g. a prop
// helper's still rotation to a bone the clip has no track for), and a new signature (+0x2C) so the game maps the
// tracks to bones afresh instead of reusing what it keeps for the old signature. Count, formats and blocks stay, so
// a patch's blocks fit as before. The list goes in before the signature (a reader in between still finds the old
// signature's mapping, which fits the same count); the signature is new each time (crc32 of the list mixed with the
// time), so a mapping the game made from a half-swapped pair is never reused. Patch the blocks first: animpatch checks
// the template's own track list.
bool RenameTracks(std::uint32_t dh, std::uint32_t ch, std::uint32_t layer, const std::vector<TrackRename>& renames, std::string& why) {
    std::uintptr_t anim = LayerAnim(dh, ch, layer, why);
    if (!anim) return false;
    std::uint64_t tl = 0;
    std::uint16_t n = 0;
    std::uint32_t sig = 0;
    if ((anim & 7) != 0 || !ReadAt(anim + 0x60, tl) || !ReadAt(anim + 0x68, n) || !ReadAt(anim + 0x2C, sig) || !tl || n == 0 ||
        n > 4096) {
        why = "the animation's track list is not readable";
        return false;
    }
    for (const TrackUndo& u : g_trackUndo)
        if (u.anim == anim && u.ours == tl) { why = "its tracks are renamed already (animunpatch first)"; return false; }
    std::vector<std::uint32_t> list(3u * n);
    if (!ReadOk(reinterpret_cast<const void*>(tl), list.data(), 12u * n)) { why = "the track list is not readable"; return false; }
    for (const TrackRename& r : renames) {
        int at = -1;
        for (int i = 0; i < n; ++i) {
            if (list[3 * i] == r.bone && list[3 * i + 1] == r.type) at = i;
            if (list[3 * i] == r.to && list[3 * i + 1] == r.type) {
                char b[96];
                std::snprintf(b, sizeof(b), "it has a track %08X/%08X already", r.to, r.type);
                why = b;
                return false;
            }
        }
        if (at < 0) {
            char b[96];
            std::snprintf(b, sizeof(b), "no track %08X/%08X", r.bone, r.type);
            why = b;
            return false;
        }
        list[3 * at] = r.to;
    }
    std::uint32_t* ours = static_cast<std::uint32_t*>(VirtualAlloc(nullptr, 12u * n + 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!ours) { why = "no memory"; return false; }
    std::memcpy(ours, list.data(), 12u * n);
    std::uint32_t fresh = Crc32(reinterpret_cast<const std::uint8_t*>(ours), 12u * n) ^ (GetTickCount() * 2654435761u);
    if (fresh == sig) fresh ^= 1;
    InterlockedExchange64(reinterpret_cast<volatile LONG64*>(anim + 0x60), static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(ours)));
    MemoryBarrier();
    InterlockedExchange(reinterpret_cast<volatile LONG*>(anim + 0x2C), static_cast<LONG>(fresh));
    g_trackUndo.push_back({dh, ch, layer, anim, tl, reinterpret_cast<std::uint64_t>(ours), sig});
    Log("tracks: layer %u of %08X/%08X: %zu track(s) renamed, signature %08X -> %08X", layer, dh, ch, renames.size(), sig, fresh);
    return true;
}

// Puts renamed track lists back (list first, then the signature), where the animation is still the one renamed.
void TrackUnrename() {
    std::size_t restored = 0, gone = 0;
    for (auto it = g_trackUndo.rbegin(); it != g_trackUndo.rend(); ++it) {
        std::string why;
        std::uint64_t now = 0;
        if (LayerAnim(it->dict, it->clip, it->layer, why) != it->anim || !ReadAt(it->anim + 0x60, now) || now != it->ours) {
            ++gone;
            continue;
        }
        InterlockedExchange64(reinterpret_cast<volatile LONG64*>(it->anim + 0x60), static_cast<LONG64>(it->list));
        MemoryBarrier();
        InterlockedExchange(reinterpret_cast<volatile LONG*>(it->anim + 0x2C), static_cast<LONG>(it->sig));
        ++restored;
    }
    if (!g_trackUndo.empty()) Log("tracks: %zu renamed list(s) put back, %zu no longer ours", restored, gone);
    g_trackUndo.clear();  // our copies stay allocated: a reader may still hold one
}

// animunpatch: puts every patched animation back, if it is still the one we patched (a dictionary that was unloaded
// and loaded again has its own blocks: nothing to undo there).
void AnimUnpatch() {
    TrackUnrename();
    std::size_t restored = 0, gone = 0;
    for (auto it = g_patchUndo.rbegin(); it != g_patchUndo.rend(); ++it) {
        std::string why;
        std::uint64_t now[2] = {};
        if (LayerAnim(it->dict, it->clip, it->layer, why) != it->anim || !ReadAt(it->anim + 0x50, now[0]) ||
            !ReadAt(it->anim + 0x58, now[1]) || now[0] != it->ours) {
            ++gone;
            continue;
        }
        if (SwapBlocks(it->anim, it->seq, now, it->fpb)) ++restored;
        else ++gone;
    }
    Log("animunpatch: %zu animation(s) restored, %zu no longer patched (reloaded or changed)", restored, gone);
    g_patchUndo.clear();
}

// ---------------------------------------------------------------- partner hold (a test command)
// A story character is one of the game's persistent characters: one script owns it, at a level (a lower number is the
// stronger claim). The other story character at home belongs to a home script at level 18, which walks them about,
// calls them away in a scene, and puts them back home within half a minute when they are anywhere else. The game's
// own follow mode ("Head out", then leaving home) is the story script taking them at level 15
// (_TRY_TO_CLAIM_PERSCHAR_OWNERSHIP), traced 2026-12-13.
// `partner hold` takes them the same way at level 17: the weakest claim that beats the home script, so the game's
// follow mode and its missions still take them from us. While it holds, no script drives them: they stand where
// they are (or where `bring` puts them) and stay through scenes away from home. `partner hold 0` gives them back
// (the home script has them again within seconds and may put them somewhere else). Nothing here runs by itself:
// the hold is kept over a core reload and ends with the game. For tests (tools/battery.py plays on open ground
// with the story partner this way).
constexpr std::uint32_t kHoldLevel = 17;

struct PartnerOwner {
    bool known = false;            // the game answered
    std::int32_t script = 0;       // the owning script's id
    std::uint32_t level = 0xFF;    // its level (0xFE, 0xFF: nobody)
    bool Nobody() const { return !known || level >= 0xFE; }
};

// The other story character and their persistent character (two cells); false when there is none here.
bool PartnerChar(PedKey& ped, std::uint64_t pc[2], int& who) {
    int me = CharOf(PlayerPed());
    if (me < 0) return false;
    who = 1 - me;
    ped = CharPed(who);
    std::uint64_t r[4] = {};
    if (!ped.first || !Call("_GET_PERSCHAR_INDEX_FROM_PED_INDEX", {ped.first, ped.second}, r) || !(r[0] || r[1])) return false;
    pc[0] = r[0], pc[1] = r[1];
    return true;
}

PartnerOwner OwnerOf(const std::uint64_t pc[2]) {
    PartnerOwner o;
    alignas(8) std::uint64_t script = 0, level = 0xFF;
    std::uint64_t r[4] = {};
    if (!Call("_GET_OWNING_THREAD_OF_PERSCHAR", {pc[0], pc[1], reinterpret_cast<std::uint64_t>(&script), reinterpret_cast<std::uint64_t>(&level)}, r))
        return o;
    o.known = true;
    if (!(r[0] & 0xFF)) return o;   // no owner
    o.script = static_cast<std::int32_t>(script & 0xFFFFFFFF);
    o.level = static_cast<std::uint32_t>(level & 0xFF);
    return o;
}

std::string OwnerText(const PartnerOwner& o) {
    char b[96];
    if (!o.known) std::snprintf(b, sizeof(b), "the game does not say who owns them");
    else if (o.Nobody()) std::snprintf(b, sizeof(b), "no script owns them");
    else std::snprintf(b, sizeof(b), "script %d level %u", o.script, o.level);
    return std::string(b);
}

// ---------------------------------------------------------------- holding a person a game script owns
// `partner hold <lo> <hi>`: any ped that is a persistent character a script owns (the club's dancers: script 35 at
// level 11, 2026-12-13) is claimed one level stronger than that owner, never stronger, in the name of the script this
// tick runs as; while held, the owner stops driving them. Refused when the owner's level is below 10: the game holds
// them for something of its own (a mission), and we do not fight it. Each claim is kept here and given back by
// `partner hold 0 <lo> <hi>`, when the ped is gone, when the owner took them back, after 10 minutes, and when the core
// shuts down or reloads (one in or just out of a scene: by the next core, once the scene's 20 s are over): one log line
// each, with the owner seen afterwards. The story partner keeps `partner hold`.
struct HeldPerson {
    PedKey ped{0, 0};
    std::uint64_t pc[2] = {0, 0};
    std::int32_t script = 0;   // ours: the tick's script at the claim
    std::uint32_t level = 0;   // ours
    PartnerOwner before;
    DWORD at = 0;
    DWORD releaseAt = 0;       // `partner hold 0` asked just out of a scene: let go then (0: not asked)
    bool kept = false;         // taken over from the last core (HeldShutdown, HeldRestore): let go at releaseAt
};
std::vector<HeldPerson> g_heldPeople;
constexpr std::uint32_t kHoldWeakestOwner = 10;   // an owner below this level is not fought
constexpr DWORD kHeldLongest = 600000;            // ms

std::string HandleText(const PedKey& p) {
    char b[40];
    std::snprintf(b, sizeof(b), "%016llX %016llX", static_cast<unsigned long long>(p.first), static_cast<unsigned long long>(p.second));
    return b;
}

bool PersCharOf(const PedKey& p, std::uint64_t pc[2]) {
    std::uint64_t r[4] = {};
    if (!p.first || !Call("_GET_PERSCHAR_INDEX_FROM_PED_INDEX", {p.first, p.second}, r) || !(r[0] || r[1])) return false;
    pc[0] = r[0], pc[1] = r[1];
    return true;
}

// Given back to the script that had them, at its level (the release's hand-over form: a thread and a level as the
// last two); when that does not take, let go (no script owns them then: their own tasks take them on).
// The release: a plain let-go (nobody owns them after). Tried 2026-12-13 at Jack of Hearts: let go away from her spot,
// the club's script owned the dancer again within 5 s and put her back on her spot (where she stood before), dancing;
// let go where she stood, nobody took her for a minute, and she stayed there. A claim in the name of the script that
// had her (_TRY_TO_CLAIM_PERSCHAR_OWNERSHIP with its id) cannot give her back: refused while nobody owns her, nothing
// to do once her script has her again. The hand-over form of the release (tried first) left her owned but standing
// where she was left, which reads as broken. Since her script moves her back within seconds, she is let go only 20 s
// after a scene with her (the game moving a ped just out of a scene froze it, 2026-12-12): until then the claim waits.
void HeldRelease(std::size_t i, const char* why) {
    const HeldPerson h = g_heldPeople[i];
    g_heldPeople.erase(g_heldPeople.begin() + static_cast<std::ptrdiff_t>(i));
    std::uint64_t r[4] = {};
    Call("_RELEASE_PERSCHAR_OWNERSHIP", {h.pc[0], h.pc[1], static_cast<std::uint64_t>(h.script), h.level, 0, 255}, r);
    Log("partner hold: let go %s (%s) after %.0f s at level %u (it was %s): the game said %d; now %s", HandleText(h.ped).c_str(),
        why, (GetTickCount() - h.at) / 1000.0f, h.level, OwnerText(h.before).c_str(), static_cast<int>(r[0] & 0xFF),
        OwnerText(OwnerOf(h.pc)).c_str());
}

int HeldIndex(const PedKey& p) {
    for (std::size_t i = 0; i < g_heldPeople.size(); ++i)
        if (g_heldPeople[i].ped == p) return static_cast<int>(i);
    return -1;
}

void HoldPerson(const PedKey& p) {
    const std::string id = HandleText(p);
    if (!PedAlive(p) || p == PlayerPed()) { Log("partner hold: not held: %s: no such ped", id.c_str()); return; }
    if (CharOf(p) >= 0) { Log("partner hold: not held: %s is a story character (`partner hold` holds the story partner)", kCharTitle[CharOf(p)]); return; }
    if (HeldIndex(p) >= 0) { Log("partner hold: held %s (already)", id.c_str()); return; }
    std::uint64_t pc[2] = {};
    if (!PersCharOf(p, pc)) { Log("partner hold: not held: %s: not a persistent character (model %08X)", id.c_str(), ModelOf(p)); return; }
    const PartnerOwner was = OwnerOf(pc);
    if (was.Nobody()) { Log("partner hold: not held: %s: %s (only a character a script owns can be taken)", id.c_str(), OwnerText(was).c_str()); return; }
    if (was.level < kHoldWeakestOwner) {
        Log("partner hold: not held: %s: the game holds them for something of its own (%s)", id.c_str(), OwnerText(was).c_str());
        return;
    }
    const int mine = ScriptOwner();
    if (mine <= 0) { Log("partner hold: not held: this tick has no script to hold with (try again)"); return; }
    if (was.script == mine) { Log("partner hold: not held: %s: our own script owns them already (%s)", id.c_str(), OwnerText(was).c_str()); return; }
    const std::uint32_t level = was.level - 1;
    std::uint64_t r[4] = {};
    Call("_TRY_TO_CLAIM_PERSCHAR_OWNERSHIP", {pc[0], pc[1], static_cast<std::uint64_t>(mine), level}, r);
    const bool took = (r[0] & 0xFF) != 0;
    const PartnerOwner now = OwnerOf(pc);
    if (!took || now.Nobody() || now.script != mine || now.level != level) {
        Log("partner hold: not held: %s: the claim %s; %s", id.c_str(), took ? "was answered yes but did not stay" : "was refused",
            OwnerText(now).c_str());
        return;
    }
    HeldPerson h;
    h.ped = p;
    h.pc[0] = pc[0], h.pc[1] = pc[1];
    h.script = mine;
    h.level = level;
    h.before = was;
    h.at = GetTickCount();
    g_heldPeople.push_back(h);
    Log("partner hold: held %s (model %08X): script %d level %u (it was %s)", id.c_str(), ModelOf(p), mine, level, OwnerText(was).c_str());
}

// Once a second (core_frame.inl): claims on people who are gone, taken back, or held 10 minutes are given back. A
// scene that plays with them is let end first: given back in the middle of it, their owner pulls them out of it.
bool HcWith(const PedKey& p);   // core_hotcoffee.inl
void HeldTick() {
    static DWORD last = 0;
    const DWORD now = GetTickCount();
    if (g_heldPeople.empty() || now - last < 1000) return;
    last = now;
    for (std::size_t i = g_heldPeople.size(); i-- > 0;) {
        const HeldPerson& h = g_heldPeople[i];
        const PartnerOwner o = OwnerOf(h.pc);
        if (!PedExists(h.ped)) HeldRelease(i, "the ped is gone");
        else if (h.releaseAt && static_cast<LONG>(now - h.releaseAt) >= 0 && !HcWith(h.ped) && !JustOutLeft(h.ped))
            HeldRelease(i, h.kept ? "kept over the core's reload, after the scene's 20 s" : "partner hold 0, after the scene's 20 s");
        else if (o.known && (o.Nobody() || o.script != h.script || o.level != h.level)) {
            Log("partner hold: %s was taken back: %s (held %.0f s)", HandleText(h.ped).c_str(), OwnerText(o).c_str(), (now - h.at) / 1000.0f);
            g_heldPeople.erase(g_heldPeople.begin() + static_cast<std::ptrdiff_t>(i));
        } else if (now - h.at > kHeldLongest && !HcWith(h.ped) && !JustOutLeft(h.ped)) HeldRelease(i, "10 minutes");   // a scene with them ends first
    }
}

// A core reload. A held person in a scene or just out of one is not let go at Shutdown (her script would move her at
// once: the freeze rule): she goes into the host's state store ("held") with the time she may be let go, and the next
// core's Restore takes her back into the list, where HeldTick lets her go then. In a scene: the scene ends with this
// core, so 20 s (kJustOutMs) from now; just out of one: when its 20 s are over. Everyone else is let go here.
struct HeldSaved {   // the store's record: plain fields only
    std::uint64_t lo, hi, pc0, pc1;
    std::int32_t script, beforeScript;
    std::uint32_t level, beforeLevel, beforeKnown;
    DWORD at, releaseAt;
};

// When a held person may be let go if the core shuts down at `now`: 0 = now (not in nor just out of a scene)
DWORD HeldKeptUntil(bool inScene, DWORD justOutLeft, DWORD now) {
    const DWORD wait = inScene ? kJustOutMs : justOutLeft;
    if (!wait) return 0;
    const DWORD at = now + wait;
    return at ? at : 1;   // 0 means "now"
}

HeldSaved HeldSave(const HeldPerson& h, DWORD until) {
    return HeldSaved{h.ped.first, h.ped.second, h.pc[0], h.pc[1], h.script, h.before.script, h.level, h.before.level,
                     h.before.known ? 1u : 0u, h.at, until};
}

HeldPerson HeldLoad(const HeldSaved& s) {
    HeldPerson h;
    h.ped = {s.lo, s.hi};
    h.pc[0] = s.pc0, h.pc[1] = s.pc1;
    h.script = s.script;
    h.level = s.level;
    h.before.known = s.beforeKnown != 0;
    h.before.script = s.beforeScript;
    h.before.level = s.beforeLevel;
    h.at = s.at;
    h.releaseAt = s.releaseAt;
    h.kept = true;
    return h;
}

void HeldShutdown() {
    const DWORD now = GetTickCount();
    std::vector<HeldSaved> kept;
    for (std::size_t i = g_heldPeople.size(); i-- > 0;) {
        const HeldPerson h = g_heldPeople[i];
        const bool inScene = HcWith(h.ped);
        const DWORD until = HeldKeptUntil(inScene, JustOutLeft(h.ped), now);
        if (!until) {
            HeldRelease(i, "the core shut down");
            continue;
        }
        kept.push_back(HeldSave(h, until));
        g_heldPeople.erase(g_heldPeople.begin() + static_cast<std::ptrdiff_t>(i));
        Log("partner hold: %s kept over the core's reload (%s): the next core lets go in %.0f s", HandleText(h.ped).c_str(),
            inScene ? "in a scene" : "just out of a scene", (until - now) / 1000.0f);
    }
    g_host->state_set("held", kept.data(), static_cast<int>(kept.size() * sizeof(HeldSaved)));
}

void HeldRestore() {
    const int bytes = g_host->state_get("held", nullptr, 0);
    std::vector<HeldSaved> kept(bytes > 0 ? static_cast<std::size_t>(bytes) / sizeof(HeldSaved) : 0);
    if (kept.empty()) return;
    g_host->state_get("held", kept.data(), static_cast<int>(kept.size() * sizeof(HeldSaved)));
    g_host->state_set("held", nullptr, 0);   // taken: a core unloaded without Shutdown does not hand them on twice
    const DWORD now = GetTickCount();
    for (const HeldSaved& s : kept) {
        const HeldPerson h = HeldLoad(s);
        if (HeldIndex(h.ped) >= 0) continue;
        g_heldPeople.push_back(h);
        const LONG left = static_cast<LONG>(h.releaseAt - now);
        Log("partner hold: %s taken over from the last core: let go in %.0f s", HandleText(h.ped).c_str(), left > 0 ? left / 1000.0f : 0.0f);
    }
}

// partner | partner hold [1|0] | partner hold [0] <lo> <hi> | partner of <lo> <hi> | partner agree ...
void PartnerCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    const std::string sub = tok.empty() ? "" : Lower(tok[0]);
    if (sub == "agree") {
        // partner agree <lo> <hi> [minutes] | clear: a person who said yes (a script's relationships decide it), for
        // the consent gate (core_anim.inl ConsentGate), for minutes (10); clear: nobody has
        if (tok.size() >= 2 && Lower(tok[1]) == "clear") {
            Log("partner agree: cleared (%zu)", g_agreed.size());
            g_agreed.clear();
            return;
        }
        if (tok.size() < 3) { Log("partner agree <lo> <hi> [minutes] | clear"); return; }
        const PedKey p{std::strtoull(tok[1].c_str(), nullptr, 16), std::strtoull(tok[2].c_str(), nullptr, 16)};
        const int minutes = tok.size() >= 4 ? std::clamp(std::atoi(tok[3].c_str()), 1, 600) : 10;
        if (!PedAlive(p)) { Log("partner agree: no such ped"); return; }
        g_agreed[p] = GetTickCount() + static_cast<DWORD>(minutes) * 60000u;
        Log("partner agree: %016llX %016llX (model %08X) said yes for %d minute(s)", static_cast<unsigned long long>(p.first),
            static_cast<unsigned long long>(p.second), ModelOf(p), minutes);
        return;
    }
    if (sub == "hold" && tok.size() >= 3 && tok[tok.size() - 1].size() == 16 && tok[tok.size() - 2].size() == 16) {
        // partner hold <lo> <hi> | partner hold 0 <lo> <hi>: a person a game script owns (above)
        const PedKey p{std::strtoull(tok[tok.size() - 2].c_str(), nullptr, 16), std::strtoull(tok[tok.size() - 1].c_str(), nullptr, 16)};
        if (tok.size() >= 4 && tok[1] == "0") {
            const int i = HeldIndex(p);
            const DWORD wait = JustOutLeft(p);
            if (i < 0) {
                Log("partner hold: nothing to release: %s is not held by us", HandleText(p).c_str());
            } else if (wait || HcWith(p)) {   // her script would move her at once: not in or just out of a scene
                g_heldPeople[static_cast<std::size_t>(i)].releaseAt = GetTickCount() + wait;
                Log("partner hold: %s let go in %.0f s (a scene with them just ended)", HandleText(p).c_str(), wait / 1000.0f);
            } else {
                HeldRelease(static_cast<std::size_t>(i), "partner hold 0");
            }
        } else {
            HoldPerson(p);
        }
        return;
    }
    if (sub == "of" && tok.size() >= 3) {
        // partner of <lo> <hi>: whether any ped is a persistent character, and which script owns it
        const PedKey p{std::strtoull(tok[1].c_str(), nullptr, 16), std::strtoull(tok[2].c_str(), nullptr, 16)};
        std::uint64_t r[4] = {};
        if (!PedAlive(p) || !Call("_GET_PERSCHAR_INDEX_FROM_PED_INDEX", {p.first, p.second}, r) || !(r[0] || r[1])) {
            Log("partner of %016llX %016llX: not a persistent character (model %08X)", static_cast<unsigned long long>(p.first),
                static_cast<unsigned long long>(p.second), ModelOf(p));
            return;
        }
        const std::uint64_t opc[2] = {r[0], r[1]};
        Log("partner of %s: persistent character %016llX %016llX, %s%s (model %08X; this tick runs as script %d)", HandleText(p).c_str(),
            static_cast<unsigned long long>(opc[0]), static_cast<unsigned long long>(opc[1]), OwnerText(OwnerOf(opc)).c_str(),
            HeldIndex(p) >= 0 ? " (ours: partner hold)" : "", ModelOf(p), ScriptOwner());
        return;
    }
    PedKey ped{0, 0};
    std::uint64_t pc[2] = {};
    int who = -1;
    if (!PartnerChar(ped, pc, who)) { Log("partner: no other story character here"); return; }
    const char* name = kCharTitle[who];
    const int mine = ScriptOwner();   // the script this tick runs as (the claim is made in its name)
    PartnerOwner was = OwnerOf(pc);
    const bool ours = !was.Nobody() && mine > 0 && was.script == mine && was.level == kHoldLevel;
    auto say = [](const PartnerOwner& o) { return OwnerText(o); };
    if (sub.empty()) {
        Log("partner: %s: %s%s (this tick runs as script %d)", name, say(was).c_str(), ours ? " (ours: partner hold)" : "", mine);
        return;
    }
    if (sub != "hold") { Log("partner | partner hold [1|0]"); return; }
    const bool on = tok.size() < 2 || std::atoi(tok[1].c_str()) != 0;
    std::uint64_t r[4] = {};
    if (!on) {
        if (!ours) { Log("partner: nothing to release: %s: %s", name, say(was).c_str()); return; }
        Call("_RELEASE_PERSCHAR_OWNERSHIP", {pc[0], pc[1], static_cast<std::uint64_t>(mine), kHoldLevel, 0, 255}, r);
        Log("partner: released: %s (was script %d level %u); now %s", name, was.script, was.level, say(OwnerOf(pc)).c_str());
        return;
    }
    if (ours) { Log("partner: held: %s, script %d level %u (already)", name, was.script, was.level); return; }
    if (mine <= 0) { Log("partner: not held: this tick has no script to hold with (try again)"); return; }
    if (was.Nobody()) { Log("partner: not held: %s: %s (only a character a script owns can be taken)", name, say(was).c_str()); return; }
    if (was.level <= kHoldLevel) {
        Log("partner: not held: %s: the game holds them itself, %s (its follow mode is level 15)", name, say(was).c_str());
        return;
    }
    Call("_TRY_TO_CLAIM_PERSCHAR_OWNERSHIP", {pc[0], pc[1], static_cast<std::uint64_t>(mine), kHoldLevel}, r);
    const bool took = (r[0] & 0xFF) != 0;
    PartnerOwner now = OwnerOf(pc);
    if (took && !now.Nobody() && now.script == mine && now.level == kHoldLevel)
        Log("partner: held: %s, script %d level %u (was %s)", name, now.script, now.level, say(was).c_str());
    else
        Log("partner: not held: %s: the claim %s; %s", name, took ? "was answered yes but did not stay" : "was refused", say(now).c_str());
}

// The research and test commands of cmd.txt; false when c is not one of them.
// adultcheck deny <lo> <hi> | deny lucia | deny jason: tests: that ped answers not-adult until cleared, whatever the
// checks say (story characters too), so every gate can be seen refusing without a non-adult in the world;
// adultcheck deny model <key>: every ped of that model, made now or later (a phone meetup's person);
// adultcheck clear: none denied; adultcheck: the denied ones; adultcheck models (dev builds only): research, the ped
// archetypes and their flags (core_places.inl, read only). It can only add refusals (core_engine.inl). In every
// build: the release check's battery uses it.
#ifdef HOTCOFVIE_DEV
void AdultModels();   // core_places.inl: research, the ped archetypes (dev builds only)
#endif

// (1.3.3; the owner: "a better more efficient low impact way to do adult check?") `adultcheck list <key> <key> ...`: the
// scripts' load asks many models in one question (scripts/lib/hotcofvie_adult.luau, 40 a list) instead of one each.
// One line, a verdict per model in order, each the archetype part of the check exactly as `adultcheck model` gives it:
// "adultcheck list: <n> model(s): <KEY>:<0|1> ...". A key that is not 1 to 16 hex digits answers "?" (no verdict: the
// scripts refuse it); at most kAdultListMax a list, the rest said left out (no verdict either). Nothing is kept: every
// question is answered from the game's data. Its own word: `adultcheck models` is the dev builds' archetype walk (30 s in one tick).
constexpr std::size_t kAdultListMax = 64;
template <class Verdict>
std::string AdultListLine(const std::vector<std::string>& keys, Verdict verdict) {
    std::string out = "adultcheck list: " + std::to_string(keys.size()) + " model(s):";
    for (std::size_t i = 0; i < keys.size() && i < kAdultListMax; ++i) {
        std::string k = keys[i];
        if (k.size() > 2 && k[0] == '0' && (k[1] == 'x' || k[1] == 'X')) k = k.substr(2);
        const bool hex = !k.empty() && k.size() <= 16 &&
                         std::all_of(k.begin(), k.end(), [](char ch) { return std::isxdigit(static_cast<unsigned char>(ch)) != 0; });
        if (!hex) {
            out += " " + keys[i].substr(0, 20) + ":?";
            continue;
        }
        const std::uint64_t key = std::strtoull(k.c_str(), nullptr, 16);
        char b[24];
        std::snprintf(b, sizeof b, "%016llX", static_cast<unsigned long long>(key));
        out += std::string(" ") + b + ":" + (verdict(key) ? "1" : "0");
    }
    if (keys.size() > kAdultListMax)
        out += "; " + std::to_string(keys.size() - kAdultListMax) + " left out (at most " + std::to_string(kAdultListMax) + " a list)";
    return out;
}

void AdultCheckCommand(const std::string& arg) {
    std::vector<std::string> tok = Words(arg);
    const std::string w = tok.empty() ? "" : Lower(tok[0]);
    if (w == "deny" && tok.size() >= 3 && Lower(tok[1]) == "model") {
        // deny model <key, 8 or 16 hex digits>: every ped of that model, made now or later (a meetup's person)
        const std::uint32_t model = static_cast<std::uint32_t>(std::strtoull(tok[2].c_str(), nullptr, 16));
        g_adultDeniedModels.insert(model);
        g_adultSeen.clear();
        Log("adultcheck: denied model %08X: its peds answer not-adult until `adultcheck clear`", model);
    } else if (w == "deny" && tok.size() >= 2) {
        PedKey p{0, 0};
        const std::string who = Lower(tok[1]);
        if (who == "lucia" || who == "jason") {
            p = CharPed(who == "lucia" ? 0 : 1);
        } else if (tok.size() >= 3) {
            p = {std::strtoull(tok[1].c_str(), nullptr, 16), std::strtoull(tok[2].c_str(), nullptr, 16)};
        }
        if (!p.first) { Log("adultcheck: no such ped (%s)", arg.c_str()); return; }
        g_adultDenied.insert(p);
        g_adultSeen.erase(p);
        Log("adultcheck: denied %016llX %016llX (model %08X)%s: answers not-adult until `adultcheck clear`",
            static_cast<unsigned long long>(p.first), static_cast<unsigned long long>(p.second), ModelOf(p),
            CharOf(p) >= 0 ? (std::string(", ") + kCharTitle[CharOf(p)]).c_str() : "");
    } else if (w == "ped" && tok.size() >= 3) {
        // ped <lo> <hi>: the whole check for a living ped (scripts: may a scene be asked of them): "gone" when the
        // handle no longer exists; else adult 0|1, the model, and how far from the player (left out when not known)
        const PedKey p{std::strtoull(tok[1].c_str(), nullptr, 16), std::strtoull(tok[2].c_str(), nullptr, 16)};
        Vec3f me, at;
        float h = 0.0f;
        char howFar[32] = "";
        if (!PedExists(p)) {
            Log("adultcheck ped %016llX %016llX: gone", static_cast<unsigned long long>(p.first),
                static_cast<unsigned long long>(p.second));
        } else {
            if (PosOf(PlayerPed(), me, h) && PosOf(p, at, h)) {
                const float dx = at.x - me.x, dy = at.y - me.y, dz = at.z - me.z;
                std::snprintf(howFar, sizeof(howFar), ", %.1f m", std::sqrt(dx * dx + dy * dy + dz * dz));
            }
            Log("adultcheck ped %016llX %016llX: adult %d (model %08X, %s)%s", static_cast<unsigned long long>(p.first),
                static_cast<unsigned long long>(p.second), PedAlive(p) && AdultPed(p) ? 1 : 0, ModelOf(p),
                IsMale(p) ? "male" : "female", howFar);
        }
    } else if (w == "list") {
        const std::vector<std::string> keys(tok.begin() + 1, tok.end());
        Log("%s", AdultListLine(keys, [](std::uint64_t key) { return !*ArchetypeRefusal(ModelArchetype(key)); }).c_str());
    } else if (w == "model" && tok.size() >= 2) {
        // model <key, 16 hex digits>: the archetype part of the check for a model nobody has spawned (for scripts: a
        // person's model before it is made): adult 0|1, the flags, the rig, and which test refused
        const std::uint64_t key = std::strtoull(tok[1].c_str(), nullptr, 16);
        const ArchetypeRead a = ModelArchetype(key);
        const char* why = ArchetypeRefusal(a);
        Log("adultcheck model %016llX: adult %d (archetype flags %02X, rig %08X)%s%s", static_cast<unsigned long long>(key),
            *why ? 0 : 1, a.flags, a.rig, *why ? ": refused by " : "", why);
#ifdef HOTCOFVIE_DEV   // it walks the model table in one tick (30 s on 2026-12-13): never in a player's build
    } else if (w == "models") {
        AdultModels();   // research, read only
#endif
    } else if (w == "clear") {
        for (const PedKey& p : g_adultDenied) g_adultSeen.erase(p);
        if (!g_adultDeniedModels.empty()) g_adultSeen.clear();
        Log("adultcheck: cleared (%zu denied, %zu model(s))", g_adultDenied.size(), g_adultDeniedModels.size());
        g_adultDenied.clear();
        g_adultDeniedModels.clear();
    } else if (w.empty()) {
        Log("adultcheck: %zu denied", g_adultDenied.size());
        for (const PedKey& p : g_adultDenied)
            Log("  %016llX %016llX (model %08X)", static_cast<unsigned long long>(p.first), static_cast<unsigned long long>(p.second), ModelOf(p));
    } else {
        Log("adultcheck deny <lo> <hi> | deny lucia | deny jason | deny model <key> | clear | model <key> | list <key> ... | ped <lo> <hi>");
    }
}

// The research and test commands no other module owns (reads and writes of game memory, bones, pairs): moved
// from DebugCommand as they were, each registered with HC_COMMAND
// pos: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_pos([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    PosCommand();
    return true;
}
void Cmd_pos([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_pos(c, arg); }
HC_COMMAND("pos", "", Cmd_pos)

#ifdef HOTCOFVIE_DEV
// ncall | ncall!: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_ncall([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    NcallCommand(arg, c == "ncall!");
    return true;
}
void Cmd_ncall([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_ncall(c, arg); }
HC_COMMAND("ncall", "", Cmd_ncall)
HC_COMMAND("ncall!", "", Cmd_ncall)
#endif

#ifdef HOTCOFVIE_DEV
// trackrename: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_trackrename([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // trackrename <dict> <clip> <layer> <bone> <track type> <new bone> [<bone> <type> <new bone>]...: see
    // RenameTracks (names or 0x hashes; types e.g. bonerotation). Undo with animunpatch.
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 6 || (tok.size() - 3) % 3 != 0) { Log("trackrename <dict> <clip> <layer> (<bone> <type> <new bone>)..."); return true; }
    std::vector<TrackRename> rn;
    for (std::size_t i = 3; i + 2 < tok.size(); i += 3) rn.push_back({NameHash(tok[i]), NameHash(tok[i + 1]), NameHash(tok[i + 2])});
    std::uint32_t dh = NameHash(tok[0]);
    if (!EnsureDict(dh)) { Log("trackrename: %s did not load", tok[0].c_str()); return true; }
    std::string why;
    if (!RenameTracks(dh, NameHash(tok[1]), static_cast<std::uint32_t>(std::atoi(tok[2].c_str())), rn, why))
        Log("trackrename: %s", why.c_str());
    return true;
}
void Cmd_trackrename([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_trackrename(c, arg); }
HC_COMMAND("trackrename", "trackrename <dict> <clip> <layer> <bone> <track type> <new bone> [<bone> <type> <new bone>]...: see", Cmd_trackrename)
#endif

#ifdef HOTCOFVIE_DEV
// lookfind: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_lookfind([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // lookfind [selected|player|lucia|jason] [bytes]: where a ped keeps its appearance request (research, reads
    // only). Scans the ped's object (entity_ptr) and what its pointers lead to (one level, 0x1000 bytes each) for
    // live request handles (u32 index | generation << 16 matching the request table, with items), live request
    // keys (an entry's u64 at +0), and the request we last put on the ped.
    std::vector<std::string> tok = Words(arg);
    std::string w = tok.empty() ? "selected" : Lower(tok[0]);
    std::size_t span = tok.size() > 1 ? static_cast<std::size_t>(std::strtoul(tok[1].c_str(), nullptr, 0)) : 0x3000;
    span = std::min<std::size_t>(std::max<std::size_t>(span, 0x100), 0x10000) & ~std::size_t(7);
    PedKey ped = w == "lucia" ? StoryPed(0) : w == "jason" ? StoryPed(1) : w == "player" ? PlayerPed() : Selected();
    const hcv_api* a = hcv::api();
    if (!ped.first || !HCV_API_HAS(a, entity_ptr) || !a->entity_ptr) { Log("lookfind: no %s, or no entity_ptr", w.c_str()); return true; }
    hcv_entity_ref ref{ped.first, ped.second};
    std::uintptr_t base = reinterpret_cast<std::uintptr_t>(a->entity_ptr(&ref));
    std::uint32_t hdr[2] = {};
    if (!base || !ReadOk(reinterpret_cast<const void*>(g_base + kRequestTable), hdr, sizeof(hdr)) || !hdr[1] || hdr[1] > 65536) {
        Log("lookfind: no object (%p) or no request table", reinterpret_cast<void*>(base));
        return true;
    }
    const std::uint32_t count = hdr[1];
    std::vector<std::uint8_t> tbl(std::size_t(count) * 0x80);
    if (!ReadOk(reinterpret_cast<const void*>(g_base + kRequestTable + 8), tbl.data(), tbl.size())) { Log("lookfind: table not readable"); return true; }
    auto u16at = [&](std::size_t off) { std::uint16_t v; std::memcpy(&v, &tbl[off], 2); return v; };
    auto u32at = [&](std::size_t off) { std::uint32_t v; std::memcpy(&v, &tbl[off], 4); return v; };
    std::unordered_map<std::uint64_t, std::uint32_t> keyIdx;
    std::uint32_t live = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::size_t e = std::size_t(i) * 0x80;
        if (!tbl[e + 0x7C] || !tbl[e + 0x7D]) continue;
        ++live;
        std::uint64_t k;
        std::memcpy(&k, &tbl[e], 8);
        if (k) keyIdx[k] = i;
    }
    std::uint32_t own = g_ownRequest.count(ped) ? g_ownRequest[ped] : 0;
    std::uint64_t ownKey = 0;
    std::uint32_t ownExt = 0;
    if (own) ReadKey(own, ownKey, ownExt);
    Log("lookfind %s: object %p, model %08X; request table %u entries (%u live, %zu keys); ours %08X key %016llX ext %08X", w.c_str(),
        reinterpret_cast<void*>(base), ModelOf(ped), count, live, keyIdx.size(), own, static_cast<unsigned long long>(ownKey), ownExt);
    if (own) {
        // a pointer back to the ped in our request's entry?
        std::size_t e = std::size_t(own & 0xFFFF) * 0x80;
        for (std::size_t o = 0; o + 8 <= 0x80 && e + o + 8 <= tbl.size(); o += 8) {
            std::uint64_t q;
            std::memcpy(&q, &tbl[e + o], 8);
            if (q >= base && q < base + span) Log("  our entry +%02zX points into the ped at +%llX", o, static_cast<unsigned long long>(q - base));
        }
    }
    int hits = 0;
    auto scan = [&](std::uintptr_t at, std::size_t n, const std::string& path) {
        std::vector<std::uint8_t> b(n);
        if (!ReadOk(reinterpret_cast<const void*>(at), b.data(), n)) return;
        for (std::size_t o = 0; o + 4 <= n && hits < 300; o += 4) {
            std::uint32_t v;
            std::memcpy(&v, &b[o], 4);
            std::uint32_t idx = v & 0xFFFF, g = v >> 16;
            if (own && v == own) {
                Log("  %s+%zX: OUR request handle %08X", path.c_str(), o, v);
                ++hits;
            } else if (g && idx < count && g == u16at(std::size_t(idx) * 0x80 + 0x78) && tbl[std::size_t(idx) * 0x80 + 0x7C]) {
                std::uint32_t items = u32at(std::size_t(idx) * 0x80 + 0x4C);
                if (items > 0 && items < 512) {
                    Log("  %s+%zX: live request %08X (%u items)", path.c_str(), o, v, items);
                    ++hits;
                }
            }
            if (o % 8 == 0 && o + 8 <= n) {
                std::uint64_t q;
                std::memcpy(&q, &b[o], 8);
                if (own && q == ownKey && q) {
                    Log("  %s+%zX: OUR request key", path.c_str(), o);
                    ++hits;
                } else if (q) {
                    auto it = keyIdx.find(q);
                    if (it != keyIdx.end()) {
                        Log("  %s+%zX: key of request %u (%u items)", path.c_str(), o, it->second, u32at(std::size_t(it->second) * 0x80 + 0x4C));
                        ++hits;
                    }
                }
            }
        }
    };
    scan(base, span, "ped");
    std::vector<std::uint8_t> b(span);
    int followed = 0;
    if (ReadOk(reinterpret_cast<const void*>(base), b.data(), span))
        for (std::size_t o = 0; o + 8 <= span; o += 8) {
            std::uint64_t q;
            std::memcpy(&q, &b[o], 8);
            if (!LooksLikePointer(q) || (q >= base && q < base + span) || (q >= g_base && q < g_base + 0x10000000)) continue;
            char p[40];
            std::snprintf(p, sizeof(p), "ped+%zX->", o);
            scan(static_cast<std::uintptr_t>(q), 0x1000, p);
            ++followed;
        }
    Log("lookfind %s: %d hit(s), %d pointer(s) followed", w.c_str(), hits, followed);
    return true;
}
void Cmd_lookfind([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_lookfind(c, arg); }
HC_COMMAND("lookfind", "lookfind [selected|player|lucia|jason] [bytes]: where a ped keeps its appearance request (research, reads", Cmd_lookfind)
#endif

#ifdef HOTCOFVIE_DEV
// wornlist: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_wornlist([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // wornlist [selected|player|lucia|jason] [mode 0|1|2]: the ped's items as the game's look copier gives them
    // (0x141AD8E10: mode 0 = C4A66B60, the persistent items; 1 = 01905CE1; 2 = B50C7619), logged with their kinds
    std::vector<std::string> tok = Words(arg);
    std::string w = tok.empty() ? "selected" : Lower(tok[0]);
    int mode = tok.size() > 1 ? std::atoi(tok[1].c_str()) : 1;
    static const char* const kCopy[3] = {"_0xC4A66B60B1AB2291", "_0x01905CE10F8F2159", kCopyAll};
    PedKey ped = w == "lucia" ? StoryPed(0) : w == "jason" ? StoryPed(1) : w == "player" ? PlayerPed() : Selected();
    if (!ped.first || mode < 0 || mode > 2) { Log("wornlist: no %s, or mode not 0-2", w.c_str()); return true; }
    std::uint64_t r[4] = {}, ok[4] = {};
    if (!Call(kCreate, {}, r)) return true;
    std::uint32_t set = static_cast<std::uint32_t>(r[0]);
    Call(kCopy[mode], {ped.first, ped.second, set}, ok);
    Items v = ReadItems(set);
    Call(kRelease, {set}, r);
    Items persistent = PersistentOf(ped);
    Log("wornlist %s mode %d: %s, %zu items (%zu persistent), model %08X", w.c_str(), mode, (ok[0] & 0xFF) ? "ok" : "refused", v.size(),
        persistent.size(), ModelOf(ped));
    for (std::uint64_t k : v) {
        const ItemInfo& inf = Info(k);
        Log("  0x%016llX  %s%s category %08X", static_cast<unsigned long long>(k), inf.clothing ? "clothing " : inf.known ? "known    " : "unknown  ",
            HasItem(persistent, k) ? "persistent" : "          ", inf.category);
    }
    return true;
}
void Cmd_wornlist([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_wornlist(c, arg); }
HC_COMMAND("wornlist", "wornlist [selected|player|lucia|jason] [mode 0|1|2]: the ped's items as the game's look copier gives them", Cmd_wornlist)
#endif

#ifdef HOTCOFVIE_DEV
// peek: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_peek([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // peek <hex address> [bytes]: guarded read, 16 bytes a line (research)
    std::vector<std::string> tok = Words(arg);
    if (tok.empty()) { Log("peek <hex address> [bytes]"); return true; }
    std::uintptr_t a = static_cast<std::uintptr_t>(std::strtoull(tok[0].c_str(), nullptr, 16));
    std::size_t n = tok.size() > 1 ? static_cast<std::size_t>(std::strtoul(tok[1].c_str(), nullptr, 0)) : 0x80;
    if (n > 0x1000) n = 0x1000;
    std::vector<std::uint8_t> b(n);
    if (!ReadOk(reinterpret_cast<const void*>(a), b.data(), n)) { Log("peek %llX: not readable", static_cast<unsigned long long>(a)); return true; }
    for (std::size_t i = 0; i < n; i += 16) {
        char line[128];
        int k = std::snprintf(line, sizeof(line), "peek +%03zX:", i);
        for (std::size_t j = i; j < i + 16 && j < n; j += 4) {
            std::uint32_t v = 0;
            std::memcpy(&v, b.data() + j, std::min<std::size_t>(4, n - j));
            k += std::snprintf(line + k, sizeof(line) - k, " %08X", v);
        }
        Log("%s", line);
    }
    return true;
}
void Cmd_peek([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_peek(c, arg); }
HC_COMMAND("peek", "peek <hex address> [bytes]: guarded read, 16 bytes a line (research)", Cmd_peek)
#endif

#ifdef HOTCOFVIE_DEV
// poke: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_poke([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // poke <hex address> <hex bytes, no spaces>: a guarded write to writable memory (research); logs what was there
    std::vector<std::string> tok = Words(arg);
    std::vector<std::uint8_t> bytes;
    if (tok.size() < 2 || !HexBytes(tok[1], bytes) || bytes.size() > 256) { Log("poke <hex address> <hex bytes>"); return true; }
    std::uintptr_t a = static_cast<std::uintptr_t>(std::strtoull(tok[0].c_str(), nullptr, 16));
    MEMORY_BASIC_INFORMATION mbi{};
    const DWORD kWrite = PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    if (VirtualQuery(reinterpret_cast<const void*>(a), &mbi, sizeof(mbi)) != sizeof(mbi) || mbi.State != MEM_COMMIT ||
        !(mbi.Protect & kWrite) || (mbi.Protect & PAGE_GUARD) ||
        a + bytes.size() > reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize) {
        Log("poke %llX: not writable memory", static_cast<unsigned long long>(a));
        return true;
    }
    std::vector<std::uint8_t> old(bytes.size());
    if (!ReadOk(reinterpret_cast<const void*>(a), old.data(), old.size())) { Log("poke %llX: not readable", static_cast<unsigned long long>(a)); return true; }
    std::string was;
    for (std::uint8_t b : old) { char h[3]; std::snprintf(h, sizeof(h), "%02x", b); was += h; }
    bool ok = WriteOk(reinterpret_cast<void*>(a), bytes.data(), bytes.size());
    Log("poke %llX: %zu byte(s) %s (was %s)", static_cast<unsigned long long>(a), bytes.size(), ok ? "written" : "FAULTED", was.c_str());
    return true;
}
void Cmd_poke([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_poke(c, arg); }
HC_COMMAND("poke", "poke <hex address> <hex bytes, no spaces>: a guarded write to writable memory (research); logs what was there", Cmd_poke)
#endif

#ifdef HOTCOFVIE_DEV
// trackunrename: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_trackunrename([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    TrackUnrename();  // renamed track lists only; patched blocks stay
    return true;
}
void Cmd_trackunrename([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_trackunrename(c, arg); }
HC_COMMAND("trackunrename", "renamed track lists only; patched blocks stay", Cmd_trackunrename)
#endif

#ifdef HOTCOFVIE_DEV
// animtracks: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_animtracks([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // animtracks <dict> <clip> <layer> [bone]: the layer animation's track list (bone, type, format), signature
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 3) { Log("animtracks <dict> <clip> <layer> [bone]"); return true; }
    std::uint32_t dh = NameHash(tok[0]), only = tok.size() > 3 ? NameHash(tok[3]) : 0;
    if (!EnsureDict(dh)) { Log("animtracks: %s did not load", tok[0].c_str()); return true; }
    std::string why;
    std::uintptr_t anim = LayerAnim(dh, NameHash(tok[1]), static_cast<std::uint32_t>(std::atoi(tok[2].c_str())), why);
    std::uint64_t tl = 0;
    std::uint16_t n = 0;
    std::uint32_t sig = 0;
    if (!anim || !ReadAt(anim + 0x60, tl) || !ReadAt(anim + 0x68, n) || !ReadAt(anim + 0x2C, sig) || n > 4096) {
        Log("animtracks: %s", anim ? "not readable" : why.c_str());
        return true;
    }
    std::vector<std::uint32_t> list(3u * n);
    if (!ReadOk(reinterpret_cast<const void*>(tl), list.data(), 12u * n)) { Log("animtracks: list not readable"); return true; }
    Log("animtracks: animation %llX, %u tracks at %llX, signature %08X", static_cast<unsigned long long>(anim), n,
        static_cast<unsigned long long>(tl), sig);
    std::string line;
    int shown = 0;
    for (int i = 0; i < n; ++i) {
        if (only && list[3 * i] != only) continue;
        char b[40];
        std::snprintf(b, sizeof(b), " %d:%08X/%08X/%u", i, list[3 * i], list[3 * i + 1], list[3 * i + 2]);
        line += b;
        if (++shown % 8 == 0) { Log("animtracks%s", line.c_str()); line.clear(); }
    }
    if (!line.empty()) Log("animtracks%s", line.c_str());
    return true;
}
void Cmd_animtracks([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_animtracks(c, arg); }
HC_COMMAND("animtracks", "animtracks <dict> <clip> <layer> [bone]: the layer animation's track list (bone, type, format), signature", Cmd_animtracks)
#endif

// bonerel: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_bonerel([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // bonerel <lucia|jason|player> <bone> <reference bone> [samples] [ms]: the distance between two bones over
    // time (e.g. FB_Jaw from SKEL_Head: does a facial clip move the face)
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 3) { Log("bonerel <who> <bone> <reference> [samples] [ms]"); return true; }
    std::string who = Lower(tok[0]);
    PedKey ped = who == "player" ? PlayerPed() : StoryPed(who == "jason" ? 1 : 0);
    auto index = [&](const std::string& name) {
        std::uint64_t r[4] = {};
        Call("GET_ENTITY_BONE_INDEX_BY_NAME", {ped.first, ped.second, static_cast<std::uint32_t>(hcv_engine_hash(Lower(name).c_str()))}, r);
        return static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
    };
    auto pos = [&](std::int32_t bi, float& x, float& y, float& z) {
        std::uint64_t r[4] = {};
        Call("GET_WORLD_POSITION_OF_ENTITY_BONE", {ped.first, ped.second, static_cast<std::uint32_t>(bi)}, r);
        x = hcv_u2f(r[0]); y = hcv_u2f(r[0] >> 32); z = hcv_u2f(r[1]);
    };
    std::int32_t a = index(tok[1]), b = index(tok[2]);
    int n = tok.size() > 3 ? std::atoi(tok[3].c_str()) : 10, ms = tok.size() > 4 ? std::atoi(tok[4].c_str()) : 200;
    std::string line;
    for (int i = 0; i < n; ++i) {
        float ax, ay, az, bx, by, bz;
        pos(a, ax, ay, az);
        pos(b, bx, by, bz);
        char v[24];
        std::snprintf(v, sizeof(v), " %.4f", std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by) + (az - bz) * (az - bz)));
        line += v;
        if (i + 1 < n) hcv::wait(static_cast<std::uint32_t>(ms));
    }
    Log("bonerel %s %s (%d) from %s (%d):%s", who.c_str(), tok[1].c_str(), a, tok[2].c_str(), b, line.c_str());
    return true;
}
void Cmd_bonerel([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_bonerel(c, arg); }
HC_COMMAND("bonerel", "bonerel <lucia|jason|player> <bone> <reference bone> [samples] [ms]: the distance between two bones over", Cmd_bonerel)

// bonescan: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_bonescan([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // bonescan <lucia|jason|player> [from] [to]: each bone index's position from SKEL_Pelvis in the ped's frame
    // (right, forward, up; cm), for indices the game answers with a position away from the origin: bones past the
    // skeleton json's (drawable helpers) and what sits where (e.g. at the crotch)
    std::vector<std::string> tok = Words(arg);
    if (tok.empty()) { Log("bonescan <who> [from] [to]"); return true; }
    std::string who = Lower(tok[0]);
    PedKey ped = who == "player" ? PlayerPed() : StoryPed(who == "jason" ? 1 : 0);
    int from = tok.size() > 1 ? std::atoi(tok[1].c_str()) : 0, to = tok.size() > 2 ? std::atoi(tok[2].c_str()) : 700;
    Vec3f at{};
    float h = 0;
    if (!PosOf(ped, at, h)) { Log("bonescan: %s not found", who.c_str()); return true; }
    auto pos = [&](std::int32_t bi, float& x, float& y, float& z) {
        std::uint64_t r[4] = {};
        Call("GET_WORLD_POSITION_OF_ENTITY_BONE", {ped.first, ped.second, static_cast<std::uint32_t>(bi)}, r);
        x = hcv_u2f(r[0]); y = hcv_u2f(r[0] >> 32); z = hcv_u2f(r[1]);
    };
    std::uint64_t r[4] = {};
    Call("GET_ENTITY_BONE_INDEX_BY_NAME", {ped.first, ped.second, static_cast<std::uint32_t>(hcv_engine_hash("skel_pelvis"))}, r);
    std::int32_t pi = static_cast<std::int32_t>(r[0] & 0xFFFFFFFF);
    float px, py, pz;
    pos(pi, px, py, pz);
    float s = std::sin(h * 3.14159265f / 180.0f), co = std::cos(h * 3.14159265f / 180.0f);
    Log("bonescan %s: entity %.3f %.3f %.3f heading %.1f, SKEL_Pelvis index %d at %.3f %.3f %.3f", who.c_str(), at.x, at.y, at.z,
        h, pi, px, py, pz);
    std::string line;
    int shown = 0, empty = 0, last = -1;
    for (int i = from; i <= to; ++i) {
        float x, y, z;
        pos(i, x, y, z);
        if ((x == 0 && y == 0 && z == 0) || (x == at.x && y == at.y && z == at.z)) { ++empty; continue; }
        last = i;
        float dx = x - px, dy = y - py, dz = z - pz;
        // heading h: forward (-sin h, cos h), right (cos h, sin h)
        float rt = dx * co + dy * s, fw = -dx * s + dy * co;
        char v[48];
        std::snprintf(v, sizeof(v), " %d:%.0f,%.0f,%.0f", i, rt * 100, fw * 100, dz * 100);
        line += v;
        if (++shown % 12 == 0) { Log("bonescan%s", line.c_str()); line.clear(); }
    }
    if (!line.empty()) Log("bonescan%s", line.c_str());
    Log("bonescan %s: %d bone(s) answered, %d empty, last %d", who.c_str(), shown, empty, last);
    return true;
}
void Cmd_bonescan([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_bonescan(c, arg); }
HC_COMMAND("bonescan", "bonescan <lucia|jason|player> [from] [to]: each bone index's position from SKEL_Pelvis in the ped's frame", Cmd_bonescan)

// bonetrace: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_bonetrace([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // bonetrace <who> <frames> <bone>...: each bone's position every frame (mm from the entity, in its frame:
    // right, forward, up), for shaking: frame-to-frame jumps a few samples a second cannot show
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 3) { Log("bonetrace <who> <frames> <bone>..."); return true; }
    std::string who = Lower(tok[0]);
    PedKey ped = who == "player" ? PlayerPed() : StoryPed(who == "jason" ? 1 : 0);
    int frames = std::max(1, std::min(300, std::atoi(tok[1].c_str())));
    std::vector<std::int32_t> idx;
    for (std::size_t i = 2; i < tok.size(); ++i) {
        std::uint64_t r[4] = {};
        Call("GET_ENTITY_BONE_INDEX_BY_NAME", {ped.first, ped.second, static_cast<std::uint32_t>(hcv_engine_hash(Lower(tok[i]).c_str()))}, r);
        idx.push_back(static_cast<std::int32_t>(r[0] & 0xFFFFFFFF));
    }
    Vec3f at;
    float h = 0;
    if (!PosOf(ped, at, h)) { Log("bonetrace: %s not found", who.c_str()); return true; }
    float s = std::sin(h * 3.14159265f / 180.0f), co = std::cos(h * 3.14159265f / 180.0f);
    for (int f = 0; f < frames; ++f) {
        std::string line;
        for (std::int32_t bi : idx) {
            std::uint64_t r[4] = {};
            Call("GET_WORLD_POSITION_OF_ENTITY_BONE", {ped.first, ped.second, static_cast<std::uint32_t>(bi)}, r);
            float dx = hcv_u2f(r[0]) - at.x, dy = hcv_u2f(r[0] >> 32) - at.y, dz = hcv_u2f(r[1]) - at.z;
            char b[48];
            std::snprintf(b, sizeof(b), " %.0f,%.0f,%.0f", (dx * co + dy * s) * 1000, (-dx * s + dy * co) * 1000, dz * 1000);
            line += b;
        }
        Log("bonetrace %s %d %lu:%s", who.c_str(), f, GetTickCount(), line.c_str());
        hcv::wait(0);
    }
    return true;
}
void Cmd_bonetrace([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_bonetrace(c, arg); }
HC_COMMAND("bonetrace", "bonetrace <who> <frames> <bone>...: each bone's position every frame (mm from the entity, in its frame:", Cmd_bonetrace)

// pairbones: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_pairbones([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // pairbones <frames> <bone>...: the player's and the partner's bones every frame, both in the player's frame
    // (mm: right, forward, up from the player's position) with the player's clip phase: a scene in the game
    // against the poses it was built from (built scenes: tools/pose_builder.py)
    std::vector<std::string> tok = Words(arg);
    if (tok.size() < 2) { Log("pairbones <frames> <bone>..."); return true; }
    int frames = std::max(1, std::min(300, std::atoi(tok[0].c_str())));
    bool story = false;
    PedKey who[2] = {PlayerPed(), Partner(story)};
    Vec3f at;
    float h = 0;
    if (!PosOf(who[0], at, h) || !who[1].first) { Log("pairbones: no player or partner"); return true; }
    float s = std::sin(h * 3.14159265f / 180.0f), co = std::cos(h * 3.14159265f / 180.0f);
    std::vector<std::int32_t> idx[2];
    for (int i = 0; i < 2; ++i)
        for (std::size_t k = 1; k < tok.size(); ++k) {
            std::uint64_t r[4] = {};
            Call("GET_ENTITY_BONE_INDEX_BY_NAME", {who[i].first, who[i].second,
                                                   static_cast<std::uint32_t>(hcv_engine_hash(Lower(tok[k]).c_str()))}, r);
            idx[i].push_back(static_cast<std::int32_t>(r[0] & 0xFFFFFFFF));
        }
    Log("pairbones: player at %.3f %.3f %.3f heading %.1f", at.x, at.y, at.z, h);
    for (int f = 0; f < frames; ++f) {
        std::uint64_t ph[4] = {};
        Call("GET_ENTITY_ANIM_CURRENT_TIME", {who[0].first, who[0].second, g_playing[0].dict, g_playing[0].clip}, ph);
        for (int i = 0; i < 2; ++i) {
            std::string line;
            for (std::int32_t bi : idx[i]) {
                std::uint64_t r[4] = {};
                Call("GET_WORLD_POSITION_OF_ENTITY_BONE", {who[i].first, who[i].second, static_cast<std::uint32_t>(bi)}, r);
                float dx = hcv_u2f(r[0]) - at.x, dy = hcv_u2f(r[0] >> 32) - at.y, dz = hcv_u2f(r[1]) - at.z;
                char b[48];
                std::snprintf(b, sizeof(b), " %.0f,%.0f,%.0f", (dx * co + dy * s) * 1000, (-dx * s + dy * co) * 1000, dz * 1000);
                line += b;
            }
            Log("pairbones %d %s phase %.4f:%s", f, i ? "partner" : "player", hcv_u2f(ph[0]), line.c_str());
        }
        hcv::wait(0);
    }
    return true;
}
void Cmd_pairbones([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_pairbones(c, arg); }
HC_COMMAND("pairbones", "pairbones <frames> <bone>...: the player's and the partner's bones every frame, both in the player's frame", Cmd_pairbones)

// pedrel: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_pedrel([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // pedrel [radius]: GET_RELATIONSHIP_BETWEEN_PEDS both ways between the player and the other story character and
    // every person within radius (default 25 m), with their relationship groups (GTA V numbering: 0 companion,
    // 1 respect, 2 like, 3 neutral, 4 dislike, 5 hate, 255 pedestrians)
    float radius = arg.empty() ? 25.0f : static_cast<float>(std::atof(arg.c_str()));
    auto relName = [](std::uint32_t v) {
        static const char* n[] = {"companion", "respect", "like", "neutral", "dislike", "hate"};
        return v < 6 ? n[v] : v == 255 ? "pedestrians" : "?";
    };
    auto rel = [](const PedKey& a, const PedKey& b) {
        std::uint64_t r[4] = {};
        Call("GET_RELATIONSHIP_BETWEEN_PEDS", {a.first, a.second, b.first, b.second}, r);
        return static_cast<std::uint32_t>(r[0] & 0xFFFFFFFF);
    };
    auto group = [](const PedKey& p) {
        std::uint64_t r[4] = {};
        Call("GET_PED_RELATIONSHIP_GROUP_HASH", {p.first, p.second}, r);
        return static_cast<std::uint32_t>(r[0] & 0xFFFFFFFF);
    };
    PedKey me = PlayerPed();
    Vec3f at;
    float h = 0;
    if (!me.first || !PosOf(me, at, h)) { Log("pedrel: no player"); return true; }
    auto line = [&](const char* label, const PedKey& p) {
        Vec3f v;
        float hh = 0;
        PosOf(p, v, hh);
        float d = std::sqrt((v.x - at.x) * (v.x - at.x) + (v.y - at.y) * (v.y - at.y) + (v.z - at.z) * (v.z - at.z));
        std::uint32_t to = rel(me, p), from = rel(p, me);
        Log("pedrel %s %.1f m, group %08X: player->it %u (%s), it->player %u (%s)", label, d, group(p), to, relName(to), from, relName(from));
    };
    Log("pedrel: player group %08X", group(me));
    for (int ch = 0; ch < 2; ++ch) {
        PedKey s = CharPed(ch);
        if (s.first && !(s == me)) line(ch == 0 ? "Lucia" : "Jason", s);
    }
    const hcv_api* a = hcv::api();
    if (HCV_API_HAS(a, world_get_all) && a->world_get_all) {
        std::vector<hcv_entity_ref> peds(512);
        int n = std::min(a->world_get_all(HCV_ENTITY_PED, peds.data(), static_cast<int>(peds.size())), static_cast<int>(peds.size()));
        int shown = 0;
        for (int i = 0; i < n && shown < 16; ++i) {
            PedKey p{peds[i].lo, peds[i].hi};
            if (!p.first || p == me || p == CharPed(0) || p == CharPed(1)) continue;
            std::uint64_t r[4] = {};
            if (!Call("IS_PED_HUMAN", {p.first, p.second}, r) || !(r[0] & 0xFF)) continue;
            Vec3f v;
            float hh = 0;
            if (!PosOf(p, v, hh)) continue;
            float d2 = (v.x - at.x) * (v.x - at.x) + (v.y - at.y) * (v.y - at.y) + (v.z - at.z) * (v.z - at.z);
            if (d2 > radius * radius) continue;
            line("person", p);
            ++shown;
        }
        Log("pedrel: %d person(s) within %.0f m", shown, radius);
    }
    return true;
}
void Cmd_pedrel([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_pedrel(c, arg); }
HC_COMMAND("pedrel", "pedrel [radius]: GET_RELATIONSHIP_BETWEEN_PEDS both ways between the player and the other story character and", Cmd_pedrel)

// pairturn: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_pairturn([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    g_pairFromCam = arg.rfind("cam", 0) == 0;
    g_pairTurn = static_cast<float>(std::atof(arg.c_str() + (g_pairFromCam ? 3 : 0)));
    Vec3f at;
    float h = 0;
    PosOf(PlayerPed(), at, h);
    std::uint64_t r[4] = {};
    Call("GET_GAMEPLAY_CAM_ROT", {2}, r);
    Log("pairturn: pairs play turned %.0f degrees from the %s's heading (player %.1f, camera %.1f)", g_pairTurn,
        g_pairFromCam ? "camera" : "player", h, CamHeading());
    return true;
}
void Cmd_pairturn([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_pairturn(c, arg); }
HC_COMMAND("pairturn", "", Cmd_pairturn)

// pairnocol: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_pairnocol([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    g_pairNoCollide = arg != "0";
    Log("pairnocol: %s", g_pairNoCollide ? "on (no collision between the pair when it starts)" : "off");
    return true;
}
void Cmd_pairnocol([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_pairnocol(c, arg); }
HC_COMMAND("pairnocol", "", Cmd_pairnocol)

// pairinfo: moved from DebugCommand (core_debug.inl) as it was
bool DebugBody_pairinfo([[maybe_unused]] const std::string& c, [[maybe_unused]] const std::string& arg) {
    // pairinfo [label]: where the player and the partner stand (entity position and heading), for placement tests
    bool story = false;
    PedKey who[2] = {PlayerPed(), Partner(story)};
    const char* name[2] = {"player", "partner"};
    for (int i = 0; i < 2; ++i) {
        Vec3f v{};
        float h = 0;
        if (PosOf(who[i], v, h))
            Log("pairinfo %s: %s at %.3f %.3f %.3f heading %.1f, anim status %d", arg.c_str(), name[i], v.x, v.y, v.z, h,
                AnimStatus(who[i]));
        else
            Log("pairinfo %s: %s not found", arg.c_str(), name[i]);
    }
    return true;
}
void Cmd_pairinfo([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) { DebugBody_pairinfo(c, arg); }
HC_COMMAND("pairinfo", "pairinfo [label]: where the player and the partner stand (entity position and heading), for placement tests", Cmd_pairinfo)

