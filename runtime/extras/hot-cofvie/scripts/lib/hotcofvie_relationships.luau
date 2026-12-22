-- Relationships for Hot CofVIe's scripts: what the player character and the people around know of each other, and
-- whether someone says yes to a scene. From Encrypted's pull request #8 (its hotcofvie_relationships.luau: the records,
-- the score and its levels, chat and time together, dating, the companion); its gifts, its unconditional partner
-- selection and its profile photo are not here (the photo comes back with the apps).
--
-- The owner's rules (2026-12-13): Jason and Lucia always say yes; people who are paid say yes when they are paid (an
-- escort, a dancer, a street pickup: `record.paid` set for that asking only);
-- anyone else says yes once they know the player a little (RULES.scene). All of that only with the Hot coffee option
-- "People can say no" on; off (its default), nobody says no. How a date builds that trust is open: the numbers are all
-- in RULES, below, to change them in one place.
--
--   Relationships.new(people)        people: the list from hotcofvie_people.luau (named people are matched by model)
--   rel:contact(myModel, near)       near: a `nearby` line read by Relationships.parse_nearby; -> a contact
--   rel:talk(contact, now, long)     chat (long: spend time together); -> a message
--   rel:romance(contact)             ask to date (from RULES.date); -> a message
--   rel:companion(contact, me)       ask to come along (from RULES.companion), or dismiss; -> a message (natives)
--   rel:following(contact)           true while that contact is the one coming along
--   rel:may_scene(contact, done)     done(yes, reason): the core's adult check first (through the bridge: gone, adult,
--                                    how far); a yes within RULES.near m is told to the core (`partner agree`,
--                                    `select id`) so its consent gate lets the scene start; farther off it is a no
--   rel:label(contact)               "Friend  32/100"
-- Natives (the companion) from vise.on_tick only; the bridge's answers come as events.
local Bridge = require("hotcofvie_bridge")
local Helpers = require("vise_helpers")
local People = require("hotcofvie_cards")   -- the saved person cards: Relationships reads and writes them through it
local Lines = require("hotcofvie_lines")   -- (1.3.3) what people say (config/lines/en.ini, from the core)
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on

local Relationships = {}
Relationships.__index = Relationships

Relationships.RULES = {
    chat = { gain = 5, cooldown = 30 },        -- score gained, seconds before the next
    together = { gain = 10, cooldown = 60 },   -- spend time together
    scene = 15,                                -- a stranger says yes to a scene from this score
    companion = 30,                            -- comes along from this score
    date = 50,                                 -- may be asked to date from this score
    max = 100,
    mood = { drift = 10, min = -50, max = 50, chat = 2, together = 5 },   -- (people framework v1) per in-game hour back to 0; gains per chat / time together
    trust = { max = 100, together = 2 },       -- trust gained by time together (no yes/no reads trust or mood yet)
    levels = {                                 -- the first that fits, top down
        { romance = true, from = 80, name = "Partner" },
        { romance = true, from = 0, name = "Dating" },
        { from = 60, name = "Close friend" },
        { from = 30, name = "Friend" },
        { from = 10, name = "Acquaintance" },
        { from = 0, name = "New contact" },
    },
    agree_minutes = 10,                        -- how long a yes holds in the core (`partner agree`)
    near = 15,                                 -- a yes counts within this many metres; the page lists people within it
}
local RULES = Relationships.RULES

local storeKey = "relationships_v1"

-- A `nearby` line ("nearby: <lo> <hi> <m> m <sex> <model>[ <story name>]") -> { lo, hi, metres, sex, model, story }
function Relationships.parse_nearby(line)
    local lo, hi, m, sex, model, rest = string.match(line, "^nearby: (%x+) (%x+) ([%d.]+) m (%a+) (%x+)(.*)$")
    if not lo then return nil end
    local story = string.match(rest or "", "^ (%a+)$")
    return { lo = lo, hi = hi, metres = tonumber(m), sex = sex, model = model, story = story }
