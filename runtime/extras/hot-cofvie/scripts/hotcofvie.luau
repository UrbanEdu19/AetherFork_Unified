-- Hot CofVIe's script side: the bridge to the mod's core, money, and the people the mod knows (scripts/lib/hotcofvie_*).
--
-- At load, once the game has a wallet (a save is in; at most 2 minutes' wait): every person's model goes to the core's
-- adult check (`adultcheck model`); one it refuses, or that gets no answer, is dropped, with a line in the mod's log.
-- Then one line: "scripts: bridge ready, N people (M dropped), wallet <balance>".
--
-- Event hotcofvie.script "selftest" (the core's `script selftest`; the release check): 1 charged and given back (given
-- and charged back on an empty wallet), `nearby 40`, and one line in the mod's log:
-- "script selftest: bridge ok, money ok (a -> b -> a), people N, nearby K".
--
-- The launcher opens from the mod's tile on the phone's home screen, or with the phone open from the launcher key
-- (keys.ini launcher: F8, F12 on vodka by setup's default, Order 39; our page drawer, drawn from vise.ui.on_hud; #8's
-- launcher rows):
-- - Relationships (scripts/lib/hotcofvie_relationships.luau): the adults within 15 m (RULES.near), their level, Chat,
--   Spend time together, Ask (may a scene be asked of them: yes, or no and why), Come along with me / Go back to your
--   plans (#8's "Ask for help": they join the player's group, from 30 points), Ask to date / Just friends (from 50)
--   and the next person. Events hotcofvie.script "ask nearest", "chat nearest", "time nearest", "along nearest",
--   "date nearest" (tests, the release check) do the same for the nearest adult within 40 m and say it in the mod's
--   log ("script ask: yes|no: <reason>", "script along: <name>: <level>: <what they said>").
-- - People cards (scripts/lib/hotcofvie_cards.luau): the saved person cards behind Relationships (affection = the old
--   score, trust, mood, kind, history); the page's row shows the mood word and "Trust n" when set. Event
--   hotcofvie.script "people" lists the played character's cards in the mod's log, "people <key or name>" one in full.
-- - Club VIP (scripts/lib/hotcofvie_club.luau): the club the player is in, its dancers, the owner's option to undress
--   some of them (off by default). In the game's own VIP (a lap dance in a booth, $1,000: a dancer by the bar asks the
--   player for a dance): "Tip for more", a scene there with the dancer's double, paid; our only line in the world. The
--   page is a status page (the page's own visit, #8's talk and private dance, was taken out on 2026-12-14). Events
--   hotcofvie.script "club scan" and "club vip test" (the release check).
-- - Palmline and Night Market (scripts/lib/hotcofvie_apps.luau, hotcofvie_meet.luau): the phone apps' meetups.
-- - Street services (scripts/lib/hotcofvie_street.luau, 1.3.2): on foot only, no page: holding the focus key on a vagrant (the
--   people data's street_service role) or on a hooker made at a street spot at night (its hooker role) offers Hand,
--   Oral or Sex for a price on our prompt line; paid once the scene has started. Events hotcofvie.script "street scan",
--   "street hookers" and "street test" (the release check). The roles' models go through the adult check at load too.
-- Back on a page goes back to the launcher; Back on the launcher, or the launcher key, closes. Event hotcofvie.script "tile off" /
-- "tile on" (tests): the phone tile not asked for / asked for, kept in the script's storage (below, tileTick).
local GameUI = require("game_ui")
local Adult = require("hotcofvie_adult")   -- (1.3.3) the load-time adult check of models, in lists
local Apps = require("hotcofvie_apps")
local Bridge = require("hotcofvie_bridge")
local Club = require("hotcofvie_club")
local Commands = require("hotcofvie_commands")   -- the scripts' commands (org/registries)
local Hold = require("hotcofvie_hold")
local Keep = require("hotcofvie_keep")   -- companions that stay (Order 28)
local Lead = require("hotcofvie_lead")
local Lines = require("hotcofvie_lines")   -- (1.3.3) what people say (config/lines/en.ini, from the core)
local Made = require("hotcofvie_made")   -- (1.3.3) the made people: make, adult check, hold, let go, remove
local Meet = require("hotcofvie_meet")
local Money = require("hotcofvie_money")
local Page = require("hotcofvie_page")
local Data = require("hotcofvie_people")
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on
local Place = require("hotcofvie_place")
local Prompt = require("hotcofvie_prompt")   -- our prompt line (Order 26): its button, its look, its place
local Relationships = require("hotcofvie_relationships")
local People = require("hotcofvie_cards")   -- the saved person cards (People framework v1)
local Street = require("hotcofvie_street")
local Npcs = require("npc_director")

local people = {}        -- the people the adult check passed
local roleModels = {}    -- [role] = the role's models the adult check passed (the people data's roles: street_service, hooker)
local dropped = 0
local phase = "wait"     -- wait (no wallet yet), asking, report, ready
local asked, answered = 0, 0
local waitedOut = false
local selftest = false

local function modLog(text)
    Bridge.run("log " .. text)
end
Prompt.setLog(modLog)   -- (Order 35) each press of our line's button: seen, or not taken and why
Lines.setLog(modLog)    -- (1.3.3) a line the file lacks: said once

local function ask()
    phase = "asking"
    -- (1.3.3) what people say (config/lines/en.ini): the core's table, read in pages alongside the adult checks
    Lines.load(Bridge.run, function(keys, pages)
        modLog(if keys > 0 then string.format("scripts: %d lines read from the core (%d pages)", keys, pages)
            else "scripts: no lines from the core (lines\\en.ini missing, or an older core): messages stay empty")
    end)
    -- (1.3.3, the owner: "a better more efficient low impact way to do adult check?") Every model in a few questions of up
    -- to 40 (hotcofvie_adult.luau: the core's `adultcheck list`), a model asked once however many people and roles
    -- carry it; a model with no verdict, or no answer, is refused (fail closed, as before)
    local waiting = {}   -- [KEY] = { callbacks }
    local keys = {}
    local function want(model, callback)
        local k = Adult.key(model)
        if not waiting[k] then
            waiting[k] = {}
            table.insert(keys, k)
        end
        table.insert(waiting[k], callback)
        asked += 1
    end
    -- the roles first, the street spots' role (hooker) first of them, then the people
    -- (1.3.3) the hooker levels' models are roles of their own for the check: "hooker_cheap", "hooker_street", "hooker_upscale"
    local checked, order = {}, {}
    for roleName, role in pairs(Data.roles or {}) do checked[roleName] = role end
    for levelName, level in pairs(Data.hooker_levels or {}) do checked["hooker_" .. levelName] = level end
    for roleName in pairs(checked) do table.insert(order, roleName) end
    table.sort(order, function(a, b)
        if (a == "hooker") ~= (b == "hooker") then return a == "hooker" end
        return a < b
    end)
    for _, roleName in ipairs(order) do   -- the roles' models (a role that is off: not yet)
        local role = checked[roleName]
        if not role.off then
            roleModels[roleName] = {}
            for _, m in ipairs(role.models or {}) do
                want(m.model, function(adult, why)
                    if adult then
                        table.insert(roleModels[roleName], m)
                    else
                        modLog(string.format("scripts: the %s role's model %s (%s) left out: %s", roleName, m.model, m.name, why))
                    end
                end)
            end
        end
    end
    for _, person in ipairs(Data.people) do
        want(person.model, function(adult, why)
            if adult then
                table.insert(people, person)
            else
                dropped += 1
                modLog(string.format("scripts: %s (model %s) dropped: %s", person.name, person.model, why))
            end
        end)
    end
    if asked == 0 then
        phase = "report"
        return
    end
    Adult.ask(keys, Bridge.run, function(key, adult, why)
        for _, callback in ipairs(waiting[key] or {}) do
            answered += 1
            local ok, err = pcall(callback, adult, why)
            if not ok then modLog("scripts: the adult check's answer for " .. key .. " failed: " .. tostring(err)) end
        end
        waiting[key] = nil
        if answered == asked then phase = "report" end
    end)
end

vise.timer.after(120000, function()
    waitedOut = true
end)

local rel = Relationships.new(Data.people)   -- the people the adult check passes replace these when it has answered
local now = 0                                 -- seconds since the script started (the cooldowns)
local outfitHold                              -- `script outfit ...` (research; below)
local outfitProbe                             -- `script outfit probe <model>` (Order 27; below)
local sourceHold                              -- `script source hold <lo> <hi> <tone>` (Order 27; below)
local partnerBody                             -- the core's "partner body <lo> <hi> <tone> <items>" (review 2026-12-15; below)
local myModel = nil                           -- the player character's model (the records are per player character)
local scriptAsk = nil                         -- "ask", "chat" or "time": a hotcofvie.script event for the nearest adult
local scriptAskFor = nil                      -- { lo, hi }: `script ask <lo> <hi>`, that person
local sceneClosesPage = false                 -- a scene started: an open page of ours is closed on the next tick
local pageTest = nil                          -- { name, untilAt }: `script page <name>`, a page shown without the phone
local appsTest = false                        -- `script apps test`
local onTick = {}                             -- work the bridge's answers (events) leave for the next tick (natives)
local tileSwitchAsked = nil                   -- `script tile on|off`: true / false, run on the next tick
local tileLookAsked, phoneTilesAsked = nil, false
local phoneQuadAsked = nil
local phoneRectAsked = nil                    -- `script phone rect <x> <y> <w> <h> | clear | ""`: on the next tick
local nativeAsked = nil                       -- (1.3.4) `script phone native on|off|status`: on the next tick
local club = Club.new(rel, Data, function(text) Bridge.run("log " .. text) end)
local meet = Meet.new(rel, Data, function(text) Bridge.run("log " .. text) end)
local street = Street.new(rel, Data, function(text) Bridge.run("log " .. text) end)

-- (Order 41) The core's status line in the game's own hint box (VISE's GameUI.hint: the game's help text, top left):
-- every 5 s the core is told the scripts show it (`quiet statusui on`; it then sends each status as "status <text>"
-- and leaves its own line out, except with the menu open); when the hint box fails once, the core gets its line back
-- (`statusui off`) for this session. The scene's rhythm lines (PERFECT, Miss) stay the core's own.
-- OFF (the owner, 2026-12-15 00:1x, on seeing it: "Don't use in game notifications ... they stay too long and take up too
-- much of screen. Just put the notifications in the top right like how before. Smaller text maybe."): the scripts never
-- ask for it, so the core keeps drawing its own line. Nothing of the mod goes through the game's hint box or its
-- notifications. Left in place, switched off, in case he wants it for some one thing later.
local STATUS_IN_HINT_BOX = false
local statusUiAskAt, statusUiBroken, statusUiSaid = -math.huge, false, false
local function statusUiTick()
    if not STATUS_IN_HINT_BOX then return end
    if statusUiBroken or now - statusUiAskAt < 5 then return end
    if type(GameUI.hint) ~= "function" or not vise.native.available() then return end
    statusUiAskAt = now
    Bridge.run("quiet statusui on")
end
-- (Order 42) The scene's button rows in the game's look (hotcofvie_prompt.luau draws them): every 5 s the core is told
-- the scripts draw them (`quiet scenerows on`; it then sends them as "scenerows ..." and leaves its own out); when the
-- UI kit fails, `scenerows off` gives the core its rows back
local rowsAskAt, rowsOn = -math.huge, false
local function sceneRowsTick()
    if Prompt.canDraw() then
        if now - rowsAskAt >= 5 then
            rowsAskAt, rowsOn = now, true
            Bridge.run("quiet scenerows on")
        end
    elseif rowsOn then
        rowsOn = false
        Bridge.run("scenerows off")
        modLog("scenerows: the UI kit failed: the core draws the scene's rows again")
    end
end

local function statusShow(text)
    if not STATUS_IN_HINT_BOX or statusUiBroken then return end
    local body = if string.sub(text, 1, 10) == "Hot coffee" then text else "Hot CofVIe: " .. text
    if #body > 250 then body = string.sub(body, 1, 247) .. "..." end
    local ok, id, err = pcall(GameUI.hint, "", body, 5)
    if ok and type(id) == "number" and id ~= 0 then
        if not statusUiSaid then
            statusUiSaid = true
            modLog("status: shown in the game's hint box")
        end
        return
    end
    statusUiBroken = true
    Bridge.run("statusui off")
    modLog("status: the game's hint box failed (" .. tostring(if ok then err or id else id) .. "): the mod's own status line again")
end

-- (Order 48) `script swap lucia|jason`: the story character made the player, the way of VISE v0.6.0's example
-- scripts\examples\protagonist_switcher.luau (MIT, letilav0; its notes docs\re-deep\player-swap-and-mods-1.0.2.1.md):
-- only its "Path A", PLAYER::_CHANGE_PLAYER_TO_PED (0, her ped, false, false, false), which needs her ped already
-- in the world and ready (the partner's ped, else her persistent character's ped); never the async way (it needs a
-- script thread and crashes without one). Not while the game swaps already. Every outcome logged ("swap <who>: ...")
local PERSCHAR_JASON, PERSCHAR_LUCIA = 0x072B3FF4, 0xD058819F
local function swapStory(who: string)
    local target = if who == "lucia" then PERSCHAR_LUCIA else PERSCHAR_JASON
    local function call(name: string, sig: string, ...)
        local ok, a = Perf.ncall(name, sig, ...)
        if ok then return a end
        return nil
    end
    local function exists(h): boolean
        return h ~= nil and vise.native.handle_valid(h) and call("ENTITY::DOES_ENTITY_EXIST", "h->b", h) == true
    end
    if call("PLAYER::_GET_PLAYER_CHARACTER_SWAP_ACTIVE", "->b") == true then
        modLog("swap " .. who .. ": the game is swapping already") return
    end
    local cur = call("PLAYER::_GET_PLAYER_CHARACTER_HASH", "i32->u32", 0)
    if cur == nil then modLog("swap " .. who .. ": the player's character was not read") return end
    if cur == target then modLog("swap " .. who .. ": already the player") return end
    local ped, from = nil, nil
    if call("PLAYER::_GET_PARTNER_PLAYER_CHARACTER_HASH", "->u32") == target then
        local p = call("PLAYER::_GET_PARTNER_PED", "->h")
        if exists(p) then ped, from = p, "the partner's ped" end
    end
    if ped == nil and call("PERSCHAR::_IS_PERSISTENT_CHARACTER_ENTITY_READY", "u32->b", target) ~= false then
        local pc = call("PERSCHAR::_QUERY_PERSCHAR_INDEX_FROM_HASH", "u32->h", target)
        if pc ~= nil and vise.native.handle_valid(pc) then
            local p = call("PERSCHAR::_GET_PERSCHAR_PED_INDEX", "h->h", pc)
            if exists(p) then ped, from = p, "her persistent character" end
        end
    end
    if ped == nil then modLog("swap " .. who .. ": not in the world now (no ped to take; go where she is)") return end
    if ped == call("PLAYER::PLAYER_PED_ID", "->h") then modLog("swap " .. who .. ": that ped is the player's") return end
    if call("PLAYER::_IS_PROTAGONIST_PED_READY_FOR_SWITCH", "h->b", ped) ~= true then
        modLog("swap " .. who .. ": found (" .. from .. ") but not ready to be taken yet; try again in a moment") return
    end
    local ok, took = Perf.ncall("PLAYER::_CHANGE_PLAYER_TO_PED", "i32,h,b,b,b->b", 0, ped, false, false, false)
    modLog("swap " .. who .. ": " .. (if not ok then "the native failed: " .. tostring(took)
        elseif took == true then "done (" .. from .. ")" else "the game refused it"))
end

-- (Order 65, tests; the owner: "probably spawn car somewhere slightly else. keeps spawning on a wall and you just
-- spawned 2") The car `car make` made last, found after the game made it (VISE::_CREATE_VEHICLE gives no handle):
-- the next `car make` removes it first and `car remove` removes it, only when nobody sits in it (as VISE's examples:
-- made a mission entity, then VEHICLE::DELETE_VEHICLE on a 16-byte copy of its handle, ENTITY::DELETE_ENTITY if that
-- fails). Forgotten when the scripts reload. One log line each.
local carMade = nil   -- { h = handle, model = "0x<16 hex>" }
local function carCall(name: string, sig: string, ...)
    local ok, a = Perf.ncall(name, sig, ...)
    if ok then return a end
    return nil
end

-- The handle it left behind (someone sits in it), else nil
local function carMadeRemove(why: string)
    local c = carMade
    carMade = nil
    if c == nil then
        if why == "car remove" then modLog("car remove: no car made by car make to remove") end
        return nil
    end
    local h = c.h
    local lo, hi = Relationships.handle_text(h)
    local there = vise.native.handle_valid(h) and carCall("ENTITY::DOES_ENTITY_EXIST", "h->b", h) == true
    local model = if there then carCall("ENTITY::GET_ENTITY_MODEL", "h->u64", h) else nil
    if not there or (model ~= nil and model ~= c.model) then
        modLog(string.format("%s: the last car made (%s %s) is gone already: forgotten", why, lo, hi))
        return nil
    end
    local driverFree = carCall("VEHICLE::IS_VEHICLE_SEAT_FREE", "h,i32->b", h, -1)
    local passengers = carCall("VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS", "h->i32", h)
    if driverFree ~= true or passengers ~= 0 then
        modLog(string.format("%s: the last car made (%s %s) is left where it is: someone sits in it (driver's seat %s, "
            .. "passengers %s); forgotten", why, lo, hi, if driverFree == true then "free" elseif driverFree == false
            then "taken" else "not read", tostring(passengers)))
        return h
    end
    Perf.ncall("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
    local how = "VEHICLE::DELETE_VEHICLE"
    local b = buffer.create(16)
    buffer.writestring(b, 0, h, 16)
    local ok, err = Perf.ncall(how, "buf->", b)
    if not ok then
        how = "ENTITY::DELETE_ENTITY"
        local b2 = buffer.create(16)
        buffer.writestring(b2, 0, h, 16)
        ok, err = Perf.ncall(how, "buf->", b2)
    end
    local gone = carCall("ENTITY::DOES_ENTITY_EXIST", "h->b", h) ~= true
    modLog(string.format("%s: the last car made (%s %s) %s", why, lo, hi,
        if not ok then "was not removed: " .. tostring(err) elseif gone then "removed (" .. how .. ")"
        else "told to go (" .. how .. "); the game takes it out by the next frame (seen 2026-12-15: gone a moment later)"))
    return nil
end

-- (Order 65) The nearest road node to a point and the road's heading there (PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING,
-- "v3,buf,buf,i32->b" by VISE's notes: the point, the node's place and heading out, the node type: 1 any road). The
-- place read as a packed vector (x, y, z at 0, 4, 8), else as 8-byte cells; the heading taken as radians unless it is
-- past a full turn (then degrees, GTA V's way). { x, y, z, heading (radians), raw heading, layout } or nil and why.
local function roadNode(px: number, py: number, pz: number)
    local pos, head = buffer.create(32), buffer.create(16)
    local ok, found = Perf.ncall("PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING", "v3,buf,buf,i32->b",
        px, py, pz, pos, head, 1)
    if not ok then return nil, "the native failed: " .. tostring(found) end
    if found ~= true then return nil, "the game found no road node" end
    local function near(x: number, y: number, z: number): boolean
        return x == x and y == y and z == z and math.abs(x - px) < 500 and math.abs(y - py) < 500 and math.abs(z - pz) < 100
    end
    local x, y, z, layout = buffer.readf32(pos, 0), buffer.readf32(pos, 4), buffer.readf32(pos, 8), "packed"
    if not near(x, y, z) then
        local x8, y8, z8 = buffer.readf32(pos, 0), buffer.readf32(pos, 8), buffer.readf32(pos, 16)
        if not near(x8, y8, z8) then
            return nil, string.format("the node's place read makes no sense (%.1f %.1f %.1f; as cells %.1f %.1f %.1f)",
                x, y, z, x8, y8, z8)
        end
        x, y, z, layout = x8, y8, z8, "8-byte cells"
    end
    local raw = buffer.readf32(head, 0)
    if raw ~= raw then return nil, "the node's heading read makes no sense" end
    local h = if math.abs(raw) > 2 * math.pi + 0.01 then math.rad(raw) else raw
    return { x = x, y = y, z = z, h = h, raw = raw, layout = layout }
end

local sceneEndedAt = nil    -- the last scene's end (the companion stays out of the group 20 s after it)
local focusLo, focusHi = nil, nil   -- (Order 60) the person the player focuses (the game's interaction target)
-- (org/registries) The core's "hotcofvie.script" events and `script <text>`: a table of commands (hotcofvie_commands.luau),
-- each run in this order for every text (one text may serve several, as before); a lib adds its own with
-- Commands.add in its file (Commands.ctx: the next tick, the log, the time).
Commands.ctx.later = function(run) table.insert(onTick, run) end
Commands.ctx.log = function(text) modLog(text) end
Commands.ctx.now = function() return now end
Commands.add("selftest", function(payload)
    if payload == "selftest" then selftest = true end
end)
Commands.add("<verb> nearest", function(payload)
    local verb = type(payload) == "string" and string.match(payload, "^(%a+) nearest$")
    if verb == "ask" or verb == "chat" or verb == "time" or verb == "along" or verb == "date" then scriptAsk = verb end
end)
Commands.add("ask <lo> <hi>", function(payload)
    local lo, hi = string.match(payload, "^ask (%x+) (%x+)$")
    if lo then scriptAskFor = { lo = string.upper(lo), hi = string.upper(hi) } end
end)
Commands.add("page <name>", function(payload)
    local name = string.match(payload, "^page (%a+)$")
    if name then pageTest = { name = name, untilAt = now + 6 } end
end)
Commands.add("apps test", function(payload)
    if payload == "apps test" then appsTest = true end
end)
Commands.add("scenerows", function(payload)
    if string.sub(payload, 1, 10) == "scenerows " then Prompt.sceneRows(payload) end   -- (Order 42) no natives
end)
-- (1.3.3) `script perf on|off`: the tick's sections timed, the natives counted, one line every 10 s in VISE's log
-- (hotcofvie_perf.luau); `script perf`: the line now
local perfSent = 0
local function perfExtra()
    local amb, made = 0, 0
    for _ in pairs(rel.ambient or {}) do amb += 1 end
    for _, line in ipairs(Made.status()) do
        local n = string.match(line, "^made: %S+: (%d+) now")
        if n then made += tonumber(n) :: number end
    end
    local b = Bridge.stats()
    local sent = b.sent - perfSent
    perfSent = b.sent
    return { ["bridge/s"] = sent, ["bridge out"] = b.out, ["bridge waiting"] = b.waiting, ["ambient people"] = amb,
        ["street hookers"] = #street.hookers, ["club dancers"] = #(club.dancers or {}), ["made people"] = made }
end
Commands.add("lines", function(payload)
    -- (1.3.3) `script lines <key> [kind]`: the line the scripts would say now (from the core's table), and whether it is loaded
    local key, kind = string.match(payload, "^lines (%S+) ?(%S*)$")
    if not key then return end
    local said = Lines.text(key, if kind ~= "" then kind else nil, { name = "Lucia", price = "$60", n = 2, reason = "a test" })
    modLog(string.format("scripts: lines %s%s -> \"%s\"%s", key, if kind ~= "" then " / " .. kind else "", said,
        if Lines.loaded() then "" else " (not loaded)"))
end)
Commands.add("perf", function(payload)
    local arg = string.match(payload, "^perf ?(%a*)$")
    if arg == nil then return end
    if arg == "on" or arg == "off" then
        Perf.set(arg == "on")
        perfSent = Bridge.stats().sent
        modLog("perf: the scripts' measuring is " .. arg .. (if arg == "on" then " (a line every 10 s in VISE's log)" else ""))
    elseif arg == "" then
        modLog(if Perf.on() then Perf.line(perfExtra) else "perf: off (`script perf on`)")
    end
end)
Commands.add("made people", function(payload)
    -- (1.3.3) the made people's scene hold (hotcofvie_made.luau): nothing removed or moved on while a scene plays or in
    -- the 20 s after; `script made`: one line per owner
    if string.sub(payload, 1, 18) == "hotcoffee started " then Made.sceneStarted()
    elseif string.sub(payload, 1, 16) == "hotcoffee ended " then Made.sceneEnded(now)
    elseif payload == "made" then
        for _, line in ipairs(Made.status()) do modLog(line) end
    end
end)
Commands.add("scene starts", function(payload)
    -- (1.3.3, the lead's J) a start that got ready over a few ticks: its word to whoever asked (Bridge.runStart)
    Bridge.startEvent(payload)
end)
Commands.add("hotcoffee started", function(payload)
    -- (2026-12-15) a scene started: a page of ours left open stood over the scene's button rows (the release
    -- check's picture of the street's scene): closed
    if string.sub(payload, 1, 18) == "hotcoffee started " then
        sceneClosesPage = true
        rel.resultTaken = {}   -- (1.3.3) a new scene: no partner's result counted yet
    end
end)
Commands.add("hotcoffee person", function(payload)
    -- (1.3.3, split meters) each partner's result at a scene's end grows her card (DESIGN-film-group-meters.md 1.5)
    if string.sub(payload, 1, 17) ~= "hotcoffee person " then return end
    local r = Relationships.parse_result(payload)
    if not r then
        modLog("people: a scene's result not read: " .. payload)
        return
    end
    if not myModel then return end
    local ok, c, said = pcall(rel.scene_result, rel, myModel, r)
    if not ok then
        modLog("people: a scene's result failed: " .. tostring(c))
    elseif c then
        modLog("people: " .. said)
    end
end)
Commands.add("partner body", function(payload)
    -- (review 2026-12-15) a scene's partner without body details: her tone's source held, then the core's profile
    local pbLo, pbHi, pbTone, pbItems = string.match(payload, "^partner body (%x+) (%x+) ([%w_]+) (.+)$")
    if pbLo then table.insert(onTick, function() partnerBody(pbLo, pbHi, pbTone, pbItems) end) end
end)
Commands.add("hotcoffee bond", function(payload)
    -- (2026-12-15) a satisfied finish with the other story character, Auto play off: their bond grows a step
    local bondName, bondAuto = string.match(payload, "^hotcoffee bond (%a+) ([01])$")
    if bondName and myModel and rel:takeResult(bondName) then   -- (1.3.3) split meters: her result grew the card already
        modLog("bond: " .. bondName .. ": counted with the scene's result")
    elseif bondName and myModel then
        local raised = rel:story_bond(myModel, bondName, bondAuto == "1")
        modLog("bond: " .. bondName .. (if raised then " grew closer (a satisfied finish, Auto play off)" else " unchanged"))
    end
end)
Commands.add("people", function(payload)
    -- `script people` lists the played character's saved cards, `script people <key or name>` shows one
    local arg = string.match(payload, "^people ?(.*)$")
    if arg == nil or not myModel then return end
    for _, line in ipairs(rel:cards():report(myModel, arg, Relationships.RULES, People.clock())) do modLog(line) end
end)
Commands.add("swap", function(payload)
    -- (Order 45/48, tests) `script swap lucia|jason`: that story character becomes the player (swapStory below,
    -- VISE's example protagonist switcher's way). Not in a scene or within 20 s of one (a ped moved then has frozen
    -- the game); natives on the next tick
    local swapTo = string.match(payload, "^swap (%a+)$")
    if swapTo == "lucia" or swapTo == "jason" then
        if street.sceneOn or (sceneEndedAt ~= nil and now - sceneEndedAt < 20) then
            modLog("swap " .. swapTo .. ": not now (a scene plays, or ended less than 20 s ago)")
        else
            table.insert(onTick, function() swapStory(swapTo) end)
        end
    end
end)
Commands.add("status", function(payload)
    local statusText = string.match(payload, "^status (.+)$")
    if statusText then table.insert(onTick, function() statusShow(statusText) end) end   -- (Order 41) natives: tick
end)
Commands.add("candidate", function(payload)
    -- (2026-12-14) the core names a person it may change: her model's outfit held (hotcofvie_hold.luau)
    local cLo, cHi, cWhy = string.match(payload, "^candidate (%x+) (%x+) ?(.*)$")
    if cLo then
        table.insert(onTick, function()
            Hold.ped(Relationships.handle(cLo, cHi), string.upper(cLo), string.upper(cHi), if cWhy ~= "" then cWhy else "the core", now, modLog)
        end)
    end
end)
Commands.add("meet make", function(payload)
    -- Order 20 (tests): `meet make <profile id>`: that person met here as the meetup makes her, without her
    -- profile's body details at the join (a survey puts them on itself); `meet make <profile id> body`
    -- (2026-12-15): with them, as a booked meetup gives her (the release's pictures: a companion made without them
    -- has the game's bare body, no nipples or genitals); `meet home`: she is sent home
    local makeId, makeBody = string.match(payload, "^meet make (%S+)%s*(%a*)$")
    if makeId then
        table.insert(onTick, function()
            local found = nil
            for _, pr in ipairs(people) do
                if pr.id == makeId then found = pr end
            end
            if not found then
                modLog("meet make: " .. makeId .. ": not among the people (unknown, or the adult check refused)")
                return
            end
            local ok, words = meet:book(found, { name = "here", here = true }, "palmline", { noBody = makeBody ~= "body" })
            modLog(string.format("meet make: %s (%s): %s%s", found.name, makeId, if ok then "booked here" else tostring(words),
                if makeBody == "body" then ", with her profile's body details" else ""))
        end)
    end
end)
Commands.add("meet home", function(payload)
    if payload == "meet home" then table.insert(onTick, function() meet:sendHome() end) end
end)
Commands.add("outfit hold / release", function(payload)
    -- (tests, 2026-12-14) `outfit hold <lo> <hi>` / `outfit release <lo> <hi>|all`: her model's own outfit held or let
    -- go by hand (hotcofvie_hold.luau holds it for every person the mod may change)
    local holdWay, holdLo, holdHi = string.match(payload, "^outfit (%a+) (%x+) (%x+)$")
    if payload == "outfit release all" then holdWay = "release all" end
    if holdWay then table.insert(onTick, function() outfitHold(holdWay, holdLo, holdHi) end) end
end)
Commands.add("outfit probe", function(payload)
    -- (Order 27, research) `outfit probe <model, 16 hex>`: a ped of that model made, her outfit read, removed;
    -- `source hold <lo> <hi> <tone>`: that tone's source models held for her (before a survey by hand)
    local probeModel = string.match(payload, "^outfit probe (%x+)$")
    if probeModel and #probeModel == 16 then outfitProbe(probeModel) end
end)
Commands.add("source hold", function(payload)
    local sLo, sHi, sTone = string.match(payload, "^source hold (%x+) (%x+) (%S+)$")
    if sLo then table.insert(onTick, function() sourceHold(sLo, sHi, sTone) end) end
end)
Commands.add("car make / car remove", function(payload)
    -- Order 19 (tests): `car make <model, 16 hex> [<metres to the right; negative: the left>]`: a vehicle of that
    -- model put beside
    -- the player (VISE::_CREATE_VEHICLE: the model loaded first; the native gives no handle, the core's `carseats`
    -- finds it). For the car data when no parked car is near; never in a mission.
    -- (2026-12-14, the lead) `car make <model> at <x> <y> <z> <heading, degrees>`: at that place, facing so (a
    -- flat spot known beforehand: a car up a low wall read its seats skewed)
    local carModel, carRight = string.match(payload, "^car make (%x+)%s*(%-?[%d%.]*)$")   -- (Order 40) -5: the left
    local atModel, ax, ay, az, ah = string.match(payload,
        "^car make (%x+) at (%-?[%d%.]+) (%-?[%d%.]+) (%-?[%d%.]+) (%-?[%d%.]+)$")
    local carAt = nil
    if atModel and tonumber(ax) and tonumber(ay) and tonumber(az) and tonumber(ah) then
        carModel, carAt = atModel, { tonumber(ax), tonumber(ay), tonumber(az), math.rad(tonumber(ah)) }
    end
    -- (Order 65) `car make <model> road`: on the nearest road node to the player, facing along the road; a node
    -- under the player (within 4 m) is passed for the place 8 m along the road
    local roadModel = string.match(payload, "^car make (%x+) road$")
    if roadModel then carModel, carRight = roadModel, nil end
    if payload == "car remove" then table.insert(onTick, function() carMadeRemove("car remove") end) end
    if carModel and #carModel == 16 then
        local model = "0x" .. string.upper(carModel)   -- a 64-bit hash goes to a native as text
        local right = tonumber(carRight) or 4
        local asked, since = false, nil   -- seconds, not ticks (VISE v0.6.0 ticks scripts every frame)
        local leftBehind = nil   -- (Order 65) the last car made, left where it is (someone sits in it)
        local function step()
            since = since or now
            local okMe, me = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
            if not okMe or not me then return end
            if not asked then
                asked = true
                leftBehind = carMadeRemove("car make")   -- (Order 65) the one before goes first
                Perf.ncall("STREAMING::REQUEST_MODEL", "u64->", model)
            end
            local okL, loaded = Perf.ncall("STREAMING::HAS_MODEL_LOADED", "u64->b", model)
            if not (okL and loaded) then
                if now - since > 10 then modLog("car make: the model " .. carModel .. " did not load in 10 s") return end
                table.insert(onTick, step)
                return
            end
            local cx, cy, z, h
            if carAt then
                cx, cy, z, h = carAt[1], carAt[2], carAt[3], carAt[4]   -- the game takes radians
            elseif roadModel then
                local okC, x, y, pz = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", me, true)
                if not okC or x == nil then modLog("car make road: the player's place was not read") return end
                local node, why = roadNode(x, y, pz)
                if node == nil then modLog("car make road: no road node: " .. tostring(why)) return end
                -- the road's forward for heading h: (-sin h, cos h), as the game's entities
                local fx, fy = -math.sin(node.h), math.cos(node.h)
                local d = math.sqrt((node.x - x) ^ 2 + (node.y - y) ^ 2)
                local along = if d < 4 then 8 else 0
                cx, cy, z, h = node.x + fx * along, node.y + fy * along, node.z + 0.5, node.h
                modLog(string.format("car make road: the nearest road node at %.2f %.2f %.2f (%s), %.1f m from you, "
                    .. "the road's heading %.1f deg (read %.3f)%s", node.x, node.y, node.z, node.layout, d,
                    math.deg(node.h), node.raw, if along > 0 then "; under you: the car 8 m along the road" else ""))
            else
                local okC, x, y, pz = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", me, true)
                local okH, ph = Perf.ncall("ENTITY::GET_ENTITY_HEADING", "h->f32", me)
                if not okC or not okH then modLog("car make: the player's place was not read") return end
                -- the player's right: (cos h, sin h) for the forward (-sin h, cos h); the car faces as he does
                cx, cy, z, h = x + math.cos(ph) * right, y + math.sin(ph) * right, pz, ph
            end
            local okV, took = Perf.ncall("VISE::_CREATE_VEHICLE", "u64,v3,f32->i32", model, cx, cy, z, h)
            modLog(string.format("car make: model %s at %.2f %.2f %.2f heading %.2f rad: %s", carModel, cx, cy, z, h,
                if not okV then "the native failed: " .. tostring(took) elseif took == 1 then "the game took the request"
                elseif took == 0 then "its queue was busy" else "refused (" .. tostring(took) .. ")"))
            if not (okV and took == 1) then return end
            -- (Order 65) found where it was asked for (a vehicle of the model within 4 m, not the one left behind),
            -- looked for up to 3 s, then remembered; the model let go either way
            local made = now
            local function find()
                for _, flags in ipairs({ 70, 127 }) do
                    local v = carCall("VEHICLE::GET_CLOSEST_VEHICLE", "v3,f32,u64,i32->h", cx, cy, z, 4.0, model, flags)
                    if v ~= nil and vise.native.handle_valid(v) and v ~= leftBehind
                        and carCall("ENTITY::DOES_ENTITY_EXIST", "h->b", v) == true then
                        carMade = { h = v, model = model }
                        Perf.ncall("STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", model)
                        local lo, hi = Relationships.handle_text(v)
                        modLog(string.format("car make: the new car is %s %s: remembered (the next car make or car "
                            .. "remove removes it)", lo, hi))
                        return
                    end
                end
                if now - made > 3 then
                    Perf.ncall("STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", model)
                    modLog("car make: the new car was not found where it was asked for within 3 s: not remembered")
                    return
                end
                table.insert(onTick, find)
            end
            table.insert(onTick, find)
        end
        table.insert(onTick, step)
    elseif string.match(payload, "^car make") then   -- (Order 40) not silent when it is not understood
        modLog("car make: not understood (" .. payload .. "): car make <model, 16 hex> [<metres to the right, "
            .. "negative: the left>] | car make <model> road | car make <model> at <x> <y> <z> <heading, degrees>")
    end
end)
Commands.add("money give", function(payload)
    -- (tests, Order 21 decision 4) `money give <n>`: the test wallet given n (at most $10,000), logged
    local giveN = tonumber(string.match(payload, "^money give (%d+)$") or "")
    if giveN and giveN > 0 and giveN <= 10000 then
        table.insert(onTick, function()
            local ok = Money.give(giveN, "a test give")
            modLog(string.format("money give: $%d %s; the wallet now %s", giveN, if ok then "given (confirmed)" else "NOT confirmed",
                tostring(Money.balance())))
        end)
    end
end)
Commands.add("tile", function(payload)
    if payload == "tile off" or payload == "tile on" then tileSwitchAsked = payload == "tile on" end
    local look = string.match(payload, "^tile (%a+)$")
    if look == "game" or look == "own" or look == "two" then tileLookAsked = look end
end)
Commands.add("phone tiles", function(payload)
    if payload == "phone tiles" then phoneTilesAsked = true end
end)
Commands.add("phone quad", function(payload)
    local quadArg = string.match(payload, "^phone quad%s*(.*)$")
    if quadArg then phoneQuadAsked = quadArg end   -- `script phone quad ...` (2026-12-15): on the next tick
end)
Commands.add("phone rect", function(payload)
    local rect = string.match(payload, "^phone rect%s*(.*)$")
    if rect then phoneRectAsked = rect end
end)
Commands.add("phone native", function(payload)
    -- (1.3.4) the pages drawn by the game in the phone (the core's rphone), or not; "lost": the core's word that our
    -- screen never reached the phone (the page goes on the overlay)
    local word = string.match(payload, "^phone native%s*(%a*)$")
    if word == "on" or word == "off" or word == "status" or word == "lost" or word == "" then
        nativeAsked = if word == "" then "status" else word
    end
end)
Commands.add("focus", function(payload)
    -- (Order 60) the person the player focuses (the core's "focus <lo> <hi> <model>" / "focus none")
    local fLo, fHi = string.match(payload, "^focus (%x+) (%x+)")
    if fLo then focusLo, focusHi = string.upper(fLo), string.upper(fHi)
    elseif payload == "focus none" then focusLo, focusHi = nil, nil end
end)
Commands.add("to the club", function(payload)
    -- the core's "focus <lo> <hi> <model>" / "focus none" (the game's interaction target) go to the club and the street
    -- (they were not routed before 2026-12-14: the street's Pay for services never saw a focus)
    if type(payload) == "string" and (string.match(payload, "^club ")
        or string.match(payload, "^hotcoffee ") or string.match(payload, "^focus ") or string.match(payload, "^menu ")) then
        club:script(payload)
    end
end)
Commands.add("to the meetup", function(payload)
    if type(payload) == "string" and (string.match(payload, "^hotcoffee ") or string.match(payload, "^bodydetails profile "))
        then meet:script(payload) end
end)
Commands.add("to the street", function(payload)
    if type(payload) == "string" and (string.match(payload, "^street ") or string.match(payload, "^hotcoffee ")
        or string.match(payload, "^focus ") or string.match(payload, "^menu ") or string.match(payload, "^hookers ")) then
        street:script(payload)
    end
end)
vise.events.on("hotcofvie.script", function(payload) Commands.run(payload) end)

-- The adults near the player (the core's `nearby`, adults only), nearest first, as contacts: done(list)
local function nearbyContacts(radius, done)
    Bridge.run("nearby " .. radius, function(lines)
        local list = {}
        for _, line in ipairs(lines or {}) do
            local near = Relationships.parse_nearby(line)
            if near then table.insert(list, rel:contact(myModel or "?", near)) end
        end
        done(list)
    end)
end

-- `script ask <lo> <hi>`: may_scene for that person (tests: the consent item asks with the option off)
local function runScriptAskFor(who)
    nearbyContacts(40, function(list)
        for _, c in ipairs(list) do
            if c.lo == who.lo and c.hi == who.hi then
                rel:may_scene(c, function(yes, reason)
                    modLog(string.format("script ask: %s: %s (%s)", if yes then "yes" else "no", reason, c.name))
                end)
                return
            end
        end
        modLog("script ask: no: not within 40 m (" .. who.lo .. " " .. who.hi .. ")")
    end)
end

local function runScriptAsk(verb)
    nearbyContacts(40, function(list)
        local c = list[1]
        if not c then
            modLog("script " .. verb .. ": no: nobody nearby")
            return
        end
        if verb == "ask" then
            rel:may_scene(c, function(yes, reason)
                modLog(string.format("script ask: %s: %s (%s)", if yes then "yes" else "no", reason, c.name))
            end)
        elseif verb == "along" or verb == "date" then   -- the companion's natives on the next tick
            table.insert(onTick, function()
                local said = if verb == "along" then rel:companion(c, vise.native.call("PLAYER::PLAYER_PED_ID", "->h"))
                    else rel:romance(c)
                modLog(string.format("script %s: %s: %s: %s", verb, c.name, rel:label(c), said))
            end)
        else
            local said = rel:talk(c, now, verb == "time")
            modLog(string.format("script %s: %s: %s: %s", verb, c.name, rel:label(c), said))
        end
    end)
end

-- The pages (hotcofvie_page.luau: the contributor's look): the launcher, Relationships, Club VIP, Palmline and Night
-- Market; one shown at a time.
local launcher, app, clubApp, apps
local peoplePage, cardPage, openPeople   -- (1.3.4, P) the people you know, one person's card, the list's opening
local current = nil
local appPageAt = 0

-- (1.3.4, R) each page's chosen row while the phone stays up: Back from Palmline comes back to Palmline's row on the
-- launcher, and a page opened again in the same phone session is on its row; forgotten when the phone is put away
local remembered = {}
local function openPage(page)
    if current and current ~= page and type(current.selected) == "number" then remembered[current] = current.selected end
    for _, p in ipairs({ launcher, app, clubApp, apps.pages.palmline, apps.pages.market, peoplePage, cardPage }) do
        if p then p.visible = false end
    end
    current = page
    if page then page.visible = true end
    if page == launcher then launcher.selected = remembered[launcher] or 1 end   -- its first row, or the one opened last
    if page and page.app then
        page.layout = nil   -- opened: it starts at its first choice
        apps:refresh(page)
        appPageAt = now + 1
        vise.log("Hot CofVIe apps: " .. page.title .. " opened")
    end
    if page and page ~= launcher and remembered[page] and type(page.rows) == "table" and #page.rows > 0 then
        page.selected = math.clamp(remembered[page], 1, #page.rows)
    end
end

local function backToLauncher()
    openPage(launcher)
end

apps = Apps.new(meet, rel, Page, backToLauncher, openPage)

-- Relationships. Its rows are pull request #8's (hotcofvie_phone.luau, its Relationships app), the photo and gift rows
-- left out.
app = Page.create({ id = "hotcofvie.relationships", title = "Relationships", on_back = backToLauncher })
local pageList, pageIndex, pageAnswer = {}, 1, ""

local function action(label, run)   -- #8's row helpers
    return { kind = "action", label = label, on_select = run }
end

local function info(label, detail)
    return { kind = "info", label = label, detail = detail }
end

local refreshPage
local function lookNearby()
    nearbyContacts(Relationships.RULES.near, function(list)
        pageList, pageIndex = list, 1
        refreshPage()
    end)
end

refreshPage = function()
    local c = pageList[pageIndex]
    app.portrait = if c and c.profile and c.profile.portrait then "hotcofvie/portraits/" .. c.profile.portrait .. ".jpg" else nil
    if not c then
        app.subtitle = ""
        app:set_rows({ info("Nobody nearby"), action("Look again", lookNearby), info(pageAnswer) })
        return
    end
    app.subtitle = string.format("%d / %d", pageIndex, #pageList)
    app:set_rows({
        info(c.name, string.format("%.0f m", c.metres or 0)),
        info(rel:label(c), rel:detail(c)),
        action("Chat", function()
            pageAnswer = rel:talk(c, now, false)
            refreshPage()
        end),
        action("Spend time together", function()
            pageAnswer = rel:talk(c, now, true)
            refreshPage()
        end),
        action("Ask", function()
            pageAnswer = "Asking..."
            refreshPage()
            rel:may_scene(c, function(yes, reason, key)
                pageAnswer = if key == "people.ask.yes" then reason else Lines.text(if yes then "people.answer.yes" else "people.answer.no") .. " " .. reason
                refreshPage()
            end)
        end),
        action(if rel:following(c) then "Go back to your plans" else "Come along with me", function()
            local okMe, me = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
            pageAnswer = if okMe and me then rel:companion(c, me) else "You are not in the world."
            refreshPage()
        end),
        action(if c.record.romance then "Just friends" else "Ask to date", function()
            pageAnswer = rel:romance(c)
            refreshPage()
        end),
        action("Next nearby person", function()
            pageIndex = pageIndex % #pageList + 1
            pageAnswer = ""
            refreshPage()
        end),
        action("People you know", function() openPeople() end),   -- (1.3.4, P)
        info(pageAnswer),
    })
end

-- (1.3.4, P) The People cards as a list: everyone saved for this player character, the closest first (name and kind;
-- hearts for affection, the mood's word, trust), each opening her card (the last scene's quality, the scenes, met,
-- dating). Read only: the cards change by what is done with people, not here.
peoplePage = Page.create({ id = "hotcofvie.people", title = "People you know", on_back = function() openPage(app) end })
cardPage = Page.create({ id = "hotcofvie.card", title = "Card", on_back = function() openPeople() end })

local function openCard(key)
    local card = rel:cards():card(key)
    if not card then openPeople() return end
    local row = People.listRow(key, card, Relationships.RULES, People.clock())
    cardPage.title = string.match(row.label, "^(.-) %(") or row.label
    cardPage.subtitle = card.kind
    local rows = {}
    for _, r in ipairs(People.cardRows(key, card, Relationships.RULES, People.clock())) do table.insert(rows, info(r.label, r.detail)) end
    table.insert(rows, action("Back to the list", function() openPeople() end))
    cardPage:set_rows(rows)
    openPage(cardPage)
end

openPeople = function()
    local rows = {}
    local list = if myModel then rel:cards():listRows(myModel, Relationships.RULES, People.clock()) else {}
    for _, r in ipairs(list) do
        local key = r.key
        table.insert(rows, { kind = "action", label = r.label, detail = r.detail, on_select = function() openCard(key) end })
    end
    if #rows == 0 then table.insert(rows, info("Nobody yet", "meet people first")) end
    table.insert(rows, action("Back", function() openPage(app) end))
    peoplePage.subtitle = string.format("%d", #list)
    peoplePage:set_rows(rows)
    openPage(peoplePage)
end

-- Club VIP (#8's Club visit app, a status page since its own visit was taken out, 2026-12-14; named Club VIP since
-- Order 47): the club, the game's VIP, the tip's row when offered, the option, the last message; the status line says
-- how to get the game's VIP (in a club or not)
clubApp = Page.create({ id = "hotcofvie.club", title = "Club VIP", on_back = backToLauncher })
local clubPageAt = 0
local function refreshClub()
    -- a new offer (the tip) starts the page at its first choice: the offer
    local layout = if club.offerNow then club.offerNow.text else "none"
    if clubApp.layout ~= layout then
        clubApp.layout = layout
        clubApp.selected = 0
    end
    clubApp:set_rows(club:rows(refreshClub))
    clubApp.status = club:statusText()
    clubPageAt = now + 1
end

local function withIcon(row, icon)   -- (1.3.4) the app's round logo on its launcher row (the page in the phone only)
    row.icon = icon
    return row
end
launcher = Page.create({ id = "hotcofvie.launcher", title = "Hot CofVIe", rows = {
    withIcon(action("Relationships", function()
        openPage(app)
        pageAnswer = ""
        refreshPage()
        lookNearby()
        vise.log("Hot CofVIe relationships: page opened")
    end), "relationships"),
    withIcon(action("Club VIP", function()
        openPage(clubApp)
        clubApp.layout = nil   -- opened: it starts at its first choice
        refreshClub()
        vise.log("Hot CofVIe club: page opened")
    end), "club"),
    withIcon(action("Palmline", function() openPage(apps.pages.palmline) end), "palmline"),
    withIcon(action(tostring(Data.market_name or "Night Market"), function() openPage(apps.pages.market) end), "market"),   -- (Order 43)
} })
openPage(nil)

-- (1.3.4, feature/phone-native) The pages drawn BY THE GAME on the phone's
-- screen (the owner: "we don't want an overlay"). With the switch on (`script phone native on`, kept in phone_v1.native,
-- ON by default since the 1.3.4 release: only a saved `off` keeps the overlay), our tile asks the core to open our screen in the phone (`rphone open`: our scene in the stock Weather
-- app's place, once, then the game's own transition to it); the page then shows as the game's own app screen, drawn
-- by the core from the same page as below (Page.model, one message a change). Input stays this script's (the phone's
-- controls held off, page:handle_input as for the overlay): Back on a page goes to the launcher, Back on the launcher
-- leaves the app (`rphone exit`: the game's exit_app). The phone away or a call: `rphone closed` (the scene's own Back is
-- then live again). Whenever the core says no, the overlay page opens as before.
local nativeOn, nativeShown, nativePending, nativeModel, nativeModelAt, nativeStarted = true, false, false, nil, 0, false
-- (third round) after Back leaves the app: the phone's controls held a moment longer (the key's release must not reach
-- the home grid); a call: our page waits (suspended) and comes back if the screen is still ours after it
local nativeGraceUntil, nativeSuspended, nativeSuspendedPage, nativeSuspendedSel, nativeResumeAt = 0, false, nil, nil, 0
local phoneCallUp = false   -- phoneTick: one of the game's calls rings or is on (VISE's call state, or the handset's 15)
do
    local saved = vise.storage and vise.storage.get("phone_v1")
    if type(saved) == "table" and saved.native == false then nativeOn = false end   -- (1.3.4) on unless switched off
end

local function nativeSave()
    if not vise.storage then return end
    local saved = vise.storage.get("phone_v1")
    saved = if type(saved) == "table" then saved else {}
    saved.native = nativeOn
    vise.storage.set("phone_v1", saved)
end

-- our tile's page: in the phone (native) when the core opens it, else on the overlay as before
local function nativeOrOverlay(page, what)
    if not nativeOn then
        openPage(page)
        vise.log("Hot CofVIe: " .. what .. " opened (the tile)")
        return
    end
    if nativePending then return end
    if phoneCallUp then   -- never under a call: the call's keys are the call's (the lead's run: Up answered one)
        vise.log("Hot CofVIe: " .. what .. " not opened: a call rings or is on")
        return
    end
    nativePending = true
    openPage(page)
    nativeModel = Page.model(page)
    Bridge.run("rphone model " .. nativeModel)   -- the picture first, so the screen opens on it
    Bridge.run("rphone open", function(lines)
        nativePending = false
        local ok = false
        for _, l in ipairs(lines or {}) do
            if string.find(l, "rphone open: ok", 1, true) then ok = true end
        end
        if ok and current == page then
            nativeShown = true
            vise.log("Hot CofVIe: " .. what .. " opened in the phone (native)")
        else
            vise.log("Hot CofVIe: " .. what .. " on the overlay (native: " .. (if lines then table.concat(lines, " / ") else "no answer") .. ")")
        end
    end)
end

-- each tick from pageTick: the page's model when it changed (at most ten a second); our screen left
local nativePromptAt, nativePromptOn, nativePromptSaid = 0, false, nil   -- (1.3.4, R) the game's BACK prompt while our page is in the phone
local function nativeTick(phoneOpen, callUp)
    if nativeShown and phoneOpen and now >= nativePromptAt then   -- asked again each second (the core lets it go after 1.5 s)
        nativePromptAt, nativePromptOn = now + 1, true
        Bridge.run("quiet nline 308588E6 Back", function(lines)   -- on the phone's own Back control: the runner's key art for it
            local said = lines and table.concat(lines, " / ") or "no answer"
            if said ~= nativePromptSaid then   -- (R1) the core's answer, once each time it changes ("nline: game" / "nline: own")
                nativePromptSaid = said
                vise.log("Hot CofVIe: the BACK prompt on our page: " .. said)
            end
        end)
    elseif nativePromptOn and not (nativeShown and phoneOpen) then
        nativePromptOn = false
        Bridge.run("quiet nline off")
    end
    if nativeSuspended then   -- a call took the phone: back to our page after it, if the screen is still ours
        if not phoneOpen then
            nativeSuspended = false
            Bridge.run("rphone closed phone-away")
            vise.log("Hot CofVIe: the page in the phone closed (the phone away after a call)")
        elseif not callUp and now >= nativeResumeAt then
            nativeResumeAt = now + 1
            Bridge.run("rphone where", function(lines)
                if not nativeSuspended then return end
                local inputs = nil
                for _, l in ipairs(lines or {}) do inputs = inputs or tonumber(string.match(l, "home inputs (%-?%d+)")) end
                nativeSuspended = false
                if inputs == 0 and nativeSuspendedPage then   -- an app screen is up, not the home grid: ours
                    local page, sel = nativeSuspendedPage, nativeSuspendedSel
                    openPage(page)
                    if sel then page.selected = sel end
                    nativeShown = true
                    nativeModel = Page.model(page)
                    Bridge.run("rphone model " .. nativeModel)
                    Bridge.run("rphone resume")
                    vise.log("Hot CofVIe: the page in the phone again after the call")
                else
                    Bridge.run("rphone closed after-call")
                    vise.log("Hot CofVIe: the page in the phone closed after the call (home inputs " .. tostring(inputs) .. ")")
                end
            end)
        end
        return
    end
    if not nativeShown then return end
    if not phoneOpen then
        nativeShown = false
        Bridge.run("rphone closed phone-away")
        if current then openPage(nil) end
        vise.log("Hot CofVIe: the page in the phone closed (the phone away)")
        return
    end
    if callUp then   -- the call's screen comes over ours: stop driving, hold nothing, wait
        nativeShown = false
        nativeSuspended = true
        nativeSuspendedPage, nativeSuspendedSel = current, current and current.selected
        nativeResumeAt = now + 1
        Bridge.run("rphone suspend a-call")
        if current then openPage(nil) end
        vise.log("Hot CofVIe: the page in the phone waits (a call)")
        return
    end
    if current == nil then   -- Back on the launcher, the launcher key, a scene
        nativeShown = false
        nativeGraceUntil = now + 0.6
        Bridge.run("rphone exit")
        return
    end
    if now >= nativeModelAt then
        nativeModelAt = now + 0.1
        local m = Page.model(current)
        if m ~= nativeModel then
            nativeModel = m
            Bridge.run("rphone model " .. m)
        end
    end
end

-- `script phone native on|off|status`, and the switch's saved state at the start (once a save is in)
local function nativeSwitch(word)
    if word == "lost" then   -- (1.3.4, the review) the page stays open, on the overlay as before: said once
        if nativeShown then
            nativeShown = false
            vise.log("Hot CofVIe: the page never reached the phone (the core's word): shown over the glass instead")
        end
        return
    end
    if word == "on" or word == "off" then
        nativeOn = word == "on"
        nativeSave()
        if not nativeOn and (nativeShown or nativeSuspended) then   -- a page up: closed first (the bridge keeps the order)
            Bridge.run(if nativeShown then "rphone exit" else "rphone closed native-off")
            nativeShown, nativeSuspended = false, false
            nativeGraceUntil = now + 0.6
            if current then openPage(nil) end
        end
    end
    if word ~= "status" or nativeOn then
        Bridge.run("rphone native " .. (if nativeOn then "on" else "off"), function(lines)
            modLog("script phone native: " .. (if nativeOn then "on" else "off") .. ": " .. (if lines then table.concat(lines, " / ") else "no answer"))
        end)
    else
        modLog("script phone native: off (the pages on the overlay)")
    end
end

-- One tile on the phone's home screen, "Hot CofVIe", that opens the launcher. The stock phone fills 15 of its home
-- screen's 16 places: with a tile for each app only the first landed (VISE: "app add ... write failed at grid full",
-- 2026-12-13). VISE adds it once the home screen is there and says in its own log whether it landed ("game ui phone:
-- app add id=... landed"); this script only learns that it was asked for. If the asking fails, one line says so and
-- the launcher key still opens the launcher.
-- The switch (tests): the script's storage "phone_v1" { tile = false } asks nothing of VISE's phone for the tile (the
-- game's phone home is filled without it); default on. `script tile off|on` sets it, saved for the next start too; off
-- also takes a tile already asked for off the phone. (A meetup's contact and messages are not under it.)
local TILE_ICON = "0x59F80CD85776D231"   -- pull request #8's Palmline icon (one of the game's own)
local TILE_STORE = "phone_v1"

-- (2026-12-14) Where the phone's glass is on this window, for the pages (hotcofvie_page.luau, Page.place): a page
-- fills it, opaque, while the phone is up, as an app in the phone. By the window's aspect ratio: GLASS (VISE's default
-- rectangle for 16:9, not measured here yet), or one set by hand for this aspect with `script phone rect <x> <y> <w>
-- <h>` (0..1 of the window), kept in the script's storage (phone_v1.rects); `script phone rect clear` forgets it,
-- `script phone rect` says what is used. Not known: the page as before (VISE's rectangle).
-- Whether the phone is up: VISE's phone.is_open() is true while the phone's home object exists, which it does without
-- the phone up (seen 2026-12-14 after a meetup's contact), so it counts only with the player's phone task
-- (PED::IS_PED_RUNNING_MOBILE_PHONE_TASK) or his phone being active (MOBILE::_IS_PED_MOBILE_PHONE_ACTIVE). Each change is
-- logged ("phone: up|down (...)"): the owner's session with the phone up tells which of them is right.
local GLASS = { ["16:9"] = { 0.775, 0.445, 0.175, 0.485 } }
-- (2026-12-15) The glass as it is seen: a slanted four-sided shape (the handset is held tilted), its corners left top,
-- right top, right bottom, left bottom, 0..1 of the window; measured in a picture of the game at 16:9 with Jason on
-- foot. The page is laid out along its edges (hotcofvie_page.luau). `script phone quad <8 numbers>` sets one for this
-- window's shape (kept), `script phone quad clear` forgets it, `script phone quad off` turns the slanted page off for
-- this run (the rectangle as before). A window shape with no quad: the rectangle.
-- At a car's wheel the handset is held elsewhere (to the right, larger, nearly upright; the Windsor, the same day):
-- its own quad, under "<shape>:car"; the commands set and say the one for where the player is now.
local GLASS_QUAD = {
    ["16:9"] = { 0.4117, 0.1736, 0.5969, 0.1889, 0.5453, 0.8236, 0.3578, 0.7778 },
    ["16:9:car"] = { 0.5781, 0.2181, 0.7820, 0.2069, 0.7906, 0.8597, 0.5773, 0.8458 },
    -- Lucia holds hers nearer and more to the right (at home, on foot, and at the sedan's wheel, the same day)
    ["16:9:lucia"] = { 0.4945, 0.1125, 0.7047, 0.1278, 0.6531, 0.8236, 0.4359, 0.7736 },
    ["16:9:lucia:car"] = { 0.5586, 0.2278, 0.7680, 0.2083, 0.7812, 0.8750, 0.5633, 0.8667 },   -- in the sedan
}
-- The quad for `key` ("<shape>[:lucia][:car]"): one set by hand, else the measured one; for another window shape the
-- 16:9 one with its x places scaled about the window's middle by the shapes' ratio (the handset is held before the
-- camera, whose upright angle of view is the same at every shape: not seen in the game at another shape yet). None:
-- nil (the page is then the panel beside, as with the phone down).
local function quadFor(key, vw, vh, byHand)
    if byHand[key] then return byHand[key] end
    if GLASS_QUAD[key] then return GLASS_QUAD[key] end
    local shape, rest = string.match(key, "^([^:]+:[^:]+)(.*)$")
    if shape == nil then shape, rest = string.match(key, "^([%d.]+)(.*)$") end   -- an unnamed shape ("1.850")
    local base = rest and GLASS_QUAD["16:9" .. rest]
    if not base or not vw or not vh or vh <= 0 then return nil end
    local k = (16 / 9) / (vw / vh)
    return { 0.5 + (base[1] - 0.5) * k, base[2], 0.5 + (base[3] - 0.5) * k, base[4],
        0.5 + (base[5] - 0.5) * k, base[6], 0.5 + (base[7] - 0.5) * k, base[8] }
end

local glassRects = {}
local glassQuads, quadOff = {}, false
do
    local saved = vise.storage and vise.storage.get(TILE_STORE)
    if type(saved) == "table" and type(saved.rects) == "table" then glassRects = saved.rects end
    if type(saved) == "table" and type(saved.quads) == "table" then glassQuads = saved.quads end
end
local phoneSaid, phoneAt = nil, 0

local function aspectKey(vw, vh)
    if not vw or not vh or vh <= 0 then return "?" end
    local r = vw / vh
    for _, a in ipairs({ { "16:9", 16 / 9 }, { "16:10", 1.6 }, { "21:9", 64 / 27 }, { "4:3", 4 / 3 }, { "32:9", 32 / 9 } }) do
        if math.abs(r - a[2]) < 0.03 then return a[1] end
    end
    return string.format("%.3f", r)
end

local function quadKey(vw, vh)
    local key = aspectKey(vw, vh)
    local okMe, me = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
    local okV, inCar = false, false
    if okMe and me then okV, inCar = Perf.ncall("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", me, false) end
    local okWho, who = Perf.ncall("PLAYER::_GET_PLAYER_CHARACTER_HASH", "i32->u32", 0)
    if okWho and who == 0xD058819F then key ..= ":lucia" end   -- PERSCHAR_LUCIA
    return if okV and inCar == true then key .. ":car" else key
end

local function phoneRect(arg)
    local vw, vh = vise.ui.viewport_size()
    local key = aspectKey(vw, vh)
    local x, y, w, h = string.match(arg, "^([%d.]+)%s+([%d.]+)%s+([%d.]+)%s+([%d.]+)$")
    if x then
        x, y, w, h = tonumber(x), tonumber(y), tonumber(w), tonumber(h)
        if not (x and y and w and h and w > 0.01 and h > 0.01 and x >= 0 and y >= 0 and x + w <= 1.001 and y + h <= 1.001) then
            modLog("script phone rect: x y w h are 0..1 of the window, inside it")
            return
        end
        glassRects[key] = { x, y, w, h }
    elseif arg == "clear" then
        glassRects[key] = nil
    elseif arg ~= "" then
        modLog("script phone rect <x> <y> <w> <h> | clear (0..1 of the window)")
        return
    end
    if vise.storage and (x or arg == "clear") then
        local saved = vise.storage.get(TILE_STORE)
        saved = if type(saved) == "table" then saved else {}
        saved.rects = glassRects
        vise.storage.set(TILE_STORE, saved)
    end
    local r = glassRects[key] or GLASS[key]
    modLog(string.format("script phone rect: %s (%dx%d): %s%s", key, vw or 0, vh or 0,
        if r then string.format("%.3f %.3f %.3f %.3f", r[1], r[2], r[3], r[4]) else "not known",
        if glassRects[key] then " (set by hand, kept)" elseif r then " (the default)" else "" ))
end

local function phoneQuad(arg)
    local vw, vh = vise.ui.viewport_size()
    local key = quadKey(vw, vh)
    local n = {}
    for v in string.gmatch(arg, "[%d.]+") do table.insert(n, tonumber(v)) end
    if arg == "off" or arg == "on" then
        quadOff = arg == "off"
    elseif arg == "clear" then
        glassQuads[key] = nil
    elseif #n == 8 then
        for _, v in ipairs(n) do
            if not v or v < 0 or v > 1 then modLog("script phone quad: eight numbers, 0..1 of the window") return end
        end
        glassQuads[key] = n
    elseif arg ~= "" then
        modLog("script phone quad <x y of the left top, right top, right bottom, left bottom> | clear | off | on")
        return
    end
    if vise.storage and (#n == 8 or arg == "clear") then
        local saved = vise.storage.get(TILE_STORE)
        saved = if type(saved) == "table" then saved else {}
        saved.quads = glassQuads
        vise.storage.set(TILE_STORE, saved)
    end
    local q = quadFor(key, vw, vh, glassQuads)
    modLog(string.format("script phone quad: %s (%dx%d): %s%s%s", key, vw or 0, vh or 0,
        if q then string.format("%.4f %.4f  %.4f %.4f  %.4f %.4f  %.4f %.4f", q[1], q[2], q[3], q[4], q[5], q[6], q[7], q[8])
        else "not known (the panel beside)", if glassQuads[key] then " (set by hand, kept)" elseif GLASS_QUAD[key] then " (measured)"
            elseif q then " (from the 16:9 one, not seen at this shape)" else "",
        if quadOff then "; off for this run" else ""))
end

-- every 0.25 s from the tick (natives)
local function phoneTick(now)
    if now < phoneAt then return end
    phoneAt = now + 0.25
    local g = vise.gameui
    local open = g ~= nil and g.available() and g.phone.is_open() == true
    local okMe, me = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
    local task, active = nil, nil
    local handState, handMode = nil, nil
    if okMe and me then
        local okT, t = Perf.ncall("PED::IS_PED_RUNNING_MOBILE_PHONE_TASK", "h->b", me)
        local okA, a = Perf.ncall("MOBILE::_IS_PED_MOBILE_PHONE_ACTIVE", "h->b", me)
        task, active = if okT then t else nil, if okA then a else nil
        local okS, hs = Perf.ncall("MOBILE::_GET_MOBILE_PHONE_STATE_FOR_PED", "h->i32", me)
        handState = if okS then hs else nil
        local okM, md = Perf.ncall("MOBILE::_GET_PLAYER_MOBILE_PHONE_MODE", "->i32")
        handMode = if okM then md else nil
    end
    -- (2026-12-14) a ringing call also sets the phone task (and the home object), the handset not in hand: VISE's call
    -- screen state (gameui.phone.call_state, v0.5.0 on) tells it; a call ringing or on: not up for our pages
    local call = "?"
    if g ~= nil and g.available() and type(g.phone.call_state) == "function" then
        local okC, st = pcall(g.phone.call_state)
        if okC and type(st) == "table" then call = tostring(st.state) end
    end
    -- (2026-12-15) The game's own handset state says whether it is held up: 9 with the phone up and its screen showing
    -- (Jason and Lucia on foot, Jason at a wheel: read in the game), 15 while one of the game's calls only rings (the
    -- handset not held up, yet the home object and the phone task are there: a page then drew in the middle of the
    -- picture, the release check's apps pictures), -1 with the phone away. Only 9 counts as up; a state that cannot be
    -- read: as before.
    local callNow = call == "ringing" or call == "connected" or handState == 15   -- (1.3.4) the native pages wait
    if callNow ~= phoneCallUp and nativeOn then Bridge.run("rphone call " .. (if callNow then "ringing" else "idle")) end
    phoneCallUp = callNow
    local inHand = handState == nil or handState == 9
    local up = open and (task == true or active == true) and call ~= "ringing" and call ~= "connected" and inHand
    local vw, vh = vise.ui.viewport_size()
    local key = aspectKey(vw, vh)
    local rect = glassRects[key] or GLASS[key]
    Page.place.up, Page.place.rect = up, rect
    local qk = quadKey(vw, vh)
    Page.place.quad = if quadOff then nil else quadFor(qk, vw, vh, glassQuads)
    -- held another way (Lucia, a car) with no quad for it: the rectangle is the on-foot handset's, not this one's; the
    -- page is the panel beside then
    if not quadOff and Page.place.quad == nil and qk ~= key then Page.place.up = false end
    local text = string.format("phone: %s (home object %s, phone task %s, phone active %s, state %s, mode %s, call %s; window %dx%d, %s, the glass %s)%s",
        if up then "up" else "down", tostring(open), tostring(task), tostring(active), tostring(handState), tostring(handMode), call, vw or 0, vh or 0, key,
        if rect then "known" else "not known", if phoneCallUp then "; a call is ringing (or on)" else "")
    if text ~= phoneSaid then
        phoneSaid = text
        modLog(text)
    end
end
-- (2026-12-16, feature/phone-tiles) The tile's look, saved with the switch: "own" (the default since the lead saw it in
-- the game, 2026-12-16: one tile, "Hot CofVIe", with our round icon, a PNG under scripts/hotcofvie/icons/ that setup
-- makes with tools/make_phone_icons.py, opening the launcher), "game" (the same tile with the game's own Palmline icon:
-- the fallback) or "two" (a tile for each app, Palmline and the market, behind the switch: the stock phone has one free
-- place,
-- each with its own icon, each opening its page). The stock phone fills 15 of 16 places, so with "two" the second
-- tile may not land (VISE 0.6.0: it is dropped, "write failed at grid full"; 0.6.2: the one place cycles); that is what
-- `script phone tiles` and VISE's log tell. A PNG that cannot load falls back to the game's icon (logged).
-- `script tile game|own|two` sets it (saved); `script tile on|off` as before.
local TILE_ICON_DIR = "hotcofvie/icons/"
local tileIds, tileTry, tileSaid, tileLanded = {}, 0, false, nil
local tileOn, tileMode = true, "own"
do
    local saved = vise.storage and vise.storage.get(TILE_STORE)
    if type(saved) == "table" and saved.tile == false then tileOn = false end
    if type(saved) == "table" and (saved.tileMode == "game" or saved.tileMode == "two") then tileMode = saved.tileMode end
end

-- The tiles to ask for under `mode`: { name, label, icon (a file under the icons folder, or nil), open }
local function tileSpecs(mode)
    local launch = { name = "hotcofvie", label = "Hot CofVIe", icon = if mode == "own" then "hotcofvie.png" else nil,
        open = function() nativeOrOverlay(launcher, "launcher") end }   -- (1.3.4) in the phone when native is on
    if mode ~= "two" then return { launch } end
    local function toPage(page, what)
        return function() nativeOrOverlay(page, what) end   -- (1.3.4) in the phone when native is on
    end
    return {
        { name = "hotcofvie-palmline", label = "Palmline", icon = "palmline.png", open = toPage(apps.pages.palmline, "Palmline") },
        { name = "hotcofvie-market", label = apps.pages.market.title, icon = "market.png", open = toPage(apps.pages.market, "the market") },
    }
end

local function tileSave(fields)
    if not vise.storage then return end
    local saved = vise.storage.get(TILE_STORE)
    saved = if type(saved) == "table" then saved else {}   -- the phone's other settings (the glass rectangles) kept
    for k, v in pairs(fields) do saved[k] = v end
    vise.storage.set(TILE_STORE, saved)
end

local function tileRemoveAll()
    local told = {}
    for _, id in ipairs(tileIds) do
        local ok, done = pcall(GameUI.phone.remove, "app", id)
        table.insert(told, if ok and done then "taken off" else "not taken off (" .. tostring(done) .. ")")
    end
    tileIds = {}
    return if #told > 0 then "; the tiles asked for before: " .. table.concat(told, ", ") else ""
end

local function tileSwitch(on)
    tileOn = on
    tileSave({ tile = on })
    local removed = ""
    if not on then removed = tileRemoveAll() end
    tileTry, tileSaid = 0, false
    modLog("script tile: " .. (if on then "on (the tile is asked for, look: " .. tileMode .. ")"
        else "off (nothing asked of VISE's phone for it)") .. removed)
end

local function tileLook(mode)
    if mode == tileMode then
        modLog("script tile: the look is already " .. mode)
        return
    end
    local removed = tileRemoveAll()
    tileMode = mode
    tileSave({ tileMode = mode })
    tileTry, tileSaid = 0, false
    modLog("script tile: look " .. mode .. " (saved)" .. removed .. "; the tiles land at the next time the phone's home is built")
end

-- Asks VISE for one tile; the picture first, the game's icon when the file cannot load
local function tileAsk(spec)
    local function ask(icon)
        return pcall(GameUI.phone.app, { id = spec.name, label = spec.label, icon_path = icon.path, icon_key = icon.key,
            on_open = spec.open })
    end
    if spec.icon then
        local ok, id, err = ask({ path = TILE_ICON_DIR .. spec.icon })
        if ok and type(id) == "number" then
            vise.log("Hot CofVIe: phone tile " .. spec.name .. " asked for with its own icon (" .. TILE_ICON_DIR .. spec.icon .. ")")
            return id
        end
        vise.log("Hot CofVIe: phone tile " .. spec.name .. ": the own icon did not take (" .. tostring(if ok then err else id)
            .. "); the game's icon instead")
    end
    local ok, id, err = ask({ key = TILE_ICON })
    if ok and type(id) == "number" then return id end
    return nil, tostring(if ok then err else id)
end

local function tileTick()
    if not tileOn then
        if not tileSaid then
            tileSaid = true
            vise.log("Hot CofVIe: the phone tile is off (storage " .. TILE_STORE .. ".tile = false): nothing asked of "
                .. "VISE's phone for it; " .. Prompt.launcherKey() .. " opens the launcher")
        end
        return
    end
    if #tileIds > 0 or now < tileTry then return end
    tileTry = now + 5
    for _, spec in ipairs(tileSpecs(tileMode)) do
        local id, err = tileAsk(spec)
        if id then
            table.insert(tileIds, id)
            vise.log("Hot CofVIe: the phone tile " .. spec.name .. " asked for (" .. id .. "); VISE's log says whether it landed")
        elseif not tileSaid then
            tileSaid = true
            vise.log("Hot CofVIe: no phone tile " .. spec.name .. " (" .. tostring(err) .. "); " .. Prompt.launcherKey()
                .. " opens the launcher")
        end
    end
end

-- `script phone tiles`: what the phone knows of our tiles (research; each call is a plain read, nothing is written):
-- the look and the ids asked for, whether the icon files load (VISE's picture_load, cached by path), the phone's home
-- (VISE 0.6.2 and later: free_slots, page_count, overflow_mode; each tile's slot), else a line saying it is not there.
local function phoneTiles()
    if phoneCallUp then modLog("script phone tiles: a call is ringing (or on): wait before pressing keys") end
    modLog(string.format("script phone tiles: tile %s, look %s, asked for %d (ids %s)", if tileOn then "on" else "off",
        tileMode, #tileIds, table.concat(tileIds, ",")))
    local g = vise.gameui
    if g == nil or not g.available() then
        modLog("script phone tiles: VISE's game UI is not there")
        return
    end
    if type(g.picture_load) == "function" then
        for _, f in ipairs({ "hotcofvie.png", "palmline.png", "market.png" }) do
            local ok, key, err = pcall(g.picture_load, TILE_ICON_DIR .. f)
            modLog(string.format("script phone tiles: picture %s: %s", f,
                if ok and key then "loaded, key " .. tostring(key) else "not loaded (" .. tostring(if ok then err else key) .. ")"))
        end
    else
        modLog("script phone tiles: this VISE has no picture_load")
    end
    local ph = g.phone
    if type(ph.home_status) == "function" then
        local ok, st, err = pcall(ph.home_status)
        if ok and type(st) == "table" then
            modLog(string.format("script phone tiles: home free_slots %s, page %s of %s, overflow %s", tostring(st.free_slots),
                tostring(st.page_index), tostring(st.page_count), tostring(st.overflow_mode)))
        else
            modLog("script phone tiles: home_status: " .. tostring(if ok then err else st))
        end
    else
        modLog("script phone tiles: this VISE has no home_status (older than 0.6.2: free slots not readable)")
    end
    if type(ph.home_apps) == "function" then
        local ok, list, err = pcall(ph.home_apps)
        if ok and type(list) == "table" then
            local custom = {}
            for _, a in ipairs(list) do
                if a.custom then table.insert(custom, string.format("slot %s %s", tostring(a.slot), tostring(a.display_name or a.label_hash))) end
            end
            modLog(string.format("script phone tiles: %d tiles on the home page, ours: %s", #list,
                if #custom > 0 then table.concat(custom, "; ") else "none"))
        else
            modLog("script phone tiles: home_apps: " .. tostring(if ok then err else list))
        end
    end
end

-- The phone's own keys, off while one of our pages shows: #8's list (GTA V's names), and the pad buttons as GTA VI
-- reports them (core_pad.inl, measured 2026-12-13: A FRONTEND_RDOWN, B _RRIGHT, X _RLEFT, Y _RUP, the d-pad _NAV_*,
-- LB / RB, LS / RS, View _SELECT, RT / LT), which vodka's keys become (Enter and Shift A, Backspace and R B): without
-- them Enter on our page was also A on the phone's home screen and opened the Camera (2026-12-13). Our pages read the
-- keyboard itself (vise.input), so they still hear the keys.
local phoneControls = {}
for _, name in ipairs({
    "INPUT_CELLPHONE_UP", "INPUT_CELLPHONE_DOWN", "INPUT_CELLPHONE_LEFT", "INPUT_CELLPHONE_RIGHT",
    "INPUT_CELLPHONE_SELECT", "INPUT_CELLPHONE_CANCEL",
    "INPUT_FRONTEND_UP", "INPUT_FRONTEND_DOWN", "INPUT_FRONTEND_LEFT", "INPUT_FRONTEND_RIGHT",
    "INPUT_FRONTEND_ACCEPT", "INPUT_FRONTEND_CANCEL",
    "INPUT_FRONTEND_RDOWN", "INPUT_FRONTEND_RRIGHT", "INPUT_FRONTEND_RLEFT", "INPUT_FRONTEND_RUP",
    "INPUT_FRONTEND_NAV_UP", "INPUT_FRONTEND_NAV_DOWN", "INPUT_FRONTEND_NAV_LEFT", "INPUT_FRONTEND_NAV_RIGHT",
    "INPUT_FRONTEND_LB", "INPUT_FRONTEND_RB", "INPUT_FRONTEND_LS", "INPUT_FRONTEND_RS", "INPUT_FRONTEND_SELECT",
    "INPUT_FRONTEND_RT", "INPUT_FRONTEND_LT",
}) do
    table.insert(phoneControls, vise.joaat(name))
end
-- ... and the controls GTA VI's phone itself hears, measured with the core's `ctlwatch` (2026-12-13, vodka's bindings,
-- the phone open with our page showing; their names are not known): Up 6BE9C207 8F87BFD6 911CB09E, Down 4403F97F
-- 8A7B8833, Left AD7FCC5B, Right 65F9EC5B, Enter / Shift (A) 43DBF61F, Backspace / R (B) 308588E6. Without them Down
-- moved the phone's own choice, Enter opened its app and Backspace closed the phone under our page.
for _, hash in ipairs({ 0x6BE9C207, 0x8F87BFD6, 0x911CB09E, 0x4403F97F, 0x8A7B8833, 0xAD7FCC5B, 0x65F9EC5B,
    0x43DBF61F, 0x308588E6 }) do
    table.insert(phoneControls, hash)
end

vise.ui.on_hud(function()
    -- drawing only here: from vise.on_tick it errors. (1.3.4) a page the game draws in the phone (native) is not drawn here
    if current and not nativeShown and not nativePending then current:draw() end
    -- our prompt line (the club's tip, the street's offer, the car scene's start) the old way, only when the UI kit
    -- cannot draw it in the game's look (hotcofvie_prompt.luau draws it from on_tick)
    local line, cap = Prompt.fallback()
    if line then pcall(Page.prompt_line, line, cap) end
end)

-- (1.3.4, R) The game's own phone Select and Back, read from the controls as the runner binds them (LarpCity: Space
-- and Ctrl; vodka: Enter and Backspace; the pad's A and B), each frame BEFORE the phone's controls are held off (a held
-- off control reads as not pressed); the shell's Enter and Backspace stay as extras. One press is one action: once
-- either way acts, the other is not heard for PHONE_QUIET s (one key can reach both on different frames).
local PHONE_SELECT = { vise.joaat("INPUT_CELLPHONE_SELECT"), 0x43DBF61F }
local PHONE_BACK = { vise.joaat("INPUT_CELLPHONE_CANCEL"), 0x308588E6 }
-- (R1, the lead's second look: neither was heard, GTA VI has no read of a held-off control) While our page is IN the
-- phone these two are not held off (the phone's own answer to them is our scene's Back, which is off while we drive),
-- so they can be read; on the overlay they are held off (the home grid would act) and the keys the game shows for them
-- on LarpCity are read instead: Space and Ctrl (virtual keys, harmless elsewhere: our pages use neither)
local PHONE_SELECT_KEYS = { 0x20 }          -- Space
local PHONE_BACK_KEYS = { 0x11, 0xA2, 0xA3 }   -- Ctrl (either)
local phoneKeep = {}
for _, h in ipairs(PHONE_SELECT) do phoneKeep[h] = true end
for _, h in ipairs(PHONE_BACK) do phoneKeep[h] = true end
local PHONE_QUIET = 0.15
local phoneQuietUntil, phoneHeard = 0, {}
local function controlJust(hash)
    for _, pad in ipairs({ 0, 2 }) do
        local ok, v = pcall(vise.native.call, "PAD::IS_CONTROL_JUST_PRESSED", "i32,u32->b", pad, hash)
        if ok and v == true then return true end
    end
    return false
end
local function phonePress(list, keys, what)
    for _, h in ipairs(list) do
        if controlJust(h) then
            if not phoneHeard[h] then
                phoneHeard[h] = true
                vise.log(string.format("Hot CofVIe: the phone's %s heard on our page (control %08X)", what, h))
            end
            return true
        end
    end
    for _, vk in ipairs(keys) do
        local ok, v = pcall(vise.input.just_pressed, vk)
        if ok and v == true then
            local tag = "key" .. vk
            if not phoneHeard[tag] then
                phoneHeard[tag] = true
                vise.log(string.format("Hot CofVIe: the phone's %s heard on our page (the key %02X, not its control)", what, vk))
            end
            return true
        end
    end
    return false
end

local pages = {}   -- `script page <name>`
local function pageTick()
    local g = vise.gameui
    local phoneOpen = g ~= nil and g.available() and g.phone.is_open() == true
    if sceneClosesPage then
        sceneClosesPage = false
        pageTest = nil
        if current then openPage(nil) end
    end
    if pageTest then   -- a test's picture of a page, without the phone (the battery has no hands)
        local page = pages[pageTest.name]
        if page and now < pageTest.untilAt then
            if current ~= page then
                openPage(page)
                if page == app then refreshPage() elseif page == clubApp then refreshClub() end
            end
            return
        end
        pageTest = nil
        openPage(nil)
    end
    local callUp = phoneCallUp   -- (1.3.4) a call (the game's or a meetup's) takes the phone: our page in it waits
    if (nativeShown or nativeSuspended) and g ~= nil and type(g.phone.call_state) == "function" then
        local okC, st = pcall(g.phone.call_state)
        callUp = callUp or (okC and type(st) == "table" and (st.state == "ringing" or st.state == "connected"))
    end
    if not current and now < nativeGraceUntil then   -- (1.3.4) just left the app: the phone's controls a moment more
        for _, control in ipairs(phoneControls) do
            pcall(vise.native.call, "PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 0, control, true)
            pcall(vise.native.call, "PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 2, control, true)
        end
    end
    if not phoneOpen then
        nativeTick(false, callUp)
        if current then openPage(nil) end
        remembered = {}   -- (1.3.4, R) a new phone session starts on the first rows
        return
    end
    if vise.input.just_pressed(Prompt.launcherKey()) then   -- (Order 39) keys.ini launcher (F8 unless set)
        if current then
            openPage(nil)
        else
            openPage(launcher)
            vise.log("Hot CofVIe: launcher opened")
        end
    end
    if current then
        local select, back = false, false
        if now >= phoneQuietUntil then   -- (1.3.4, R) read before they are held off
            select = phonePress(PHONE_SELECT, PHONE_SELECT_KEYS, "Select")
            back = not select and phonePress(PHONE_BACK, PHONE_BACK_KEYS, "Back")
        end
        for _, control in ipairs(phoneControls) do
            if not (nativeShown and phoneKeep[control]) then   -- (R1) in the phone: its Select and Back stay readable
                Perf.ncall("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 0, control, true)
                Perf.ncall("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 2, control, true)
            end
        end
        local page = current
        if select or back then
            phoneQuietUntil = now + PHONE_QUIET
            if select then page:activate_selected()
            elseif page._on_back ~= nil then page._on_back()
            else page.visible = false end
        elseif now >= phoneQuietUntil then
            local did = page:handle_input()
            if did == "accept" or did == "back" then phoneQuietUntil = now + PHONE_QUIET end
        end
        if current == page and not page.visible then current = nil end   -- Back on the launcher hid it
        if current == clubApp and now >= clubPageAt then refreshClub() end   -- the dancers change
        if current and current.app and now >= appPageAt then   -- the meetup moves on
            appPageAt = now + 1
            apps:refresh(current)
        end
    end
    nativeTick(true, callUp)   -- (1.3.4) the page in the phone (its model, or it was left)
end

pages = { launcher = launcher, relationships = app, club = clubApp, palmline = apps.pages.palmline, market = apps.pages.market }

local function runSelftest()
    do   -- (1.3.4) a page as one line for the core's native page renderer (Page.model; the
        -- core's selftest parses the same fields)
        local m = Page.model({ look = "market", title = "Night|Market", subtitle = "2 / 5", status = "a=b%", selected = 2,
            rows = { { kind = "info", label = "Jada", detail = "$350" }, { kind = "toggle", label = "X", value = true },
                { kind = "choice", label = "Y", choices = { "one", "two" }, value = 2 }, { kind = "action", label = "Next" } } })
        local want = "app=|look=market|title=Night%7CMarket|sub=2 / 5|pic=|status=a%3Db%25|sel=2|r=info|l=Jada|d=$350"
            .. "|r=toggle|l=X|d=ON|r=choice|l=Y|d=two|r=action|l=Next"
        modLog("script selftest: page model " .. (if m == want then "ok" else "FAIL " .. m))
    end
    do   -- (1.3.3) the made people over a stand-in game: the adult check of each (refused, no answer), the scene hold, the
        -- walk off and the removal out of sight, never from a car, close
        local bad = Made.selftest()
        modLog(string.format("script selftest: made %s", if #bad == 0 then "ok" else "FAIL " .. table.concat(bad, ", ")))
    end
    do   -- (1.3.3) the load's adult check in lists, over a stand-in core: 85 models in 3 questions, a refused one, one with no
        -- verdict, no answer, an empty list, an older core asked one by one
        local bad = Adult.selftest()
        modLog(string.format("script selftest: adult list %s", if #bad == 0 then "ok" else "FAIL " .. table.concat(bad, ", ")))
    end
    do   -- (1.3.3) the lines: read from the core's pages, a variant never twice in a row, the kind first, the names filled
        local bad = Lines.selftest()
        modLog(string.format("script selftest: lines %s", if #bad == 0 then "ok" else "FAIL " .. table.concat(bad, ", ")))
    end
    do   -- (1.3.3) `script perf`: the biggest by count and by time, the sections counted only while on, set clears
        local bad = Perf.selftest()
        modLog(string.format("script selftest: perf %s", if #bad == 0 then "ok" else "FAIL " .. table.concat(bad, ", ")))
    end
    do   -- (2026-12-16) the bridge's queue over a stand-in: 100 commands, 24 out at most, one answer that never comes, no timers
        local bad = Bridge.selftest()
        modLog(string.format("script selftest: bridge queue %s", if #bad == 0 then "ok" else "FAIL " .. table.concat(bad, ", ")))
    end
    local a = Money.balance()
    local b, ok = nil, false
    if a ~= nil then
        if a >= 1 then
            ok = Money.charge(1, "the script selftest")
            b = Money.balance()
            ok = Money.give(1, "the script selftest") and ok
        else
            ok = Money.give(1, "the script selftest")
            b = Money.balance()
            ok = Money.charge(1, "the script selftest") and ok
        end
    end
    do   -- the story bond rule (a stand-in record: nothing is saved, the player's stored records never touched)
        local t = Relationships.new({})
        t.save = function() end
        t.saved = { named = {} }   -- (review 2026-12-15) its own table: never the one the storage may hand back live
        local before = (t.saved.named["M:story:Lucia"] or { score = 0 }).score
        local autoRaised = t:story_bond("M", "Lucia", true)
        local manualRaised = t:story_bond("M", "Lucia", false)
        local after = t.saved.named["M:story:Lucia"].score
        local strangerRaised = t:story_bond("M", "Kat", false)
        modLog(string.format("script selftest: bond %s", if not autoRaised and manualRaised and not strangerRaised
            and after == before + Relationships.RULES.together.gain then "ok" else "FAIL"))
    end
    do   -- the hooker levels (1.3.3): level at a place, prices, hours across midnight, the cap, the area line (pure: nothing is made)
        local areas = {
            { name = "A", x = 0, y = 0, r = 100, level = "cheap" },
            { name = "B", x = 50, y = 0, r = 20, level = "upscale" },
            { name = "N", x = 1000, y = 1000, r = 50, level = "none" },
        }
        local inside = Street.levelAt(areas, -60, 0) == "cheap"                  -- inside A only
        local edge = Street.levelAt(areas, 100, 0) == "cheap"                    -- on A's edge: in
        local lvl, hit = Street.levelAt(areas, 55, 0)
        local deepest = lvl == "upscale" and hit and hit.name == "B"             -- in both: the smaller circle (B)
        local out, outArea = Street.levelAt(areas, 500, 500)
        local outside = out == "street" and outArea == nil                       -- outside all: the middle level, no area
        local none = Street.levelAt(areas, 1000, 1010) == "none"
        -- a stand-in street for its tables (its made people's owner closed below: it must never take the live street's place,
        -- 2026-12-16: the live street's makings went unanswered after this)
        local st = Street.new(rel, Data, function(_) end)
        local lv = st.levels
        st.made:close()
        local prices = Street.price(lv.cheap, "hand") == 30 and Street.price(lv.cheap, "oral") == 60 and Street.price(lv.cheap, "sex") == 120
            and Street.price(lv.street, "hand") == 60 and Street.price(lv.street, "oral") == 120 and Street.price(lv.street, "sex") == 250
            and Street.price(lv.upscale, "hand") == 150 and Street.price(lv.upscale, "oral") == 300 and Street.price(lv.upscale, "sex") == 600
            and Street.lineText(lv.upscale, "sex") == "Sex $600" and Street.lineText(lv.cheap, "hand") == "Hand $30"
        local hours = Street.inHours(lv.street.hours, 23) and Street.inHours(lv.street.hours, 4) and not Street.inHours(lv.street.hours, 5)
            and not Street.inHours(lv.street.hours, 12) and Street.inHours(lv.cheap.hours, 20) and Street.inHours(lv.cheap.hours, 5)
            and not Street.inHours(lv.cheap.hours, 6) and not Street.inHours(lv.cheap.hours, 19) and Street.inHours({ 8, 17 }, 8)
            and not Street.inHours({ 8, 17 }, 17) and not Street.inHours(lv.street.hours, nil)
        local cap = Street.room("cheap", 2, 1, 3, 4) and not Street.room("cheap", 2, 2, 3, 4) and not Street.room("cheap", 2, 1, 4, 4)
            and not Street.room("none", 2, 0, 0, 4) and Street.room("street", Street.OUTSIDE_NEAR, 0, 0) and not Street.room("street", Street.OUTSIDE_NEAR, 1, 0)
        local line = Street.areaLine("cheap -12 345", -12.34, 345.67, Street.AREA_RADIUS, "cheap")
        local back = Street.parseArea(line)
        local areaLine = back ~= nil and back.name == "cheap -12 345" and math.abs(back.x + 12.3) < 0.06 and math.abs(back.y - 345.7) < 0.06
            and back.r == 120 and back.level == "cheap" and Street.parseArea("nonsense") == nil
        -- (review) the dynamic maker waits in a scene, 20 s after any scene, in a mission, with the phone or menu up, moving fast
        local H = Street.dynamicHeld
        local held = H({ speed = 0 }) == nil and H({ sceneOn = true, speed = 0 }) ~= nil and H({ sinceScene = 5, speed = 0 }) ~= nil
            and H({ sinceScene = 25, speed = 0 }) == nil and H({ mission = true, speed = 0 }) ~= nil and H({ phone = true, speed = 0 }) ~= nil
            and H({ menu = true, speed = 0 }) ~= nil and H({ speed = 20 }) ~= nil and H({}) ~= nil
        local data = true   -- the people data's tables: every level and area is a known one, every area has a circle
        for _, a in ipairs(Data.hooker_areas or {}) do
            if not (a.name and a.x and a.y and a.r and a.r > 0 and (a.level == "none" or lv[a.level])) then data = false end
        end
        -- the lead's first table (2026-12-16): a nested area (the trailer park inside the town: the smaller wins), a spot's
        -- circle inside a cheap area (the Xero gas station inside Crosstown: the spot's own middle level there, cheap round
        -- it), a suburb (none)
        local function at(x, y)
            local l, a = Street.levelAt(Data.hooker_areas or {}, x, y)
            return l, a and a.name
        end
        local tl, tn = at(-6700, 3800)
        local xl, xn = at(-708.5, 1150.1)
        local cl, cn = at(-720, 950)
        local table1 = tl == "cheap" and tn == "Port Gellhorn trailer park" and xl == "street" and xn == "Xero Gas Station"
            and cl == "cheap" and cn == "Crosstown (pawn, liquor)" and at(-6843, 368) == "none" and lv.cheap.near == 3
            and lv.street.near == 2 and lv.upscale.near == 2
        data = data and table1
        -- the live street's and meetups' made people are still ticked (their makings answered)
        local live = Made.registered(street.made) and Made.registered(meet.made) and not Made.registered(st.made)
        modLog(string.format("script selftest: hooker levels %s", if inside and edge and deepest and outside and none and prices and hours and cap
            and areaLine and data and held and live then "ok" else string.format("FAIL (inside %s, edge %s, deepest %s, outside %s, none %s, prices %s, hours %s, cap %s, line %s, data %s, held %s, live makers %s)",
            tostring(inside), tostring(edge), tostring(deepest), tostring(outside), tostring(none), tostring(prices), tostring(hours),
            tostring(cap), tostring(areaLine), tostring(data), tostring(held), tostring(live))))
    end
    do   -- (1.3.4, O) "Both of you": the price (the two Sex prices less 10 %) and the offer's four services in turn (pure)
        local st = Street.new(rel, Data, function(_) end)
        local lv = st.levels
        st.made:close()
        local price = Street.bothPrice(lv.street, lv.street) == math.floor((Street.price(lv.street, "sex") * 2) * 0.9)
            and Street.bothPrice(lv.cheap, lv.upscale) == math.floor((Street.price(lv.cheap, "sex") + Street.price(lv.upscale, "sex")) * 0.9)
            and Street.bothPrice(lv.cheap, lv.cheap) < 2 * Street.price(lv.cheap, "sex")
        local c = Street.newCycle()
        Street.cycle(c, "k", true, 0, 4)
        local seen = { c.idx }
        local t = 0
        for _ = 1, 4 do   -- looked away and back: the next service, round the four
            t += 1
            Street.cycle(c, "k", false, t, 4)
            t += 2   -- over the flicker (1.6 s), within the cycle's window (4.6 s)
            Street.cycle(c, "k", true, t, 4)
            table.insert(seen, c.idx)
        end
        local cycle = seen[1] == 1 and seen[2] == 2 and seen[3] == 3 and seen[4] == 4 and seen[5] == 1
            and Street.SERVICES_BOTH[4] == "both" and Street.LABELS.both == "Both"
        -- (T) the other one within 10 m of her and 12 m of the player: Jack of Hearts' two, 6.7 m apart, are offered
        local me = { -676.6, 1231.9, 2.8 }
        local near = Street.bothNear({ -679.50, 1233.86, 2.8 }, { -673.85, 1230.18, 2.8 }, me)
            and not Street.bothNear({ 0, 0, 0 }, { 10.5, 0, 0 }, { 5, 0, 0 })       -- 10.5 m from her
            and not Street.bothNear({ 0, 0, 0 }, { 9, 0, 0 }, { -4, 0, 0 })         -- 13 m from the player
            and Street.bothNear({ 0, 0, 0 }, { 9.9, 0, 0 }, { 0, 0, 0 })
        cycle = cycle and near
        -- (U1) the selection at the start: the two checks select each one asked (may_scene: her, then the other), then
        -- payBoth's own lines; the partner is the first, the third the second, never the same one
        local first, second = { lo = "000203D06B22A1AA", hi = "0000000000000001" }, { lo = "000203D06B22A1DC", hi = "0000000000000002" }
        local lines = {
            string.format("select id %s %s", first.lo, first.hi),
            string.format("select id %s %s", second.lo, second.hi),
        }
        for _, l in ipairs(Street.bothCommands(first, second)) do table.insert(lines, l) end
        local selected, third = nil, nil
        for _, l in ipairs(lines) do
            local a, b = string.match(l, "^select id (%x+) (%x+)$")
            if a then selected = a .. " " .. b end
            local c, d = string.match(l, "^hcthird (%x+) (%x+)$")
            if c then third = c .. " " .. d end
        end
        local pair = selected == first.lo .. " " .. first.hi and third == second.lo .. " " .. second.hi and selected ~= third
        -- (U3) the two let go count at their spot until they have walked off (25 m) or are removed
        local left = {
            { spot = 3, at = { 0, 0, 0 }, now = { 2, 1, 0 } },                          -- still standing there
            { spot = 3, at = { 0, 0, 0 }, now = { 24, 0, 0 } },                         -- walking, 24 m off
            { spot = 3, at = { 0, 0, 0 }, now = { 26, 0, 0 } },                         -- walked off
            { spot = 4, at = { 0, 0, 0 }, now = nil },                                  -- removed
            { dynamic = true, level = "cheap", at = { 0, 0, 0 }, now = { 1, 0, 0 } },   -- a dynamic one
        }
        local bySpot, byLevel, all = Street.leftCounts(left, function(e)
            if e.now then return e.now[1], e.now[2], e.now[3] end
            return nil
        end)
        local counted = bySpot[3] == 2 and bySpot[4] == nil and byLevel.cheap == 1 and all == 3 and #left == 3
        pair = pair and counted
        modLog("script selftest: street both " .. (if price and cycle and pair then "ok" else string.format("FAIL (price %s, cycle %s: %s, the pair at the start and the let go counted %s: selected %s, third %s)",
            tostring(price), tostring(cycle), table.concat(seen, ","), tostring(pair), tostring(selected), tostring(third))))
    end
    do   -- (1.3.4) the street's place finder: the core's answer read, and the rules a safe place must pass (pure)
        local yes = Street.parseSafe("safecoord pick -403.8 1267.8 3.0: yes -392.20 1254.50 2.50 moved 17.7 road no")
        local no = Street.parseSafe("safecoord pick 1630.6 402.4 4.8: no")
        local other = Street.parseSafe("safecoord -403.8 1267.8 3.0: road no, interior 0, ground none")
        local read = yes and yes.x == -392.2 and yes.z == 2.5 and yes.moved == 17.7 and yes.road == "no" and no == false and other == nil
        -- the player at (0, 0, 3): his ground about 2
        local good = { x = 30, y = 0, z = 2.2, moved = 6, road = "no" }
        local rules = Street.placeOk(0, 0, 3, good) == true
            and not Street.placeOk(0, 0, 3, { x = 30, y = 0, z = 2.2, moved = 17.7, road = "no" })   -- moved too far
            and not Street.placeOk(0, 0, 3, { x = 30, y = 0, z = 26.5, moved = 6, road = "no" })     -- a deck 24 m up
            and not Street.placeOk(0, 0, 3, { x = 30, y = 0, z = 2.2, moved = 6, road = "yes" })     -- on a road
            and not Street.placeOk(0, 0, 3, { x = 12, y = 0, z = 2.2, moved = 6, road = "no" })      -- too near him
            and not Street.placeOk(0, 0, 3, { x = 90, y = 0, z = 2.2, moved = 6, road = "no" })      -- too far
            and not Street.placeOk(0, 0, 3, nil)                                                      -- no safe place
        modLog("script selftest: street place finder " .. (if read and rules then "ok" else string.format("FAIL (read %s, rules %s)", tostring(read), tostring(rules))))
    end
    do   -- the street's service price table and the service cycle (pure: nothing is made, asked or paid)
        local hooker, vagrant = (Data.roles or {}).hooker, (Data.roles or {}).street_service
        local priced = Street.price(hooker, "hand") == 60 and Street.price(hooker, "oral") == 120 and Street.price(hooker, "sex") == 250
            and Street.price(vagrant, "hand") == 50 and Street.price(vagrant, "oral") == 100 and Street.price(vagrant, "sex") == 200
            and Street.price({ price = 75 }, "oral") == 75 and Street.price({}, "sex") == 200
            and Street.lineText(vagrant, "hand") == "Hand $50" and Street.lineText(hooker, "sex") == "Sex $250"
        local cy = Street.newCycle()
        Street.cycle(cy, "A", true, 0)                       -- first look: Hand
        local first = cy.idx == 1
        Street.cycle(cy, "A", false, 1)                      -- let go
        local flicker = not Street.cycle(cy, "A", true, 1.5) and cy.idx == 1   -- 0.5 s: a flicker, no move
        Street.cycle(cy, "A", false, 2)
        local moved = Street.cycle(cy, "A", true, 4.5) and cy.idx == 2         -- 2.5 s later: Oral
        Street.cycle(cy, "A", false, 5)
        local moved2 = Street.cycle(cy, "A", true, 7) and cy.idx == 3          -- Sex
        Street.cycle(cy, "A", false, 8)
        local wraps = Street.cycle(cy, "A", true, 10) and cy.idx == 1          -- and round to Hand
        Street.cycle(cy, "A", false, 11)
        local late = not Street.cycle(cy, "A", true, 30) and cy.idx == 1       -- too long: Hand again
        Street.cycle(cy, "A", true, 31)
        Street.cycle(cy, "A", false, 32)
        Street.cycle(cy, "A", true, 34)                                        -- Oral
        Street.cycle(cy, "B", true, 35)                                        -- someone else: Hand
        local other = cy.key == "B" and cy.idx == 1
        -- (1.3.2) our hookers are left as they are while any scene plays and 20 s after its end (none ended yet: not held)
        local hold = Street.sceneHold(true, nil, 0) and Street.sceneHold(false, 100, 119.9) and not Street.sceneHold(false, 100, 120)
            and not Street.sceneHold(false, nil, 5) and not Street.sceneHold(nil, nil, nil)
        modLog(string.format("script selftest: street %s", if priced and first and flicker and moved and moved2 and wraps and late
            and other and hold then "ok" else string.format("FAIL (prices %s, cycle %s %s %s %s %s %s %s, scene hold %s)", tostring(priced),
            tostring(first), tostring(flicker), tostring(moved), tostring(moved2), tostring(wraps), tostring(late), tostring(other),
            tostring(hold))))
    end
    do   -- the person cards (people framework v1): the pure checks, then the stand-in records
        local bad = People.selftest(Relationships.RULES)
        local t = Relationships.new({})
        t.save = function() end
        t.saved = { named = {} }
        local R = Relationships.RULES
        local cooldownTime = 1000
        local c1 = t:contact("M", { lo = "0A", hi = "0B", metres = 1, sex = "female", model = "11112222", story = "Lucia" })
        local c2 = t:contact("M", { lo = "0C", hi = "0D", metres = 1, sex = "female", model = "33334444" })
        t:talk(c2, cooldownTime, false)
        t:talk(c2, cooldownTime + 100, true)
        if c2.record.score ~= R.chat.gain + R.together.gain or c2.record.trust ~= R.trust.together then table.insert(bad, "talk") end
        if c1.record.kind ~= "story" or c2.record.kind ~= "stranger" then table.insert(bad, "kind") end
        -- a record the old code wrote loads with its fields and gets defaults on read
        t.saved.named["M:story:Jason"] = { score = 33, romance = true, paid = false }
        local old = t:cards():card("M:story:Jason")
        if not old or old.score ~= 33 or old.romance ~= true or old.trust ~= 0 or old.kind ~= "story" then table.insert(bad, "old record") end
        -- the old fields stay where they were after the card is filled (a plain copy stands in for the save text,
        -- which only copies tables of strings, numbers and booleans)
        local function copy(v)
            if type(v) ~= "table" then return v end
            local out = {}
            for k, x in pairs(v) do out[k] = copy(x) end
            return out
        end
        local back = copy(t.saved).named["M:story:Jason"]
        if not back or back.score ~= 33 or back.romance ~= true or back.trust ~= 0 or back.history.scenes ~= 0 then
            table.insert(bad, "round trip")
        end
        -- consent at default fields, for each kind (the option on: the trust rule decides)
        local story = Relationships.verdict({ story = "Lucia", record = c1.record }, false, true, true, true)
        local paidYes = Relationships.verdict({ record = { score = 0, paid = true } }, false, true, true, true)
        local lowYes = Relationships.verdict({ record = c2.record }, false, true, true, true)
        local highYes = Relationships.verdict({ record = { score = R.scene, paid = false, trust = 0, mood = 0 } }, false, true, true, true)
        local lowZero = Relationships.verdict({ record = { score = R.scene - 1, paid = false, trust = 0, mood = 0 } }, false, true, true, true)
        local escort = Relationships.verdict({ record = { score = 90, paid = false }, profile = { tags = { "escort" }, price = 5 } }, false, true, true, true)
        if not (story and paidYes and highYes and not lowZero and not escort) then table.insert(bad, "consent") end
        if lowYes ~= (c2.record.score >= R.scene) then table.insert(bad, "consent stranger") end
        -- a listener that errors never reaches the caller
        People.on("selftest", function() error("listener boom") end)
        local fired = false
        People.on("selftest", function() fired = true end)
        People.emit("selftest", c1.record, nil)
        if not fired then table.insert(bad, "listener") end
        modLog(string.format("script selftest: cards %s", if #bad == 0 then "ok" else "FAIL " .. table.concat(bad, ", ")))
    end
    do   -- (1.3.3, split meters) a scene's result into her card: the line read, 1.5 applied, the story bond not counted twice
        local bad = {}
        local t = Relationships.new({})
        t.save = function() end
        t.saved = { named = {} }
        local P = Relationships.parse_result
        local r1 = P("hotcoffee person 00000000000000A1 0002000000000001 3F959856 sat 82 fin 1 tog 1 early 0 auto 0 forced 0 secs 44 story Lucia scene Missionary 1")
        if not (r1 and r1.sat == 82 and r1.tog and not r1.auto and r1.story == "Lucia" and r1.scene == "Missionary 1" and r1.model == "3F959856") then
            table.insert(bad, "read")
        end
        if P("hotcoffee person A B 1 sat 5") ~= nil or P("hotcoffee bond Lucia 0") ~= nil then table.insert(bad, "not a result") end
        local c1, said = t:scene_result("M", r1)
        local h = c1 and c1.record.history
        if not (h and h.scenes == 1 and h.satisfied == 1 and h.lastQuality == 82 and h.positions["Missionary 1"] and c1.record.score == 3
            and c1.record.trust == 2 and c1.record.kind == "story" and string.find(said or "", "loved it", 1, true)) then
            table.insert(bad, "applied " .. tostring(said))
        end
        if not t:takeResult("Lucia") or t:takeResult("Lucia") then table.insert(bad, "the bond once") end
        -- a stranger with Auto play: no affection, the mood down, not satisfied; the same handle finds the same card
        local r2 = P("hotcoffee person 0C 0D 33334444 sat 20 fin 0 tog 0 early 1 auto 1 forced 0 secs 12 story - scene Doggy1")
        local c2 = t:scene_result("M", r2)
        local c3 = t:contact("M", { lo = "0C", hi = "0D", metres = 1, sex = "female", model = "33334444" })
        if not (c2 and c2.record.score == 0 and c2.record.history.satisfied == 0 and c2.record.history.lastQuality == 20
            and c2.record.mood == -6 and c3.record == c2.record and c2.record.trust == 0) then table.insert(bad, "stranger") end
        if t:takeResult("Jason") then table.insert(bad, "no story") end
        -- a forced finish grows no affection
        local r3 = P("hotcoffee person 0E 0F 55556666 sat 90 fin 1 tog 0 early 0 auto 0 forced 1 secs 30 story - scene Lotus1")
        local c4 = t:scene_result("M", r3)
        if not (c4 and c4.record.score == 0 and c4.record.history.satisfied == 1) then table.insert(bad, "forced") end
        if Relationships.band(75) ~= "loved it" or Relationships.band(50) ~= "satisfied" or Relationships.band(49) ~= "so-so"
            or Relationships.band(24) ~= "disappointed" then table.insert(bad, "bands") end
        modLog(string.format("script selftest: scene result %s", if #bad == 0 then "ok" else "FAIL " .. table.concat(bad, ", ")))
    end
    local c = Money.balance()
    local moneyOk = ok and a ~= nil and c == a
    Bridge.run("nearby 40", function(lines)
        local k = "?"
        for _, line in ipairs(lines or {}) do
            local n = string.match(line, "^nearby: (%d+) adult")
            if n then k = n end
        end
        modLog(string.format("script selftest: bridge %s, money %s (%s -> %s -> %s), people %d, nearby %s",
            if lines then "ok" else "no answer", if moneyOk then "ok" else "not confirmed", tostring(a), tostring(b),
            tostring(c), #people, k))
    end)
end

local modelAt = -1
local clockAt = -1

-- (Order 26) The car scene's start on our prompt line: at the wheel of a standing car with the partner beside him (the
-- core's `quiet carpair`, asked every 0.5 s while he sits in a vehicle); not while the phone or the menu is up. (Order 35) In a car with the line not shown, a press says why
-- (hotcofvie_prompt.luau's press log): the core's own reason (carpair: no (...)), the phone, the menu.
local carPair, carAskAt, carAsking, carWhy = false, -math.huge, false, nil
local function carLineTick()
    local okMe, me = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
    local okIn, inCar = Perf.ncall("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", me, false)
    if not okMe or not me or not okIn or inCar ~= true then
        carPair = false
        return
    end
    if not carAsking and now - carAskAt >= 0.5 then
        carAsking, carAskAt = true, now
        Bridge.run("quiet carpair", function(lines)
            carAsking = false
            local yes, why = false, if lines then nil else "the core did not answer"
            for _, l in ipairs(lines or {}) do
                if string.match(l, "^carpair: yes ") then yes = true end
                why = string.match(l, "^carpair: no %((.*)%)$") or why
            end
            carPair, carWhy = yes, why
        end)
    end
    if carWhy == "Hot coffee prompt is off" then return end   -- the Dev page's switch: no line
    local g = vise.gameui
    local phoneUp = g ~= nil and g.available() and g.phone.is_open() == true
    local held = if phoneUp then "the phone is up" elseif street.menuOpen then "the menu is open"
        elseif not carPair then (carWhy or "not asked yet") else nil
    if held then
        Prompt.hold("Hot coffee", held)
    else
        Prompt.show("Hot coffee")
        if Prompt.pressed() then
            carPair = false
            modLog("car: Hot coffee pressed (" .. Prompt.capName() .. "): a car scene")
            Bridge.run("hotcoffee pick car")
        end
    end
end

-- (Order 60) Hot coffee on focus (the owner: "make them feel like real in game ones"): while the player focuses a person
-- the core says may be the partner (`quiet hcfocus`, every 0.5 s while focused: the other story character, someone who
-- said yes, or one we keep with him: the companion, a meetup's person; within 3 m, on foot, nothing of ours on; the
-- page's "Hot coffee on focus"), our line "Hot coffee" on the prompt button, as the street's Pay and the club's Tip;
-- its press: `hotcoffee focus` (the core checks again and starts a scene with them). Another line of ours this tick
-- comes first (Prompt.taken). Focused but not taken: the line held back with the core's reason, so a press says why.
local focusAsk = { at = -math.huge, asking = false, yes = false, why = nil, key = nil }
local function focusKept()   -- the people the scripts keep with the player, as "lo hi" pairs for the core
    local list = {}
    local f = rel.follow
    if f and f.ped then
        local lo, hi = Relationships.handle_text(f.ped)
        if lo and hi then table.insert(list, lo .. " " .. hi) end
    end
    local m = meet.meeting
    if m and m.phase == "joined" and m.lo and m.hi then table.insert(list, m.lo .. " " .. m.hi) end
    return table.concat(list, " ")
end
local function focusLineTick()
    if not focusLo then
        focusAsk.key, focusAsk.yes = nil, false
        return
    end
    local key = focusLo .. " " .. focusHi
    if focusAsk.key ~= key then focusAsk.key, focusAsk.yes, focusAsk.why = key, false, "not asked yet" end
    if not focusAsk.asking and now - focusAsk.at >= 0.5 then
        focusAsk.asking, focusAsk.at = true, now
        Bridge.run((string.gsub("quiet hcfocus " .. focusKept(), "%s+$", "")), function(lines)
            focusAsk.asking = false
            if focusAsk.key ~= key then return end
            local yes, why = false, if lines then nil else "the core did not answer"
            for _, l in ipairs(lines or {}) do
                if string.match(l, "^hcfocus: yes ") then yes = true end
                why = string.match(l, "^hcfocus: no %((.*)%)$") or why
            end
            focusAsk.yes, focusAsk.why = yes, why
        end)
    end
    if Prompt.taken() or focusAsk.why == "Hot coffee on focus is off" or focusAsk.why == "Hot coffee prompt is off" then return end
    local g = vise.gameui
    local phoneUp = g ~= nil and g.available() and g.phone.is_open() == true
    local held = if phoneUp then "the phone is up" elseif street.menuOpen then "the menu is open"
        elseif street.sceneOn then "a scene plays" elseif not focusAsk.yes then (focusAsk.why or "not asked yet") else nil
    if held then
        Prompt.hold("Hot coffee", held)
    else
        Prompt.show("Hot coffee")
        if Prompt.pressed() then
            focusAsk.yes = false
            modLog("focus: Hot coffee pressed (" .. Prompt.capName() .. ") on " .. key)
            Bridge.run((string.gsub("hotcoffee focus " .. focusKept(), "%s+$", "")))
        end
    end
end

-- (Order 31) The core's adult check on a person, then `go` on a tick; no answer or a refusal: `go` is not run (fail
-- closed), one line says so
local function adultThen(lo, hi, what, go)
    Bridge.run(string.format("adultcheck ped %s %s", lo, hi), function(lines)
        local adult = false
        for _, l in ipairs(lines or {}) do
            if string.match(l, "^adultcheck ped %x+ %x+: adult 1") then adult = true end
        end
        table.insert(onTick, function()
            if adult then go() else modLog(string.format("%s %s %s: refused (the adult check%s)", what, lo, hi, if lines then "" else ": no answer")) end
        end)
    end)
end

-- `script outfit probe <model>` (Order 27, research): one ped of that model made in front of the player (after the
-- core's adult check of the model), her outfit read once her look has settled (PED::_GET_EQUIPPED_OUTFIT_FOR_PED: one of
-- her model's own, what a source hold needs: the people data's source_outfits), then removed. One line.
local probeCast = Npcs.Director.new({ prune_dead_on_tick = true, default_cleanup_mode = "delete" })
local PROBE_SETTLE, PROBE_LONGEST = 2.5, 8   -- s: her outfit read from then on, until it is not 0 or this long

outfitProbe = function(model16)
    local key = string.upper(model16)
    Bridge.run("adultcheck model " .. key, function(lines)
        local adult = false
        for _, l in ipairs(lines or {}) do
            if string.match(l, "^adultcheck model %x+: adult 1") then adult = true end
        end
        table.insert(onTick, function()
            if not adult then modLog("outfit probe " .. key .. ": refused (the adult check)") return end
            local okMe, me = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
            local okC, x, y, z = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", me, true)
            local okH, h = Perf.ncall("ENTITY::GET_ENTITY_HEADING", "h->f32", me)
            if not (okMe and okC and okH) or type(z) ~= "number" or type(h) ~= "number" then
                modLog("outfit probe " .. key .. ": the player's place was not read")
                return
            end
            -- round the player as a meetup's places (2026-12-14: one place 3 m in front was over a balcony's ledge)
            local points = Place.around(me, 2.2, false)
            if type(points) ~= "table" or #points == 0 then points = { { x - math.sin(h) * 3, y + math.cos(h) * 3, z } } end
            Place.make(probeCast, { model = "0x" .. key, mission_entity = true, snap_ground = true, behavior = "none",
                timeout_ms = 3000, search_radius = 1.5, heading = h + math.pi }, points, {}, modLog, "outfit probe", function(ped, why)
                if not ped then modLog("outfit probe " .. key .. ": not made (" .. tostring(why) .. ")") return end
                local madeAt = now
                local function read()
                    local okO, outfit = Perf.ncall("PED::_GET_EQUIPPED_OUTFIT_FOR_PED", "h->u32", ped)
                    local got = okO and type(outfit) == "number" and outfit ~= 0
                    if now - madeAt < PROBE_SETTLE or (not got and now - madeAt < PROBE_LONGEST) then
                        table.insert(onTick, read)
                        return
                    end
                    modLog(string.format("outfit probe %s: outfit %s (%.1f s after she was made; one of the model's own: the people "
                        .. "data's source_outfits)", key, if got then string.format("%08X", outfit) else "not read", now - madeAt))
                    probeCast:delete(ped)
                end
                table.insert(onTick, read)
            end)
        end)
    end)
end

-- `script source hold <lo> <hi> <tone>` (Order 27, tests): that tone's source models held for her (one line: each
-- model's state, and the tone's parts to name in a survey)
-- (review 2026-12-15) A scene's partner without body details (the core's HcPartnerBody): her tone's source models held
-- for her first, as a meetup's (the Olive nipples were refused without them), then the core's profile with `try` (a
-- refusal not kept for her model); built without the source when it is not loaded in SOURCE_WAIT s. One line each.
local SOURCE_WAIT = 10
partnerBody = function(lo, hi, toneName, items)
    local tone = (Data.tones or {})[toneName]
    local key, ped, since = string.upper(lo) .. " " .. string.upper(hi), Relationships.handle(lo, hi), now
    local function check()
        local waiting, failed = false, nil
        for _, model in ipairs((tone and tone.sources) or {}) do
            local state = Hold.source(model, (Data.source_outfits or {})[model], key, ped, "a scene's partner, " .. toneName, now, modLog)
            if state == "loading" then waiting = true elseif state ~= "loaded" then failed = model .. " " .. state end
        end
        if waiting and not failed and now - since < SOURCE_WAIT then
            table.insert(onTick, check)
            return
        end
        modLog(string.format("partner body %s %s: %s", lo, hi, if failed then "her tone's source " .. failed .. ": built without it"
            elseif waiting then string.format("her tone's source not loaded in %d s: built without it", SOURCE_WAIT)
            elseif tone then "her tone's source loaded (" .. toneName .. ")" else "no tone " .. toneName .. " in the people data"))
        Bridge.run(string.format("bodydetails profile %s %s try %s", lo, hi, items), function() end)
    end
    check()
end

sourceHold = function(lo, hi, toneName)
    local tone = (Data.tones or {})[toneName]
    if not tone then modLog("source hold: no tone " .. toneName) return end
    adultThen(lo, hi, "source hold", function()
        local states = {}
        for _, model in ipairs(tone.sources or {}) do
            local state = Hold.source(model, (Data.source_outfits or {})[model], string.upper(lo) .. " " .. string.upper(hi),
                Relationships.handle(lo, hi), "asked", now, modLog)
            table.insert(states, model .. " " .. state)
        end
        modLog(string.format("source hold %s %s %s: %s; the tone's parts: nipples %s, vulva %s", lo, hi, toneName,
            table.concat(states, ", "), tone.nipples or "her own", tone.vulva or "her own"))
    end)
end


-- `script outfit ...` (tests): hotcofvie_hold.luau by hand
outfitHold = function(way, lo, hi)
    if way == "release all" then
        modLog(string.format("outfit release all: %d let go", Hold.releaseAll("asked", modLog)))
    elseif way == "release" then
        if not Hold.release(string.upper(lo), string.upper(hi), "asked", modLog) then modLog("outfit release " .. lo .. " " .. hi .. ": none held") end
    elseif way == "hold" then
        adultThen(lo, hi, "outfit hold", function()
            Hold.ped(Relationships.handle(lo, hi), string.upper(lo), string.upper(hi), "asked", now, modLog)
        end)
    else
        modLog("outfit hold|release <lo> <hi> | outfit release all")
    end
end
local companionRide = nil   -- (Order 25 2b) the companion (Come along) rides along in the player's car too
local companionKeep = nil   -- (Order 28) and stays: hotcofvie_keep.luau
local companionKeepFor = nil   -- whose keeper it is (her handle)

vise.on_tick(function(dt)
    now += dt
    Perf.begin()   -- (1.3.3) `script perf`: each section below marked as it ends (nothing while off)
    if now - clockAt >= 1 then   -- the game clock in hours, for the cards' mood drift (nil when the natives say nothing)
        clockAt = now
        local okH, h = Perf.ncall("CLOCK::GET_CLOCK_HOURS", "->i32")
        local okD, d = Perf.ncall("CLOCK::GET_CLOCK_DAY_OF_MONTH", "->i32")
        local okM, m = Perf.ncall("CLOCK::GET_CLOCK_MONTH", "->i32")
        People.setClock(if okH and okD and okM and type(h) == "number" and type(d) == "number" and type(m) == "number"
            then (m * 31 + d) * 24 + h else nil)
    end
    Perf.mark("clock")
    pcall(Prompt.tick, now)   -- our prompt line's button, read before the scripts' ticks ask for it
    Perf.mark("prompt read")
    pcall(statusUiTick)       -- (Order 41) the core's status in the game's hint box
    Perf.mark("status")
    pcall(sceneRowsTick)      -- (Order 42) the scene's button rows in the game's look
    Perf.mark("scene rows")
    pcall(probeCast.tick, probeCast, dt)   -- `script outfit probe`'s made people
    Perf.mark("probe")
    if #onTick > 0 then
        local runs = onTick
        onTick = {}
        for _, run in ipairs(runs) do
            local ok, err = pcall(run)
            if not ok then vise.log("Hot CofVIe: " .. tostring(err)) end
        end
    end
    if now - modelAt >= 1 then
        modelAt = now
        local okMe, me = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
        if okMe and me then
            local okModel, model = Perf.ncall("ENTITY::GET_ENTITY_MODEL", "h->u64", me)
            if okModel and model ~= nil then myModel = string.upper(tostring(model)) end
        end
        -- (2026-12-15) as Lucia the street's roles are their men: the models follow who plays, never while an offer is on
        if phase == "ready" and street.pick == nil then
            local okWho, who = Perf.ncall("PLAYER::_GET_PLAYER_CHARACTER_HASH", "i32->u32", 0)
            local men = okWho and who == PERSCHAR_LUCIA
            if men ~= street.men then
                street:setModels(roleModels, men)
                modLog("street: the roles are now the street's " .. (if men then "men (Lucia plays)" else "women"))
            end
        end
        rel:tick(companionKeep ~= nil)
        Hold.tick(now, modLog)   -- the held outfits: loaded, and let go of people no longer in the world
        local follow = rel.follow
        -- (Order 28) the companion stays: kept from when she comes along until she goes back to her plans
        if companionKeep and (not follow or companionKeepFor ~= follow.ped) then
            companionKeep:stop()
            companionKeep, companionKeepFor = nil, nil
        end
        if follow and okMe and me and companionKeepFor ~= follow.ped then
            -- (Order 31) behind the core's adult check, fail closed
            local ped, lo, hi = follow.ped, Relationships.handle_text(follow.ped)
            companionKeepFor = ped
            adultThen(lo, hi, "keep: the companion", function()
                if not rel.follow or rel.follow.ped ~= ped or companionKeepFor ~= ped then return end
                local okP, player = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
                local keep, why = Keep.start(ped, "companion " .. lo, false, okP and player or nil, now, modLog)
                companionKeep = keep
                if not keep then modLog("keep: the companion " .. lo .. " is not kept (" .. tostring(why) .. ")") end
            end)
        end
        if follow and okMe and me then
            if not companionRide or companionRide.ped ~= follow.ped then
                local lo, hi = Relationships.handle_text(follow.ped)
                companionRide = Lead.ride(follow.ped, lo, hi, modLog)
            end
            local ok, err = pcall(companionRide.tick, companionRide, now, me, false)   -- the core holds it in and after a scene
            if not ok then vise.log("Hot CofVIe ride: " .. tostring(err)) end
        else
            companionRide = nil
        end
    end
    Perf.mark("later, model, people")
    pageTick()
    Perf.mark("page")
    local madeOk, madeErr = pcall(Made.tick, now, dt)   -- (1.3.3) the made people: their casts, answers, the ones let go
    if not madeOk then vise.log("Hot CofVIe made: " .. tostring(madeErr)) end
    Perf.mark("made")
    local clubOk, clubErr = pcall(club.tick, club, now, myModel)   -- an error stops a tick handler: not this one
    if not clubOk then vise.log("Hot CofVIe club: " .. tostring(clubErr)) end
    Perf.mark("club")
    local meetOk, meetErr = pcall(meet.tick, meet, now, myModel, dt)
    if not meetOk then vise.log("Hot CofVIe meet: " .. tostring(meetErr)) end
    Perf.mark("meet")
    local streetOk, streetErr = pcall(street.tick, street, now, myModel, dt)
    if not streetOk then vise.log("Hot CofVIe street: " .. tostring(streetErr)) end
    Perf.mark("street")
    pcall(phoneTick, now)
    Perf.mark("phone")
    if phoneQuadAsked ~= nil then   -- `script phone quad ...`
        local arg = phoneQuadAsked
        phoneQuadAsked = nil
        phoneQuad(arg)
    end
    if phoneRectAsked ~= nil then   -- `script phone rect ...`
        local arg = phoneRectAsked
        phoneRectAsked = nil
        phoneRect(arg)
    end
    if tileSwitchAsked ~= nil then   -- `script tile on|off`
        local on = tileSwitchAsked
        tileSwitchAsked = nil
        tileSwitch(on)
    end
    if tileLookAsked ~= nil then   -- `script tile game|own|two`
        local look = tileLookAsked
        tileLookAsked = nil
        tileLook(look)
    end
    if phoneTilesAsked then   -- `script phone tiles`
        phoneTilesAsked = false
        pcall(phoneTiles)
    end
    if nativeAsked ~= nil then   -- (1.3.4) `script phone native on|off|status`
        local word = nativeAsked
        nativeAsked = nil
        nativeSwitch(word)
    end
    if nativeOn and not nativeStarted and phase ~= "wait" then   -- (1.3.4) the saved switch, once a save is in
        nativeStarted = true
        nativeSwitch("status")
    end
    if phase ~= "wait" then pcall(tileTick) end   -- once a save is in (the game has a wallet)
    GameUI.update()   -- once a tick: the club's prompts are pressed through it
    if scriptAsk then
        local verb = scriptAsk
        scriptAsk = nil
        runScriptAsk(verb)
    end
    if scriptAskFor then
        local who = scriptAskFor
        scriptAskFor = nil
        runScriptAskFor(who)
    end
    if appsTest then
        appsTest = false
        if not apps.ready then
            modLog("apps test: palmline: not tried: the people are not loaded yet")
            modLog("apps test: market: not tried: the people are not loaded yet")
        else
            -- (2026-12-14) each app's first profile whose model is not in the people data's no_profile: the test puts
            -- her profile's body details on her (Pricilla Pace, the market's first, is marked)
            local function profiled(list)
                for _, p in ipairs(list) do
                    if not (Data.no_profile or {})[string.upper(string.sub(p.model, -8))] then return p end
                end
                return list[1]
            end
            meet:startTest({ { app = "palmline", profile = profiled(apps:profiles("palmline")) },
                { app = "market", profile = profiled(apps:profiles("market")) } })
        end
    end
    if phase == "wait" and (Money.balance() ~= nil or waitedOut) then
        local okAsk, err = pcall(ask)   -- (2026-12-16) an error here once stopped the whole tick handler
        if not okAsk then
            modLog("scripts: the load's adult checks stopped: " .. tostring(err) .. " (only the answers so far count)")
            if answered == asked then phase = "report" end   -- else the last answer of those asked moves it on
        end
    elseif phase == "report" then
        phase = "ready"
        rel.people = people
        apps.ready = true   -- the apps list only the people the adult check passed
        street:setModels(roleModels)   -- street services only of models the adult check passed
        local balance = Money.balance()
        local line = string.format("scripts: bridge ready, %d people (%d dropped), wallet %s", #people, dropped,
            if balance then tostring(balance) else "unknown")
        vise.log("Hot CofVIe " .. line)
        modLog(line)
    end
    if selftest then
        selftest = false
        runSelftest()
    end
    Perf.mark("asked, tests, report")
    pcall(carLineTick)                -- the car scene's start (Order 26)
    Perf.mark("car line")
    pcall(focusLineTick)              -- Hot coffee on the focused person (Order 60): after the others' lines
    Perf.mark("focus line")
    if street.sceneOn then sceneEndedAt = now end   -- the last scene's end (the companion's hold, `script swap`)
    if companionKeep then   -- (Order 28) every tick; out of the group while a scene plays and 20 s after
        local okMe, me = Perf.ncall("PLAYER::PLAYER_PED_ID", "->h")
        local hold = street.sceneOn or (sceneEndedAt ~= nil and now - sceneEndedAt < 20)
        if okMe and me then pcall(companionKeep.tick, companionKeep, now, me, hold) end
    end
    Perf.mark("companion")
    local okP, errP = pcall(Prompt.draw, dt)   -- our prompt line, last: in the game's look
    if not okP then vise.log("Hot CofVIe prompt: " .. tostring(errP)) end
    Perf.mark("prompt draw")
    Perf.finish(perfExtra)
end)

if vise.on_unload then
    vise.on_unload(function()
        Bridge.run("statusui off")   -- (Order 41) the core draws its own status line again
        Bridge.run("scenerows off")  -- (Order 42) and its own scene rows
        club:close()        -- a visit's dancer let go, the blips and prompts removed
        meet:close()        -- a meetup's person removed
        Hold.releaseAll("the scripts unload", modLog)   -- the held model outfits
        if companionKeep then pcall(companionKeep.stop, companionKeep) end   -- the companion's groups as they were
        pcall(probeCast.cleanup, probeCast, "delete")   -- a probe's person
        street:close()      -- the hookers we made removed
        GameUI.close_all()
    end)
end
