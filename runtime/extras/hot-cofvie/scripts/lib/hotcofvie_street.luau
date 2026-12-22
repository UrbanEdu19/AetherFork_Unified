-- Street services on foot (1.3.2). The owner, 2026-12-15: "STREET hookups are only supposed to be on foot. not in app.
-- should be interaction with any vagrant (to be changed in future) out in world to pay for services (handjob/blowjob/sex)
-- and only have those options" and "add hookers to game for the hooker pickup stuff". It replaces 1.3.0's street pickups
-- (a person picked up, brought along, a scene by the car): no phone page, no walking to the player, no ride, no car scene.
--
-- Who is offered (the people data's roles, each model passed the core's `adultcheck model` at load; the main script
-- gives them to Street:setModels by who the player is: Jason's player is offered women, Lucia's men):
--   street_service  the game's own vagrants, anywhere, at any hour (the owner will widen the list later)
--   hooker          made here at the street spots in the role's hours (22:00 to 05:00), up to `per_spot` (2) at a spot, standing
--                   still; removed once the player is far off or looking away after the hours; none with the option
--                   "Street hookers" off (the core tells: "hookers option 0|1"). No map blip.
-- The offer: while the player HOLDS THE FOCUS KEY on such a person (the core's "focus <lo> <hi> <model>": its Focus hold
-- gates it, "focus hold 0|1"; the game's interaction target beside its own Greet / Taunt) within SERVICE_AT m, our prompt
-- line (one button, the D-pad down by default, the game's own prompt through the core's `nline`) reads "Hand $50".
-- Which service: the prompt machinery has ONE line on ONE button, so the choice is made by looking away and focusing
-- again: the focus let go for a moment (more than FLICKER s: the game's target flickers shorter than that, and a flicker
-- does not count) and held on the same person again within CYCLE_WITHIN s moves to the next of Hand, Oral, Sex; after
-- longer, or on someone else, it starts again at Hand. The press of the button pays.
-- Paying (Street:pay): the price in the wallet; the core's adult check on the person (fail closed: no answer is a no) and
-- the consent option, a yes because paid (`record.paid` for that asking only: rel:may_scene, which also selects the
-- person and tells the core they agreed); `hotcoffee pick service <hand|oral|sex>` (the core: a scene of that service
-- standing on level ground, through the same partner / adult / consent path as every start); the price charged only once
-- the scene has STARTED (confirmed by the wallet), else nothing is charged (and the scene stopped when the charge was
-- not confirmed). The scene plays where they stand. At its end the selection and the yes are cleared; a hooker is then
-- let go (blocking of events and ragdoll as they were, she walks off 20 s after the scene's end, removed out of sight or
-- after 60 s) and a new one is made later; a vagrant is left as the core leaves them. Every refusal is one log line and the
-- mod's own status line (the core's `say`).
--
--   Street.new(rel, data, log)        rel: relationships; data: the people data; log(text): the mod's log
--   street:setModels(lists, men)      lists = { street_service = {...}, hooker = {...} }: the roles' models the adult check passed
--                                     ({ model = "0x..", name = "..", men = true? }); men: Lucia plays (their men)
--   street:tick(now, myModel, dt)     from vise.on_tick (natives; npc_director's tick too)
--   street:script(text)               hotcofvie.script "street scan" | "street hookers" | "street test [hand|oral|sex|both] [keep]" |
--                                     "focus ..." | "hotcoffee started|ended ..." | "hookers option 0|1" | "menu opened|closed"
--   street:close()                    the script stops: the hookers we made are removed
--   Street.price(role, service), Street.lineText(role, service), Street.cycle(state, key, focused, now),
--   Street.sceneHold(sceneOn, endedAt, now), Street.bothCommands(first, other), Street.leftCounts(entries, where): pure (the selftest)
--   Street.levelAt(areas, x, y), Street.inHours(hours, h), Street.room(level, near, here, total, cap), Street.areaLine(...),
--   Street.parseArea(line), Street.dynamicHeld(state): pure (the selftest)
--   (review 2026-12-16) No dynamic hooker is made while a scene plays or in the 20 s after any scene's end, in a mission
--   (the game's mission flag, as the offers), with the phone up or the menu open; nothing of ours removes or re-tasks a
--   hooker while a scene plays or in the 20 s after one (the walk-off rule's reach); one ring of five points a try.
--   (1.3.4, U3) The spots' maker holds the same way (in a scene and 20 s after any), and the ones let go after a scene
--   count where they stood (a spot's, a level's near) until they are 25 m off or removed (Street:leavingNow).
--
-- Levels and dynamic hookers (1.3.3, the owner 2026-12-16: hookers not only at the spots, of different levels by area, made
-- round the player while he is in range): the people data's `hooker_levels` (cheap, street, upscale: models, the three prices,
-- hours, how many near him) and `hooker_areas` (named circles on the map, each with a level; the game has no zone native we
-- can rely on, see docs/research/hooker-tiers.md). While the option is on, the hours of the level fit, no spot is within
-- NEAR_SPOT m and he is on foot or in a vehicle under DYN_SPEED m/s, up to the level's `near` (outside every area: 1, and
-- only with the chance OUTSIDE_CHANCE a try) hookers are made, DYN_CAP at most, one try every MAKE_EVERY s, DYN_NEAR to
-- DYN_FAR m from him BEHIND his heading (the street's own points round the player: not on a road, the made person checked
-- on level ground: hotcofvie_place.luau; removed again when seen on screen at her making or in water). A hooker keeps her
-- level: the focus line, the charge and the log use it. Removed 150 m from the player, out of hours off screen, with the option
-- off. A spot's own hookers take the level of the circle the spot is in (the six spots' circles are the middle level). `street
-- here <level> [radius]` logs the player's place as a line for the data's `hooker_areas`.
--
-- `street scan` (tests): one line, "street scan: <state>" ("offer near <spot>: hooker ..." when one stands within 90 m).
-- `street hookers`: one line, how many stand where. `street test` (the battery): the nearest hooker within SERVICE_AT, her
-- first service (or the word's) paid, the scene started by itself and charged, stopped, the selection cleared, the money
-- given back: one line, "street test: ok|failed|not tried: <who> near <spot>: <steps>; $n given back". `street test <what> keep`:
-- the scene is not stopped; it plays until `hcstop`, then the test ends the same way.
local Bridge = require("hotcofvie_bridge")
local Lines = require("hotcofvie_lines")   -- (1.3.3) what people say (config/lines/en.ini, from the core)
local Money = require("hotcofvie_money")
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on
local Relationships = require("hotcofvie_relationships")
local Hold = require("hotcofvie_hold")   -- a person's model outfit held before the mod changes her look
local Prompt = require("hotcofvie_prompt")   -- our prompt line: a pad button and its key, the game's look
local Made = require("hotcofvie_made")   -- (1.3.3) the made people: make, adult check, hold, let go, remove
local Place = require("hotcofvie_place")

local Street = {}
Street.__index = Street

local NEAR_SPOT = 90        -- m: a spot this near has its hookers made
local KEEP_SPOT = 150       -- m: hookers farther from their spot than this are removed
local MAKE_EVERY = 8        -- s: a spot's next hooker is made this long after the last one
local RETRY_AFTER = 10      -- s: after a hooker that could not be made (doubled after each failure in a row at that spot)
local RETRY_LONGEST = 300   -- s: at most (the lead's look: a spot under a roof failed every place, again and again)
local SERVICE_AT = 5        -- m: the offer shows, and the scene starts, this near (the core's own limit says the same)
local FOCUS_MEMORY = 1.5    -- s: the game's target flickers off for 0.2-1.5 s (the owner's play, 2026-12-14): the person counts
                            -- as focused this long after it went (the line stays)
local FLICKER = 1.6         -- s: a focus let go for less than this was a flicker; a real release is longer
local CYCLE_WITHIN = 4.6    -- s: the focus on the same person again within this of its release moves to the next service
local STILL_AFTER = 20      -- s after a scene's end: nothing of ours moves the hooker
local WALKED_OFF = 25       -- m: (U3) one let go after a scene counts where she stood until she is this far off (or removed)
local STAND_FOR = 120       -- s: her stand-still task is given again this often
local MAKING_LONGEST = 30   -- s: a try still asking the core who stands near (5 s at most) is given up, said
local MADE_LONGEST = 300    -- s: a try handed to the made people (which end every making within their own limit) is given up, said
local TEST_LONGEST = 60     -- s: `street test`
local DYN_NEAR = 25         -- m: a dynamic hooker is made this near the player at the least ...
local DYN_FAR = 60          -- m: ... and this far at the most
local DYN_SPEED = 15        -- m/s: none are made while he moves faster
local DYN_CAP = 4           -- the most dynamic hookers standing at once
-- (1.3.4, the place finder: the lead's place test of 2026-12-16 at four places) a ring point goes to the game's safe place
-- for a ped (the core's `safecoord ... pick`: a pavement), taken only when it moved under FIND_MOVED m, lies within
-- FIND_LEVEL m of the player's ground, is not on a road and is FIND_NEAR to FIND_FAR m from him (the place test saw it
-- moved 17 to 24 m, and 23 m up onto a deck downtown); else the next ring point; none: the off-road ring as before
local FIND_MOVED = 12
local FIND_LEVEL = 2.5
local FIND_NEAR, FIND_FAR = 20, 70
local LOS_CHECK = 25        -- m: when he first comes this near a dynamic one, she must be in clear sight (else remade unseen)
local TRY_KEEP = 20         -- s: `street place try`: each one made stands this long, then is removed
local OUTSIDE_NEAR = 1      -- outside every area: this many at once
local OUTSIDE_CHANCE = 0.3  -- ... and a try only with this chance
local AREA_RADIUS = 120     -- m: `street here` without a radius

Street.SERVICES = { "hand", "oral", "sex" }
Street.SERVICES_BOTH = { "hand", "oral", "sex", "both" }   -- (1.3.4, O) with two of one spot near: "Both of you"
Street.LABELS = { hand = "Hand", oral = "Oral", sex = "Sex", both = "Both" }
local BOTH_NEAR = 10       -- m: the other one of her spot this near her for "Both" (T: two of one spot stood 6.7 m apart) ...
local BOTH_REACH = 12      -- m: ... and this near the player (she walks to the pair anyway)
local BOTH_OFF = 0.10      -- "Both": the two prices of Sex, less this share
Street.LEVELS = { "cheap", "street", "upscale" }
Street.DYN_CAP, Street.OUTSIDE_NEAR, Street.AREA_RADIUS = DYN_CAP, OUTSIDE_NEAR, AREA_RADIUS

-- ---------------------------------------------------------------- pure (the selftest)
-- The service's price in a role: its `services` table, else the role's `price`, else 200
function Street.price(role, service)
    local table_ = role and role.services
    local value = table_ and table_[service]
    if type(value) == "number" and value > 0 then return math.floor(value) end
    local fallback = role and role.price
    if type(fallback) == "number" and fallback > 0 then return math.floor(fallback) end
    return 200
end

-- (1.3.4, O; T) The other one may join "Both": within BOTH_NEAR m of her and BOTH_REACH m of the player (each { x, y, z })
function Street.bothNear(her, other, me)
    local function d(a, b) return math.sqrt((a[1] - b[1]) ^ 2 + (a[2] - b[2]) ^ 2 + (a[3] - b[3]) ^ 2) end
    return d(her, other) <= BOTH_NEAR and d(me, other) <= BOTH_REACH
end

-- (1.3.4, O) "Both of you": the two Sex prices, less BOTH_OFF (whole dollars, down)
function Street.bothPrice(roleA, roleB)
    return math.floor((Street.price(roleA, "sex") + Street.price(roleB, "sex")) * (1 - BOTH_OFF))
end

-- (1.3.4, the lead's U1) What "Both" runs once both said yes, before the start: each check (rel:may_scene) selected
-- the one it asked, so the selection stood on the second and the scene started with her as the partner AND the third.
-- The first is selected again (the partner), then the second named the third. first, other: { lo, hi }
function Street.bothCommands(first, other)
    return {
        string.format("select id %s %s", first.lo, first.hi),
        "lines partner paid",
        string.format("hcthird %s %s", other.lo, other.hi),   -- the core checks her again (fail closed)
    }
end

-- The prompt line's words: "Hand $50" (the game draws them in capitals)
function Street.lineText(role, service)
    return string.format("%s $%d", Street.LABELS[service] or tostring(service), Street.price(role, service))
end

-- The level at a place: the smallest area (of `areas`: { name, x, y, r, level }) the place is in (the edge counts as in), else
-- "street" and no area (outside every area). -> level, area
function Street.levelAt(areas, x, y)
    local best, bestD = nil, nil
    for _, a in ipairs(areas or {}) do
        local d = math.sqrt((x - a.x) ^ 2 + (y - a.y) ^ 2)
        if d <= a.r and (best == nil or a.r < best.r or (a.r == best.r and d < bestD)) then best, bestD = a, d end
    end
    if best then return best.level, best end
    return "street", nil
end

-- Whether the clock's hour h is within hours { from, to } (22 to 5: 22:00 to 05:00, across midnight)
function Street.inHours(hours, h)
    if type(h) ~= "number" or type(hours) ~= "table" then return false end
    local from, to = hours[1], hours[2]
    if from <= to then return h >= from and h < to end
    return h >= from or h < to
end

-- Why no dynamic hooker may be made now (nil: one may). s: { sceneOn, sinceScene (s since any scene's end; nil: none yet),
-- mission, phone, menu, speed (m/s; not a number: unread, held) }
function Street.dynamicHeld(s)
    if s.sceneOn then return "a scene plays" end
    if type(s.sinceScene) == "number" and s.sinceScene < STILL_AFTER then return "a scene just ended" end
    if s.mission then return "a mission is on" end
    if s.phone then return "the phone is up" end
    if s.menu then return "the menu is open" end
    if type(s.speed) ~= "number" or s.speed >= DYN_SPEED then return "the player moves fast" end
    return nil
end

-- (1.3.4) The core's `safecoord <x> <y> <z> pick` answer: { x, y, z, moved, road } for a safe place, false for "no", nil
-- for another line
function Street.parseSafe(line)
    if type(line) ~= "string" or not string.match(line, "^safecoord pick ") then return nil end
    if string.match(line, ": no$") then return false end
    local x, y, z, moved, road = string.match(line, ": yes (%-?[%d.]+) (%-?[%d.]+) (%-?[%d.]+) moved ([%d.]+) road (%S+)$")
    if not x then return nil end
    return { x = tonumber(x), y = tonumber(y), z = tonumber(z), moved = tonumber(moved), road = road }
end

-- (1.3.4) Whether a safe place is taken for a hooker made round the player at (px, py, pz) (his ped's middle, about a
-- metre over his ground): true, or false and why
function Street.placeOk(px, py, pz, safe)
    if not safe then return false, "no safe place there" end
    if safe.moved >= FIND_MOVED then return false, string.format("moved %.0f m", safe.moved) end
    if math.abs(safe.z - (pz - 1.0)) > FIND_LEVEL then return false, string.format("%.0f m off his level", safe.z - (pz - 1.0)) end
    if safe.road ~= "no" then return false, "on a road" end
    local d = math.sqrt((safe.x - px) ^ 2 + (safe.y - py) ^ 2)
    if d < FIND_NEAR or d > FIND_FAR then return false, string.format("%.0f m from him", d) end
    return true, nil
end

-- Whether one more dynamic hooker of a level may be made: here = the level's standing ones, total = all standing dynamic ones
function Street.room(level, near, here, total, cap)
    if level == "none" or level == nil then return false end
    return here < near and total < (cap or DYN_CAP)
end

-- An area's line for the people data (`street here`), and the line read back (nil when it is not one)
function Street.areaLine(name, x, y, r, level)
    return string.format('{ name = "%s", x = %.1f, y = %.1f, r = %d, level = "%s" },', name, x, y, r, level)
end

function Street.parseArea(line)
    local name, x, y, r, level = string.match(line, '^%s*{ name = "([^"]*)", x = (%-?[%d%.]+), y = (%-?[%d%.]+), r = (%d+), level = "(%a+)" },?%s*$')
    if not name then return nil end
    return { name = name, x = tonumber(x), y = tonumber(y), r = tonumber(r), level = level }
end

-- (1.3.2, the review) Whether our hookers are left as they are: while any scene plays and STILL_AFTER s after its end. A
-- hooker may be in a scene the core started (selected by hand, not through the pay step: not `busy`), and a scene's camera
-- can leave her off screen: nothing of ours removes or re-tasks her then (the walk-off rule's reach, for every scene)
function Street.sceneHold(sceneOn, endedAt, now)
    return sceneOn == true or (type(endedAt) == "number" and type(now) == "number" and now - endedAt < STILL_AFTER)
end

function Street.newCycle()
    return { key = nil, idx = 1, lostAt = nil }
end

-- One look at the focus: `key` the person it is on (a person who may be offered), `focused` whether it is on them now.
-- A new person starts at Hand. The focus let go and held again on the same person after FLICKER s and within CYCLE_WITHIN s
-- moves to the next service; after longer it starts again at Hand. -> true when it moved on.
function Street.cycle(state, key, focused, now, count)
    count = count or #Street.SERVICES   -- (1.3.4) four with "Both"
    if focused and key then
        if state.key ~= key then
            state.key, state.idx, state.lostAt = key, 1, nil
            return false
        end
        local moved = false
        if state.lostAt then
            local gap = now - state.lostAt
            if gap >= FLICKER and gap <= CYCLE_WITHIN then
                state.idx = state.idx % count + 1
                moved = true
            elseif gap > CYCLE_WITHIN then
                state.idx = 1
            end
            state.lostAt = nil
        end
        return moved
    end
    if state.key and not state.lostAt then state.lostAt = now end
    return false
end

-- ---------------------------------------------------------------- natives
local function native(name, signature, ...)
    local ok, value = Perf.ncall(name, signature, ...)
    if ok then return value end
    return nil
end

local function alive(ped)
    return type(ped) == "string" and native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) == true
        and native("ENTITY::IS_ENTITY_DEAD", "h->b", ped) == false
end

local function coords(ped)
    local ok, x, y, z = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
    if ok and type(z) == "number" then return x, y, z end
    return nil
end

local function dist(ax, ay, az, b)
    return math.sqrt((ax - b[1]) ^ 2 + (ay - b[2]) ^ 2 + (az - b[3]) ^ 2)
end

local function dollars(amount)
    local s = tostring(math.floor(amount or 0))
    local out = s:reverse():gsub("(%d%d%d)", "%1,"):reverse()
    return "$" .. out:gsub("^,", "")
end

local function inMission()
    local g = vise.gameui
    return g ~= nil and g.available() and type(g.mission_flag) == "function" and g.mission_flag() == true
end

local function key8(model)
    return string.upper(string.sub(model, -8))
end

function Street.new(rel, data, log)
    local roles = data.roles or {}
    local levels = {}   -- each level is its own role: services, price, hours, near (the middle level's are the `hooker` role's)
    for _, name in ipairs(Street.LEVELS) do
        local d = (data.hooker_levels or {})[name] or {}
        local base = if name == "street" then roles.hooker or {} else {}
        levels[name] = { name = name, services = d.services or base.services, price = d.price or base.price,
            hours = d.hours or base.hours or { 22, 5 }, near = d.near or 2 }
    end
    return setmetatable({
        rel = rel, data = data, log = log or function(_) end,
        roles = { street_service = roles.street_service or {}, hooker = roles.hooker or {} },
        levels = levels, areas = data.hooker_areas or {},
        hours = levels.street.hours,
        perSpot = (roles.hooker or {}).per_spot or 2,
        men = false,
        vagrants = {},          -- [32-bit model hex] = model: the vagrants the player may be offered
        hookerModels = {},      -- the hooker models the adult check passed (for who plays): the spots' (the `hooker` role's)
        levelModels = { cheap = {}, street = {}, upscale = {} },   -- the same for the dynamic ones, by level
        dynLogged = false, dynNext = 0, dynFailAt = nil, speed = 0,
        hookers = {},           -- the ones standing: { ped, lo, hi, key, model, spot, spotName, phase, made } (one let go: the made people's)
        leaving = {},           -- (U3) the ones let go after a scene, until they have walked off: { made, ped, spot, dynamic, level, at }
        byKey = {},             -- [lo .. hi] = hooker
        hookersOn = true,       -- the option "Street hookers" (the core's "hookers option 0|1")
        mapOn = false,          -- (1.3.3) the option "Hookers round the map" (the core's "hookers map 0|1"): the dynamic ones
        made = Made.owner("street", log),   -- (1.3.3) its made people (hotcofvie_made.luau): the cast, the adult check, the holds
        spotNext = {}, spotFails = {}, making = nil, makingAt = 0, none = false,
        pick = nil,             -- the offer, then the payment and its scene: { phase = offer|checking|scene, ... }
        focus = nil, cycle = Street.newCycle(), lineText = nil, lineWhy = nil, lineWhyText = nil, lineShown = false,
        menuOpen = false, sceneOn = false, stillUntil = 0, ours = false,
        later = {}, now = 0, me = nil, myModel = nil, stepAt = 0, test = nil,
    }, Street)
end

function Street:setModels(lists, men)
    self.men = men == true
    self:removeHookers("the role changed")
    self.vagrants, self.hookerModels = {}, {}
    self.levelModels = { cheap = {}, street = {}, upscale = {} }
    for _, m in ipairs((lists or {}).street_service or {}) do
        if (m.men == true) == self.men then self.vagrants[key8(m.model)] = m end
    end
    for _, m in ipairs((lists or {}).hooker or {}) do
        if (m.men == true) == self.men then
            table.insert(self.hookerModels, m)
            table.insert(self.levelModels.street, m)
        end
    end
    for _, name in ipairs(Street.LEVELS) do   -- the levels' own lists (the middle one's are the extras: the spots' four are first)
        for _, m in ipairs((lists or {})["hooker_" .. name] or {}) do
            if (m.men == true) == self.men then table.insert(self.levelModels[name], m) end
        end
    end
    self.none = false
end

function Street:open(level)
    local h = native("CLOCK::GET_CLOCK_HOURS", "->i32")
    return Street.inHours((self.levels[level or "street"] or self.levels.street).hours, h)
end

function Street:hoursText(level)
    local hours = (self.levels[level or "street"] or self.levels.street).hours
    return string.format("%02d:00 to %02d:00", hours[1], hours[2])
end

-- Tell the player (the mod's own status line, top right, through the core) and the log, once
function Street:refuse(text, p)
    self.log("street: " .. text)
    Bridge.run("say " .. text)
    if p then p.lastError = text end
end

-- ---------------------------------------------------------------- the hookers
-- Where to make one (as 1.3.0's pickups were): near the spot (15 m) in two rings round the player, else the spot's own
-- off-road points; the second at a spot starts at other points than the first (`shift`).
local AROUND_SPOT = { { 0, 0 }, { 4, 0 }, { 0, 4 }, { -4, 0 }, { 0, -4 }, { 7, 7 }, { -7, 7 }, { -7, -7 }, { 7, -7 } }
local function rotate(list, by)
    local n = #list
    if n == 0 then return list end
    local out = {}
    for i = 1, n do out[i] = list[(i - 1 + by) % n + 1] end
    return out
end
local function places(spot, me, shift)
    local x, y = coords(me)
    if x and math.sqrt((spot[1] - x) ^ 2 + (spot[2] - y) ^ 2) <= 15 then
        local out = Place.around(me, 3.5, true)
        for _, q in ipairs(Place.around(me, 6.0, true)) do table.insert(out, q) end
        return rotate(out, shift * 3)
    end
    local out = {}
    for _, o in ipairs(AROUND_SPOT) do
        local qx, qy = spot[1] + o[1], spot[2] + o[2]
        if native("PATH::IS_POINT_ON_ROAD", "v3->b", qx, qy, spot[3]) == false then table.insert(out, { qx, qy, spot[3], spot[3] + 1.0 }) end
    end
    return rotate(out, shift * 2)
end

-- She is stood up when the game made her lying (the vagrants' sleeping idle); one we made has nothing to lose
local function standUp(ped, always)
    local lying = native("PED::_IS_PED_LYING_DOWN", "h->b", ped) == true or native("PED::IS_PED_RAGDOLL", "h->b", ped) == true
    if lying or always then native("TASK::CLEAR_PED_TASKS_IMMEDIATELY", "h->", ped) end
    return lying
end

function Street:standHere(rec)
    rec.standAt = self.now + STAND_FOR
    native("TASK::TASK_STAND_STILL", "h,i32->", rec.ped, 300000)
end

function Street:dropHooker(rec, why)
    for i, r in ipairs(self.hookers) do
        if r == rec then table.remove(self.hookers, i) break end
    end
    self.byKey[rec.key] = nil
    if why then self.log(string.format("street: hooker %s %s near %s removed (%s)", rec.lo, rec.hi, rec.spotName, why)) end
end

function Street:removeHookers(why)
    for _, rec in ipairs(table.clone(self.hookers)) do
        self.made:remove(rec.made, nil, true)
        self:dropHooker(rec, why)
    end
end

function Street:countAt(idx)
    local n = 0
    for _, r in ipairs(self.hookers) do
        if r.spot == idx and r.phase == "standing" then n += 1 end
    end
    return n
end

-- The dynamic ones standing: of a level (nil: of all) -> count
function Street:countDynamic(level)
    local n = 0
    for _, r in ipairs(self.hookers) do
        if r.dynamic and r.phase == "standing" and (level == nil or r.level == level) then n += 1 end
    end
    return n
end

-- (1.3.4, the lead's U3) One let go after a scene: counted where she stood until she has walked off (Street:leavingNow)
function Street:noteLeaving(rec)
    local x, y, z = coords(rec.ped)
    if not x then return end
    table.insert(self.leaving, { made = rec.made, ped = rec.ped, spot = rec.spot, dynamic = rec.dynamic == true, level = rec.level, at = { x, y, z } })
end

-- The ones let go still there: those removed, dead or WALKED_OFF m from where they stood are dropped first (the lead's
-- look 2026-12-16: two let go at 06:37:56, one more made 1 s later at their spot, four stood there for 20 s).
-- -> { [spot index] = n }, { [level] = n } (the dynamic ones), n in all
function Street:leavingNow()
    return Street.leftCounts(self.leaving, function(e)
        if self.made:holds(e.made) and alive(e.ped) then return coords(e.ped) end
        return nil
    end)
end

-- (pure, the selftest) entries as Street:noteLeaving keeps them; where(e) -> x, y, z while she is still ours, else nil.
-- Those gone or WALKED_OFF m off are taken out of `entries`. -> { [spot] = n }, { [level] = n } (the dynamic ones), n in all
function Street.leftCounts(entries, where)
    local bySpot, byLevel, all = {}, {}, 0
    for i = #entries, 1, -1 do
        local e = entries[i]
        local x, y, z = where(e)
        if not x or dist(x, y, z, e.at) > WALKED_OFF then
            table.remove(entries, i)
        else
            all += 1
            if e.spot then bySpot[e.spot] = (bySpot[e.spot] or 0) + 1 end
            if e.dynamic and e.level then byLevel[e.level] = (byLevel[e.level] or 0) + 1 end
        end
    end
    return bySpot, byLevel, all
end

-- A level's models for a making: the street spots' are the `hooker` role's (as they were); the dynamic ones the level's whole list
function Street:modelsFor(level, dynamic)
    if level == "street" and not dynamic then return self.hookerModels end
    return self.levelModels[level] or {}
end

-- Where to make a dynamic one: round the player, DYN_NEAR to DYN_FAR m, behind him and to his sides (out of his view), off the road
-- One ring a try (review: five points, about a dozen natives in that tick, not fifteen); the next try takes another distance
local BEHIND = { { 0, -1 }, { -0.7, -0.7 }, { 0.7, -0.7 }, { -1, -0.2 }, { 1, -0.2 } }
local RINGS = { 32, 46, 58 }
local function dynamicPlaces(me)
    return rotate(Place.around(me, RINGS[math.random(1, #RINGS)], true, BEHIND), math.random(0, 4))
end

-- (1.3.4) The place finder: the ring's points (any, on the road or not) one after the other to the core's safe place,
-- the first taken (Street.placeOk); none: the off-road ring as before. done(points, how): how says which, for the line.
function Street:findPlace(me, done)
    local px, py, pz = coords(me)
    local ring = rotate(Place.around(me, RINGS[math.random(1, #RINGS)], false, BEHIND), math.random(0, 4))
    local why = {}
    local i = 0
    local function nextPoint()
        i += 1
        local q = ring[i]
        if not q or not px then
            done(dynamicPlaces(me), "the off-road ring (" .. (if #why > 0 then table.concat(why, ", ") else "no ring point") .. ")")
            return
        end
        Bridge.run(string.format("quiet safecoord %.2f %.2f %.2f pick", q[1], q[2], q[3]), function(lines)
            local safe = nil
            for _, l in ipairs(lines or {}) do
                local got = Street.parseSafe(l)
                if got ~= nil then safe = got end
            end
            local ok, no = Street.placeOk(px, py, pz, safe or nil)
            if ok then
                done({ { safe.x, safe.y, safe.z, safe.z + 1.0, interior = 0 } }, string.format("a pavement %.0f m from the ring point %d", safe.moved, i))
                return
            end
            table.insert(why, string.format("%d: %s", i, no or "no answer"))
            nextPoint()
        end)
    end
    nextPoint()
end

local function where(t)
    return if t.dynamic then "round the player (" .. t.name .. ")" else "near " .. t.name
end

-- A try that made nobody: its one line, and the back-off at that place (doubled for each in a row)
function Street:tryFailed(try, why)
    local t, idx = try.t, try.t.key
    if self.try == try then self.making, self.try = nil, nil end
    local fails = (self.spotFails[idx] or 0) + 1
    self.spotFails[idx] = fails
    local wait = math.min(RETRY_AFTER * 2 ^ (fails - 1), RETRY_LONGEST)
    self.spotNext[idx] = self.now + wait
    if t.dynamic then
        if try.x then self.dynFailAt = { x = try.x, y = try.y } end   -- the back-off ends when he is 100 m from here
        self.dynNext = self.now + wait
    end
    self.log(string.format("street: no hooker (%s) was made %s: %s (%d in a row there: the next try in %d s)", t.level, where(t),
        tostring(why), fails, wait))
end

-- t: { key = spot index | "dyn", name, level, dynamic?, spotIdx?, spot? }. A spot's making is as 1.3.2's; a dynamic one is round the player.
-- (2026-12-16, the lead's look: the dynamic hookers made nobody and said nothing) Every try ends in exactly one line: "hooker
-- made" or "no hooker ... was made: <why>"; `try` is this try (self.try while it runs), given up only with its line.
function Street:makeHooker(t)
    local idx = t.key
    local x, y, z = coords(self.me)
    local try = { t = t, x = x, y = y, stage = "asking" }
    self.making, self.makingAt, self.try = idx, self.now, try
    local reach = if t.dynamic then 100 else math.min(200, math.ceil((x and dist(x, y, z, t.spot.spot) or NEAR_SPOT) + 40))
    local shift = if t.dynamic then 0 else self:countAt(idx)
    Bridge.run("quiet nearby " .. reach, function(lines)
        local before = {}
        for _, line in ipairs(lines or {}) do
            local n = Relationships.parse_nearby(line)
            if n then before[n.lo .. n.hi] = true end
        end
        table.insert(self.later, function()
            if self.try ~= try then return end   -- given up meanwhile (its line was said then)
            local models = self:modelsFor(t.level, t.dynamic)
            if #models == 0 then
                self:tryFailed(try, "no " .. t.level .. " model passed the adult check")
                return
            end
            local m = models[math.random(#models)]
            if t.dynamic then   -- (1.3.4) the place finder first (the core's answers: a frame or so each)
                self:findPlace(self.me, function(points, how)
                    table.insert(self.later, function()
                        if self.try ~= try then return end
                        try.how = how
                        self:makeAt(t, try, m, points, before)
                    end)
                end)
                return
            end
            self:makeAt(t, try, m, places(t.spot.spot, self.me, shift), before)
        end)
    end)
end

-- The making itself, at `points` (a spot's, or the finder's)
function Street:makeAt(t, try, m, points, before)
    local idx = t.key
    local x, y, z = coords(self.me)
    do
        do
            -- (1.3.3) made through the made people (hotcofvie_made.luau): the core's adult check of this person before she is
            -- ours (fail closed), her removal held while a scene plays or just ended; it answers every making exactly once
            try.stage, self.makingAt = "making", self.now
            self.made:make({ model = m.model, mission_entity = true, snap_ground = true, behavior = "none", timeout_ms = 12000,
                search_radius = 7.0 }, points, before, "street hooker", function(mrec, why)
                if try.over then   -- given up by the street's own limit (said then): one made now is not kept
                    if mrec then self.made:remove(mrec, "made after her try was given up", true) end
                    return
                end
                if self.try == try then self.making, self.try = nil, nil end
                if not mrec then
                    self:tryFailed(try, why)
                    return
                end
                local ped = mrec.ped
                if not self.hookersOn or self.men ~= (m.men == true) then   -- the option or the role changed meanwhile
                    self.made:remove(mrec, nil, true)
                    self.log(string.format("street: no hooker (%s) was made %s: %s meanwhile (she was removed)", t.level, where(t),
                        if not self.hookersOn then "the option was turned off" else "who plays changed"))
                    return
                end
                do   -- (the lead's look 2026-12-16: one made in a shop's stockroom) never indoors: read again now, a tick or more on
                    local inside, which = Place.indoors(ped)
                    if inside then
                        self.made:remove(mrec, nil, true)
                        self:tryFailed(try, "she was made indoors (" .. which .. "): removed")
                        return
                    end
                end
                if t.dynamic then   -- not seen popping in, and not in water (the second read is unproven: only ever a reason to remove)
                    local seen = native("ENTITY::IS_ENTITY_ON_SCREEN", "h->b", ped) == true
                    local wet = native("ENTITY::IS_ENTITY_IN_WATER", "h->b", ped) == true
                    if seen or wet then
                        self.made:remove(mrec, nil, true)
                        self:tryFailed(try, if seen then "she was made on screen: removed" else "she was made in water: removed")
                        return
                    end
                end
                self.spotFails[idx] = 0
                local lo, hi = mrec.lo, mrec.hi
                local rec = { ped = ped, lo = lo, hi = hi, key = lo .. hi, model = m.model, spot = t.spotIdx, spotName = t.name,
                    phase = "standing", level = t.level, dynamic = t.dynamic == true, made = mrec, indoorsAt = self.now + 2,
                    losPending = t.dynamic == true or nil, removeAt = if t.tryKeep then self.now + t.tryKeep else nil }
                -- she stands and does not react to what goes on round her (one that ran from it ran into the traffic)
                rec.wasBlocked = native("PED::_GET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h->b", ped)
                native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, true)
                native("PED::SET_PED_CAN_RAGDOLL", "h,b->", ped, false)   -- while she is ours (put back when she is let go)
                standUp(ped, true)
                self:standHere(rec)
                table.insert(self.hookers, rec)
                self.byKey[rec.key] = rec
                self.spotNext[idx] = self.now + MAKE_EVERY
                if t.dynamic then self.dynNext = self.now + MAKE_EVERY end
                local px, py, pz = coords(ped)
                self.log(string.format("street: hooker made %s: %s %s (model %s) (hooker, %s), %s%s", where(t), lo, hi, m.model, t.level, if t.dynamic then string.format("%d of %d near, %.0f m away", self:countDynamic(t.level),
                    t.near or self.levels[t.level].near, (px and x) and math.sqrt((px - x) ^ 2 + (py - y) ^ 2) or -1)
                    else string.format("%d of %d there", self:countAt(idx), self.perSpot), if try.how then "; the place: " .. try.how else ""))
                if t.tryKeep and px then   -- `street place try`: where to look (a goto line for the picture)
                    self.log(string.format("street place try: she stands at %.2f %.2f %.2f (road %s; `goto %.1f %.1f %.1f` to look; removed in %d s)",
                        px, py, pz, tostring(native("PATH::IS_POINT_ON_ROAD", "v3->b", px, py, pz)), px, py, pz + 1.0, t.tryKeep))
                end
            end, { nextOnTimeout = true })
        end
    end
end

-- Every step: the standing ones kept (alive, standing, removed when far / looked away), and one made where one is missing
function Street:hookerStep(now, me, x, y, z, onFoot)
    local spots = self.data.street_spots or {}
    local busy = self.pick and self.pick.rec
    for _, rec in ipairs(table.clone(self.hookers)) do
        if not alive(rec.ped) then
            local exists = native("ENTITY::DOES_ENTITY_EXIST", "h->b", rec.ped) == true
            self:dropHooker(rec, if exists then "dead" else "no longer in the world")
        elseif rec.indoorsAt and now >= rec.indoorsAt and rec ~= busy and not Street.sceneHold(self.sceneOn, self.sceneEndAt, now) then
            rec.indoorsAt = nil   -- once more 2 s after she stands (the game may put her in a room a moment late)
            local inside, which = Place.indoors(rec.ped)
            if inside and self.made:remove(rec.made, nil, false) then
                self:dropHooker(rec, "she stood indoors (" .. which .. ")")
            end
        elseif rec ~= busy and not Street.sceneHold(self.sceneOn, self.sceneEndAt, now) then
            local px, py, pz = coords(rec.ped)
            local far = px ~= nil and dist(x, y, z, { px, py, pz }) > KEEP_SPOT
            if far or not self.hookersOn or not self:open(rec.level) then
                local onScreen = native("ENTITY::IS_ENTITY_ON_SCREEN", "h->b", rec.ped) == true
                if (far or not onScreen) and self.made:remove(rec.made, nil, false) then
                    self:dropHooker(rec, if far then "the player went away" elseif not self.hookersOn then "the option is off" else "out of hours")
                end
            elseif now >= (rec.standAt or 0) then
                self:standHere(rec)
            end
        end
        if rec.ped and self.byKey[rec.key] == rec and rec ~= busy and not Street.sceneHold(self.sceneOn, self.sceneEndAt, now) then
            if rec.removeAt and now >= rec.removeAt then   -- (1.3.4) `street place try`: her time is up
                rec.removeAt = nil
                if self.made:remove(rec.made, nil, false) then self:dropHooker(rec, "the place try is over") end
            elseif rec.losPending and x then
                -- (1.3.4) the first time he comes within LOS_CHECK m: in clear sight (not inside planting or a wall), or
                -- removed while unseen and made again elsewhere
                local px, py, pz = coords(rec.ped)
                if px and dist(x, y, z, { px, py, pz }) <= LOS_CHECK then
                    rec.losPending = nil
                    local clear = native("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", "h,h,i32->b", me, rec.ped, 17) == true
                    local onScreen = native("ENTITY::IS_ENTITY_ON_SCREEN", "h->b", rec.ped) == true
                    if not clear and not onScreen and self.made:remove(rec.made, nil, false) then
                        self:dropHooker(rec, string.format("not in clear sight from %d m (planting or a wall?): made again elsewhere, unseen", LOS_CHECK))
                        self.dynNext = math.min(self.dynNext, now + 2)
                    end
                end
            end
        end
    end
    local try = self.try   -- the street's own limits (a try never ends without its line)
    if try and now - self.makingAt > (if try.stage == "asking" then MAKING_LONGEST else MADE_LONGEST) then
        try.over = true
        self:tryFailed(try, if try.stage == "asking" then string.format("no answer from the core (who stands near) in %d s", MAKING_LONGEST)
            else string.format("the making had not ended in %d s", MADE_LONGEST))
    end
    if self.dynFailAt and dist(x, y, 0, { self.dynFailAt.x, self.dynFailAt.y, 0 }) > 100 then   -- he went on: the dynamic back-off is over
        self.dynFailAt, self.spotFails.dyn, self.spotNext.dyn, self.dynNext = nil, 0, 0, 0
    end
    if self.making or not self.hookersOn or self.pick or self.test then return end
    -- not while the player is inside (a club near a spot: the spots are the doors, outside). (1.3.4, T) his interior OR
    -- his room key, as for her (Place.indoors): the lead, put inside Jack of Hearts, had one made 2 m from him there
    local inside = native("INTERIOR::GET_INTERIOR_FROM_ENTITY", "h->i32", me)
    if type(inside) ~= "number" or inside ~= 0 or Place.indoors(me) then return end
    -- (U3) the spots too (the dynamic maker always was): nothing made while a scene plays or STILL_AFTER s after one
    if Street.sceneHold(self.sceneOn, self.sceneEndAt, now) or now < self.stillUntil then return end
    local leftBy, leftDyn = self:leavingNow()   -- the ones let go, until they have walked off
    self.leftDyn = leftDyn
    local atIdx = nil   -- while he stands at one (15 m) only that one
    for idx, s in ipairs(spots) do
        if dist(x, y, z, s.spot) <= 15 then atIdx = idx end
    end
    local best, bestD, nearSpot = nil, nil, false
    for idx, s in ipairs(spots) do
        local d = dist(x, y, z, s.spot)
        if d <= NEAR_SPOT then nearSpot = true end
        local level = Street.levelAt(self.areas, s.spot[1], s.spot[2])
        if onFoot and #self:modelsFor(level, false) > 0 and level ~= "none" and self:open(level) and (atIdx == nil or atIdx == idx)
            and now >= (self.spotNext[idx] or 0) and d <= NEAR_SPOT and self:countAt(idx) + (leftBy[idx] or 0) < self.perSpot and (bestD == nil or d < bestD) then
            best, bestD = idx, d
        end
    end
    if best then
        local level = Street.levelAt(self.areas, spots[best].spot[1], spots[best].spot[2])
        self:makeHooker({ key = best, name = spots[best].name, level = level, spotIdx = best, spot = spots[best] })
        return
    end
    if nearSpot then return end   -- a spot within 90 m has its own (the spots first)
    self:dynamicStep(now, x, y, z)
end

-- The dynamic hookers: one try now and then, round the player, by the level of the area he is in
-- (self.dynWhy: why the last step made no try, for `script street hookers`)
function Street:dynamicStep(now, x, y, z)
    if not self.mapOn then self.dynWhy = "off (the option Hookers round the map)" return end
    if now < self.dynNext then return end
    self.dynHeld = Street.dynamicHeld({ sceneOn = self.sceneOn, sinceScene = if self.sceneEndAt then now - self.sceneEndAt else nil,
        mission = inMission(), phone = self.onPhone, menu = self.menuOpen, speed = self.speed })
    if self.dynHeld then self.dynWhy = "held (" .. self.dynHeld .. ")" return end
    if now < self.stillUntil then self.dynWhy = "held (just after a scene)" return end
    local level, area = Street.levelAt(self.areas, x, y)
    if level == "none" then self.dynWhy = "none here (" .. (if area then area.name else "?") .. ")" return end
    if not self:open(level) then self.dynWhy = level .. " closed at this hour" return end
    if #self:modelsFor(level, true) == 0 then self.dynWhy = "no " .. level .. " model passed the adult check" return end
    local near = if area then self.levels[level].near else OUTSIDE_NEAR
    local left = self.leftDyn or {}   -- (U3) the ones let go, until they have walked off (hookerStep read them)
    local leftAll = 0
    for _, n in pairs(left) do leftAll += n end
    if not Street.room(level, near, self:countDynamic(level) + (left[level] or 0), self:countDynamic(nil) + leftAll, DYN_CAP) then
        self.dynWhy = string.format("full (%d of %d near%s)", self:countDynamic(level), near,
            if (left[level] or 0) > 0 then string.format(", %d let go still there", left[level]) else "")
        return
    end
    self.dynNext = now + MAKE_EVERY
    if not area and math.random() >= OUTSIDE_CHANCE then self.dynWhy = string.format("outside every area: no try this time (a %d %% chance)", OUTSIDE_CHANCE * 100) return end
    self.dynWhy = nil
    if not self.dynLogged then
        self.dynLogged = true
        self.log("street: dynamic hookers on: made round the player " .. DYN_NEAR .. " to " .. DYN_FAR .. " m off, behind him, on level ground off the road")
    end
    -- (the lead's look 2026-12-16: "1 of 2 near" outside every area, where 1 at a time is the cap) the cap in force is said
    self:makeHooker({ key = "dyn", name = if area then area.name else "outside every area", level = level, dynamic = true, near = near })
end

-- ---------------------------------------------------------------- the offer
-- The person the player focuses who may be offered: one of our hookers, or a vagrant; nil otherwise. memory: the focus
-- counts FOCUS_MEMORY s after the game let go of it (the line); the cycle reads it without.
function Street:candidate(memory)
    local f = self.focus
    if not f then return nil end
    if f.lostAt and (not memory or (self.now or 0) - f.lostAt > FOCUS_MEMORY) then return nil end
    local key = f.lo .. f.hi
    local rec = self.byKey[key]
    if rec and rec.phase == "standing" then
        return { key = key, kind = "hooker", role = self.levels[rec.level] or self.roles.hooker, level = rec.level, lo = f.lo, hi = f.hi,
            model = f.model, rec = rec }
    end
    if not rec and self.vagrants[f.model] then
        return { key = key, kind = "vagrant", role = self.roles.street_service, lo = f.lo, hi = f.hi, model = f.model }
    end
    return nil
end

function Street:near(p, within)
    local x, y, z = coords(self.me)
    local px, py, pz = coords(p.ped)
    if not x or not px then return false, math.huge end
    local d = math.sqrt((x - px) ^ 2 + (y - py) ^ 2 + (z - pz) ^ 2)
    return d <= within, d
end

function Street:clearOffer()
    self.pick = nil
    self.lineShown = false
    self.lineText = nil
end

-- The offer on the person the player focuses within reach (every step); the line's words follow the service
-- (1.3.4, O; T) The other hooker of her spot near her and the player (Street.bothNear), for "Both": with the core's
-- option Three people on and the money for both. -> rec, price; or nil, why
function Street:bothFor(p)
    if not self.threeOn then return nil, "Three people is off" end
    if p.kind ~= "hooker" or not p.rec or p.rec.spot == nil then return nil, "she is not a hooker of a spot" end
    local px, py, pz = coords(p.ped)
    local mx, my, mz = coords(self.me)
    if not px or not mx then return nil, "their places were not read" end
    local short = nil
    for _, rec in ipairs(self.hookers) do
        if rec ~= p.rec and rec.spot == p.rec.spot and rec.phase == "standing" and alive(rec.ped) then
            local x, y, z = coords(rec.ped)
            if x and Street.bothNear({ px, py, pz }, { x, y, z }, { mx, my, mz }) then
                local balance = Money.balance()
                local price = Street.bothPrice(p.role, self.levels[rec.level] or p.role)
                if balance and balance >= price then return rec, price end
                short = "not the money for both (" .. dollars(price) .. ")"
            end
        end
    end
    return nil, short or "no second hooker of her spot near"
end

function Street:offerStep(now, onFoot, onPhone)
    local raw = self:candidate(false)
    Street.cycle(self.cycle, raw and raw.key, raw ~= nil, now, self.cycleCount)
    local p = self.pick
    if p and p.phase ~= "offer" then return end   -- paying, or in the scene
    local c = if onFoot and not inMission() then self:candidate(true) else nil
    if not c then
        if p then self:clearOffer() end
        return
    end
    if self.cycle.key ~= c.key then Street.cycle(self.cycle, c.key, true, now, self.cycleCount) end
    if p and p.key == c.key and now >= (p.bothAt or 0) then   -- (1.3.4) "Both": looked at once a second
        p.bothAt = now + 1
        local was = p.both
        p.both, p.bothPrice = self:bothFor(p)
        if p.both and p.both ~= was then
            self.log(string.format("street: %s %s and %s %s stand together: Both %s", p.lo, p.hi, p.both.lo, p.both.hi, dollars(p.bothPrice)))
        end
    end
    local list = if p and p.key == c.key and p.both then Street.SERVICES_BOTH else Street.SERVICES
    self.cycleCount = #list
    local service = list[math.min(self.cycle.idx, #list)]
    if not p or p.key ~= c.key then
        local ped = Relationships.handle(c.lo, c.hi)
        if not alive(ped) then
            if p then self:clearOffer() end
            return
        end
        p = { phase = "offer", key = c.key, kind = c.kind, role = c.role, level = c.level, lo = c.lo, hi = c.hi, model = c.model, ped = ped, rec = c.rec }
        self.pick = p
        self.log(string.format("street: %s %s (%s) in focus: services Hand %s, Oral %s, Sex %s", c.lo, c.hi,
            c.kind .. (if c.level then ", " .. c.level else ""),
            dollars(Street.price(c.role, "hand")), dollars(Street.price(c.role, "oral")), dollars(Street.price(c.role, "sex"))))
    end
    if not alive(p.ped) then
        self:clearOffer()
        return
    end
    if p.service ~= service then
        p.service = service
        self.log(string.format("street: %s %s: the service is %s (%s)", p.lo, p.hi, service,   -- (U4) Both: its own price, as the prompt
            dollars(if service == "both" then p.bothPrice or 0 else Street.price(p.role, service))))
    end
    local close = self:near(p, SERVICE_AT)
    local why = nil
    if onPhone then why = Lines.text("street.line.phone")
    elseif self.menuOpen then why = Lines.text("street.line.menu")
    elseif not close then why = Lines.text("street.line.far", nil, { n = string.format("%g", SERVICE_AT) })
    elseif now < self.stillUntil then why = Lines.text("street.line.still", nil, { n = math.ceil(self.stillUntil - now) }) end
    self.lineText = if service == "both" then string.format("Both $%d", p.bothPrice or 0) else Street.lineText(p.role, service)
    self.lineWhyText = why
    local show = why == nil
    if show and p.kind == "hooker" and p.rec and not p.rec.offered then   -- (1.3.3) her level's offer, once, and her hello
        p.rec.offered = true
        local said = Lines.text("street.offer", p.level)
        if said ~= "" then Bridge.run("say \"" .. said .. "\"") end
        Bridge.run(string.format("voiceline greet_friendly %s %s the offer", p.lo, p.hi))
    end
    if show ~= self.lineShown then
        self.lineShown = show
        self.log(if show then string.format('street: the line "%s" shown on %s %s (%s)', self.lineText, p.lo, p.hi, Prompt.capName())
            else "street: the service line hidden" .. (if why then " (" .. why .. ")" else ""))
    end
end

-- ---------------------------------------------------------------- pay
function Street:endPayment(p)
    Bridge.run("select clear")
    Bridge.run("partner agree clear")
    if self.pick == p then self:clearOffer() end
end

-- (1.3.4, O) "Both of you": each her own adult check and yes (may_scene, one after the other: any no and "Both" is
-- refused, the single services stay); then the first is the partner (as any service) and the second is the core's third
-- (`hcthird`: it checks her again, fail closed), the scene of Sex for the two prices less BOTH_OFF
function Street:payBoth(p, test)
    local other, price = p.both, p.bothPrice
    if not other or not price or not alive(other.ped) then self:refuse(Lines.text("street.refuse.noscene", nil, { reason = "the other one is gone" }), p) return end
    if inMission() then self:refuse(Lines.text("street.refuse.mission"), p) return end
    if self.sceneOn then return end
    local close, d = self:near(p, SERVICE_AT)
    if not close then self:refuse(Lines.text("street.refuse.closer"), p) return end
    if self.now < self.stillUntil and not test then
        self:refuse(Lines.text("street.refuse.still", nil, { n = math.ceil(self.stillUntil - self.now) }), p)
        return
    end
    local balance = Money.balance()
    if balance == nil then self:refuse(Lines.text("wallet.unread"), p) return end
    if balance < price then self:refuse(Lines.text("street.refuse.short", nil, { price = dollars(price) }), p) return end
    p.phase, p.price, p.paidService = "checking", price, "both"
    local sex = if self.men then "male" else "female"
    local c1 = self.rel:contact(self.myModel or "?", { lo = p.lo, hi = p.hi, metres = d, sex = sex, model = key8(p.model) })
    local ox, oy, oz = coords(other.ped)
    local mx, my, mz = coords(self.me)
    local c2 = self.rel:contact(self.myModel or "?", { lo = other.lo, hi = other.hi, sex = sex, model = key8(other.model),
        metres = if ox and mx then dist(mx, my, mz, { ox, oy, oz }) else d })
    p.contact = c1
    self.log(string.format("street: %s %s and %s %s: both for %s asked for", p.lo, p.hi, other.lo, other.hi, dollars(price)))
    c1.record.paid = true
    self.rel:may_scene(c1, function(yes1, reason1)
        c1.record.paid = false
        if not yes1 then
            table.insert(self.later, function()
                if self.pick ~= p then return end
                p.phase = "offer"
                self:refuse(Lines.text("street.refuse.noscene", nil, { reason = tostring(reason1) }), p)
            end)
            return
        end
        c2.record.paid = true
        self.rel:may_scene(c2, function(yes2, reason2)
            c2.record.paid = false
            table.insert(self.later, function()
                if self.pick ~= p then return end
                if not yes2 then   -- her no ends it for her: "Both" refused, the single services stay
                    p.phase = "offer"
                    Bridge.run("partner agree clear")
                    self:refuse(Lines.text("street.refuse.noscene", nil, { reason = "the other one: " .. tostring(reason2) }), p)
                    return
                end
                for _, who in ipairs({ { ped = p.ped, lo = p.lo, hi = p.hi, rec = p.rec }, { ped = other.ped, lo = other.lo, hi = other.hi, rec = other } }) do
                    if who.rec and standUp(who.ped, false) then self.log(string.format("street: %s %s lay on the ground: stood up", who.lo, who.hi)) end
                    Hold.ped(who.ped, who.lo, who.hi, "a street service for two", self.now, self.log)
                end
                for _, line in ipairs(Street.bothCommands(p, other)) do Bridge.run(line) end
                Bridge.runStart("hotcoffee pick service sex", function(name)
                    table.insert(self.later, function()
                        if self.pick ~= p then return end
                        if not name then
                            p.phase = "offer"
                            self:refuse(Lines.text("street.refuse.notstarted"), p)
                            Bridge.run("hcthird clear")
                            Bridge.run("select clear")
                            Bridge.run("partner agree clear")
                            return
                        end
                        if not Money.charge(price, "a street service for two") then
                            Bridge.run("hcstop")
                            p.phase = "offer"
                            self:refuse(Lines.text("pay.failed.stopped"), p)
                            Bridge.run("select clear")
                            Bridge.run("partner agree clear")
                            return
                        end
                        p.phase, p.scene, p.paid, p.second = "scene", name, price, other
                        Bridge.run(string.format("voiceline thanks %s %s the payment", p.lo, p.hi))
                        self.ours, self.lineShown = true, false
                        self.log(string.format("street: scene %s started with %s %s and %s %s waiting her turn, %s paid (confirmed)", name,
                            p.lo, p.hi, other.lo, other.hi, dollars(price)))
                    end)
                end)
            end)
        end)
    end)
end

function Street:pay(p, test)
    if self.pick ~= p or p.phase ~= "offer" then return end
    if p.service == "both" then self:payBoth(p, test) return end
    if inMission() then self:refuse(Lines.text("street.refuse.mission"), p) return end
    if self.sceneOn then return end
    local service = p.service or Street.SERVICES[1]
    local price = Street.price(p.role, service)
    local close, d = self:near(p, SERVICE_AT)
    if not close then self:refuse(Lines.text("street.refuse.closer"), p) return end
    if self.now < self.stillUntil and not test then
        self:refuse(Lines.text("street.refuse.still", nil, { n = math.ceil(self.stillUntil - self.now) }), p)
        return
    end
    local balance = Money.balance()
    if balance == nil then self:refuse(Lines.text("wallet.unread"), p) return end
    if balance < price then self:refuse(Lines.text("street.refuse.short", nil, { price = dollars(price) }), p) return end
    p.phase, p.price, p.paidService = "checking", price, service
    local c = self.rel:contact(self.myModel or "?", { lo = p.lo, hi = p.hi, metres = d, sex = if self.men then "male" else "female",
        model = key8(p.model) })
    p.contact = c
    c.record.paid = true   -- paid, for this asking only
    self.log(string.format("street: %s %s: %s for %s asked for", p.lo, p.hi, service, dollars(price)))
    self.rel:may_scene(c, function(yes, reason)
        c.record.paid = false
        table.insert(self.later, function()
            if self.pick ~= p then return end
            if not yes then
                p.phase = "offer"
                self:refuse(Lines.text("street.refuse.noscene", nil, { reason = tostring(reason) }), p)
                return
            end
            if p.rec and standUp(p.ped, false) then self.log(string.format("street: %s %s lay on the ground: stood up", p.lo, p.hi)) end
            -- her model's outfit held once the adult check has passed, before anything of ours changes her look
            Hold.ped(p.ped, p.lo, p.hi, "a street service", self.now, self.log)
            Bridge.run("lines partner paid")   -- (1.3.3) the scene's captions in a paid partner's words
            Bridge.runStart("hotcoffee pick service " .. service, function(name)   -- (1.3.3) it may get ready first
                table.insert(self.later, function()
                    if self.pick ~= p then return end
                    if not name then
                        p.phase = "offer"
                        self:refuse(Lines.text("street.refuse.notstarted"), p)
                        Bridge.run("select clear")
                        Bridge.run("partner agree clear")
                        return
                    end
                    if not Money.charge(price, "a street service") then
                        Bridge.run("hcstop")
                        p.phase = "offer"
                        self:refuse(Lines.text("pay.failed.stopped"), p)
                        Bridge.run("select clear")
                        Bridge.run("partner agree clear")
                        return
                    end
                    p.phase, p.scene, p.paid = "scene", name, price
                    Bridge.run(string.format("voiceline thanks %s %s the payment", p.lo, p.hi))   -- (1.3.3) when the voice has it
                    self.ours, self.lineShown = true, false
                    self.log(string.format("street: scene %s started with %s %s, %s paid (confirmed)", name, p.lo, p.hi, dollars(price)))
                end)
            end)
        end)
    end)
end

-- The scene ended: the selection and the yes cleared; a hooker let go
function Street:sceneEnded(now)
    local p = self.pick
    if not self.ours then return end
    self.ours = false
    self.stillUntil = now + STILL_AFTER   -- the core does not start a scene with them within 20 s of one's end
    if not p or p.phase ~= "scene" then return end
    Bridge.run("select clear")
    Bridge.run("partner agree clear")
    local second = p.second   -- (1.3.4, O) "Both": she is let go the same way
    if second and second.phase == "standing" and self.byKey[second.key] == second then
        second.phase = "leaving"
        local blocked = second.wasBlocked
        self.made:letGo(second.made, now, { afterScene = true, onWander = function(m)
            if type(blocked) == "boolean" then native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", m.ped, blocked) end
            native("PED::SET_PED_CAN_RAGDOLL", "h,b->", m.ped, true)
        end })
        self:noteLeaving(second)
        self:dropHooker(second, nil)
        self.log(string.format("street: hooker %s %s let go too (she was the second): she walks off %d s after the scene's end", second.lo, second.hi, STILL_AFTER))
    end
    local rec = p.rec
    if rec and rec.phase == "standing" then
        -- (1.3.3) let go through the made people: she walks off STILL_AFTER s after the scene's end (her settings of ours
        -- put back first), removed out of sight or after Made.GONE_AFTER s; no longer the street's
        rec.phase = "leaving"
        local wasBlocked = rec.wasBlocked
        self.made:letGo(rec.made, now, { afterScene = true, onWander = function(m)
            Bridge.run(string.format("voiceline bye %s %s leaving", m.lo, m.hi))   -- (1.3.3) her voice, when it has the line
            if type(wasBlocked) == "boolean" then native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", m.ped, wasBlocked) end
            native("PED::SET_PED_CAN_RAGDOLL", "h,b->", m.ped, true)
        end })
        self:noteLeaving(rec)
        self:dropHooker(rec, nil)
        self.log(string.format("street: hooker %s %s let go: she walks off %d s after the scene's end", rec.lo, rec.hi, STILL_AFTER))
    end
    self.log(string.format("street: the scene with %s %s ended (%s)", p.lo, p.hi, p.scene or "?"))
    self:clearOffer()
end

-- ---------------------------------------------------------------- the tick
function Street:tick(now, myModel, dt)
    self.now, self.myModel = now, myModel
    if now >= (self.threeAt or 0) then   -- (1.3.4, O) the core's option Three people, mirrored every 5 s
        self.threeAt = now + 5
        Bridge.run("quiet option three", function(lines)
            for _, l in ipairs(lines or {}) do
                local v = string.match(l, "^option three=(%d)")
                if v then self.threeOn = v == "1" end
            end
        end)
    end
    local later = self.later
    self.later = {}
    for _, run in ipairs(later) do
        local ok, err = pcall(run)
        if not ok then vise.log("Hot CofVIe street: " .. tostring(err)) end
    end
    local p = self.pick
    if self.lineShown and self.lineText then   -- every tick: our line (hotcofvie_prompt.luau draws it), and a press between steps
        Prompt.show(self.lineText)
        if Prompt.pressed() then
            local cap = Prompt.capName()
            self.lineShown = false
            self.log("street: " .. self.lineText .. " pressed (" .. cap .. ")")
            table.insert(self.later, function() self:pay(self.pick, false) end)
        end
    elseif p and p.phase == "offer" and self.lineText and self.lineWhyText then   -- a press says why the line is not up
        Prompt.hold(self.lineText, self.lineWhyText)
    end
    if self.test and now >= (self.testAt or 0) then
        self.testAt = now + 0.25
        local ok, err = pcall(self.testTick, self)
        if not ok then
            vise.log("Hot CofVIe street test: " .. tostring(err))
            self.test = nil
        end
    end
    if now < self.stepAt then return end
    self.stepAt = now + 0.25
    local me = native("PLAYER::PLAYER_PED_ID", "->h")
    self.me = me
    if not me then return end
    local x, y, z = coords(me)
    if not x then return end
    local onFoot = native("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", me, false) == false
    local speed = native("ENTITY::GET_ENTITY_SPEED", "h->f32", me)   -- m/s (read the same way in hotcofvie_meet.luau)
    self.speed = if type(speed) == "number" then speed else 99   -- unread: as fast, so nothing is made
    local g = vise.gameui
    local onPhone = g ~= nil and g.available() and g.phone.is_open() == true
    self.onPhone = onPhone   -- (review) the dynamic maker waits while the phone is up
    if p and p.phase == "scene" and not alive(p.ped) then   -- the person is gone: nothing of ours is left to wait for
        self.log(string.format("street: %s %s is gone (the scene's person)", p.lo, p.hi))
        Bridge.run("select clear")
        Bridge.run("partner agree clear")
        self.ours = false
        self:clearOffer()
    end
    self:hookerStep(now, me, x, y, z, onFoot)
    self:placeTryStep(now, x, y)
    if self.test then return end
    if self.sceneOn then
        if p and p.phase == "offer" then self:clearOffer() end   -- a scene of another kind plays: no offer
    else
        self:offerStep(now, onFoot, onPhone)
    end
end

-- ---------------------------------------------------------------- tests and events
function Street:nearestHooker()
    local x, y, z = coords(self.me)
    if not x then return nil end
    local best, bestD = nil, nil
    for _, r in ipairs(self.hookers) do
        local px, py, pz = coords(r.ped)
        if px and r.phase == "standing" then
            local d = dist(x, y, z, { px, py, pz })
            if bestD == nil or d < bestD then best, bestD = r, d end
        end
    end
    return best, bestD
end

function Street:scanLine()
    if not self.hookersOn then return "the option Street hookers is off" end
    local r, d = self:nearestHooker()
    if r and d <= NEAR_SPOT then
        return string.format("offer near %s: hooker (%s) made %s %s, %.1f m", r.spotName, r.level or "street", r.lo, r.hi, d)
    end
    local x, y = coords(self.me)
    local level, area = "street", nil
    if x then level, area = Street.levelAt(self.areas, x, y) end
    if not self:open(level) then return string.format("out of hours (%s, level %s)", self:hoursText(level), level) end
    return string.format("no hooker near (the spots: within %d m; you are %s, level %s)", NEAR_SPOT,
        if area then "in " .. area.name else "outside every area", level)
end

function Street:hookersLine()
    local per, byLevel, n = {}, { cheap = 0, street = 0, upscale = 0 }, 0
    for _, r in ipairs(self.hookers) do
        if r.phase == "standing" then
            n += 1
            byLevel[r.level or "street"] = (byLevel[r.level or "street"] or 0) + 1
            per[r.spotName] = per[r.spotName] or {}
            table.insert(per[r.spotName], r.lo .. " " .. r.hi)
        end
    end
    local parts = {}
    for name, who in pairs(per) do table.insert(parts, string.format("%s %d (%s)", name, #who, table.concat(who, ", "))) end
    table.sort(parts)
    local x, y = coords(self.me)
    local level, area = "street", nil
    if x then level, area = Street.levelAt(self.areas, x, y) end
    local hours = {}
    for _, name in ipairs(Street.LEVELS) do
        table.insert(hours, string.format("%s %s (%s)", name, self:hoursText(name), if self:open(name) then "open" else "closed"))
    end
    return string.format("street hookers: the option is %s; you are %s, level %s; hours %s; models passed the adult check: spots %d, dynamic cheap %d, street %d, upscale %d; %d standing (cheap %d, street %d, upscale %d; %d of them round the player; making round the player: %s%s)%s",
        if self.hookersOn then "on" else "off", if area then "in " .. area.name else "outside every area", level, table.concat(hours, ", "),
        #self.hookerModels, #self.levelModels.cheap, #self.levelModels.street, #self.levelModels.upscale, n, byLevel.cheap, byLevel.street,
        byLevel.upscale, self:countDynamic(nil), self.dynWhy or "free",
        if self.try then string.format("; a try %s: %s %.0f s", where(self.try.t), self.try.stage, (self.now or 0) - self.makingAt) else "",
        if n > 0 then ": " .. table.concat(parts, "; ") else "")
end

-- `street place test [n]` (1.3.3, the lead's fault 2: a hooker made behind a tower's planting): n points round the player
-- at the dynamic maker's middle ring (all of them, on the road or not), each asked of the core (`safecoord`: the point's
-- road, interior and ground, and the game's safe place for a ped for flags 0, 1 and 13), one line each. Nothing is made.
local PLACE_TEST_RING = 46
function Street:placeTest(n)
    local me = self.me
    if not me then
        self.log("street place test: the player was not read")
        return
    end
    n = math.clamp(n, 1, 24)
    local offsets = {}
    for i = 1, n do
        local a = (i - 1) / n * 2 * math.pi
        table.insert(offsets, { math.sin(a), math.cos(a) })
    end
    local points = Place.around(me, PLACE_TEST_RING, false, offsets)
    self.log(string.format("street place test: %d of %d points read, %d m round the player (nothing is made)", #points, n, PLACE_TEST_RING))
    for i, q in ipairs(points) do
        local deg = math.floor((i - 1) / n * 360 + 0.5)
        Bridge.run(string.format("quiet safecoord %.2f %.2f %.2f", q[1], q[2], q[3]), function(lines)
            local said = nil
            for _, l in ipairs(lines or {}) do
                if string.match(l, "^safecoord ") then said = l end
            end
            self.log(string.format("street place test %d of %d (%d deg): %s", i, #points, deg, said or "no answer"))
        end)
    end
end

-- `street place try [n]` (1.3.4, the lead: ten makings in a row on pavements before "Hookers round the map" may be on by
-- default): n hookers made one at a time round the player as the dynamic maker makes them (the place finder), each line
-- with where the place came from and where she stands (a goto line for a picture), each removed after TRY_KEEP s
function Street:placeTryStep(now, x, y)
    local pt = self.placeTry
    if not pt or self.making or now < pt.next or not x then return end
    if not self.hookersOn then
        self.placeTry = nil
        self.log("street place try: stopped (the option Street hookers was turned off)")
        return
    end
    if pt.left <= 0 then
        self.placeTry = nil
        self.log(string.format("street place try: done (%d making(s))", pt.total))
        return
    end
    pt.left -= 1
    pt.next = now + 4
    local level = Street.levelAt(self.areas, x, y)
    if level == "none" then level = "street" end
    self.log(string.format("street place try %d of %d (%s)", pt.total - pt.left, pt.total, level))
    self:makeHooker({ key = "try", name = "the place try", level = level, dynamic = true, near = DYN_CAP, tryKeep = TRY_KEEP })
end

-- `street here <level> [radius]`: the player's place as a line for the people data's hooker_areas
function Street:hereLine(level, radius)
    local x, y = coords(self.me)
    if not x then return "street here: the player's place cannot be read now" end
    if level ~= "none" and not self.levels[level] then return "street here: the level is cheap, street, upscale or none (not " .. tostring(level) .. ")" end
    local r = radius or AREA_RADIUS
    local line = Street.areaLine(string.format("%s %d %d", level, math.floor(x + 0.5), math.floor(y + 0.5)), x, y, r, level)
    return "street here: paste into hooker_areas in hotcofvie_people.luau: " .. line
end

function Street:script(text)
    if text == "menu opened" or text == "menu closed" then
        self.menuOpen = text == "menu opened"
        return
    end
    local map = string.match(text, "^hookers map ([01])$")   -- (1.3.3) Hookers round the map
    if map then
        local on = map == "1"
        if on ~= self.mapOn then
            self.mapOn = on
            self.log("street: hookers round the map " .. (if on then "on" else "off (the six spots' hookers only)"))
        end
        return
    end
    local option = string.match(text, "^hookers option ([01])$")
    if option then
        local on = option == "1"
        if on ~= self.hookersOn then
            self.hookersOn = on
            self.log("street: the option Street hookers is " .. (if on then "on" else "off"))
        end
        return
    end
    if string.match(text, "^focus hold [01]$") then return end   -- the core's Focus hold gates the focus itself
    local lo, hi, model = string.match(text, "^focus (%x+) (%x+) (%x+)$")
    if lo then
        self.focus = { lo = string.upper(lo), hi = string.upper(hi), model = string.upper(model) }
        return
    elseif text == "focus none" then
        if self.focus and not self.focus.lostAt then self.focus.lostAt = self.now or 0 end   -- kept FOCUS_MEMORY s
        return
    end
    local placeN = string.match(text, "^street place test%s*(%d*)$")
    if placeN then
        table.insert(self.later, function() self:placeTest(tonumber(placeN) or 10) end)
        return
    end
    local tryN = string.match(text, "^street place try%s*(%d*)$")
    if tryN then
        local n = math.clamp(tonumber(tryN) or 10, 1, 20)
        if not self.hookersOn then
            self.log("street place try: not started (the option Street hookers is off)")
        else
            self.placeTry = { left = n, total = n, next = 0 }
            self.log(string.format("street place try: %d making(s) round the player with the place finder, one at a time, each removed after %d s", n, TRY_KEEP))
        end
        return
    end
    local hereLevel, hereRadius = string.match(text, "^street here (%a+)%s*(%d*)$")
    if hereLevel then
        table.insert(self.later, function() self.log(self:hereLine(hereLevel, tonumber(hereRadius))) end)
        return
    elseif text == "street here" then
        table.insert(self.later, function() self.log("street here: say the level: street here cheap|street|upscale|none [radius]") end)
        return
    end
    if text == "street scan" then
        table.insert(self.later, function() self.log("street scan: " .. self:scanLine()) end)
    elseif text == "street hookers" then
        table.insert(self.later, function() self.log(self:hookersLine()) end)
    elseif string.match(text, "^street test") then
        local word, keep = string.match(text, "^street test (%a+)%s*(%a*)$")
        if word == "keep" then word, keep = nil, "keep" end
        table.insert(self.later, function() self:startTest(word, keep == "keep") end)
    elseif string.match(text, "^hotcoffee started ") then
        self.sceneOn = true
    elseif string.match(text, "^hotcoffee ended ") then
        self.sceneOn = false
        self.sceneEndAt = self.now or 0   -- (review) any scene's end: nothing made, removed or re-tasked for STILL_AFTER s
        self:sceneEnded(self.now or 0)
    end
end

-- keep (1.3.4, the lead's look at "Both"): the scene is not stopped after 2 s; it plays until the player stops it
-- (`hcstop`), then the test ends as it does (the selection cleared, she is let go, the money given back)
function Street:startTest(word, keep)
    if self.test then return end
    if self.pick then
        self.log("street test: not tried: an offer or a scene is on")
        return
    end
    local rec, d = self:nearestHooker()
    if not rec or d > SERVICE_AT then
        self.log("street test: not tried: no hooker within " .. SERVICE_AT .. " m (" .. self:scanLine() .. ")")
        return
    end
    local service = word and Street.LABELS[word] and word or Street.SERVICES[1]
    local p = { phase = "offer", key = rec.key, kind = "hooker", role = self.levels[rec.level] or self.roles.hooker, level = rec.level, lo = rec.lo, hi = rec.hi, model = rec.model,
        ped = rec.ped, rec = rec, service = service }
    if service == "both" then   -- (1.3.4, T) the second one first, as the offer finds her
        local other, price = self:bothFor(p)
        if not other then
            self.log("street test: not tried: " .. tostring(price))
            return
        end
        p.both, p.bothPrice = other, price
    end
    self.pick = p
    self.test = { t0 = self.now, step = "pay", notes = { "offered (hooker), " .. service .. " "
        .. dollars(if service == "both" then p.bothPrice else Street.price(p.role, service)) },
        paid = 0, p = p, rec = rec, keep = keep == true }
    self:pay(p, true)
    if p.phase == "offer" then self:testEnd(false, "pay: " .. tostring(p.lastError)) end
end

function Street:testEnd(ok, why)
    local t = self.test
    if not t then return end
    self.test = nil
    if self.pick and self.pick.phase == "scene" then Bridge.run("hcstop") end
    if self.pick == t.p then
        Bridge.run("select clear")
        Bridge.run("partner agree clear")
        self:clearOffer()
    end
    local back = if t.paid > 0 then Money.give(t.paid, "the street test") else true
    self.log(string.format("street test: %s: %s %s near %s: %s; %s given back%s", if ok then "ok" else "failed",
        t.p.lo or "?", t.p.hi or "?", t.rec.spotName, if ok then table.concat(t.notes, ", ") else why, dollars(t.paid),
        if back then "" else " (NOT confirmed)"))
end

function Street:testTick()
    local t = self.test
    local p = t.p
    if t.step ~= "kept" and self.now - t.t0 > TEST_LONGEST then
        self:testEnd(false, "timed out at " .. t.step)
    elseif t.step == "pay" then
        if p.phase == "scene" then
            t.paid += p.paid or 0
            table.insert(t.notes, "the adult check passed")
            table.insert(t.notes, "the scene " .. tostring(p.scene) .. " started by itself (" .. dollars(p.paid or 0) .. " charged, confirmed)")
            if t.keep then
                t.step = "kept"
                self.log("street test: the scene is kept: it plays until you stop it (hcstop); the money is given back then")
            else
                t.step, t.stopAt = "stop", self.now + 2
            end
        elseif p.phase == "offer" and p.lastError then
            self:testEnd(false, "pay: " .. p.lastError)
        elseif self.pick ~= p then
            self:testEnd(false, "pay: the offer ended")
        end
    elseif t.step == "kept" then
        if self.sceneOn then t.seenOn = true end   -- the core's "started" may come a tick after the scene's phase
        if (t.seenOn and not self.sceneOn) or self.pick ~= p then   -- stopped by the player
            table.insert(t.notes, "kept, then stopped")
            t.step, t.endBy, t.t0 = "ended", self.now + 25, self.now
        end
    elseif t.step == "stop" and self.now >= t.stopAt then
        Bridge.run("hcstop")
        table.insert(t.notes, "stopped")
        t.step, t.endBy = "ended", self.now + 25
    elseif t.step == "ended" then
        if self.pick == nil and not self.sceneOn then
            table.insert(t.notes, "the selection cleared, she is let go")
            self:testEnd(true)
        elseif self.now > t.endBy then
            self:testEnd(false, "the scene did not end")
        end
    end
end

function Street:close()
    local p = self.pick
    if p and p.phase == "scene" then Bridge.run("select clear") end
    self:clearOffer()
    self.test = nil
    self.hookers, self.byKey = {}, {}
    self.made:close()
end

return Street