end

-- The 16-byte handle natives take, from the core's two hex words (each little-endian)
function Relationships.handle(lo, hi)
    local b = buffer.create(16)
    buffer.writeu32(b, 0, tonumber(string.sub(lo, 9, 16), 16))
    buffer.writeu32(b, 4, tonumber(string.sub(lo, 1, 8), 16))
    buffer.writeu32(b, 8, tonumber(string.sub(hi, 9, 16), 16))
    buffer.writeu32(b, 12, tonumber(string.sub(hi, 1, 8), 16))
    return buffer.tostring(b)
end

-- The core's two hex words (as `nearby` writes them) from a 16-byte handle: lo, hi
function Relationships.handle_text(handle)
    local b = buffer.fromstring(handle)
    return string.format("%08X%08X", buffer.readu32(b, 4), buffer.readu32(b, 0)),
        string.format("%08X%08X", buffer.readu32(b, 12), buffer.readu32(b, 8))
end

function Relationships.new(people)
    local saved = vise.storage and vise.storage.get(storeKey)
    if type(saved) ~= "table" then saved = {} end
    saved.named = if type(saved.named) == "table" then saved.named else {}
    return setmetatable({ people = people or {}, saved = saved, ambient = {}, cooldowns = {}, follow = nil }, Relationships)
end

