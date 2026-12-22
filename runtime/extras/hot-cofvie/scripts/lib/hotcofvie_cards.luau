-- People cards for Hot CofVIe's scripts: the saved person cards (People framework v1, slice 3 of DESIGN-big-picture.md).
-- This file is hotcofvie_cards.luau because hotcofvie_people.luau is already the people DATA (profiles, spots).
--
-- ADULTS ONLY. A card stores no "adult pass" of any kind and decides nothing about who may be a partner: the core's
-- adult check (Relationships:may_scene, through the bridge) stays in front of every action exactly as before. Nothing
-- here can be used to get around it; Trust and Mood change no yes/no yet.
--
-- A card is the relationship record itself, in the saved table `relationships_v1`.named under its old key
-- ("<player model>:story:Lucia", "<player model>:<profile id>"); strangers' cards stay in the session. Saved keys of the
-- old code stay where they are (score = Affection, romance, paid, model), so old saves load unchanged and a file the
-- new code wrote is still read by the old code. Fields:
--   score (Affection 0..100), trust (0..100), mood (-50..50) + moodAt (the game-hour stamp it was set at), kind, name,
--   romance, paid (flags as before), history { met, dates, scenes, satisfied, lastQuality, positions = {name = true} },
--   prefs {} (empty for now), seen (game hour last met; nil: not read yet)
-- Defaults are filled in when a card is read (People.fill), never by rewriting the file at load. A card is saved
-- compact (People.compact): a field at its default is left out, as the old code wrote it. VISE keeps one saved value
-- to 1024 values in all and raises an error past that; a full card is about 18, so 29 people for each of two player
-- characters would not fit, and compact ones (about 10) do.
--
-- Public surface (what is really here):
--   local book = People.new(saved, profileFor)   profileFor(key): a key's profile, for the kind (optional); saved: the table of relationships_v1 (its .named holds the cards)
--   book:card(key)                       a saved or session card with its defaults filled, or nil
--   book:make(records, key, model, kind, name)   a new card in `records` (emits "met")
--   book:list(prefix)                    the saved cards whose key starts with prefix, sorted by key
--   People.on(name, fn) / People.emit(name, card, detail)   events: met, changed (affection, trust, mood), scene,
--                                        asked, answered. fn(card, detail); a listener's error never reaches the caller
--   People.addKind("name")               a new kind of person (a card of an unknown kind reads as "stranger")
--   People.moodNow(card, clock, rules)   mood drifted toward 0 over game hours (the stored value is unchanged)
--   People.addScore / addTrust / addMood change a card and emit "changed"; People.moodWord(mood)
--   People.setClock(hours) / People.clock()   the game clock in hours (hotcofvie.luau sets it every tick)
--   People.compact(saved)                a copy of the saved table to store: defaults left out (the cards in memory unchanged)
--   People.count(value)                  how many values VISE's storage counts in a value (its cap: 1024)
--   VISE's event bus (1.3.3, the lead's F): every event is also emitted as "hotcofvie.people" (People.BUS) to any other
--                                        script: a flat table (People.busPayload): event, the card's name, kind,
--                                        affection, trust, mood, and the detail's plain fields (strings, numbers, booleans)
local People = {}
People.__index = People

local DEFAULT_RULES = {
    max = 100,
    mood = { drift = 10, min = -50, max = 50 },
    trust = { max = 100 },
}

People.kinds = { story = true, app = true, escort = true, dancer = true, street = true, boss = true, stranger = true }

function People.addKind(name)
    if type(name) == "string" and name ~= "" then People.kinds[name] = true end
end

local function clamp(v, lo, hi)
    return math.max(lo, math.min(hi, v))
end

-- ---- events ----
local listeners = {}   -- name -> list of functions

function People.on(name, fn)
    if type(name) ~= "string" or type(fn) ~= "function" then return end
    listeners[name] = listeners[name] or {}
    table.insert(listeners[name], fn)
end

People.BUS = "hotcofvie.people"

-- An event as VISE's bus carries it: flat, plain values only (nothing of the card's own tables)
function People.busPayload(name, card, detail)
    local out = { event = name }
    if type(card) == "table" then
        out.name, out.kind, out.affection, out.trust, out.mood = card.name, card.kind, card.score, card.trust, card.mood
    end
    if type(detail) == "table" then
        for k, v in pairs(detail) do
            local t = type(v)
            if type(k) == "string" and out[k] == nil and (t == "string" or t == "number" or t == "boolean") then out[k] = v end
        end
    end
    return out
