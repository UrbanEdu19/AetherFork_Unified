-- The club for Hot CofVIe's scripts: the three clubs of the people data, their dancers, the Club VIP page (a status
-- page and the help for the game's VIP; "Club visit" before, Order 47), and one addition to the game's own VIP (its lap dance in a booth, $1,000): "Tip for more", a scene in the
-- booth, paid. From Encrypted's pull request #8 (its hotcofvie_clubs.luau and the club parts of hotcofvie_phone.luau:
-- the clubs and their dancers found by model in the club's interior, the blips, the Club visit page, the dancers
-- undressed near the player, the club's data and names), rebuilt on the bridge (the core's `nearby` (quiet),
-- `dancerlook`, `hotcoffee pick seat|floor`, `putback`, `looklike`, `hide`, `show`), the people data, money and
-- relationships. #8's own visit (talk to a dancer, the hold, the lead, the private dance and the page's scene) was taken
-- out on 2026-12-14 (Order 23, the owner: "we don't need a second method"): the one way in a club is the game's own
-- VIP. The stock game offers it itself: a dancer walking the floor by the bar comes up to the player ("You want a dance
-- with lil' ol' me?") with "VIP $1,000 (F)" among her prompts (the owner's recorded play, 2026-12-14).
--
-- Out of the game's way (the owner's recorded play, 2026-12-14): in a club nothing of ours shows in the world but the
-- blips on the dancers and, in the game's VIP, our one line "Tip for more". Nothing of ours holds, leads or tasks a
-- club's dancer. Messages go to the Club VIP page and the log.
--
-- The game's VIP: the wallet falls by exactly $1,000 while the player is in a club (our own charges left out:
-- Money.moved), and within 30 s a plain person (not a persistent character) of the club's dancers is the focus (the
-- core's "focus" events: the game's interaction target) or stands within 4 m: she is the VIP dancer until she is gone
-- (the game deletes her after its goodbye: it ends its VIP itself after our scene, 2026-12-14), the player leaves the
-- club, or 15 minutes pass. One log line when it starts and one when it ends. 45 s into the VIP (the throwing stack
-- does not come out of the wallet: no other sign, 2026-12-14) the tip is offered: our own line in the game's prompt
-- list, in its look ("TIP FOR MORE ($500) [T]", Page.prompt_line; the game's own prompt group hid VISE's prompt in the
-- booth, and F is the game's Drinks and Sit there), shown while she is the focus (kept 1.5 s: the game's target
-- flickers) within 3 m, no scene of ours on, the phone down, the menu closed; the key (keys.ini tip_key, T: vodka binds
-- it to nothing) read by us; and the row at the top of the F5 menu's root (the core's `tipoffer`) and on the Club VIP
-- page. When the tip is offered her DOUBLE is made (Order 22, 2026-12-14: the game's VIP gives her a new dance task
-- about every 8 s and wins, so she is never tasked, held or moved by us): a person of her own model made where the
-- scene's origin will be (the core's `seat` line: the seat's front, or 0.8 m in front of the player when he does not
-- sit; Place: not in another interior, on this floor), within 3 s, the adult check on the double, hidden at once and
-- held there with no collision, dressed by `looklike` (every item of hers built) once her own first look has settled.
-- Pressed: the price in the wallet, paid for this asking, may_scene (the adult check; the records and the yes stay
-- hers), then `hide` her, the double shown, selected and agreed, `hotcoffee pick seat` (on the seat he sits on;
-- standing: a floor scene where they are), charged once it has started, stopped when the charge is not confirmed. When
-- the scene ends (any way) she is shown (the core shows whom it hid at every scene's end; `show` once more), the double
-- hidden at once and removed 20 s later (the core dresses the player as before the scene); she is not touched. No double (any
-- step failed): the double removed, nobody hidden, the scene on her as she is (no hold; the core's hold in place on the
-- seat), put back and her tasks cleared after, one log line saying why. The game's own prompts, throwing, exit and
-- goodbye are not touched.
--
--   Club.new(rel, data, log)   rel: relationships; data: the people data; log(text): a line in the mod's log
--   club:tick(now, myModel)    from vise.on_tick, every tick (natives)
--   club:script(text)          hotcofvie.script "club scan" / "club vip test" / "club tip [n]" / "club page offer" (tests:
--                              the page's tip row pressed) / "club double look" (tests: the VIP dancer's double made and
--                              dressed, not hidden, removed after 20 s: for pictures of both) / "hotcoffee started
--                              <scene>" / "hotcoffee ended <why>" / "focus <lo> <hi> <model>" / "focus none" /
--                              "menu opened" / "menu closed"
--   club:rows(refresh)         the Club VIP page's rows (a status page); club:statusText(): its status line
--   club:close()               everything it made goes (blips, doubles; the VIP's end logged)
local Bridge = require("hotcofvie_bridge")
local Lines = require("hotcofvie_lines")   -- (1.3.3) what people say (config/lines/en.ini, from the core)
local Money = require("hotcofvie_money")
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on
local Relationships = require("hotcofvie_relationships")
local Lead = require("hotcofvie_lead")
local Hold = require("hotcofvie_hold")   -- a person's model outfit held before the mod changes her look
local Prompt = require("hotcofvie_prompt")   -- our prompt line: a pad button and its key, the game's look (Order 26)
local GameUI = require("game_ui")
local Place = require("hotcofvie_place")
local Npcs = require("npc_director")

local Club = {}
Club.__index = Club

local STORE = "club_v1"
local SCAN_EVERY = 2        -- s
local CLUB_RADIUS = 55      -- m from a club's spot: in it (#8)
local SCAN_RADIUS = 30      -- m: the dancers seen (#8: 28)
local PAGE_REACH = 8        -- m: the page offers the tip with the VIP dancer this near
local UNDRESS_RANGE = 12    -- m (#8)
local UNDRESS_SHARE = 25    -- % of the dancers near the player (#8)
local VIP_PRICE = 1000      -- $: the game's VIP (its prompt says "VIP $1,000")
local VIP_FIND = 30         -- s after the wallet's fall: her, the focus or within VIP_NEAR
local VIP_NEAR = 4          -- m
local VIP_LONGEST = 15 * 60 -- s
local VIP_OFFER_AFTER = 45  -- s into the VIP: the tip is offered
local TIP_REACH = 4         -- m: our line shows with her this near (and the focus); she dances in and out of 3 m
local TIP_HOLD = 0.75       -- s: the line stays this long after its conditions went (no flicker as she dances)
local FOCUS_MEMORY = 1.5    -- s: the game's target flickers off for 0.2-1.5 s while the player stands by her
local VIP_TEST_LONGEST = 90 -- s for `club vip test` (the double's 5 s, the scene, the double's 20 s)
local DOUBLE_MAKE = 3       -- s: the VIP dancer's double made within this, else the tip plays on her (Order 22)
local SPOT_CLEAR = 1.8      -- m: the double asked for this far from anyone of her model (npc_director's search: 1.5 m)
local DOUBLE_GONE = 20      -- s after the tip's scene: its double (hidden at once) removed
local DOUBLE_LOOK = 20      -- s: `club double look` (tests) leaves its double standing, not hidden, for the pictures
-- (2026-12-14) A person just made is still getting her own first look from the game; what is put on her in her first
-- second or two is overwritten when it lands (the double dressed 0.5 s after she was made kept her spawn look; Pricilla
-- dressed at 1.0 s was reset 1.5 s later). The double is dressed only once her own look has settled: SETTLE_SAME reads
-- SETTLE_EVERY s apart the same (`lookitems`: the count and a hash of her items) and she at least SETTLE_AGE s old.
local SETTLE_AGE = 3
local SETTLE_EVERY = 0.5
local SETTLE_SAME = 3
local SETTLE_LONGEST = 12   -- s: not settled by then: no double

local function native(name, signature, ...)
    local ok, value = Perf.ncall(name, signature, ...)
    if ok then return value end
    return nil
end

local function alive(ped)
    return type(ped) == "string" and native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) == true
        and native("ENTITY::IS_ENTITY_DEAD", "h->b", ped) == false
end

local function interior(entity)
    return native("INTERIOR::GET_INTERIOR_FROM_ENTITY", "h->i32", entity)
end

local function room(entity)
    return native("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", "h->u32", entity)
end

local function coords(entity)
    local ok, x, y, z = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", entity, true)
    if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then return x, y, z end
    return nil
end

local function gameTime()
    local h, m = native("CLOCK::GET_CLOCK_HOURS", "->i32"), native("CLOCK::GET_CLOCK_MINUTES", "->i32")
    if type(h) ~= "number" or type(m) ~= "number" then return "?" end
    return string.format("%02d:%02d", h, m)
end

local function dollars(amount)
    local s = tostring(math.floor(amount or 0))
    local out = s:reverse():gsub("(%d%d%d)", "%1,"):reverse()
    return "$" .. out:gsub("^,", "")
end

function Club.new(rel, data, log)
    local saved = vise.storage and vise.storage.get(STORE)
    if type(saved) ~= "table" then saved = {} end
    return setmetatable({
        rel = rel, data = data, log = log or function(_) end, prices = data.club_prices or {},
        undress = saved.undress == true,   -- the owner's option: off by default
        resumeVip = if type(saved.vip) == "table" then saved.vip else nil,   -- a VIP on when the script reloaded
        here = nil,          -- { name, interior }: the club the player is in
        dancers = {},        -- { contact, ped, key, name, room, metres }, nearest first
        blips = {},          -- dancer key -> blip id
        looked = {},         -- dancer key -> whether she was picked for the undress option
        plain = {},          -- dancer key -> true (not a persistent character) | false | "asking"
        later = {},          -- bridge answers that need natives: run on the next tick
        focus = nil,         -- the core's "focus" events: { lo, hi, model, lostAt }
        wallet = nil, walletAt = 0,   -- the last wallet read { bal, own } (every 0.5 s in a club)
        vipPaid = nil,       -- { at }: the wallet fell by $1,000: looking for the VIP dancer
        vip = nil,           -- the game's VIP: { d, key, ped, contact, at, by, ready, tipping, tipScene, prep, tipped }
        tipShown = false,    -- our Tip for more line is up (hotcofvie_prompt.luau draws it)
        tipWhy = nil,        -- (Order 35) on offer but not up: why (a press then says so)
        tipHoldUntil = 0,    -- kept up until then (TIP_HOLD) once its conditions went
        tipOffered = nil,    -- the row text the core's menu has (`tipoffer`), or nil
        menuOpen = false,    -- the core's F5 menu (its "menu opened" / "menu closed")
        putBack = nil,       -- a tip's scene is on: { lo, hi, name, double } put back when it ends
        cast = Npcs.Director.new({ prune_dead_on_tick = true, default_cleanup_mode = "delete" }),   -- the doubles
        doubles = {},        -- doubles to remove: { ped, lo, hi, removeAt, why }
        doubleKeys = {},     -- [lo..hi] of every double made: never one of the club's dancers (scan)
        lastTick = nil,
        timers = {},         -- { at, run }: run (natives allowed) once the time has come
        vipTest = nil, message = "", wantScanLine = false,
        now = 0, stepAt = 0, scanAt = 0, scanning = false, me = nil, myModel = nil,
    }, Club)
end

-- A message for the player: on the Club VIP page (its last row) and in the log; never a box on the screen
function Club:say(text)
    self.message = text
    self.log("club (page): " .. text)
end

local function isDancerOf(profile, clubName)
    if not profile or profile.home ~= clubName then return false end
    for _, t in ipairs(profile.tags or {}) do
        if t == "dancer" then return true end
    end
    return false
end

-- The club the player is in: inside an interior, within CLUB_RADIUS of a club's spot (#8)
function Club:where(me)
    local inside = interior(me)
    if type(inside) ~= "number" or inside == 0 then return nil end
    local x, y, z = coords(me)
    if not x then return nil end
    for _, name in ipairs(self.data.clubs or {}) do
        local s = self.data.spots[name]
        if s and math.sqrt((x - s[1]) ^ 2 + (y - s[2]) ^ 2 + (z - s[3]) ^ 2) <= CLUB_RADIUS then
            return { name = name, interior = inside }
        end
    end
    return nil
end

-- Where the player is against the clubs, for the scan line when not in one
function Club:whereLine(me)
    local x, y, z = coords(me)
    if not x then return "the player's position was not read" end
    local best, bestName = math.huge, "?"
    for _, name in ipairs(self.data.clubs or {}) do
        local s = self.data.spots[name]
        local d = s and math.sqrt((x - s[1]) ^ 2 + (y - s[2]) ^ 2 + (z - s[3]) ^ 2) or math.huge
        if d < best then best, bestName = d, name end
    end
    return string.format("interior %s, %s %.0f m away, at %.2f %.2f %.2f", tostring(interior(me)), bestName, best, x, y, z)
end

-- The dancers: the core's `nearby` (adults only), those of this club's dancers by model, inside its interior. Each is
-- named in the log by her profile's name and the second word of her handle (no stage names: the game names its own)
function Club:scan()
    if self.scanning then return end
    self.scanning = true
    Bridge.run("quiet nearby " .. SCAN_RADIUS, function(lines)   -- every 2 s: kept out of the log file
        table.insert(self.later, function()
            self.scanning = false
            self:scanned(lines or {})
        end)
    end)
end

function Club:scanned(lines)
    local here, found = self.here, {}
    if here and self.myModel then
        for _, line in ipairs(lines) do
            local near = Relationships.parse_nearby(line)
            if near and not near.story and not self.doubleKeys[near.lo .. near.hi] then   -- a double is not a dancer
                local contact = self.rel:contact(self.myModel, near)
                if isDancerOf(contact.profile, here.name) then
                    local ped = Relationships.handle(near.lo, near.hi)
                    if interior(ped) == here.interior then
                        local key = near.lo .. near.hi
                        table.insert(found, { contact = contact, ped = ped, key = key, metres = near.metres, room = room(ped),
                            name = tostring(contact.profile.name) .. " " .. near.hi })
                    end
                end
            end
        end
    end
    self.dancers = found
    for _, known in ipairs({ self.looked, self.plain }) do   -- the gone forgotten
        for key in pairs(known) do
            if not alive(Relationships.handle(string.sub(key, 1, 16), string.sub(key, 17, 32))) then known[key] = nil end
        end
    end
    self:updateBlips()
    self:maybeUndress()
    if self.wantScanLine and here then
        self.wantScanLine = false
        local names = {}
        for _, d in ipairs(found) do table.insert(names, string.format("%s %.0f m", d.name, d.metres or 0)) end
        self.log(string.format("club scan: %s, %d dancer(s), game time %s%s", here.name, #found, gameTime(),
            if #names > 0 then " (" .. table.concat(names, ", ") .. ")" else ""))
    end
end

function Club:updateBlips()
    local present = {}
    for _, d in ipairs(self.dancers) do
        present[d.key] = true
        if not self.blips[d.key] then
            local id = GameUI.blip({ entity = d.ped, text = "Dancer" })
            if not id then id = GameUI.blip({ entity = d.ped }) end
            self.blips[d.key] = id
        end
    end
    for key, id in pairs(self.blips) do
        if not present[key] then
            GameUI.remove_blip(id)
            self.blips[key] = nil
        end
    end
end

-- The owner's option (off by default): some dancers near the player are undressed (#8: a quarter of them, one a
-- scan, each asked once). Off: `dancerlook` is never sent. Never on the game's VIP dancer.
function Club:maybeUndress()
    if not self.undress or self.vip or not self.me then return end
    local key = room(self.me)
    for _, d in ipairs(self.dancers) do
        if self.looked[d.key] == nil and d.room == key and (d.metres or math.huge) <= UNDRESS_RANGE then
            local picked = math.random(100) <= UNDRESS_SHARE
            self.looked[d.key] = picked
            if picked then
                -- her model's outfit held first (hotcofvie_hold.luau); both: the club's dancers' clothes have no names,
                -- so the core cannot tell a top from a bottom
                Hold.ped(Relationships.handle(d.contact.lo, d.contact.hi), d.contact.lo, d.contact.hi, "a club dancer undressed",
                    self.now, self.log)
                Bridge.run(string.format("dancerlook %s %s both", d.contact.lo, d.contact.hi))
                return
            end
        end
    end
end

-- The script's storage: the owner's option, and the game's VIP while it is on (so a script reload keeps it)
function Club:save()
    if not vise.storage then return end
    local v = self.vip
    vise.storage.set(STORE, { undress = self.undress, vip = if v then { lo = v.contact.lo, hi = v.contact.hi } else nil })
end

function Club:setUndress(on)
    self.undress = on == true
    self:save()
    self.log("club: undress some dancers near the player: " .. (if self.undress then "on" else "off"))
end

-- ---------------------------------------------------------------- the focus (the game's interaction target)
function Club:focusNow()
    local f = self.focus
    if f and f.lostAt and self.now - f.lostAt > FOCUS_MEMORY then
        self.focus = nil
        return nil
    end
    return f
end

function Club:focused(contact)
    local f = self:focusNow()
    return f ~= nil and contact ~= nil and f.lo == contact.lo and f.hi == contact.hi
end

-- Whether a dancer is a plain person (not a persistent character): the core's `partner of`, asked once (quiet)
function Club:askPlain(d)
    if self.plain[d.key] ~= nil then return end
    self.plain[d.key] = "asking"
    Bridge.run(string.format("quiet partner of %s %s", d.contact.lo, d.contact.hi), function(lines)
        local plain = nil
        for _, l in ipairs(lines or {}) do
            if string.find(l, ": not a persistent character", 1, true) then plain = true end
            if string.find(l, ": persistent character ", 1, true) then plain = false end
        end
        table.insert(self.later, function()
            if plain == nil then self.plain[d.key] = nil else self.plain[d.key] = plain end   -- no answer: asked again
        end)
    end)
end

-- ---------------------------------------------------------------- the game's VIP
-- The wallet, every 0.5 s in a club: what the game took (our own moves left out)
function Club:walletTick()
    if self.now < self.walletAt then return end
    self.walletAt = self.now + 0.5
    local bal, own = Money.balance(), Money.moved()
    if bal == nil then
        self.wallet = nil
        return
    end
    local last = self.wallet
    self.wallet = { bal = bal, own = own }
    if not last then return end
    local fall = (last.bal - bal) + (own - last.own)
    if fall <= 0 then return end
    if self.vip then return end   -- in the VIP the wallet tells nothing more (the throwing stack is not taken from it)
    if fall == VIP_PRICE then
        self.vipPaid = { at = self.now }
        self.log(string.format("club: the wallet fell by %s at %s (the game's VIP?): looking for her for %d s",
            dollars(fall), self.here and self.here.name or "?", VIP_FIND))
    end
end

-- Within 30 s of the $1,000: a plain dancer, the focus first, else the nearest within 4 m
function Club:vipFind()
    local p = self.vipPaid
    if not p or self.vip or not self.me then return end
    if self.now - p.at > VIP_FIND then
        self.vipPaid = nil
        self.log(string.format("club: no plain dancer focused or within %d m in the %d s after the $1,000: not the VIP",
            VIP_NEAR, VIP_FIND))
        return
    end
    local cands = {}
    local f = self:focusNow()
    if f then
        for _, d in ipairs(self.dancers) do
            if d.contact.lo == f.lo and d.contact.hi == f.hi then table.insert(cands, { d = d, by = "the focus" }) end
        end
    end
    for _, d in ipairs(self.dancers) do
        local far = Lead.distanceBetween(d.ped, self.me)
        if far <= VIP_NEAR then table.insert(cands, { d = d, by = string.format("nearness (%.1f m)", far) }) end
    end
    for _, c in ipairs(cands) do
        local plain = self.plain[c.d.key]
        if plain == nil then
            self:askPlain(c.d)
        elseif plain == true then
            self.vipPaid = nil
            local d = c.d
            self.vip = { d = d, key = d.key, ped = d.ped, contact = d.contact, at = self.now, by = c.by }
            self.log(string.format("club: the game's VIP: %s, a plain dancer, found by %s %.1f s after the $1,000",
                d.name, c.by, self.now - p.at))
            self:save()
            return
        end
    end
end

function Club:vipEnd(why)
    local v = self.vip
    if not v then return end
    self.vip = nil
    local prep = v.prep
    v.prep = nil
    if prep and prep.dbl then self:dropDouble(prep.dbl, "the VIP ended (she waited for a tip)") end
    self.log(string.format("club: the game's VIP ended: %s (%s, %.0f s)", why, v.d.name, self.now - v.at))
    self:save()
end

-- After a script reload in the club: the VIP that was on, found again among the dancers (10 s), offered at once
function Club:vipResume()
    local r = self.resumeVip
    if not r or self.vip then return end
    if not r.since then r.since = self.now end
    for _, d in ipairs(self.dancers) do
        if d.contact.lo == r.lo and d.contact.hi == r.hi then
            self.resumeVip = nil
            self.vip = { d = d, key = d.key, ped = d.ped, contact = d.contact, at = self.now - VIP_OFFER_AFTER, by = "a reload",
                ready = true }
            self.plain[d.key] = true
            self.log(string.format("club: the game's VIP kept over a script reload: %s (the tip offered)", d.name))
            return
        end
    end
    if self.now - r.since > 10 then
        self.resumeVip = nil
        self.log("club: the VIP on before the script reload was not found again (she is gone)")
        self:save()
    end
end

-- In the VIP: a plain dancer of the club the player focuses within reach is the VIP dancer (the nearness at the
-- $1,000 can take another plain one: 2026-12-14, the one picked walked off, the game's own sat in the booth)
function Club:vipFocus()
    local v, f = self.vip, self:focusNow()
    if not v or not f or v.tipping or self.sceneOn or (f.lo == v.contact.lo and f.hi == v.contact.hi) then return end
    for _, d in ipairs(self.dancers) do
        if d.contact.lo == f.lo and d.contact.hi == f.hi then
            local plain = self.plain[d.key]
            if plain == nil then
                self:askPlain(d)
            elseif plain == true and Lead.distanceBetween(d.ped, self.me) <= VIP_NEAR then
                self.log(string.format("club: the VIP dancer is %s (the focus), not %s", d.name, v.d.name))
                v.d, v.key, v.ped, v.contact, v.by = d, d.key, d.ped, d.contact, "the focus"
                self:save()
            end
            return
        end
    end
end

function Club:vipTick()
    local v = self.vip
    if not v then return end
    if not alive(v.ped) then
        self:vipEnd("she is gone")
    elseif self.now - v.at > VIP_LONGEST then
        self:vipEnd("15 minutes")
    elseif not v.ready and self.now - v.at >= VIP_OFFER_AFTER then
        v.ready = true
        self.log(string.format("club: Tip for more offered on %s (%d s into the VIP; %s)", v.d.name, VIP_OFFER_AFTER,
            Prompt.capName()))
    end
    -- offered and no double waiting: one made for the next tip (`club vip test` plays one tip: none after it); not
    -- for a VIP that just ended above (2026-12-14: one was made for it, and removed 3 s later)
    if self.vip == v and v.ready and not v.tipping and not v.prep and not self.sceneOn and not (self.vipTest and v.tipped) then
        self:prepDouble(v)
    end
end

-- Our Tip for more line: offered, she the focus within reach, no scene of ours, the phone down, the menu closed; and
-- the core's menu row while offered (any focus). On each change one log line; the key read every tick (tipKeyTick).
function Club:tipLineTick(me)
    local v = self.vip
    local offered = v ~= nil and v.ready == true and not v.tipping and not self.sceneOn and not self.vipTest
    local g = vise.gameui
    local phoneUp = g ~= nil and g.available() and g.phone.is_open() == true
    local blocked = not offered or phoneUp or self.menuOpen   -- these hide it at once
    local want = not blocked and me ~= nil and self:focused(v.contact) and Lead.distanceBetween(v.ped, me) <= TIP_REACH
    if want then self.tipHoldUntil = self.now + TIP_HOLD end
    local shown = want or (not blocked and self.tipShown and self.now < (self.tipHoldUntil or 0))
    -- (Order 35) on offer but not shown: why, for a press then (hotcofvie_prompt.luau's press log)
    self.tipWhy = if shown or not offered then nil elseif phoneUp then "the phone is up" elseif self.menuOpen then "the menu is open"
        elseif me == nil then "the player is not read" elseif not self:focused(v.contact) then "she is not your focus"
        else string.format("she is farther than %g m", TIP_REACH)
    if shown ~= self.tipShown then
        self.tipShown = shown
        self.log(if shown then string.format("club: the Tip for more line shown (%s)", Prompt.capName())
            else "club: the Tip for more line hidden")
    end
    local row = if offered then "Tip for more (" .. dollars(self.prices.scene) .. ")" else nil
    if row ~= self.tipOffered then
        self.tipOffered = row
        Bridge.run("tipoffer " .. (row or "off"))
    end
end

-- Every tick (a press between the 0.25 s steps would be missed): our line while it is up (hotcofvie_prompt.luau
-- draws it) and its button
function Club:tipKeyTick()
    if not self.tipShown then
        if self.tipWhy then Prompt.hold("Tip for more (" .. dollars(self.prices.scene) .. ")", self.tipWhy) end
        return
    end
    Prompt.show("Tip for more (" .. dollars(self.prices.scene) .. ")", true)   -- in the booth: this module's own line
    if Prompt.pressed() then
        self.log("club: Tip for more pressed (" .. Prompt.capName() .. ")")
        table.insert(self.later, function() self:tip() end)
    end
end

local function tipText(self)
    return "Tip for more (" .. dollars(self.prices.scene) .. ")"
end

-- A double removed at once (natives: from the tick or `later`)
function Club:dropDouble(dbl, why)
    if dbl.ped and native("ENTITY::DOES_ENTITY_EXIST", "h->b", dbl.ped) == true then self.cast:delete(dbl.ped) end
    self.doubleKeys[dbl.lo .. dbl.hi] = nil
    self.log(string.format("club: the double %s %s removed (%s)", dbl.lo, dbl.hi, why))
end

function Club:after(seconds, run)
    table.insert(self.timers, { at = self.now + seconds, run = run })
end

-- `quiet lookitems <lo> <hi>`: done(items as a set, count, hash) or done(nil) (gone, refused, no answer)
local function readLook(lo, hi, done)
    Bridge.run(string.format("quiet lookitems %s %s", lo, hi), function(lines)
        local set, count, hash = nil, nil, nil
        for _, l in ipairs(lines or {}) do
            local n, h, rest = string.match(l, "^lookitems %x+ %x+: (%d+) items, hash (%x+):?(.*)$")
            local more = string.match(l, "^lookitems %x+ %x+: more:(.*)$")
            if n then
                count, hash, set = tonumber(n), h, {}
                for k in string.gmatch(rest, "%x+") do set[k] = true end
            elseif more and set then
                for k in string.gmatch(more, "%x+") do set[k] = true end
            end
        end
        done(set, count, hash)
    end)
end

local function overlap(a, b)
    local n = 0
    for k in pairs(a or {}) do
        if b and b[k] then n += 1 end
    end
    return n
end

-- Her own first look settled (SETTLE_*): done(true, ownSet, count, took, reads) or done(false, why). From the bridge's
-- answers through `later` (natives allowed in done).
function Club:settleLook(dbl, madeAt, done)
    local last, same, reads = nil, 0, 0
    local function poll()
        readLook(dbl.lo, dbl.hi, function(set, count, hash)
            table.insert(self.later, function()
                reads += 1
                if not set then
                    done(false, "her look could not be read (gone or refused)")
                    return
                end
                if hash == last then same += 1 else last, same = hash, 1 end
                local age = self.now - madeAt
                if same >= SETTLE_SAME and age >= SETTLE_AGE then
                    done(true, set, count, age, reads)
                elseif age > SETTLE_LONGEST then
                    done(false, string.format("her own look did not settle in %d s (%d reads)", SETTLE_LONGEST, reads))
                else
                    self:after(SETTLE_EVERY, poll)
                end
            end)
        end)
    end
    poll()
end

-- Order 22: the double of dancer d, made where the seat scene's origin will be (the core's `seat` line: "; place x y z
-- heading seat|stand"), checked by Place (within 4 m across and 1.2 m of the floor's level, in the player's interior),
-- made within DOUBLE_MAKE s, passed by the adult check, dressed as her by `looklike` (every item of hers built). She
-- stands and does not react meanwhile. done({ ped, lo, hi, built }) or done(nil, why); a failed double is removed.
function Club:makeDouble(d, done, waiting)
    local model = d.contact.profile and d.contact.profile.model
    if type(model) ~= "string" then
        done(nil, "her model is not in the people data")
        return
    end
    Bridge.run("seat", function(lines)
        local px, py, pz, ph, kind
        for _, l in ipairs(lines or {}) do
            local a, b, c, h, k = string.match(l, "; place (%-?[%d.]+) (%-?[%d.]+) (%-?[%d.]+) (%-?[%d.]+) (%a+)$")
            if a then px, py, pz, ph, kind = tonumber(a), tonumber(b), tonumber(c), tonumber(h), k end
        end
        if not px then
            table.insert(self.later, function() done(nil, "the seat's place was not read") end)
            return
        end
        Bridge.run("quiet nearby 12", function(near)   -- who stood there before: never taken for the double
            local before, same = {}, {}
            local model32 = string.upper(string.sub(model, -8))
            for _, line in ipairs(near or {}) do
                local n = Relationships.parse_nearby(line)
                if n then
                    before[n.lo .. n.hi] = true
                    if string.upper(n.model) == model32 then table.insert(same, n) end
                end
            end
            -- npc_director takes the first person of her model it finds near the point as the one it made (2026-12-14,
            -- `club vip test`: a dancer standing there was taken, then a spawn did not arrive): where the people of her
            -- model stand, and only points at least SPOT_CLEAR m from them
            local spots, asked = {}, 0
            local function placed()
                table.insert(self.later, function()
                    local inside = if self.me then interior(self.me) else nil
                    local t0 = self.now
                    local level = if type(inside) == "number" then inside else nil
                    local points = {}
                    for _, o in ipairs({ { 0, 0 }, { 1.2, 0 }, { -1.2, 0 }, { 0, 1.2 }, { 0, -1.2 }, { 2, 2 }, { -2, 2 },
                        { 2, -2 }, { -2, -2 } }) do
                        local qx, qy = px + o[1], py + o[2]
                        local clear = true
                        for _, sp in ipairs(spots) do
                            if math.sqrt((qx - sp[1]) ^ 2 + (qy - sp[2]) ^ 2) < SPOT_CLEAR then clear = false end
                        end
                        if clear then table.insert(points, { qx, qy, pz + 1.0, pz + 1.0, interior = level }) end
                    end
                    if #points == 0 then
                        done(nil, "no place clear of the people of her model")
                        return
                    end
                    Place.make(self.cast, { model = model, mission_entity = true, snap_ground = true, behavior = "none",
                        timeout_ms = DOUBLE_MAKE * 1000, search_radius = 1.5, heading = math.rad(ph) },   -- VISE::_CREATE_PED: radians
                        points, before, self.log, "club double", function(ped, why)
                        if not ped then
                            done(nil, "not made (" .. tostring(why) .. ")")
                            return
                        end
                        local lo, hi = Relationships.handle_text(ped)
                        local dbl = { ped = ped, lo = lo, hi = hi, madeAt = self.now }
                        self.doubleKeys[lo .. hi] = true
                        if self.now - t0 > DOUBLE_MAKE * #points + 0.5 then
                            self:dropDouble(dbl, "made too late")
                            done(nil, string.format("not made in %d s (%.1f s)", DOUBLE_MAKE, self.now - t0))
                            return
                        end
                        native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, true)
                        native("TASK::TASK_STAND_STILL", "h,i32->", ped, 60000)
                        self.log(string.format("club: the double of %s made: %s %s at the %s's place (%.1f s)", d.name, lo, hi,
                            kind, self.now - t0))
                        Bridge.run(string.format("adultcheck ped %s %s", lo, hi), function(al)
                            local adult = false
                            for _, l in ipairs(al or {}) do
                                if string.match(l, "^adultcheck ped %x+ %x+: adult 1") then adult = true end
                            end
                            if not adult then   -- fail closed: no answer is a no
                                table.insert(self.later, function()
                                    self:dropDouble(dbl, "the adult check refused it")
                                    done(nil, "the adult check refused the double" .. (if al then "" else " (no answer)"))
                                end)
                                return
                            end
                            if waiting then   -- hidden at once, held where she stands and out of the dancer's way
                                Bridge.run(string.format("hide %s %s wait", lo, hi))
                            end
                            table.insert(self.later, function()
                                -- her model's outfit held before `looklike` changes her look (hotcofvie_hold.luau)
                                Hold.ped(ped, lo, hi, "the VIP dancer's double", self.now, self.log)
                                if waiting then
                                    native("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", ped, true)
                                    native("ENTITY::SET_ENTITY_COLLISION", "h,b,b->", ped, false, false)
                                    dbl.waiting = true
                                end
                                self:settleLook(dbl, dbl.madeAt, function(settled, own, count, took, reads)
                                    if not settled then
                                        self:dropDouble(dbl, own)
                                        done(nil, own)
                                        return
                                    end
                                    dbl.own, dbl.ownCount = own, count
                                    self.log(string.format("club: the double's own look settled %.1f s after she was made (%d items, %d reads)",
                                        took, count, reads))
                                    readLook(d.contact.lo, d.contact.hi, function(hers, hersCount)
                                        dbl.hers, dbl.hersCount = hers, hersCount
                                        Bridge.run(string.format("looklike %s %s %s %s", lo, hi, d.contact.lo, d.contact.hi), function(ll)
                                            local asked, built, out
                                            for _, l in ipairs(ll or {}) do
                                                local a, b, c = string.match(l, "^looklike %x+ %x+: (%d+) asked, (%d+) built, (%d+) left out")
                                                if a then asked, built, out = tonumber(a), tonumber(b), tonumber(c) end
                                            end
                                            table.insert(self.later, function()
                                                if not asked or built == 0 or out > 0 then
                                                    local why2 = if asked then string.format("her look was not built on it (%d of %d, %d left out)",
                                                        built, asked, out) else "her look was not built on it (no answer)"
                                                    self:dropDouble(dbl, why2)
                                                    done(nil, why2)
                                                    return
                                                end
                                                dbl.built, dbl.dressedAt = built, self.now
                                                done(dbl)
                                            end)
                                        end)
                                    end)
                                end)
                            end)
                        end)
                    end, true)   -- a spawn that did not arrive: the next point
                end)
            end
            for _, n in ipairs(same) do
                asked += 1
                Bridge.run(string.format("quiet posof %s %s", n.lo, n.hi), function(lines)
                    for _, l in ipairs(lines or {}) do
                        local x, y = string.match(l, "^posof %x+ %x+: (%-?[%d.]+) (%-?[%d.]+) ")
                        if x then table.insert(spots, { tonumber(x), tonumber(y) }) end
                    end
                    asked -= 1
                    if asked == 0 then placed() end
                end)
            end
            if asked == 0 then placed() end
        end)
    end)
end

function Club:tipGiveUp(v, why)
    v.contact.record.paid = false
    v.tipping = false
    self:say("The dancer: " .. why)
    self.log("club: tip: " .. why)
end

-- The double for the next tip, made when the tip is OFFERED (the lead, 2026-12-14: so the press does not wait out her
-- settling): hidden at once (`hide ... wait`: the core's 30 s rule leaves a double waiting in a VIP alone), held where
-- she stands with no collision (out of the dancer's way), dressed as the dancer once her own look settled. v.prep:
-- { state = "making" | "ready" | "failed", dbl, why, onReady }
function Club:prepDouble(v)
    local prep = { state = "making", at = self.now }
    v.prep = prep
    self:makeDouble(v.d, function(dbl, why)
        if self.vip ~= v or v.prep ~= prep then
            if dbl then self:dropDouble(dbl, "the VIP ended before the press") end
            return
        end
        if dbl then
            prep.state, prep.dbl = "ready", dbl
            self.log(string.format("club: the double of %s is ready, hidden at the seat's front (made at the offer, %.1f s)",
                v.d.name, self.now - prep.at))
        else
            prep.state, prep.why = "failed", why
            self.log("club: no double for the next tip: " .. tostring(why))
        end
        if prep.onReady then prep.onReady() end
    end, true)
end

-- "Tip for more": the price in the wallet, paid for this asking, may_scene (hers), then the prepared double (the press
-- waits for one still settling): she hidden, the double shown, selected and agreed, the scene (tipScene). No double:
-- the tip on her (tipOnHer).
function Club:tip()
    local v = self.vip
    if not v or not v.ready or v.tipping or self.sceneOn then return end
    local c, price = v.contact, self.prices.scene or 0
    local bal = Money.balance()
    if bal == nil or bal < price then
        self:say(Lines.text("club.tip.short", nil, { price = dollars(price) }))
        return
    end
    v.tipping = true
    v.pick, self.tipPick = self.tipPick, nil   -- `club tip <n>` (tests): that seat scene
    self.log(string.format("club: Tip for more pressed (%s, %s)", v.d.name, dollars(price)))
    c.record.paid = true
    self.rel:may_scene(c, function(yes, reason)
        c.record.paid = false   -- paid for this asking only: the core's `partner agree` holds the yes
        table.insert(self.later, function()
            if self.vip ~= v then return end
            if not yes then
                self:tipGiveUp(v, reason)
                return
            end
            if not v.prep then self:prepDouble(v) end   -- none made at the offer (a reload): made now, the press waits
            local prep = v.prep
            local function go()
                if self.vip ~= v or v.prep ~= prep then return end
                v.prep = nil   -- this double is the tip's now (or there is none)
                if prep.state == "ready" then
                    self:useDouble(v, prep.dbl)
                else
                    self:tipOnHer(v, prep.why or "no double")
                end
            end
            if prep.state == "making" then
                self.log("club: tip: her double is still settling: the scene starts once she is dressed")
                prep.onReady = function() table.insert(self.later, go) end
            else
                go()
            end
        end)
    end)
end

-- The prepared double takes her place: let go where she stands (collision back), the dancer hidden, the double
-- shown, selected and agreed, the scene
function Club:useDouble(v, dbl)
    local c = v.contact
    native("ENTITY::SET_ENTITY_COLLISION", "h,b,b->", dbl.ped, true, true)
    native("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", dbl.ped, false)
    dbl.waiting = false
    Bridge.run(string.format("hide %s %s", c.lo, c.hi), function(lines)
        local hidden = false
        for _, l in ipairs(lines or {}) do
            if string.match(l, "^hide %x+ %x+: hidden") then hidden = true end
        end
        table.insert(self.later, function()
            if self.vip ~= v then
                if hidden then Bridge.run(string.format("show %s %s", c.lo, c.hi)) end
                self:dropDouble(dbl, "the VIP ended")
                return
            end
            if not hidden then
                self:dropDouble(dbl, "the dancer was not hidden")
                self:tipOnHer(v, "the dancer was not hidden")
                return
            end
            Bridge.run(string.format("show %s %s", dbl.lo, dbl.hi))
            v.tipHow = "with her double"
            Bridge.run(string.format("partner agree %s %s 10", dbl.lo, dbl.hi))
            Bridge.run(string.format("select id %s %s", dbl.lo, dbl.hi))
            self.log(string.format("club: tip: %s hidden; her double %s %s plays the scene", v.d.name, dbl.lo, dbl.hi))
            self:tipScene(v, dbl)
        end)
    end)
end

-- No double (any step failed): the tip on the dancer herself, as she is (nothing of ours holds a club's dancer, Order
-- 23; on a seat scene the core holds her in place), one log line why
function Club:tipOnHer(v, why)
    local c = v.contact
    self.log("club: tip: no double (" .. why .. "): the tip plays on " .. v.d.name .. " herself")
    v.tipHow = "on her (no double: " .. why .. ")"
    Bridge.run(string.format("select id %s %s", c.lo, c.hi))
    self:tipScene(v, nil)
end

-- The scene (from the seat he sits on, the owner 2026-12-14; standing: a floor scene where they are), charged once it
-- has started (stopped when not confirmed)
function Club:tipScene(v, dbl)
    local c, price = v.contact, self.prices.scene or 0
    local pick = if v.pick then "hotcoffee pick seat " .. v.pick else "hotcoffee pick seat"
    v.pick = nil
    -- (1.3.3) the scene's captions in a paid partner's words, with her profile's name (d.name is the log's label: the
    -- name and her handle's half, which the release check saw on screen as "Malena 000201396B2285E8: ...")
    local profile = v.d and v.d.contact and v.d.contact.profile
    Bridge.run("lines partner paid " .. tostring(profile and profile.name or ""))
    Bridge.runStart(pick, function(name)   -- (1.3.3) it may get ready first
        table.insert(self.later, function()
            if not name then
                if dbl then   -- nobody stays hidden; the double goes (she never played)
                    Bridge.run(string.format("show %s %s", c.lo, c.hi))
                    Bridge.run(string.format("select id %s %s", c.lo, c.hi))
                    self:dropDouble(dbl, "the scene did not start")
                end
                self:tipGiveUp(v, "the scene did not start: nothing was charged")
                return
            end
            self.putBack = { lo = c.lo, hi = c.hi, name = v.d.name, double = dbl }   -- when it ends
            if not Money.charge(price, "a tip for more") then
                Bridge.run("hcstop")
                self:say(Lines.text("pay.failed.stopped"))
                self.log("club: tip: the payment did not go through (the scene was stopped)")
                return
            end
            v.tipScene, v.tipped = name, true
            self:say(Lines.text("club.scene.paid", nil, { price = dollars(price) }))
            Bridge.run(string.format("voiceline thanks %s %s the tip", c.lo, c.hi))   -- (1.3.3) when her voice has it
            self.log(string.format("club: tip for more: the scene %s started %s, %s paid (confirmed)", name,
                if dbl then "with her double" else "where they are", dollars(price)))
        end)
    end)
end

-- A tip's scene ended. The core has dressed both as they were before the scene (its "dressed again as before the
-- scene"; Order 57: no `putback`, which is the look from before the mod's FIRST change and took a player's own outfit
-- off). With the double: she is shown (the core showed whom it hid at the scene's end; once more costs nothing) and not
-- touched (she never left the game's script); the double hidden at once and removed DOUBLE_GONE s later (not moved, not
-- deleted inside the 20 s after a scene). On her (no double): her tasks cleared (the game's VIP takes her on again).
function Club:tipEnded(why)
    local b = self.putBack
    if not b then return end
    self.putBack = nil
    if b.double then
        Bridge.run(string.format("show %s %s", b.lo, b.hi))
        Bridge.run(string.format("hide %s %s", b.double.lo, b.double.hi))
        b.double.removeAt, b.double.why = self.now + DOUBLE_GONE, string.format("%d s after the tip's scene", DOUBLE_GONE)
        table.insert(self.doubles, b.double)
        self.log(string.format("club: after the tip's scene (%s): %s shown, her double hidden (removed in %d s); the player "
            .. "dressed by the core as before it", why, b.name, DOUBLE_GONE))
    else
        self.log(string.format("club: after the tip's scene (%s): the player and %s dressed by the core as before it", why, b.name))
        -- her tasks cleared (blended, not at once): the scene's stopped clip left her in its last pose, and the game's
        -- VIP did not take her on again nor let the player out (2026-12-14: frozen bent over, Exit VIP held 4 s did nothing)
        local ped = Relationships.handle(b.lo, b.hi)
        if alive(ped) then
            native("TASK::CLEAR_PED_TASKS", "h,b->", ped, false)
            self.log("club: her tasks cleared after the tip's scene (the game's VIP to take her on again)")
        end
    end
    local v = self.vip
    if v and v.contact.lo == b.lo and v.contact.hi == b.hi then v.tipping, v.tipScene = false, nil end
    if self.vipTest then self.vipTest.putBack = true end
end

-- The doubles whose time is up removed (every step, in a club or not)
function Club:doubleTick()
    for i = #self.doubles, 1, -1 do
        local dbl = self.doubles[i]
        if self.now >= dbl.removeAt then
            table.remove(self.doubles, i)
            self:dropDouble(dbl, dbl.why or "its time")
        end
    end
end

-- `club double look` (tests): the VIP dancer's double (else the nearest dancer's) made and dressed as her, NOT hidden,
-- left standing DOUBLE_LOOK s for pictures of both, then removed
function Club:doubleLook()
    local d = (self.vip and self.vip.d) or self.dancers[1]
    if not d then
        self.log("club double look: not tried: no dancer near")
        return
    end
    if self.putBack or self.lookTest then
        self.log("club double look: not now (a tip's scene, or one already being made)")
        return
    end
    self.lookTest = true
    self:makeDouble(d, function(dbl, why)
        self.lookTest = nil
        if not dbl then
            self.log("club double look: failed: " .. tostring(why))
            return
        end
        dbl.removeAt, dbl.why = self.now + DOUBLE_LOOK, "the look test's " .. DOUBLE_LOOK .. " s"
        table.insert(self.doubles, dbl)
        self.log(string.format("club double look: %s's double %s %s made and dressed as her (%d items built), not hidden; removed in %d s",
            d.name, dbl.lo, dbl.hi, dbl.built, DOUBLE_LOOK))
        -- read back 2 s and 5 s after the dress: how much of the dancer's look she still wears, and of her own first look
        for _, at in ipairs({ 2, 5 }) do
            self:after(at, function()
                readLook(dbl.lo, dbl.hi, function(now, count)
                    local kept, onlyOwn = {}, 0   -- her own first look's items still worn; those the dancer does not wear
                    for k in pairs(dbl.own or {}) do
                        if now and now[k] then
                            table.insert(kept, k)
                            if not (dbl.hers and dbl.hers[k]) then onlyOwn += 1 end
                        end
                    end
                    table.sort(kept)
                    self.log(string.format("club double look: +%d s: she wears %d of the dancer's %d items and %d of her own first look's %d (%s items now; %d of those not the dancer's too): %s",
                        at, overlap(dbl.hers, now), dbl.hersCount or 0, overlap(dbl.own, now), dbl.ownCount or 0, tostring(count),
                        onlyOwn, table.concat(kept, " ")))
                end)
            end)
        end
    end)
end

-- ---------------------------------------------------------------- a scene's end, the page's offer
function Club:sceneEnded(why)
    self.sceneOn = false
    if self.putBack then self:tipEnded(why) end
    local prep = self.vip and self.vip.prep
    if prep and prep.dbl then   -- the core showed everyone it hid at the scene's end: a waiting double hidden again
        Bridge.run(string.format("hide %s %s wait", prep.dbl.lo, prep.dbl.hi))
    end
end

-- The page's offer: in the game's VIP, the tip (she within the page's reach): { text, press }, or nil. The press runs
-- on the next tick.
function Club:pageOffer(me)
    if self.vipTest or self.sceneOn then return nil end
    local v = self.vip
    if v and v.ready and not v.tipping and Lead.distanceBetween(v.ped, me) <= PAGE_REACH then
        return { text = tipText(self), press = function() table.insert(self.later, function() self:tip() end) end }
    end
    return nil
end

-- ---------------------------------------------------------------- `club vip test` (the battery)
-- The game's VIP without hands (Order 23, 2026-12-14). With the double no dancer has to come near, be plain or be
-- held: the nearest dancer of the scan is taken as the VIP's (the line says so), the wallet's $1,000 taken as the game
-- takes it, the 45 s skipped; the offer, the double made, dressed and the dancer hidden, the scene (the seat's, or the
-- floor's where he stands) started and $500 charged, stopped, the dancer shown, the double gone DOUBLE_GONE s after
-- the scene, the money given back. Not tried only when the club has no dancer at all.
function Club:startVipTest()
    if self.vipTest then return end
    if not self.here then
        self.log("club vip test: not tried: not in a club (" .. (if self.me then self:whereLine(self.me) else "no player") .. ")")
        return
    end
    if self.vip then self:vipEnd("the test") end
    local d = self.dancers[1]
    if not d then
        self.log(string.format("club vip test: not tried: no dancers at %s at game time %s", self.here.name, gameTime()))
        return
    end
    if not Money.as_game(-VIP_PRICE, "the VIP (club vip test)") then
        self.log("club vip test: failed: " .. d.name .. ": the wallet did not take the $1,000 (as the game)")
        return
    end
    self.vipTest = { step = "offer", d = d, t0 = self.now, taken = VIP_PRICE, paid = 0,
        notes = { string.format("the nearest dancer of the scan (%.0f m) taken as the VIP's, $1,000 taken as the game", d.metres or 0) } }
    self.vip = { d = d, key = d.key, ped = d.ped, contact = d.contact, at = self.now - VIP_OFFER_AFTER,
        by = "the test (the nearest dancer of the scan)" }
    self.vipPaid = nil
    self.log(string.format("club: the game's VIP (club vip test): %s, the nearest dancer of the scan, taken as the VIP's", d.name))
end

function Club:vipTestEnd(result, why)
    local t = self.vipTest
    if not t then return end
    self.vipTest = nil
    local backGame = if t.taken > 0 then Money.as_game(t.taken, "the club vip test") else true
    local backTip = if t.paid > 0 then Money.give(t.paid, "the club vip test") else true
    if self.vip then self:vipEnd("the test") end
    self.vipPaid = nil   -- the test's own $1,000 is no VIP of the game's
    self.log(string.format("club vip test: %s: %s at %s: %s; %s given back%s", result, t.d.name,
        self.here and self.here.name or "?", if result == "ok" then table.concat(t.notes, ", ") else why,
        dollars(t.taken + t.paid), if backGame and backTip then "" else " (NOT confirmed)"))
end

function Club:vipTestTick()
    local t = self.vipTest
    if not t then return end
    if self.now - t.t0 > VIP_TEST_LONGEST then
        self:vipTestEnd("failed", "timed out at " .. t.step)
        return
    end
    local v = self.vip
    if t.step == "offer" then
        if not v then
            self:vipTestEnd("failed", "the VIP ended before the offer")
        elseif v.ready and v.prep and v.prep.state ~= "making" then   -- the double made at the offer, or none
            table.insert(t.notes, if v.prep.state == "ready" then "offered (the 45 s skipped), her double made and dressed as her"
                else "offered (the 45 s skipped), no double (" .. tostring(v.prep.why) .. ")")
            t.step, t.tipAt = "scene", self.now
            self:tip()
        end
    elseif t.step == "scene" then
        if v and v.tipScene then
            t.paid += self.prices.scene or 0
            t.dbl = self.putBack and self.putBack.double
            table.insert(t.notes, string.format("scene %s started %s (%s charged, confirmed)", v.tipScene, v.tipHow or "?",
                dollars(self.prices.scene)))
            t.step, t.stopAt = "stop", self.now + 2
        elseif v and not v.tipping and self.now - t.tipAt > 1 then
            self:vipTestEnd("failed", "the tip: " .. self.message)
        elseif not v then
            self:vipTestEnd("failed", "the VIP ended before the scene")
        elseif self.now - t.tipAt > 25 then
            self:vipTestEnd("failed", "no scene 25 s after the tip")
        end
    elseif t.step == "stop" and self.now >= t.stopAt then
        Bridge.run("hcstop")
        t.step, t.backAt = "putback", self.now
    elseif t.step == "putback" then
        if t.putBack and t.dbl then
            table.insert(t.notes, "stopped: she shown, her double hidden, the player dressed as before")
            t.step = "gone"
        elseif t.putBack then
            table.insert(t.notes, "stopped: both dressed as before")
            self:vipTestEnd("ok")
        elseif self.now - t.backAt > 8 then
            self:vipTestEnd("failed", "nothing put back 8 s after the scene stopped")
        end
    elseif t.step == "gone" then
        if native("ENTITY::DOES_ENTITY_EXIST", "h->b", t.dbl.ped) ~= true then
            table.insert(t.notes, string.format("her double gone %.0f s after the scene", self.now - t.backAt))
            self:vipTestEnd("ok")
        elseif self.now - t.backAt > DOUBLE_GONE + 8 then
            self:vipTestEnd("failed", "her double was not removed " .. (DOUBLE_GONE + 8) .. " s after the scene")
        end
    end
end

-- ---------------------------------------------------------------- the tick, the script's events, the page
function Club:clear()
    self.dancers = {}
    self:updateBlips()
end

function Club:tick(now, myModel)
    self.now, self.myModel = now, myModel
    local dt = if self.lastTick then now - self.lastTick else 0
    self.lastTick = now
    self.cast:tick(dt)   -- the doubles (npc_director's spawns)
    for i = #self.timers, 1, -1 do
        local t = self.timers[i]
        if now >= t.at then
            table.remove(self.timers, i)
            table.insert(self.later, t.run)
        end
    end
    local later = self.later
    self.later = {}
    for _, run in ipairs(later) do
        local ok, err = pcall(run)
        if not ok then vise.log("Hot CofVIe club: " .. tostring(err)) end
    end
    self:tipKeyTick()
    if now < self.stepAt then return end
    self.stepAt = now + 0.25
    local me = native("PLAYER::PLAYER_PED_ID", "->h")
    self.me = me
    local g = vise.gameui
    local mission = g and g.available() and type(g.mission_flag) == "function" and g.mission_flag() == true
    local here = if me and not mission then self:where(me) else nil
    if (here and here.name) ~= (self.here and self.here.name) then
        self.log(if here then "club: in " .. here.name else "club: left " .. self.here.name)
        self.scanAt = 0
    end
    self.here = here
    self:doubleTick()
    if self.wantScanLine and not here then
        self.wantScanLine = false
        self.log("club scan: not in a club (" .. (if me then self:whereLine(me) else "no player") .. ")")
    end
    if not here then
        if self.vipTest then self:vipTestEnd("failed", "the player left the club") end
        if self.vip then self:vipEnd("the player left the club") end
        self.vipPaid, self.wallet = nil, nil
        self:tipLineTick(me)   -- hidden, the menu's row off
        if next(self.blips) then self:clear() end
        return
    end
    if now >= self.scanAt then
        self.scanAt = now + SCAN_EVERY
        self:scan()
    end
    self:walletTick()
    self:vipResume()
    self:vipFind()
    self:vipFocus()
    self:vipTick()
    self:vipTestTick()
    self:tipLineTick(me)
    self.offerNow = if me then self:pageOffer(me) else nil
end

-- From the event (not a tick): what needs natives waits for the next tick.
function Club:script(text)
    if text == "menu opened" or text == "menu closed" then
        self.menuOpen = text == "menu opened"
        return
    end
    local lo, hi, model = string.match(text, "^focus (%x+) (%x+) (%x+)$")
    if lo then
        self.focus = { lo = lo, hi = hi, model = string.upper(model) }
        return
    elseif text == "focus none" then
        if self.focus and not self.focus.lostAt then self.focus.lostAt = self.now end   -- kept FOCUS_MEMORY s
        return
    end
    if text == "club scan" then
        self.wantScanLine, self.scanAt = true, 0
    elseif text == "club vip test" then
        table.insert(self.later, function() self:startVipTest() end)
    elseif text == "club page offer" then   -- tests: the Club VIP page's offer row pressed (the tip)
        table.insert(self.later, function()
            local o = self.offerNow
            self.log("club page offer: " .. (if o then o.text .. ": pressed" else "nothing offered now"))
            if o then o.press() end
        end)
    elseif text == "club double look" then
        table.insert(self.later, function() self:doubleLook() end)
    elseif text == "club tip" or string.match(text, "^club tip %d+$") then
        -- tests: Tip for more as the prompt's press does it (in the game's VIP, offered); `club tip <n>`: hot coffee
        -- scene n when it is a seat scene (the core's `hotcoffee pick seat <n>`)
        local n = tonumber(string.match(text, "^club tip (%d+)$") or "")
        table.insert(self.later, function()
            if not (self.vip and self.vip.ready) then self.log("club tip: not offered now (no VIP, or not yet)") end
            self.tipPick = n
            self:tip()
        end)
    elseif string.match(text, "^hotcoffee started ") then
        self.sceneOn = true
    else
        local ended = string.match(text, "^hotcoffee ended (.*)$")
        if ended then table.insert(self.later, function() self:sceneEnded(ended) end) end
    end
end

function Club:rows(refresh)
    local function info(label, detail) return { kind = "info", label = label, detail = detail } end
    local function act(label, run)
        return { kind = "action", label = label, on_select = function()
            run()
            if refresh then refresh() end
        end }
    end
    local rows = {}
    if not self.here then
        table.insert(rows, info("Not in a club", "Jack of Hearts, Delights, NINE1NINE"))
    else
        table.insert(rows, info(self.here.name, string.format("%d dancer(s)", #self.dancers)))
        local o = self.offerNow
        local v = self.vip
        if v then
            table.insert(rows, info("In the game's VIP with the dancer", string.format("%.0f s", self.now - v.at)))
            if o then
                table.insert(rows, act(o.text, o.press))
            elseif v.tipping then
                table.insert(rows, info("The tip's scene is on"))
            elseif not v.ready then
                table.insert(rows, info("Tip for more: offered " .. VIP_OFFER_AFTER .. " s into the VIP"))
            end
        else   -- how to get there: the page's status line (statusText)
            table.insert(rows, info("Not in the game's VIP", dollars(VIP_PRICE)))
            table.insert(rows, info("Tip for more in the VIP", dollars(self.prices.scene)))
        end
    end
    table.insert(rows, { kind = "toggle", label = "Undress some dancers near you", value = self.undress,
        on_change = function(value) self:setUndress(value == true) end })
    table.insert(rows, { kind = "action", label = "Look again", on_select = refresh })
    if self.message ~= "" then table.insert(rows, info(self.message)) end
    return rows
end

-- The page's status line (it wraps to three lines): out of the VIP, the stock game's own way in (the owner's play,
-- 2026-12-14), and out of a club where the clubs are (Order 47: the page is the help for the game's VIP and our tip);
-- in the VIP nil (its rows say how it stands)
function Club:statusText()
    if self.vip then return nil end
    -- (R) shorter: the page in the phone has five lines of about 44 characters for it
    local tip = "Tip for more (" .. dollars(self.prices.scene) .. "): offered " .. VIP_OFFER_AFTER .. " s in."
    if self.here then
        return "Walk by the bar until a dancer asks you for a dance, then hold F on VIP " .. dollars(VIP_PRICE) .. ". " .. tip
    end
    return "At night in Jack of Hearts, Delights or NINE1NINE a dancer by the bar asks you for a dance: hold F on VIP "
        .. dollars(VIP_PRICE) .. ". " .. tip
end

function Club:close()
    local v = self.vip
    if v then   -- kept in the storage: a script reload finds her again (vipResume)
        self.log(string.format("club: the script stopped in the game's VIP (%s): kept for the next load", v.d.name))
    end
    self.vipTest = nil
    -- the doubles go with the script (a scene with one: it ends as its partner goes; she is shown by the core)
    local b = self.putBack
    if b and b.double then Bridge.run(string.format("show %s %s", b.lo, b.hi)) end
    if #self.doubles > 0 or (b and b.double) then
        self.log(string.format("club: the script stopped: %d double(s) removed at once", #self.doubles + (if b and b.double then 1 else 0)))
    end
    self.doubles = {}
    self.cast:cleanup("delete")
    self:clear()
end

return Club
