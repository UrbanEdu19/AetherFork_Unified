-- Someone follows another ped (the player) on foot: Encrypted's escort from pull request #8 (hotcofvie_clubs.luau:
-- TASK_GO_TO_ENTITY again every 2.5 s while more than 1.8 m off; their blocking of events on while it lasts and put
-- back after), made a small helper any script can use: the club's dancer, later a date or a pickup.
--
--   local lead, why = Lead.start(ped, target, now)   -> a lead, or nil and why (now: the script's clock, seconds)
--   lead:tick(now)          keeps them coming (call it every tick or so)
--   lead:distance()         how far they are from the target (math.huge when it cannot be told)
--   lead:stop(clearTasks)   lets them go; their blocking of events is put back
--
-- Riding along (Order 25 2b, 2026-12-14, the lead): someone with the player (a pickup paid for, a meetup's person, a
-- companion) gets into the front passenger's seat of the car he drives, and out when he gets out, by the game's own
-- tasks: the core's `ride <lo> <hi> in|out` (behind its adult check; never during a scene of ours nor within 20 s of
-- one's end; never a warp; one line each way in the log). The follow above waits while she rides.
--   local ride = Lead.ride(ped, lo, hi, log)
--   ride:tick(now, me, hold)   every tick or so (me: the player's ped; hold: a scene plays or just ended, nothing
--                              asked then); -> true while she is in a car or getting into one
--   ride:riding()              she sits in a car (got in with him)
--
-- Natives: call these from vise.on_tick only.
local Bridge = require("hotcofvie_bridge")
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on

local Lead = {}
Lead.__index = Lead

local function native(name, signature, ...)
    local ok, value = Perf.ncall(name, signature, ...)
    if ok then return value end
    return nil
end

local function alive(ped)
    return type(ped) == "string" and native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) == true
        and native("ENTITY::IS_ENTITY_DEAD", "h->b", ped) == false
end

function Lead.distanceBetween(a, b)
    local okA, ax, ay, az = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", a, true)
    local okB, bx, by, bz = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", b, true)
    if not okA or not okB or type(az) ~= "number" or type(bz) ~= "number" then return math.huge end
    return math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2 + (az - bz) ^ 2)
end

function Lead.start(ped, target, now)
    if not alive(ped) or not alive(target) then return nil, "they are not there" end
    local blocked = native("PED::_GET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h->b", ped)
    if type(blocked) ~= "boolean" then return nil, "their blocking of events could not be read" end
    native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, true)
    native("TASK::CLEAR_PED_TASKS", "h,b->", ped, true)
    local self = setmetatable({ ped = ped, target = target, wasBlocked = blocked, nextAt = 0, stopped = false }, Lead)
    if not self:go(now) then
        self:stop(false)
        return nil, "they could not start following"
    end
    return self
end

function Lead:go(now)
    self.nextAt = now + 2.5
    return (Perf.ncall("TASK::TASK_GO_TO_ENTITY", "h,h,i32,f32,f32->", self.ped, self.target, 15000, 1.25, 1.15))
end

function Lead:distance()
    return Lead.distanceBetween(self.ped, self.target)
end

function Lead:tick(now)
    if self.stopped or now < self.nextAt then return end
    if self:distance() > 1.8 then self:go(now) else self.nextAt = now + 2.5 end
end

function Lead:stop(clearTasks)
    if self.stopped then return end
    self.stopped = true
    if alive(self.ped) then
        if clearTasks then native("TASK::CLEAR_PED_TASKS", "h,b->", self.ped, true) end
        native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", self.ped, self.wasBlocked)
    end
end

-- ---------------------------------------------------------------- riding along
local Ride = {}
Ride.__index = Ride
local BOARD_LONGEST = 25   -- s: she gets in by then, else the follow takes her again
local LEAVE_LONGEST = 10   -- s: she is out by then, else asked again
local RETRY_AFTER = 5      -- s: after the core's "not now"

function Lead.ride(ped, lo, hi, log)
    return setmetatable({ ped = ped, lo = lo, hi = hi, log = log or function(_) end, state = "foot", nextAt = 0,
        asked = false, waiting = false, untilAt = 0 }, Ride)
end

-- The core's answer (an event: no natives here): what it did, or why not
function Ride:ask(way, now)
    self.waiting = true
    Bridge.run(string.format("ride %s %s %s", self.lo, self.hi, way), function(lines)
        self.waiting = false
        local did, notNow, notYet = false, false, false
        for _, l in ipairs(lines or {}) do
            if string.match(l, "^ride %x+ %x+: gets ") then did = true end
            if string.match(l, ": not now ") then notNow = true end
            if string.match(l, ": not yet ") then notYet = true end   -- he is still getting in: asked again in 1 s
        end
        if did then
            self.state = if way == "in" then "boarding" else "leaving"
            self.untilAt = now + (if way == "in" then BOARD_LONGEST else LEAVE_LONGEST)
        elseif notYet then
            self.asked = false
            self.nextAt = now + 1
        elseif notNow or lines == nil then
            self.asked = false                 -- asked again a little later
            self.nextAt = now + RETRY_AFTER
        end                                    -- else (he is not at the wheel, her seat is taken): not until he moves
    end)
end

function Ride:riding()
    return self.state == "riding" or self.state == "leaving"
end

function Ride:tick(now, me, hold)
    if self.waiting or now < self.nextAt then return self.state ~= "foot" end
    self.nextAt = now + 0.5
    if not me or not alive(self.ped) then return false end
    local meIn = native("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", me, false) == true
    local herIn = native("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", self.ped, false) == true
    if self.state == "foot" then
        if herIn and meIn then
            self.state = "riding"              -- in with him another way (the game's own group)
        elseif not meIn then
            self.asked = false                 -- he is on foot: the next time he sits in a car she is asked in
        elseif not self.asked and not hold then
            self.asked = true
            self:ask("in", now)
        end
    elseif self.state == "boarding" then
        if herIn then
            self.state = "riding"
        elseif not meIn or now > self.untilAt then
            if now > self.untilAt then
                self.log(string.format("ride: %s %s did not get into the car within %d s: she follows on foot", self.lo, self.hi,
                    BOARD_LONGEST))
            end
            self.state = "foot"                -- he got out first, or she did not get in: the follow takes her again
        end
    elseif self.state == "riding" then
        if not herIn then
            self.state, self.asked = "foot", meIn   -- out by herself (not asked in again while he still sits)
        elseif not meIn and not hold then
            self:ask("out", now)
        end
    elseif self.state == "leaving" then
        if not herIn then
            self.state = "foot"
        elseif now > self.untilAt then
            self.state = "riding"              -- asked again
        end
    end
    return self.state ~= "foot"
end

return Lead