end

function People.emit(name, card, detail)
    for _, fn in ipairs(listeners[name] or {}) do
        local ok, err = pcall(fn, card, detail)
        if not ok and vise and vise.log then pcall(vise.log, "Hot CofVIe cards: a listener for " .. name .. " failed: " .. tostring(err)) end
    end
    -- (1.3.3) on VISE's bus too, for other scripts; a failure there never reaches the caller
    if vise and vise.events and vise.events.emit then pcall(vise.events.emit, People.BUS, People.busPayload(name, card, detail)) end
end

-- ---- the game clock (hours; nil until read) ----
local clockHours = nil
function People.setClock(hours)
    if type(hours) == "number" then clockHours = hours else clockHours = nil end
end
function People.clock() return clockHours end

-- ---- pure: defaults and migration ----

-- The kind an old record or key already says: ":story:" in the key is a story character; a profile's tags (date: an
-- app person, escort, dancer); else a stranger. `profile` may be nil.
function People.deriveKind(key, record, profile)
    if type(key) == "string" and string.find(key, ":story:", 1, true) then return "story" end
    local tags = profile and profile.tags
    if type(tags) == "table" then
        for _, want in ipairs({ "escort", "dancer", "date" }) do
            for _, t in ipairs(tags) do
                if t == want then return (if want == "date" then "app" else want) end
            end
        end
    end
    return "stranger"
end

-- Fill the missing fields of a card in place, keeping every field it has; returns it. Pure (no storage, no game).
function People.fill(record, key, profile)
    if record.score == nil then record.score = 0 end
    if record.romance == nil then record.romance = false end
    if record.paid == nil then record.paid = false end
    if record.trust == nil then record.trust = 0 end
    if record.mood == nil then record.mood = 0 end
    if record.kind == nil or not People.kinds[record.kind] then record.kind = People.deriveKind(key, record, profile) end
    if type(record.history) ~= "table" then record.history = {} end
    local h = record.history
    for _, field in ipairs({ "met", "dates", "scenes", "satisfied" }) do
        if h[field] == nil then h[field] = 0 end
    end
    if type(h.positions) ~= "table" then h.positions = {} end
    if type(record.prefs) ~= "table" then record.prefs = {} end
    return record
end

-- The clock counts hours within a game year ((month * 31 + day) * 24 + hour, hotcofvie.luau): it wraps at New Year
People.YEAR_HOURS = 12 * 31 * 24

-- Mood drifted toward 0 at rules.mood.drift points per game hour since moodAt. No clock or no stamp: as stored.
function People.moodNow(card, clock, rules)
    local mood = card.mood or 0
    local r = (rules or DEFAULT_RULES).mood or DEFAULT_RULES.mood
    if type(clock) ~= "number" or type(card.moodAt) ~= "number" or mood == 0 then return mood end
    local hours = clock - card.moodAt
    if hours < 0 then hours += People.YEAR_HOURS end   -- past New Year (or an earlier save loaded: it fades)
    local step = math.max(0, hours) * (r.drift or 10)
    if mood > 0 then return math.max(0, mood - step) end
    return math.min(0, mood + step)
end

-- Cold / Cool / Fine / Warm / Glowing by fifths of the range
local WORDS = { "Cold", "Cool", "Fine", "Warm", "Glowing" }
function People.moodWord(mood, rules)
    local r = (rules or DEFAULT_RULES).mood or DEFAULT_RULES.mood
    local span = r.max - r.min
    local i = math.floor((clamp(mood, r.min, r.max) - r.min) / (span / 5)) + 1
    return WORDS[clamp(i, 1, 5)]
end

-- ---- changes (emit "changed") ----
function People.addScore(card, n, rules)
    local before = card.score or 0
    card.score = clamp(before + n, 0, (rules or DEFAULT_RULES).max)   -- (the old code only capped from above)
    if card.score ~= before then People.emit("changed", card, { field = "score", from = before, to = card.score }) end
end

function People.addTrust(card, n, rules)
    local before = card.trust or 0
    card.trust = clamp(before + n, 0, ((rules or DEFAULT_RULES).trust or DEFAULT_RULES.trust).max)
    if card.trust ~= before then People.emit("changed", card, { field = "trust", from = before, to = card.trust }) end
end

function People.addMood(card, n, clock, rules)
    local r = (rules or DEFAULT_RULES).mood or DEFAULT_RULES.mood
    local before = People.moodNow(card, clock, rules)
    card.mood = clamp(before + n, r.min, r.max)
    card.moodAt = clock
    if card.mood ~= before then People.emit("changed", card, { field = "mood", from = before, to = card.mood }) end
