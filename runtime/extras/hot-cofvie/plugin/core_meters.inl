// Part of hotcofvie_core.cpp (included by core_hotcoffee.inl after its numbers): split pleasure meters (1.3.3; the owner,
// 2026-12-16: "Split pleasure meters for player and partners"; DESIGN-film-group-meters.md section 1, the lead's four
// decisions for the first build). The rules as a pure namespace (no game calls, a clock given in), so
// the selftests run them without the game.
//
// Each person in the scene has a meter 0..100: [0] the player, then the partners. A stroke on the beat is worth today's
// amount to every RECEIVER (the scene's `receiver =`, or everyone with `both`): a partner x1.0 (today's numbers), the
// player x their intensity's factor (0.70 .. 1.45: going all out brings you there faster than her); in manual play a
// partner gains less when the intensity is two or more steps off the one she wants. The one who only GIVES gets a
// quarter, up to 70 %. Everyone drifts down 0.8 a second; a miss and a beat let pass cost the receiving partners.
// Finishes: ready at 90 %; the Finish press on the beat finishes everyone ready (nobody ready: "NOT YET", -12; off the
// beat: -8), never in the first 10 s; a partner at 100 % finishes by herself on the next beat (up to three times a
// scene, then 35 %; a saved option); the player at 100 % finishes at once. Together: the player's finish and a
// partner's within 1.5 s. The scene ends when the player and every partner who can finish have finished; the player
// finishing before every partner who can finish has: "too early" (a saved option: a 10 s pause with the player's meter
// empty and the partners cooling down twice as fast, or the scene ends). Auto play holds the player 5 points behind the
// partner furthest from finishing and finishes Together when she reaches 90 %. Satisfaction per partner when it ends.
// `config/meters.ini` holds every number (read with the scene files); the defaults below are the design's.
namespace meters {

constexpr int kMax = 4;   // people in a scene: the player and up to three partners (the arrays from day one)

struct Config {
    float self[5] = {0.70f, 0.85f, 1.00f, 1.20f, 1.45f};   // the player's climb per stroke, x the stroke's worth
    float partner = 1.00f, giving = 0.25f, givingCap = 70.0f, watching = 0.3f, watchingCap = 50.0f;
    float drift = 0.8f, miss = 3.0f, letPass = 1.5f, controlPerLevel = 0.07f, startPartner = 10.0f, startSelf = 0.0f;
    float steps[4] = {0.0f, 22.0f, 44.0f, 66.0f};          // a partner wants intensity 2..5 from these meter values
    float oneOff = 1.00f, twoOff = 0.85f, threeOff = 0.70f;
    float ready = 90.0f, afterPartner = 35.0f, pauseS = 10.0f, pausePartnerDrift = 1.6f;
    int maxFinishes = 3;
    float togetherS = 1.5f, togetherPerControl = 0.25f, noFinishBeforeS = 10.0f, holdBehind = 5.0f;
    float notYet = 12.0f, missedMoment = 8.0f, exhausted = 10.0f, moodGoneS = 5.0f, moodGoneAfterS = 8.0f;
};
Config g_cfg;

// config/meters.ini as the design writes it: [section] then `name = value ...` (a list for the arrays); a line it does
// not know is left out and named in the notes
std::string ParseConfig(const std::string& text, Config& c) {
    std::string notes, section;
    std::istringstream in(text);
    auto floats = [](const std::string& v) {
        std::vector<float> out;
        std::istringstream is(v);
        for (float f; is >> f;) out.push_back(f);
        return out;
    };
    for (std::string line; std::getline(in, line);) {
        const std::size_t semi = line.find(';');
        if (semi != std::string::npos) line.resize(semi);
        line = Trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = Lower(line.substr(1, line.size() - 2));
            continue;
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = Lower(Trim(line.substr(0, eq))), v = Trim(line.substr(eq + 1));
        const std::vector<float> f = floats(v);
        const float one = f.empty() ? -1.0f : f[0];
        bool ok = !f.empty();
        if (section == "fill" && k == "self_by_intensity" && f.size() == 5) for (int i = 0; i < 5; ++i) c.self[i] = std::clamp(f[i], 0.1f, 3.0f);
        else if (section == "fill" && k == "partner") c.partner = std::clamp(one, 0.1f, 3.0f);
        else if (section == "fill" && k == "giving") c.giving = std::clamp(one, 0.0f, 1.0f);
        else if (section == "fill" && k == "giving_cap") c.givingCap = std::clamp(one, 0.0f, 100.0f);
        else if (section == "fill" && k == "watching_per_s") c.watching = std::clamp(one, 0.0f, 5.0f);
        else if (section == "fill" && k == "watching_cap") c.watchingCap = std::clamp(one, 0.0f, 100.0f);
        else if (section == "fill" && k == "drift_per_s") c.drift = std::clamp(one, 0.0f, 10.0f);
        else if (section == "fill" && k == "miss") c.miss = std::clamp(one, 0.0f, 50.0f);
        else if (section == "fill" && k == "let_pass") c.letPass = std::clamp(one, 0.0f, 50.0f);
        else if (section == "fill" && k == "control_per_level") c.controlPerLevel = std::clamp(one, 0.0f, 0.2f);
        else if (section == "fill" && k == "start_partner") c.startPartner = std::clamp(one, 0.0f, 89.0f);
        else if (section == "fill" && k == "start_self") c.startSelf = std::clamp(one, 0.0f, 89.0f);
        else if (section == "want" && k == "steps_at" && f.size() == 4) for (int i = 0; i < 4; ++i) c.steps[i] = std::clamp(f[i], 0.0f, 100.0f);
        else if (section == "want" && k == "one_off") c.oneOff = std::clamp(one, 0.1f, 1.0f);
        else if (section == "want" && k == "two_off") c.twoOff = std::clamp(one, 0.1f, 1.0f);
        else if (section == "want" && k == "three_off") c.threeOff = std::clamp(one, 0.1f, 1.0f);
        else if (section == "finish" && k == "ready") c.ready = std::clamp(one, 50.0f, 100.0f);
        else if (section == "finish" && k == "after_partner") c.afterPartner = std::clamp(one, 0.0f, 89.0f);
        else if (section == "finish" && k == "max_finishes") c.maxFinishes = std::clamp(static_cast<int>(one), 1, 9);
        else if (section == "finish" && k == "pause_s") c.pauseS = std::clamp(one, 0.0f, 60.0f);
        else if (section == "finish" && k == "pause_partner_drift_per_s") c.pausePartnerDrift = std::clamp(one, 0.0f, 10.0f);
        else if (section == "finish" && k == "together_s") c.togetherS = std::clamp(one, 0.0f, 10.0f);
        else if (section == "finish" && k == "together_per_control") c.togetherPerControl = std::clamp(one, 0.0f, 2.0f);
        else if (section == "finish" && k == "no_finish_before_s") c.noFinishBeforeS = std::clamp(one, 0.0f, 60.0f);
        else if (section == "finish" && k == "too_early") ok = true;   // the option's default: the saved option wins
        else if (section == "auto" && k == "hold_behind") c.holdBehind = std::clamp(one, 0.0f, 50.0f);
        else ok = false;
        if (!ok) notes += " [" + section + "] " + k;
    }
    return notes;
}

struct Person {
    bool self = false;        // the player
    bool receives = false;    // the scene's receiver (or `both`): the full stroke
    bool canFinish = false;   // ready at 90 %, finishes
    int part = 0;             // the scene's part: 0 a (the man's, "jason"), 1 b (the woman's, "lucia")
    std::string name;         // "you" / "Lucia" / "your partner"
    float meter = 0.0f, best = 0.0f;
    int finishes = 0;
    float finishedAt = -1e9f;   // the last finish (the scene's seconds)
    bool together = false, tooEarly = false, peakWaiting = false;
    int strokes = 0, goodStrokes = 0;   // strokes she received, the good ones (clean play)
};

struct Scene {
    int n = 0;
    Person p[kMax];
    float t = 0.0f;              // the scene's seconds
    bool pause = false;          // the player's pause after finishing too early
    float pauseUntil = 0.0f;
    bool ended = false, won = false;
    bool tooEarlyEnds = false;   // the option: finishing too early ends the scene
    bool peaks = true;           // the option: a partner at 100 % finishes by herself
    int control = 0;             // Control skill (later: the big picture); 0 now
    float zeroSince = -1.0f;
    bool forceNow = false;       // (1.3.3) `hcpleasure` at the ready mark: the next finish skips the no-finish-before gate
};

// The scene's people: the player first. receiverMask: kRecvJason (1, part a) / kRecvLucia (2, part b); playerPart 0 / 1
void Setup(Scene& s, int people, int receiverMask, int playerPart, const std::string& partnerName, const Config& c = g_cfg) {
    s = Scene{};
    s.n = std::clamp(people, 1, kMax);
    for (int i = 0; i < s.n; ++i) {
        Person& q = s.p[i];
        q.self = i == 0;
        q.part = i == 0 ? playerPart : 1 - playerPart;
        q.receives = (receiverMask & (q.part == 0 ? 1 : 2)) != 0;
        q.canFinish = q.receives;
        q.name = i == 0 ? "you" : partnerName;
        q.meter = q.best = i == 0 ? c.startSelf : c.startPartner;
    }
}

// A partner's wanted intensity (0-based level 1..4 = intensity 2..5) at her meter, and her gain's factor at `level`
int WantedLevel(float meter, const Config& c = g_cfg) {
    int lvl = 1;
    for (int i = 1; i < 4; ++i)
        if (meter >= c.steps[i]) lvl = i + 1;
    return lvl;
}
float WantFactor(float meter, int level, const Config& c = g_cfg) {
    const int off = std::abs(level - WantedLevel(meter, c));
    return off <= 1 ? c.oneOff : off == 2 ? c.twoOff : c.threeOff;
}

// Today's stroke worth (the core's HcStroke): intensity, perfect, combo, wind-up, pace
float StrokeGain(int level, bool perfect, int combo, float wind, float pace) {
    return kHcGain[std::clamp(level, 0, 4)] * (perfect ? 1.5f : 1.0f) * (1.0f + 0.05f * static_cast<float>(std::min(combo, 10))) * wind * pace;
}

int Lead(const Scene& s);

// A stroke on the beat worth `gain` to each receiver (by their factor), a quarter to the givers up to the cap
void Stroke(Scene& s, float gain, int level, bool autoPlay, bool good = true, const Config& c = g_cfg) {
    for (int i = 0; i < s.n; ++i) {
        Person& q = s.p[i];
        float add = 0.0f;
        if (q.self && s.pause) continue;   // the pause: the player's meter stays empty
        if (q.receives) {
            add = q.self ? gain * c.self[std::clamp(level, 0, 4)] * (1.0f - c.controlPerLevel * static_cast<float>(s.control))
                         : gain * c.partner * (autoPlay ? 1.0f : WantFactor(q.meter, level, c));
            if (!q.self) {
                ++q.strokes;
                if (good) ++q.goodStrokes;
            }
            q.meter = std::min(100.0f, q.meter + add);
        } else if (q.meter < c.givingCap) {
            q.meter = std::min(c.givingCap, q.meter + gain * c.giving);
        }
        q.best = std::max(q.best, q.meter);
    }
}

// A miss / a beat let pass / the stamina run out / NOT YET: the receiving partners lose `amount` (the player never)
void Lose(Scene& s, float amount) {
    for (int i = 1; i < s.n; ++i)
        if (s.p[i].receives) {
            s.p[i].meter = std::max(0.0f, s.p[i].meter - amount);
            if (amount > 0.0f) ++s.p[i].strokes;   // a stroke she should have had: counts against clean play
        }
}

// The scene's clock (seconds since its start); the pause ends when its time is up
void Advance(Scene& s, float t) {
    s.t = t;
    if (s.pause && s.t >= s.pauseUntil) s.pause = false;
}

void Drift(Scene& s, float dt, const Config& c = g_cfg) {
    for (int i = 0; i < s.n; ++i) {
        Person& q = s.p[i];
        const float rate = !q.self && s.pause ? c.pausePartnerDrift : c.drift;
        q.meter = std::max(0.0f, q.meter - rate * dt);
    }
}

// Whether everyone who can finish but the player has finished at least once
bool PartnersDone(const Scene& s) {
    for (int i = 1; i < s.n; ++i)
        if (s.p[i].canFinish && s.p[i].finishes == 0) return false;
    return true;
}

// The partner furthest from finishing (not yet finished first; then the lowest meter); -1: no partner can finish
int Lead(const Scene& s) {
    int best = -1;
    for (int i = 1; i < s.n; ++i) {
        const Person& q = s.p[i];
        if (!q.canFinish) continue;
        if (best < 0) { best = i; continue; }
        const Person& b = s.p[best];
        if ((q.finishes == 0) != (b.finishes == 0)) { if (q.finishes == 0) best = i; continue; }
        if (q.meter < b.meter) best = i;
    }
    return best;
}

struct Event {
    int who = -1;            // the person
    const char* how = "";    // "peak", "press", "at 100 %"
    bool together = false;
    int with = -1;           // together with
    float apart = 0.0f;
};

// One person's finish now: partners to their after-finish meter (counted, up to the most), the player marked; Together
// when the other side's finish lies within the window
Event FinishOne(Scene& s, int i, const char* how, const Config& c = g_cfg) {
    Event e;
    e.who = i, e.how = how;
    Person& q = s.p[i];
    const float window = c.togetherS + c.togetherPerControl * static_cast<float>(s.control);
    if (q.self) {
        for (int k = 1; k < s.n; ++k)
            if (s.t - s.p[k].finishedAt <= window && (e.with < 0 || s.p[k].finishedAt > s.p[e.with].finishedAt)) e.with = k;
    } else if (s.t - s.p[0].finishedAt <= window) {
        e.with = 0;
    }
    if (e.with >= 0) {
        e.together = true, e.apart = s.t - s.p[e.with].finishedAt;
        q.together = s.p[e.with].together = true;
    }
    q.finishes = std::min(q.finishes + 1, c.maxFinishes);
    q.finishedAt = s.t;
    q.meter = q.self ? 0.0f : c.afterPartner;
    q.peakWaiting = false;
    return e;
}

// After the player's finish: the scene ends (everyone who can has finished), or too early (a pause or the end)
void AfterSelf(Scene& s, const Config& c = g_cfg) {
    if (PartnersDone(s)) {
        s.ended = s.won = true;
        return;
    }
    s.p[0].tooEarly = true;
    if (s.tooEarlyEnds) {
        s.ended = true, s.won = true;   // it ends as a finish, marked too early (the satisfaction says so)
        return;
    }
    s.pause = true, s.pauseUntil = s.t + c.pauseS;
    s.p[0].meter = 0.0f;
}

enum class Press { NotYet, TooSoon, Missed, Finished };

// The Finish press: everyone ready finishes on the beat; nobody ready: NOT YET (receivers -12); off the beat: -8
Press FinishPress(Scene& s, bool onBeat, std::vector<Event>& out, const Config& c = g_cfg) {
    if (s.t < c.noFinishBeforeS && !s.forceNow) return Press::TooSoon;
    std::vector<int> ready;
    for (int i = 0; i < s.n; ++i)
        if (s.p[i].canFinish && s.p[i].meter >= c.ready && !(s.p[i].self && s.pause) && s.p[i].finishes < c.maxFinishes)
            ready.push_back(i);
    if (ready.empty()) {
        Lose(s, c.notYet);
        return Press::NotYet;
    }
    if (!onBeat) {
        Lose(s, c.missedMoment);
        return Press::Missed;
    }
    s.forceNow = false;
    bool selfIn = false;
    for (int i : ready) {   // the partners first, then the player: a press for both is Together
        if (s.p[i].self) { selfIn = true; continue; }
        out.push_back(FinishOne(s, i, "press", c));
    }
    if (selfIn) {
        out.push_back(FinishOne(s, 0, "press", c));
        AfterSelf(s, c);
    } else if (s.p[0].finishes > 0 || !s.p[0].canFinish) {
        if (PartnersDone(s)) s.ended = s.won = true;   // the player finished before (or cannot): everyone has now
    }
    return Press::Finished;
}

// Every beat (the core's tick sees one pass): a partner at 100 % peaks on it; the player at 100 % finishes at once;
// the end when every partner's meter sits at 0
void Beat(Scene& s, bool onBeat, std::vector<Event>& out, const Config& c = g_cfg) {
    if (s.ended) return;
    for (int i = 1; i < s.n; ++i) {
        Person& q = s.p[i];
        if (!q.canFinish || q.finishes >= c.maxFinishes) continue;
        if (q.meter >= 99.9f) q.peakWaiting = true;
        if (q.peakWaiting && onBeat && s.peaks) {
            out.push_back(FinishOne(s, i, "peak", c));
            if (s.p[0].finishes > 0 && !s.pause && PartnersDone(s)) s.ended = s.won = true;
            if (!s.p[0].canFinish && PartnersDone(s)) s.ended = s.won = true;
        }
    }
    Person& me = s.p[0];
    if (me.canFinish && !s.pause && me.meter >= 99.9f && me.finishes < c.maxFinishes) {
        out.push_back(FinishOne(s, 0, "at 100 %", c));
        AfterSelf(s, c);
    }
    bool allZero = s.n > 1;
    for (int i = 1; i < s.n; ++i) allZero = allZero && s.p[i].meter <= 0.0f;
    if (allZero && s.t > c.moodGoneAfterS) {
        if (s.zeroSince < 0.0f) s.zeroSince = s.t;
        if (s.t - s.zeroSince > c.moodGoneS) s.ended = true, s.won = false;
    } else {
        s.zeroSince = -1.0f;
    }
}

// Auto play: the player held `holdBehind` points behind the lead partner while she has not finished; when she is ready
// the press comes with the player raised to ready (Together), and with several partners the others over first. Only
// the player receives: the press at ready. -> true: press now (on this beat)
bool AutoPress(Scene& s, const Config& c = g_cfg) {
    const int lead = Lead(s);
    Person& me = s.p[0];
    if (lead < 0) return me.canFinish && me.meter >= c.ready;
    if (s.p[lead].finishes == 0) me.meter = std::min(me.meter, std::max(0.0f, s.p[lead].meter - c.holdBehind));
    if (s.p[lead].meter < c.ready || (s.t < c.noFinishBeforeS && !s.forceNow)) return false;
    int waiting = 0;   // partners who can finish and have not
    for (int i = 1; i < s.n; ++i) waiting += s.p[i].canFinish && s.p[i].finishes == 0 ? 1 : 0;
    if (waiting <= 1 && me.canFinish) me.meter = std::max(me.meter, c.ready);   // the last one: Together
    return true;
}

// Satisfaction 0..100 when the scene ends (section 1.5); clean: the share of good strokes she received
int Satisfaction(const Scene& s, int i, bool autoPlay) {
    (void)autoPlay;
    const Person& q = s.p[i];
    const float clean = q.strokes > 0 ? static_cast<float>(q.goodStrokes) / static_cast<float>(q.strokes) : 1.0f;
    float v;
    if (!q.canFinish) {   // only gave
        v = 55.0f + (s.p[0].finishes > 0 ? 25.0f : 0.0f) + 15.0f * clean;
    } else {
        v = q.finishes > 0 ? 40.0f : q.best * 0.4f;
        v += 10.0f * static_cast<float>(std::min(2, std::max(0, q.finishes - 1)));
        if (q.together) v += 20.0f;
        v += 15.0f * clean;
        if (s.p[0].tooEarly) v -= q.finishes > 0 ? 10.0f : 20.0f;
    }
    if (s.t >= 60.0f) v += 5.0f;
    return std::clamp(static_cast<int>(v + 0.5f), 0, 100);
}
const char* Band(int sat) { return sat >= 75 ? "loved it" : sat >= 50 ? "satisfied" : sat >= 25 ? "so-so" : "disappointed"; }

// The bridge line to the scripts, one per partner at the end (the People cards take it)
// story: the story character's name ("Jason", "Lucia") or "-" (the scripts find her card by it, as contacts are found);
// forced: a finish forced by a command or the Dev page (the scripts grow no affection on it, as with Auto play)
std::string PersonLine(const std::string& lo, const std::string& hi, std::uint32_t model, int sat, int fin, bool tog, bool early, bool autoPlay,
                       int secs, const std::string& scene, const char* story, bool forced) {
    char b[300];
    std::snprintf(b, sizeof b, "hotcoffee person %s %s %08X sat %d fin %d tog %d early %d auto %d forced %d secs %d story %s scene ", lo.c_str(),
                  hi.c_str(), model, sat, fin, tog ? 1 : 0, early ? 1 : 0, autoPlay ? 1 : 0, forced ? 1 : 0, secs, story && *story ? story : "-");
    return b + scene;
}

}  // namespace meters
