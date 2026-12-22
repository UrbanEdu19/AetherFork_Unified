-- A meetup with someone from the phone apps (Palmline: dates; Night Market: escorts), rebuilt from Encrypted's pull
-- request #8 (hotcofvie_phone.luau: startMeeting, updateMeeting, joinMeeting, finishMeeting, its places to meet, the
-- texts and the phone contact) on the bridge, the people data, money, relationships and the lead.
--
-- One meetup at a time, in free roam only (not in a mission). Its phases:
--   booked    a profile and a place were chosen (the blip and the route come on the next tick)
--   travel    the player goes there; on foot, the phone put away, within 30 m: she is asked for
--   spawning  VISE's npc_director makes her 2.2 m in front of the player, else round him (hotcofvie_place.luau: one
--             the game made elsewhere, more than 4 m across or 1.2 m up or down, on a ledge or under an overhang, is
--             removed and the next point tried, up to six). Stock VISE 0.5.0 can take a ped that already stood nearer
--             than the spawn point for her: the people near (the core's `nearby`) are noted before, one of them is
--             refused (left alone) and the next point tried; none left: the meetup ends with a plain line
--   waiting   the core's adult check on her (`adultcheck ped`; fail closed: no answer is a no); refused: she is
--             deleted and the meetup ends. Passed: she comes to the player (hotcofvie_lead.luau)
--   joined    she is with the player (2 m): a Night Market escort is charged now (Money.charge, confirmed; not
--             confirmed: she leaves, nothing is owed); her profile's body items go on (`bodydetails profile`, the
--             core's adult and sex checks); she becomes a contact in relationships (her profile) and on
--             the phone; she follows the player (not while a scene plays); Chat, Spend time together, Ask (paid set for
--             an escort's asking only, as the club does), a scene (`hotcoffee pick floor`)
--   ended     sent home or cancelled: she walks off and is removed once off the screen, or after 60 s
--
--   Meet.new(rel, data, log)        rel: relationships; data: the people data; log(text): the mod's log
--   meet:places(profile)            where to meet: her home, Jason's place, here, the map pin, the venues
--   meet:book(profile, place, app)  -> ok, message (app: "palmline" | "market")
--   meet:cancel() / meet:sendHome() -> message
--   meet:talk(long), meet:ask(done), meet:scene(done)
--   meet:tick(now, myModel, dt)     from vise.on_tick (natives; npc_director's and the blips' ticks too)
--   meet:script(text)               hotcofvie.script "hotcoffee started|ended ..." (the lead waits out a scene)
--   meet:startTest(list)            `script apps test` (the battery): book each { app, profile } "here", one after the
--                                   other: made, the adult check passed, joined (an escort's charge confirmed, and given
--                                   back after), sent home, removed; one line each: "apps test: <app>: ok|failed|not tried"
--   meet:close()                    the script stops: she is removed
local Bridge = require("hotcofvie_bridge")
local Lines = require("hotcofvie_lines")   -- (1.3.3) what people say (config/lines/en.ini, from the core)
local Money = require("hotcofvie_money")
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on
local Relationships = require("hotcofvie_relationships")
local Lead = require("hotcofvie_lead")
local Hold = require("hotcofvie_hold")   -- a person's model outfit held before the mod changes her look
local Keep = require("hotcofvie_keep")   -- companions that stay (Order 28)
local CATCH_UP = 10   -- m: with her kept in the player's group, our own follow only past this (the group follows nearer)
local SCENE_STILL = 20   -- s after a scene's end: she stays out of the group (nothing of ours moves her then)
local GameUI = require("game_ui")
local Nav = require("world_nav")
local Helpers = require("vise_helpers")
local Place = require("hotcofvie_place")
local Made = require("hotcofvie_made")   -- (1.3.3) the made people: make, adult check, hold, let go, remove

local Meet = {}
Meet.__index = Meet

local NEAR_SPOT = 30        -- m: from here on she is asked for (#8)
local JOIN_AT = 2.0         -- m: with the player
local GONE_AFTER = 60       -- s: removed at the latest after she was sent home
local WAIT_LONGEST = 45     -- s: from the spawn to joining
local LEFT_FAR = 80         -- m: joined, and this far from the player ...
local LEFT_FOR = 30         -- s: ... this long: she leaves ("left behind")
local TEST_GONE = 10        -- s: `apps test` does not wait the full minute for her to walk off
local TEST_LONGEST = 120    -- s: one app's part of `apps test` (the profile builds one style at a time)
-- (2026-12-14, the lead) No build on a person before her own look has settled: a person just made is still getting her
-- look from the game, and what is put on her in her first second or two is overwritten when it lands (the profiles'
-- body details were refused or reset at noon for that, not for the models). Her profile's body details wait for three
-- reads of her look (`lookitems`) SETTLE_EVERY s apart that are the same, and for her to be SETTLE_AGE s old; at most
-- SETTLE_LONGEST s after she was made (then they go on anyway, and the line says so).
-- (the release check, 2026-12-14 19:06: Pricilla Pace, three same reads at 3.4 s old, her look changed once more after
-- that and took the profile with it; surveyed at 8 s old the same model held everything: so 6 s old and four reads)
local SETTLE_EVERY = 0.5
local SETTLE_SAME = 4
local SETTLE_AGE = 6
local SETTLE_LONGEST = 14

local function native(name, signature, ...)
    local ok, value = Perf.ncall(name, signature, ...)
    if ok then return value end
    return nil
end

local function alive(ped)
    return type(ped) == "string" and native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) == true
        and native("ENTITY::IS_ENTITY_DEAD", "h->b", ped) == false
end

local function tagged(profile, tag)
    for _, t in ipairs(profile and profile.tags or {}) do
        if t == tag then return true end
    end
    return false
end

local function dollars(amount)
    local s = tostring(math.floor(amount or 0))
    local out = s:reverse():gsub("(%d%d%d)", "%1,"):reverse()
    return "$" .. out:gsub("^,", "")
end

function Meet.new(rel, data, log)
    return setmetatable({
        rel = rel, data = data, log = log or function(_) end,
        made = Made.owner("meet", log),   -- (1.3.3) her making, the adult check of her, her walk off and removal
        map = Nav.BlipTracker.new(),
        meeting = nil, message = "", later = {}, contacts = {}, texts = {},
        now = 0, me = nil, myModel = nil, sceneOn = false, onCall = nil,
    }, Meet)
end

-- The player's word on the pages, and a text from her on the phone
function Meet:say(text)
    self.message = text
end

function Meet:text(profile, body)
    local previous = self.texts[profile.id]
    if previous then pcall(GameUI.phone.remove, "message", previous) end
    local ok, id = pcall(GameUI.phone.message, { conversation = profile.name, sender = profile.name, body = body })
    self.texts[profile.id] = if ok and type(id) == "number" then id else nil
    self.message = profile.name .. ": " .. body
end

-- Where to meet a profile (#8's choices): her home spot, Jason's place, here, the map pin, the venues
function Meet:places(profile)
    local out = {}
    local home = profile.home and self.data.spots[profile.home]
    if home then table.insert(out, { name = profile.home, spot = home }) end
    if self.data.jason_place then table.insert(out, { name = self.data.jason_place.name, spot = self.data.jason_place.spot }) end
    table.insert(out, { name = "here", here = true })
    table.insert(out, { name = "your map pin", pin = true })
    for _, v in ipairs(self.data.venues or {}) do table.insert(out, { name = v.name, spot = v.spot, venue = true }) end
    return out
end

local function inMission()
    local g = vise.gameui
    return g ~= nil and g.available() and type(g.mission_flag) == "function" and g.mission_flag() == true
end

function Meet:book(profile, place, app, opts)
    if self.meeting then return false, Lines.text("meet.book.busy") end
    if inMission() then return false, Lines.text("meet.book.mission") end
    local price = if app == "market" then (profile.price or 0) else 0
    if price > 0 then
        local balance = Money.balance()
        if balance == nil then return false, Lines.text("wallet.unread") end
        if balance < price then return false, Lines.text("meet.book.short", nil, { price = dollars(price) }) end
    end
    local spot = place.spot
    if place.pin then
        local pinned, x, y, z = Helpers.get_waypoint_coords()
        if not pinned or type(x) ~= "number" then return false, Lines.text("meet.book.waypoint") end
        spot = { x, y, z }
    end
    self.meeting = { profile = profile, place = place, spot = spot, app = app, price = price, phase = "booked",
        tries = 0, paid = 0, bookedAt = self.now, noBody = type(opts) == "table" and opts.noBody == true }
    self.log(string.format("meet: %s booked (%s) at %s", profile.name, app, place.name))
    self:text(profile, if place.here then Lines.text("meet.text.coming")
        else Lines.text("meet.text.see", nil, { name = place.name }))
    return true, self.message
end

-- The meetup ends; she (if made) is left to walk off and be removed
function Meet:finish(why)
    local m = self.meeting
    if not m then return end
    if m.keep then m.keep:stop(); m.keep = nil end   -- her groups and events as they were (Order 28)
    if m.lead then m.lead:stop(true) end
    self.map:cleanup()
    if m.ped and alive(m.ped) and m.phase ~= "ended" and m.made then
        m.phase = "ended"
        -- (1.3.3) let go through the made people: she walks off now, removed once out of sight or after the time below
        -- (noBody: a survey's person); (Order 25) in his car out of it first (the core's `ride out`, asked every 5 s:
        -- the core waits out a scene's 20 s), never removed from it; the meetup stays on until she is removed
        local made = m.made
        Bridge.run(string.format("voiceline bye %s %s leaving", made.lo, made.hi))   -- (1.3.3) her voice, when it has the line
        self.made:letGo(m.made, self.now, { goneAfter = if self.test or m.noBody then TEST_GONE else GONE_AFTER, car = true,
            whileInCar = function(rec, now)
                if now >= (m.outAt or 0) then
                    m.outAt = now + 5
                    Bridge.run(string.format("ride %s %s out", rec.lo, rec.hi))
                end
            end,
            onGone = function(_, how)
                self.log(string.format("meet: %s removed (%s)", m.profile.name, tostring(how)))
                if self.meeting == m then self.meeting = nil end
            end })
        self.log(string.format("meet: %s leaves (%s)", m.profile.name, why))
    else
        if m.made then self.made:remove(m.made, nil, true) end
        self.meeting = nil
        self.log(string.format("meet: %s: the meetup ended (%s)", m.profile.name, why))
    end
    self.lastEnd = why
end

function Meet:cancel()
    local m = self.meeting
    if not m then return "No meetup is on." end
    if m.phase == "joined" then return self:sendHome() end
    self:finish("cancelled")
    self:say(Lines.text("meet.cancelled", nil, { name = m.profile.name }))
    return self.message
end

function Meet:sendHome()
    local m = self.meeting
    if not m then return "No meetup is on." end
    self:finish("sent home")
    self:text(m.profile, Lines.text("meet.text.bye"))
    return self.message
end

-- 2 m in front of the player, or where the player stands (#8's)
function Meet:spawnSpot(me)
    local okP, x, y, z = Nav.player_coords()
    local ok, px, py, pz = Perf.ncall("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", me, 0.0, 2.2, 0.0)
    if ok and type(pz) == "number" and okP and math.sqrt((px - x) ^ 2 + (py - y) ^ 2 + (pz - z) ^ 2) <= 4 then
        return px, py, pz
    end
    return x, y, z
end

function Meet:spawn()
    local m = self.meeting
    m.phase = "spawning"
    m.tries += 1
    Bridge.run("quiet nearby 40", function(lines)   -- who stood here before she was asked for
        local before = {}
        for _, line in ipairs(lines or {}) do
            local near = Relationships.parse_nearby(line)
            if near then before[near.lo .. near.hi] = true end
        end
        table.insert(self.later, function()
            if self.meeting ~= m or not self.me then return end
            -- 2.2 m in front of the player first, then round him (hotcofvie_place.luau: one the game made elsewhere, on a
            -- ledge or under an overhang, is removed and the next point tried); none: where the player stands, as before
            -- in a car: beside it, the passenger's side first, then the driver's, then behind (3 m: clear of its body)
            local inCar = native("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", self.me, false) == true
            local points = if inCar then Place.around(self.me, 3.0, false,
                    { { 1, 0 }, { -1, 0 }, { 0.71, -0.71 }, { -0.71, -0.71 }, { 0.71, 0.71 }, { -0.71, 0.71 } })
                else Place.around(self.me, 2.2, false)
            if #points == 0 then
                local x, y, z = self:spawnSpot(self.me)
                points = { { x, y, z } }
            end
            local inside = native("INTERIOR::GET_INTERIOR_FROM_ENTITY", "h->i32", self.me) or 0
            self.log(string.format("meet: asking for %s (%s) at %.1f %.1f %.1f", m.profile.name, m.profile.model,
                points[1][1], points[1][2], points[1][3]))
            -- (1.3.3) made through the made people: the core's adult check of her before she is the meetup's (fail closed)
            self.made:make({ model = m.profile.model, mission_entity = true, snap_ground = inside == 0,
                behavior = "none", timeout_ms = 12000, search_radius = 7.0 }, points, before, "meet", function(mrec, why)
                if self.meeting ~= m then
                    if mrec then self.made:remove(mrec, nil, true) end
                    return
                end
                if not mrec then
                    if why == "refused by the adult check" then
                        self.log(string.format("meet: %s refused by the adult check", m.profile.name))
                        self:finish("the adult check refused her")
                        self:say(Lines.text("meet.cannot", nil, { name = m.profile.name }))
                    else
                        self.log("meet: " .. m.profile.name .. " was not made: " .. tostring(why))
                        self:finish("she was not made")
                        self:say(Lines.text("meet.notmade", nil, { name = m.profile.name }))
                    end
                    return
                end
                m.ped, m.lo, m.hi, m.madeAt, m.made = mrec.ped, mrec.lo, mrec.hi, self.now, mrec
                for _, line in ipairs(mrec.answer or {}) do   -- the core's word for her sex
                    m.sex = string.match(line, "^adultcheck ped %x+ %x+: adult %d %(model %x+, (%a+)%)") or m.sex
                end
                m.phase = "waiting"
                m.waitUntil = self.now + WAIT_LONGEST
                self:passed(m)
            end)
        end)
    end)
end

-- She passed the adult check (the made people asked the core of her before handing her over): on the scripts' tick
function Meet:passed(m)
    -- her model's outfit held before anything of ours changes her look (hotcofvie_hold.luau)
    Hold.ped(m.ped, m.lo, m.hi, "a meetup", self.now, self.log)
    local lead, why = Lead.start(m.ped, self.me, self.now)
    if not lead then
        self:finish("she could not walk to the player: " .. tostring(why))
        return
    end
    m.lead = lead
    self.map:cleanup()
    self.log(string.format("meet: %s (%s %s) passed the adult check; she comes to the player", m.profile.name, m.lo, m.hi))
end

function Meet:join()
    local m = self.meeting
    if m.price > 0 then
        if not Money.charge(m.price, tostring(self.data.market_name or "Night Market") .. ": " .. m.profile.name) then
            self.log("meet: " .. m.profile.name .. ": the payment was not confirmed: she leaves, nothing owed")
            self:say(Lines.text("meet.pay.failed", nil, { name = m.profile.name }))
            self:finish("not paid")
            return
        end
        m.paid = m.price
    end
    m.phase = "joined"
    m.ride = Lead.ride(m.ped, m.lo, m.hi, self.log)   -- (Order 25 2b) into his car with him and out again
    -- (Order 28) she stays: the ally group, events blocked, the player's group, all again every 2 s (one we made)
    local keep, why = Keep.start(m.ped, m.profile.name, true, self.me, self.now, self.log)
    m.keep = keep
    if not keep then self.log(string.format("meet: %s is not kept in the player's group (%s): she follows as before", m.profile.name, why)) end
    local model32 = string.upper(string.sub(m.profile.model, -8))
    m.contact = self.rel:contact(self.myModel or "?", { lo = m.lo, hi = m.hi, metres = 0, sex = m.sex or "unknown", model = model32 })
    if not self.contacts[m.profile.id] then
        local profile = m.profile
        local ok, id = pcall(GameUI.phone.contact, { name = profile.name, subtitle = if m.app == "market" then tostring(self.data.market_name or "Night Market") else "Palmline",
            on_call = function() if self.onCall then self.onCall(profile) end end })
        if ok and type(id) == "number" then self.contacts[profile.id] = id end
    end
    self.log(string.format("meet: %s joined the player%s", m.profile.name, if m.paid > 0 then ", " .. dollars(m.paid) .. " paid (confirmed)" else ""))
    -- her profile's body items (the people data's `body`, #8's body profiles): the core puts them on through its adult and
    -- sex checks, one style a build, and an undress keeps them (they are body items); not on a model in `no_profile`
    local noProfile = (self.data.no_profile or {})[model32]
    if noProfile and not m.noBody and type(m.profile.body) == "table" and #m.profile.body > 0 then
        -- (2026-12-14, the lead) a build of ours costs her model her own items: none at a meetup
        self.log(string.format("meet: %s: her profile's body details left off: model %s: %s", m.profile.name, model32, noProfile))
    elseif not m.noBody and type(m.profile.body) == "table" and #m.profile.body > 0 then   -- noBody: `meet make` (a survey)
        m.bodyWanted = true   -- asked once her own look has settled (bodySettleTick)
        m.settle = { last = nil, same = 0, reads = 0, at = self.now, asking = false }
    end
    self:text(m.profile, if m.paid > 0 then Lines.text("meet.text.withpaid", nil, { price = dollars(m.paid) }) else Lines.text("meet.text.with"))
    if m.contact then Bridge.run(string.format("voiceline greet_friendly %s %s arrival", m.contact.lo, m.contact.hi)) end   -- (1.3.3) her voice
end

-- Her profile's body details, once her own look has settled (SETTLE_*): `quiet lookitems` for the count and hash of her
-- items, every SETTLE_EVERY s; then the core puts them on through its adult and sex checks, in one look rebuild
function Meet:bodySettleTick(m)
    local st = m.settle
    if not st or st.asking or self.now < st.at then return end
    st.asking = true
    Bridge.run(string.format("quiet lookitems %s %s", m.lo, m.hi), function(lines)
        local hash = nil
        for _, l in ipairs(lines or {}) do hash = string.match(l, "^lookitems %x+ %x+: %d+ items, hash (%x+)") or hash end
        table.insert(self.later, function()
            if self.meeting ~= m or m.settle ~= st then return end
            st.asking, st.reads = false, st.reads + 1
            if hash and hash == st.last then st.same += 1 else st.last, st.same = hash, (if hash then 1 else 0) end
            local age = self.now - (m.madeAt or self.now)
            local settled = st.same >= SETTLE_SAME and age >= SETTLE_AGE
            if not settled and age < SETTLE_LONGEST then
                st.at = self.now + SETTLE_EVERY
                return
            end
            m.settle = nil
            self.log(string.format("meet: %s's own look %s %.1f s after she was made (%d reads): her profile's body details",
                m.profile.name, if settled then "settled" else "still changing", age, st.reads))
            self:askBody(m)
        end)
    end)
end

-- (Order 27) Her tone's parts (the people data's tones) once every source model's outfit is held and loaded
-- (hotcofvie_hold.luau: the parts' records loaded), else her profile's own body details; one line says which
local SOURCE_LONGEST = 10   -- s: the sources loaded by then, else her own

-- The tone's vulva (2026-12-15, the lead's look): taken with all three of its source model's outfit loaded, the core's
-- content tag on while it is built and worn (core_body_details.inl tag::), and the plain type (2B55A578 held on Valeria;
-- 2026-12-14 it was refused with the tag off and the type C152FDC0). Only a tone the data marks `proven` (seen held in
-- the game: olive, deep brown, fair) gets its vulva; light and tan keep her own (review 2026-12-15: tan names one with no
-- type but was never seen held).
local function toneBody(own, tone)
    local vulva = tone.proven and tone.vulva or own[3]
    return { tone.nipples or own[1], own[2], vulva }
end

function Meet:askBody(m)
    local body = m.profile.body
    local tone = m.profile.tone and (self.data.tones or {})[m.profile.tone]
    if tone then
        m.sourceSince = m.sourceSince or self.now
        local waiting, failed = false, nil
        for _, model in ipairs(tone.sources or {}) do
            local state = Hold.source(model, (self.data.source_outfits or {})[model], m.lo .. " " .. m.hi, m.ped,
                "her tone, " .. m.profile.tone, self.now, self.log)
            if state == "loading" then waiting = true elseif state ~= "loaded" then failed = model .. " " .. state end
        end
        if waiting and not failed and self.now - m.sourceSince < SOURCE_LONGEST then
            table.insert(self.later, function() if self.meeting == m and m.ped and alive(m.ped) then self:askBody(m) end end)
            return
        end
        if not waiting and not failed then
            body = toneBody(m.profile.body, tone)
            self.log(string.format("meet: %s: her tone's parts (%s, its sources loaded): %s", m.profile.name, m.profile.tone,
                table.concat(body, " ")))
        else
            self.log(string.format("meet: %s: her own body details (her tone's source %s)", m.profile.name,
                failed or string.format("not loaded in %d s", SOURCE_LONGEST)))
        end
    end
    m.bodyAsked = true   -- the core's last word comes as the event "bodydetails profile <lo> <hi> held N of M"
    Bridge.run(string.format("bodydetails profile %s %s %s", m.lo, m.hi, table.concat(body, " ")), function(lines)
        for _, l in ipairs(lines or {}) do
            if string.match(l, "^bodydetails profile: %x+ %x+: put on ") then m.bodyOn = true end
        end
    end)
end

function Meet:talk(long)
    local m = self.meeting
    if not m or m.phase ~= "joined" or not m.contact then return Lines.text("meet.notwith") end
    self.message = self.rel:talk(m.contact, self.now, long)
    return self.message
end

-- may_scene for her: an escort counts as paid for this asking only (the core's `partner agree` holds the yes)
function Meet:ask(done)
    local m = self.meeting
    if not m or m.phase ~= "joined" or not m.contact then
        done(false, Lines.text("meet.notwith"))
        return
    end
    local c = m.contact
    if m.paid > 0 then c.record.paid = true end
    self.rel:may_scene(c, function(yes, reason, key)
        c.record.paid = false
        m.agreed = yes
        self.message = if key == "people.ask.yes" then reason else Lines.text(if yes then "people.answer.yes" else "people.answer.no") .. " " .. reason
        done(yes, reason)
    end)
end

function Meet:scene(done)
    local m = self.meeting
    if not m or not m.agreed then
        done(false, Lines.text("meet.askfirst"))
        return
    end
    Bridge.run("lines partner made " .. m.profile.name)   -- (1.3.3) the scene's captions in her words, with her name
    Bridge.runStart("hotcoffee pick floor", function(name)   -- (1.3.3) it may get ready first
        self.message = if name then Lines.text("meet.scene.started", nil, { name = name }) else Lines.text("meet.scene.failed")
        done(name ~= nil, self.message)
    end)
end

function Meet:script(text)
    local lo, hi, held, of, why = string.match(text, "^bodydetails profile (%x+) (%x+) held (%d+) of (%d+):? ?(.*)$")
    if lo then   -- her profile's body details, checked by the core (1.5 s after; 3 s when her look reset and was put back)
        local m = self.meeting
        if m and m.lo and string.upper(m.lo) == lo and string.upper(m.hi) == hi then
            m.bodyHeld = { tonumber(held), tonumber(of), why }
        end
        return
    end
    if string.match(text, "^hotcoffee started ") then
        self.sceneOn = true
    elseif string.match(text, "^hotcoffee ended ") then
        self.sceneOn = false
        self.sceneEndedAt = self.now
    end
end

function Meet:tick(now, myModel, dt)
    self.now, self.myModel = now, myModel
    self.map:tick()
    local later = self.later
    self.later = {}
    for _, run in ipairs(later) do
        local ok, err = pcall(run)
        if not ok then vise.log("Hot CofVIe meet: " .. tostring(err)) end
    end
    if self.test and now >= (self.testAt or 0) then
        self.testAt = now + 0.25
        local ok, err = pcall(self.testTick, self)
        if not ok then
            vise.log("Hot CofVIe meet test: " .. tostring(err))
            self.test = nil
        end
    end
    local m = self.meeting
    if not m then return end
    if now < (self.stepAt or 0) then return end
    self.stepAt = now + 0.25
    local me = native("PLAYER::PLAYER_PED_ID", "->h")
    self.me = me
    if not me then return end
    if inMission() and m.phase ~= "ended" then
        self:finish("a mission started")
        self:say(Lines.text("meet.off.mission"))
        return
    end
    local g = vise.gameui
    local onPhone = g ~= nil and g.available() and g.phone.is_open() == true
    local onFoot = native("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", me, false) == false
    if m.phase == "booked" then
        m.phase = "travel"
        if m.spot then
            self.map:add_coord_blip(m.spot[1], m.spot[2], m.spot[3])
            local ok, x, y = Nav.player_coords()
            if ok and math.sqrt((x - m.spot[1]) ^ 2 + (y - m.spot[2]) ^ 2) > NEAR_SPOT then
                self.map:set_waypoint(m.spot[1], m.spot[2], m.spot[3])
            end
        end
    elseif m.phase == "travel" then
        local ok, x, y = Nav.player_coords()
        local near = m.place.here or (ok and m.spot and math.sqrt((x - m.spot[1]) ^ 2 + (y - m.spot[2]) ^ 2) <= NEAR_SPOT)
        -- (2026-12-14, the owner's own try: he booked from the driver's seat and nobody came) also while he sits in a
        -- car that stands: she is made beside it, comes to him and rides along (the lead's 2b)
        local standing = not onFoot and (native("ENTITY::GET_ENTITY_SPEED", "h->f32", me) or 99) < 1.0
        if near and (onFoot or standing) and not onPhone then self:spawn() end
    elseif m.phase == "waiting" then
        if not alive(m.ped) then
            self:finish("she is gone")
        elseif m.lead then
            if now > m.waitUntil then
                self:finish("she did not reach the player")
                self:say(Lines.text("meet.unreachable", nil, { name = m.profile.name }))
            elseif m.lead:distance() <= JOIN_AT then
                self:join()
            else
                m.lead:tick(now)
            end
        end
    elseif m.phase == "joined" then
        if m.settle then self:bodySettleTick(m) end
        local far = if m.lead then m.lead:distance() else 0
        if far > LEFT_FAR then m.farSince = m.farSince or now else m.farSince = nil end
        -- (Order 25 2b) she rides along in his car: the follow waits meanwhile
        local riding = m.ride ~= nil and alive(m.ped) and m.ride:tick(now, me, self.sceneOn)
        local held = self.sceneOn or (self.sceneEndedAt ~= nil and now - self.sceneEndedAt < SCENE_STILL)
        if m.keep then m.keep:tick(now, me, held) end
        if not alive(m.ped) then
            self:finish("she is gone")
        elseif m.farSince and now - m.farSince > LEFT_FOR then   -- not led across the map behind a car
            self:finish("left behind")
            self:say(Lines.text("meet.lefthome", nil, { name = m.profile.name }))
        elseif m.lead and not self.sceneOn and not riding and (not m.keep or far > CATCH_UP) then
            m.lead:tick(now)   -- she keeps near the player (not while a scene holds her; kept: only to catch up)
        end
    elseif m.phase == "ended" then
        -- (1.3.3) the made people walk her off and remove her (Meet:finish's letGo); the meetup ends when she is removed
        if not m.made then self.meeting = nil end
    end
end

-- `script apps test` (the battery): each { app, profile } booked "here" in turn, followed through its phases
function Meet:startTest(list)
    if self.test then return end
    if self.meeting then self:finish("the test") end
    self.test = { list = list, i = 0, notes = {} }
    self:testNext()
end

function Meet:testNext()
    local t = self.test
    t.i += 1
    local entry = t.list[t.i]
    if not entry then
        self.test = nil
        return
    end
    if not entry.profile then
        self.log("apps test: " .. entry.app .. ": not tried: nobody in the app (the people not loaded, or refused)")
        self:testNext()
        return
    end
    t.app, t.profile, t.t0, t.seen, t.paid = entry.app, entry.profile, self.now, {}, 0
    t.made, t.checked, t.joined, t.sentHome, t.homeAt, t.body = false, false, false, false, nil, false   -- each app from the start
    local ok, words = self:book(entry.profile, { name = "here", here = true }, entry.app)
    if not ok then
        self.log("apps test: " .. entry.app .. ": not tried: " .. words)
        self:testNext()
    end
end

function Meet:testEnd(result, why)
    local t = self.test
    local back = true
    if t.paid > 0 then back = Money.give(t.paid, "the apps test") end
    local steps = table.concat(t.seen, ", ")
    self.log(string.format("apps test: %s: %s: %s: %s%s", t.app, result, t.profile.name, if why then why .. "; " else "",
        steps .. (if t.paid > 0 then "; " .. dollars(t.paid) .. (if back then " given back" else " NOT given back") else "")))
    if self.meeting then self:finish("the test ended") end
    self:testNext()
end

function Meet:testTick()
    local t = self.test
    if not t or not t.app then return end
    local m = self.meeting
    local function seen(word)
        for _, w in ipairs(t.seen) do if w == word then return end end
        table.insert(t.seen, word)
    end
    if self.now - t.t0 > TEST_LONGEST then
        self:testEnd("failed", "timed out")
        return
    end
    if not m then
        if t.sentHome then
            seen("removed (" .. tostring(self.lastEnd) .. ")")
            t.sentHome = false
            local priced = (t.profile.price or 0) > 0 and t.app == "market"
            if t.made and t.checked and t.joined and (not priced or t.paid > 0) then
                self:testEnd("ok")
            else
                self:testEnd("failed", "not every step was seen")
            end
        elseif #t.seen == 0 or not t.made then
            self:testEnd("not tried", "nobody could be made: " .. tostring(self.lastEnd))
        else
            self:testEnd("failed", "the meetup ended: " .. tostring(self.lastEnd))
        end
        return
    end
    if m.ped and not t.made then t.made = true; seen("made") end
    if m.lead and not t.checked then t.checked = true; seen("the adult check passed") end
    if m.phase == "joined" and not t.joined then
        t.joined, t.paid, t.joinedAt = true, m.paid, self.now
        seen(if m.paid > 0 then "joined, " .. dollars(m.paid) .. " charged (confirmed)" else "joined")
        -- her profile's body details first: her look's settle (up to 12 s from her making) and the core's last word
        -- the settle (up to 14 s), then one build per style (each read up to 7.5 s), a put-back read back up to 6 s
        t.homeAt = self.now + (if m.bodyWanted then 45 else 2.5)
    end
    if m.bodyHeld and not t.body then
        t.body = true
        local n, of, why = m.bodyHeld[1], m.bodyHeld[2], m.bodyHeld[3]
        local said = if n == 0 then string.format("her profile's body details: none of %d held", of)
            else string.format("her profile's body details: %d of %d held", n, of)
        seen(said .. (if why and why ~= "" then " (" .. why .. ")" else ""))
    end
    if t.joined and not t.sentHome and m.bodyWanted and not m.bodyHeld and self.now >= t.homeAt then
        t.body = true
        seen("her profile's body details: no answer from the core")
    end
    if t.joined and not t.sentHome and (self.now >= t.homeAt or (m.bodyHeld and self.now >= t.joinedAt + 2.5)) then
        t.sentHome = true
        self:sendHome()
        seen("sent home")
    end
end

-- The pages: what to show of the meetup on
function Meet:state()
    local m = self.meeting
    if not m then return nil end
    local words = {
        booked = "Booked", travel = if m.place.here then "On her way" else "Meet at " .. m.place.name,
        spawning = "Arriving", waiting = "Coming to you", joined = "With you", ended = "Leaving",
    }
    return { profile = m.profile, phase = m.phase, words = words[m.phase] or m.phase, agreed = m.agreed == true, app = m.app }
end

function Meet:close()
    local m = self.meeting
    if m and m.lead then m.lead:stop(true) end
    self.meeting = nil
    self.map:cleanup()
    self.made:close()
end

return Meet