end

-- ---- saving: compact ----
-- How many values VISE's storage counts (every value, a table included; keys are not counted)
function People.count(v)
    if type(v) ~= "table" then return 1 end
    local n = 1
    for _, x in pairs(v) do n += People.count(x) end
    return n
end

-- A card as it is stored: the old code's fields (score, romance, paid, model) always; the new ones only when not at
-- their default (People.fill puts them back on read)
local function compactCard(card)
    local out = {}
    for k, v in pairs(card) do
        if k ~= "history" and k ~= "prefs" and k ~= "trust" and k ~= "mood" and k ~= "moodAt" then out[k] = v end
    end
    if (card.trust or 0) ~= 0 then out.trust = card.trust end
    if (card.mood or 0) ~= 0 then out.mood, out.moodAt = card.mood, card.moodAt end
    if type(card.prefs) == "table" and next(card.prefs) ~= nil then out.prefs = card.prefs end
    if type(card.history) == "table" then
        local h = {}
        for k, v in pairs(card.history) do
            if not (v == 0 or (type(v) == "table" and next(v) == nil)) then h[k] = v end
        end
        if next(h) ~= nil then out.history = h end
    end
    return out
end

function People.compact(saved)
    local out = {}
    for k, v in pairs(saved) do out[k] = v end
    if type(saved.named) == "table" then
        local named = {}
        for key, card in pairs(saved.named) do named[key] = if type(card) == "table" then compactCard(card) else card end
        out.named = named
    end
    return out
end

-- ---- the book over the saved table ----
function People.new(saved, profileFor)   -- profileFor(key) -> the people data's profile of a named key, or nil
    return setmetatable({ saved = saved, profileFor = profileFor }, People)
end

function People:named()
    if type(self.saved.named) ~= "table" then self.saved.named = {} end
    return self.saved.named
end

-- A saved card by key (or a session one in `ambient`), defaults filled when read
function People:card(key, ambient)
    local record = self:named()[key] or (ambient and ambient[key])
    if not record then return nil end
    return People.fill(record, key, self.profileFor and self.profileFor(key))
end

function People:make(records, key, model, kind, name)
    local record = { score = 0, romance = false, paid = false, model = model, kind = kind, name = name }
    People.fill(record, key)
    record.history.met = 1
    record.seen = clockHours
    records[key] = record
    People.emit("met", record, { key = key })
    return record
end