-- The person cards over this object's saved table (a fresh wrapper each time: it holds no state of its own)
function Relationships:cards()
    return People.new(self.saved, function(key)
        for _, person in ipairs(self.people) do
            if type(person.id) == "string" and string.sub(key, -(#person.id + 1)) == ":" .. person.id then return person end
        end
        return nil
    end)
end

-- Saved compact (the cards' defaults left out: VISE keeps a value to 1024 values); a refusal is said once and never
-- reaches the caller (a chat, a bond, a date still happen; the change is saved with the next one that fits)
local saveSaid = false
function Relationships:save()
    if not vise.storage then return end
    local ok, err = Perf.store(storeKey, People.compact(self.saved))
    if (not ok or err == false) and not saveSaid then
        saveSaid = true
        pcall(vise.log, "Hot CofVIe relationships: not saved: " .. tostring(if ok then "the storage said no" else err))
    end
end

-- The named person with that model (its low 32 bits, as `nearby` gives it), or nil
function Relationships:profile(model32)
    for _, person in ipairs(self.people) do
        if string.upper(string.sub(person.model, -8)) == string.upper(model32) then return person end
    end
    return nil
end

function Relationships:contact(myModel, near)
    local profile = self:profile(near.model)
    local key = if profile then myModel .. ":" .. profile.id else myModel .. ":" .. near.lo .. near.hi
    local records = if profile then self.saved.named else self.ambient   -- named people kept, strangers this session
    if near.story then   -- the other story character: kept like a named person (one record per player character)
        key, records = myModel .. ":story:" .. near.story, self.saved.named
    end
    local record = records[key]
    local cards = self:cards()
    if not record or (record.model ~= near.model and not near.story) then
        local kind = People.deriveKind(key, nil, profile)
        record = cards:make(records, key, near.model, kind, if near.story or profile then (near.story or profile.name) else nil)
    else
        People.fill(record, key, profile)   -- an old card gets its new fields when it is read (kept in memory; saved with the next change)
    end
    return {
        lo = near.lo, hi = near.hi, story = near.story, profile = profile, record = record, metres = near.metres,
        name = near.story or (profile and profile.name) or ("Someone nearby (" .. near.sex .. ")"),
    }
end

local function level(record)
    for _, l in ipairs(RULES.levels) do
        if (l.romance == nil or l.romance == record.romance) and record.score >= l.from then return l.name end
    end
    return "New contact"
end

function Relationships:label(contact)
    return string.format("%s  %d/%d", level(contact.record), contact.record.score, RULES.max)
end

-- The page's one line after the level and score: mood as a word (only when not 0), "Trust n" (only when above 0)
function Relationships:detail(contact)
    local record = contact.record
    local out = {}
    local mood = People.moodNow(record, People.clock(), RULES)
    if mood ~= 0 then table.insert(out, People.moodWord(mood, RULES)) end
    if (record.trust or 0) > 0 then table.insert(out, "Trust " .. record.trust) end
    return table.concat(out, "  ")
end

function Relationships:talk(contact, now, long)
    local rule = if long then RULES.together else RULES.chat
    local record = contact.record
    if now < (self.cooldowns[record] or 0) then return Lines.text("people.talk.wait") end
    self.cooldowns[record] = now + rule.cooldown
    People.addScore(record, rule.gain, RULES)
    if long then
        People.addTrust(record, RULES.trust.together, RULES)
        People.addMood(record, RULES.mood.together, People.clock(), RULES)
    else
        People.addMood(record, RULES.mood.chat, People.clock(), RULES)
    end
    self:save()
    return Lines.text(if record.romance then "people.talk.closer" elseif long then "people.talk.together" else "people.talk.chat")
end

-- A scene with the other story character ended in a satisfied finish with Auto play off (the core's "hotcoffee bond
-- <Jason|Lucia> <auto 0|1>"): their score rises by the time-together step. Auto play on: nothing. -> true when raised
function Relationships:story_bond(myModel, name, auto)
    if name ~= "Jason" and name ~= "Lucia" then return false end
    local key = myModel .. ":story:" .. name
    local cards = self:cards()
    local record = cards:card(key) or cards:make(self.saved.named, key, nil, "story", name)
    -- the scene counts in the card's history (a satisfied finish) with Auto play on or off; the position is not in the message
    record.history.scenes += 1
    record.history.satisfied += 1
    if not auto then People.addScore(record, RULES.together.gain, RULES) end
    People.emit("scene", record, { name = name, auto = auto })
    self:save()
    return not auto
end

-- (1.3.3, split meters) One partner's result at a scene's end, the core's line (DESIGN-film-group-meters.md 1.5):
-- "hotcoffee person <lo> <hi> <model> sat <n> fin <n> tog <0|1> early <0|1> auto <0|1> forced <0|1> secs <n>
-- story <Jason|Lucia|-> scene <name>" -> { lo, hi, model, sat, fin, tog, early, auto, forced, secs, story, scene } or nil
function Relationships.parse_result(line)
    if type(line) ~= "string" then return nil end
    local lo, hi, model, sat, fin, tog, early, auto, forced, secs, story, scene = string.match(line,
        "^hotcoffee person (%x+) (%x+) (%x+) sat (%d+) fin (%d+) tog ([01]) early ([01]) auto ([01]) forced ([01]) secs (%d+) story (%S+) scene (.+)$")
    if not lo then return nil end
    return { lo = lo, hi = hi, model = string.upper(model), sat = math.clamp(tonumber(sat) :: number, 0, 100), fin = tonumber(fin),
        tog = tog == "1", early = early == "1", auto = auto == "1", forced = forced == "1", secs = tonumber(secs),
        story = if story == "Jason" or story == "Lucia" then story else nil, scene = scene }
end

-- The band of a satisfaction (the card's and the score card's words)
function Relationships.band(sat)
    return if sat >= 75 then "loved it" elseif sat >= 50 then "satisfied" elseif sat >= 25 then "so-so" else "disappointed"
end

local function round(x)
    return if x >= 0 then math.floor(x + 0.5) else -math.floor(-x + 0.5)
end

-- 1.5 on a card, pure (no save): history scenes +1, satisfied +1 at 50 or more, lastQuality, the position done;
-- Affection + (sat - 50) / 10 only with Auto play off and no forced finish (the bond's rule); Mood + (sat - 50) / 5;
-- Trust +2 for a Together. -> what changed, as words
function Relationships.apply_result(record, r, clock, rules)
    rules = rules or RULES
    local h = record.history
    h.scenes += 1
    if r.sat >= 50 then h.satisfied += 1 end
    h.lastQuality = r.sat
    if type(r.scene) == "string" and r.scene ~= "" and r.scene ~= "?" then h.positions[r.scene] = true end
    local out = { string.format("satisfaction %d (%s)", r.sat, Relationships.band(r.sat)) }
    if not r.auto and not r.forced then
        local before = record.score
        People.addScore(record, round((r.sat - 50) / 10), rules)
        table.insert(out, string.format("affection %+d", record.score - before))
    else
        table.insert(out, "affection unchanged (" .. (if r.forced then "a forced finish" else "Auto play") .. ")")
    end
    local mood = round((r.sat - 50) / 5)
    People.addMood(record, mood, clock, rules)
    table.insert(out, string.format("mood %+d", mood))
    if r.tog then
        local before = record.trust or 0
        People.addTrust(record, 2, rules)
        table.insert(out, string.format("trust %+d (together)", (record.trust or 0) - before))
    end
    table.insert(out, string.format("scenes %d, satisfied %d", h.scenes, h.satisfied))
    return table.concat(out, ", ")
end

-- Her card found or made as a contact's is (a profile person by model, the story partner by name, a stranger of this
-- session by handle), 1.5 applied and saved. A story partner's result is marked: the bond line that follows it (sent
-- at 50 or more) is then not counted again. -> the contact and a line for the log, or nil
function Relationships:scene_result(myModel, r)
    if not myModel or not r then return nil end
    local c = self:contact(myModel, { lo = r.lo, hi = r.hi, model = r.model, story = r.story, sex = "a partner", metres = 0 })
    local said = Relationships.apply_result(c.record, r, People.clock(), RULES)
    People.emit("scene", c.record, { name = c.name, auto = r.auto, satisfaction = r.sat, scene = r.scene })
    if r.story then
        self.resultTaken = self.resultTaken or {}
        self.resultTaken[r.story] = true
    end
    self:save()
    return c, string.format("%s after %s: %s", c.name, r.scene, said)
end

-- The bond line of a story partner whose result was already counted this scene (split meters): true once
function Relationships:takeResult(name)
    if self.resultTaken and self.resultTaken[name] then
        self.resultTaken[name] = nil
        return true
    end
    return false
end

function Relationships:romance(contact)
    if contact.record.score < RULES.date then return Lines.text("people.date.low") end
    contact.record.romance = not contact.record.romance
    self:save()
    return Lines.text(if contact.record.romance then "people.date.yes" else "people.date.friends")
end

local function tagged(profile, tag)
    for _, t in ipairs(profile and profile.tags or {}) do
        if t == tag then return true end
    end
    return false
end

-- The yes/no ladder, pure (Trust and Mood are not read: people framework v1 changes no answer). answered: the core answered.
-- -> yes, the reason (a line of config/lines/en.ini), its key (a caller tells the plain "Yes." by its key, not its text)
function Relationships.verdict(contact, gone, adult, optionOn, answered)
    local function said(yes, key, vars) return yes, Lines.text(key, nil, vars), key end
    if gone then
        return said(false, "people.ask.gone")
    elseif not adult then
        return said(false, if answered then "people.ask.notadult" else "people.ask.noanswer")
    elseif contact.story then
        return said(true, "people.ask.story", { name = contact.story })
    elseif not optionOn then
        return said(true, "people.ask.yes")
    elseif contact.record.paid then   -- paid for this asking (an escort, a dancer, a street pickup)
        return said(true, "people.ask.paid")
    elseif tagged(contact.profile, "escort") or tagged(contact.profile, "dancer") then
        return said(false, "people.ask.expects", { price = "$" .. tostring(contact.profile.price or 0) })
    elseif contact.record.score >= RULES.scene then
        return said(true, "people.ask.likes")
    end
    return said(false, "people.ask.stranger")
end

-- done(yes, reason). The core's adult check first (gone, adult, how far), then the option "People can say no"
-- (`hcconsent`): off (the default), nobody says no (an adult within reach answers "Yes."); on, the trust rule decides
-- (story characters, paid escorts and dancers, the score). No answer about the option counts as on.
function Relationships:may_scene(contact, done)
    People.emit("asked", contact.record, { name = contact.name })
    local askedDone = done
    done = function(yes, reason, key)
        People.emit("answered", contact.record, { name = contact.name, yes = yes, reason = reason })
        askedDone(yes, reason, key)
    end
    Bridge.run(string.format("adultcheck ped %s %s", contact.lo, contact.hi), function(lines)
        local gone, adult, metres = false, false, nil   -- "gone", or "adult 0|1 (model X, sex)[, N m]"
        for _, line in ipairs(lines or {}) do
            if string.match(line, "^adultcheck ped %x+ %x+: gone") then gone = true end
            local a, rest = string.match(line, "^adultcheck ped %x+ %x+: adult (%d) (.*)$")
            if a then
                adult = a == "1"
                local m = string.match(rest, ", ([%d.]+) m$")
                metres = m and tonumber(m)
            end
        end
        Bridge.run("hcconsent", function(optionLines)
            local optionOn = true
            for _, line in ipairs(optionLines or {}) do
                if string.match(line, "^hcconsent: off") then optionOn = false end
            end
            local yes, reason, key = Relationships.verdict(contact, gone, adult, optionOn, lines ~= nil)
            if yes and not (metres and metres <= RULES.near) then   -- a yes counts only near the player (how far: the core)
                yes, reason, key = false, Lines.text("people.ask.far"), "people.ask.far"
            end
            if yes and not optionOn and not contact.story then
                Bridge.run("log relationships: " .. tostring(contact.name) .. " says yes: the option People can say no is off")
            end
            if yes then
                Bridge.run(string.format("partner agree %s %s %d", contact.lo, contact.hi, RULES.agree_minutes))
                Bridge.run(string.format("select id %s %s", contact.lo, contact.hi))
            end
            done(yes, reason, key)
        end)
    end)
end

-- The companion (#8's "Ask for help"): someone who follows the player, in the player's group.
function Relationships:stopFollowing()
    local current = self.follow
    self.follow = nil
    if current and current.owned then
        pcall(Helpers.set_ped_never_leaves_group, current.ped, false)
        if Helpers.get_ped_group_index(current.ped) == current.group then
            Perf.ncall("PED::REMOVE_PED_FROM_GROUP", "h->", current.ped)
        end
    end
end

function Relationships:companion(contact, me)
    local ped = Relationships.handle(contact.lo, contact.hi)
    if self.follow and self.follow.ped == ped then
        local owned = self.follow.owned
        self:stopFollowing()
        return Lines.text(if owned then "people.along.back" else "people.along.stays")
    end
    if contact.record.score < RULES.companion then return Lines.text("people.along.low") end
    local group = Helpers.get_ped_group_index(me)
    if not group then return Lines.text("people.along.nogroup") end
    local existing = Helpers.get_ped_group_index(ped)
    self:stopFollowing()
    if existing ~= group then
        if not Helpers.set_ped_as_group_member(ped, group) then return Lines.text("people.along.failed") end
        Helpers.set_ped_never_leaves_group(ped, true)
    end
    self.follow = { ped = ped, group = group, owned = existing ~= group }
    return Lines.text("people.along.yes")
end

-- Is this contact the one coming along now?
function Relationships:following(contact)
    return self.follow ~= nil and self.follow.ped == Relationships.handle(contact.lo, contact.hi)
end

-- Every tick: a companion who left the group is let go; not one kept (Order 28, hotcofvie_keep.luau: she is joined
-- again instead)
function Relationships:tick(kept)
    local current = self.follow
    if current and not kept and Helpers.get_ped_group_index(current.ped) ~= current.group then self:stopFollowing() end
end

return Relationships