function People:list(prefix)
    local keys = {}
    for key, record in pairs(self:named()) do
        if type(record) == "table" and (prefix == nil or string.sub(key, 1, #prefix) == prefix) then table.insert(keys, key) end
    end
    table.sort(keys)
    local out = {}
    for _, key in ipairs(keys) do table.insert(out, { key = key, card = People.fill(self:named()[key], key, self.profileFor and self.profileFor(key)) }) end
    return out
end

-- ---- the `people` command: lines for the mod's log (short) ----
local function nameOf(key, card)
    return card.name or (string.match(key, "^[^:]*:story:(.*)$")) or key
end

function People.summary(key, card, rules, clock)
    return string.format("%s [%s] aff %d trust %d mood %d scenes %d", nameOf(key, card), card.kind, card.score,
        card.trust, People.moodNow(card, clock, rules), card.history.scenes)
end

function People.detail(key, card, rules, clock)
    local h = card.history
    local positions = {}
    for name in pairs(h.positions) do table.insert(positions, name) end
    table.sort(positions)
    return {
        string.format("%s (%s) kind %s", nameOf(key, card), key, card.kind),
        string.format("affection %d  trust %d  mood %d (%s)", card.score, card.trust, People.moodNow(card, clock, rules),
            People.moodWord(People.moodNow(card, clock, rules), rules)),
        string.format("dating %s  paid %s  seen %s", tostring(card.romance), tostring(card.paid), tostring(card.seen)),
        string.format("met %d  dates %d  scenes %d  satisfied %d  last %s", h.met, h.dates, h.scenes, h.satisfied,
            tostring(h.lastQuality)),
        "positions: " .. (if #positions > 0 then table.concat(positions, ", ") else "none"),
    }
end

-- `people` (arg nil) or `people <key-or-name>`; myModel: the played character. -> lines
function People:report(myModel, arg, rules, clock)
    local lines = {}
    local cards = self:list((myModel or "") .. ":")
    if arg == nil or arg == "" then
        for _, e in ipairs(cards) do table.insert(lines, People.summary(e.key, e.card, rules, clock)) end
        if #lines == 0 then lines[1] = "people: no saved cards" end
        return lines
    end
    local want = string.lower(arg)
    for _, e in ipairs(cards) do
        if string.lower(e.key) == want or string.lower(nameOf(e.key, e.card)) == want then
            return People.detail(e.key, e.card, rules, clock)
        end
    end
    return { "people: no card for " .. arg }
end

-- ---- the Relationships page's list (1.3.4, P): pure, the page draws the rows ----

-- Affection 0..100 as hearts out of five (0-9: none, 10-29: one, ... 90-100: five)
function People.hearts(score)
    return math.clamp(math.floor(((score or 0) + 10) / 20), 0, 5)
end

-- A scene's quality, a word (the same bands as the scene's result: Relationships.band)
function People.qualityWord(sat)
    if type(sat) ~= "number" then return "none yet" end
    return if sat >= 75 then "loved it" elseif sat >= 50 then "satisfied" elseif sat >= 25 then "so-so" else "disappointed"
end

-- One person on the list: { key, label = "Name (kind)", detail = "3/5 · Warm" }: the hearts as a number out of five (whether
-- the page's font has a heart glyph is not known) and the mood. (1.3.4, the lead's look) The page's right column cut
-- "Hearts 0/5 · Fine · Trust 0" at "Hearts 0/5 · Fin...": the word Hearts and the trust are on her card
function People.listRow(key, card, rules, clock)
    local mood = People.moodWord(People.moodNow(card, clock, rules), rules)
    return { key = key, label = string.format("%s (%s)", nameOf(key, card), card.kind),
        detail = string.format("%d/5 · %s", People.hearts(card.score), mood) }
end

-- How often: "once", "N times" (the card's "Met"; the lead's look: not "1 time(s)")
function People.times(n)
    n = n or 0
    return if n == 1 then "once" else string.format("%d times", n)
end

-- Everyone saved for this player character, the closest first (affection, then the name): the list's rows
function People:listRows(myModel, rules, clock)
    local rows = {}
    for _, e in ipairs(self:list((myModel or "") .. ":")) do table.insert(rows, People.listRow(e.key, e.card, rules, clock)) end
    local byKey = {}
    for _, e in ipairs(self:list((myModel or "") .. ":")) do byKey[e.key] = e.card end
    table.sort(rows, function(a, b)
        local sa, sb = byKey[a.key].score or 0, byKey[b.key].score or 0
        if sa ~= sb then return sa > sb end
        return a.label < b.label
    end)
    return rows
end

-- One person's card as label / detail pairs: hearts, mood, trust, the last scene, the scenes, met, dating
function People.cardRows(key, card, rules, clock)
    local h = card.history
    local mood = People.moodNow(card, clock, rules)
    return {
        { label = "Hearts", detail = string.format("%d/5 (affection %d)", People.hearts(card.score), card.score or 0) },
        { label = "Mood", detail = People.moodWord(mood, rules) },
        { label = "Trust", detail = tostring(card.trust or 0) },
        { label = "Last scene", detail = People.qualityWord(h.lastQuality) },
        { label = "Scenes together", detail = string.format("%d (%d satisfied)", h.scenes or 0, h.satisfied or 0) },
        { label = "Met", detail = People.times(h.met) },
        { label = "Dating", detail = if card.romance then "yes" else "no" },
    }
end

-- The pure checks, callable without the game; -> a list of the failures (empty: all well)
function People.selftest(rules)
    local bad = {}
    local function check(name, ok) if not ok then table.insert(bad, name) end end
    local old = { score = 42, romance = true, paid = false, model = "ABC" }
    People.fill(old, "M:story:Lucia")
    check("old keeps score", old.score == 42 and old.romance == true and old.model == "ABC")
    check("old defaults", old.trust == 0 and old.mood == 0 and old.kind == "story" and old.history.scenes == 0
        and next(old.prefs) == nil)
    check("kind stranger", People.fill({ score = 1 }, "M:0011").kind == "stranger")
    check("kind from tags", People.fill({}, "M:x", { tags = { "dancer" } }).kind == "dancer")
    local m = { mood = 20, moodAt = 100 }
    check("mood 0 h", People.moodNow(m, 100, rules) == 20)
    check("mood 1 h", People.moodNow(m, 101, rules) == 10)
    check("mood 10 h", People.moodNow(m, 110, rules) == 0)
    check("mood negative", People.moodNow({ mood = -25, moodAt = 0 }, 1, rules) == -15)
    check("mood no clock", People.moodNow(m, nil, rules) == 20)
    check("mood words", People.moodWord(-50, rules) == "Cold" and People.moodWord(0, rules) == "Fine"
        and People.moodWord(50, rules) == "Glowing")
    -- (review) past New Year the clock starts again: the mood still fades
    check("mood new year", People.moodNow({ mood = 20, moodAt = People.YEAR_HOURS + 23 }, 24, rules) == 10)
    -- (review) saved compact: the old fields kept, defaults left out, read back the same; 60 cards (29 people for
    -- each player character and the two story characters) within VISE's 1024 values
    local card = People.fill({ score = 5, romance = false, paid = false, model = "ABC", name = "Val" }, "M:val")
    card.history.met = 1
    card.seen = 100
    local saved = { named = {}, other = 1 }
    for i = 1, 60 do saved.named["M:" .. i] = card end
    local small = People.compact(saved)
    local one = small.named["M:1"]
    check("compact keeps", one.score == 5 and one.romance == false and one.paid == false and one.model == "ABC"
        and one.name == "Val" and one.seen == 100 and one.history.met == 1 and small.other == 1)
    check("compact leaves out", one.trust == nil and one.mood == nil and one.prefs == nil and one.history.scenes == nil
        and one.history.positions == nil)
    check("compact in memory unchanged", card.trust == 0 and card.history.scenes == 0 and type(card.prefs) == "table")
    local back = People.fill(one, "M:val")
    check("compact read back", back.trust == 0 and back.mood == 0 and back.history.scenes == 0 and back.history.met == 1
        and back.kind == card.kind)
    local moody = People.fill({ score = 30, romance = false, paid = false, model = "ABC", name = "Val", mood = 5, moodAt = 100 }, "M:val")
    moody.history.met = 1
    moody.seen = 100
    local many = { named = {} }
    for i = 1, 60 do many.named["M:" .. i] = moody end
    check("compact fits", People.count(People.compact(many)) <= 1024 and People.count(many) > 1024)
    -- the bus's payload: flat and plain; a detail never overwrites the card's fields
    local bp = People.busPayload("scene", { name = "Ana", kind = "app", score = 12, trust = 3, mood = -2, history = { scenes = 1 } },
        { name = "Other", satisfaction = 82, auto = false, positions = { a = true } })
    check("bus payload", bp.event == "scene" and bp.name == "Ana" and bp.kind == "app" and bp.affection == 12 and bp.trust == 3
        and bp.mood == -2 and bp.satisfaction == 82 and bp.auto == false and bp.positions == nil and bp.history == nil)
    -- (1.3.4, P) the list: hearts by fifths, the row's words, the order (closest first), a card's rows
    check("hearts", People.hearts(0) == 0 and People.hearts(9) == 0 and People.hearts(10) == 1 and People.hearts(50) == 3
        and People.hearts(89) == 4 and People.hearts(90) == 5 and People.hearts(100) == 5 and People.hearts(nil) == 0)
    local lucia = People.fill({ score = 62, trust = 40, mood = 15, kind = "story", name = "Lucia" }, "M:story:Lucia")   -- mood 15: Warm
    local row = People.listRow("M:story:Lucia", lucia, rules, nil)
    check("list row", row.label == "Lucia (story)" and row.detail == "3/5 · Warm")
    check("times", People.times(1) == "once" and People.times(2) == "2 times" and People.times(0) == "0 times" and People.times(nil) == "0 times")
    local book = People.new({ named = { ["M:story:Lucia"] = { score = 62, kind = "story", name = "Lucia" },
        ["M:0011"] = { score = 90, kind = "escort", name = "Malena" }, ["M:0022"] = { score = 62, kind = "app", name = "Aanya" },
        ["X:0033"] = { score = 99, kind = "app", name = "Other" } } })
    local rows = book:listRows("M", rules, nil)
    check("list order", #rows == 3 and rows[1].label == "Malena (escort)" and rows[2].label == "Aanya (app)" and rows[3].label == "Lucia (story)")
    lucia.history.lastQuality, lucia.history.scenes, lucia.history.satisfied = 80, 3, 2
    local cr = People.cardRows("M:story:Lucia", lucia, rules, nil)
    check("card rows", cr[1].detail == "3/5 (affection 62)" and cr[4].detail == "loved it" and cr[5].detail == "3 (2 satisfied)"
        and People.qualityWord(nil) == "none yet")
    return bad
end

return People
