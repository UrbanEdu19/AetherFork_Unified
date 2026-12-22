-- Companions that stay (Order 28, 2026-12-14): the recipe for someone who comes along with the player (a street pickup
-- with him, a meetup's person once joined, a companion from Come along), after VISF (fxceless) and Persistent Bodyguard
-- (Apiz Pudin): ideas only, CREDITS.md. "Game scripts reset peds": so, every 2 s, all of it again:
--   * the player's ally relationship group (REL_PLAYER_ALLY) as her current AND default group (the game puts a ped back
--     in its model's group now and then);
--   * the game's events blocked (she does not react to what goes on round her), her task kept;
--   * the player's group, and never leaving it; when she has left it: joined again (a rejoin, not a let-go); the
--     group's separation range 250 m;
-- and every 1.5 s a look at her moving away (farther than 6 m, farther than at the last look by over 1 m, and faster
-- than 3 m/s): her tasks cleared and the group joined again. Out of the group while a scene of ours plays or just ended
-- (both mods step out for a scene), back after. Behind the adult check as before (the callers' people passed it).
-- Never on a person a game script owns: someone who is a mission entity and not one the scripts made is left as she is
-- (a story character is the game's own mission entity too). Let go (stop): everything put back as it was.
--
--   local keep, why = Keep.start(ped, label, ours, me, now, log)   -> a keeper, or nil and why
--   keep:tick(now, me, hold)    every tick (natives); hold: a scene plays or just ended
--   keep:stop()                 her groups, her blocking of events as they were; out of the player's group
--
-- Natives: call these from vise.on_tick only.
local Helpers = require("vise_helpers")
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on

local Keep = {}
Keep.__index = Keep

local ALLY = 0xA448EF1C       -- REL_PLAYER_ALLY (VISF's value)
local AGAIN_EVERY = 2         -- s: everything applied again
local LOOK_EVERY = 1.5        -- s: the moving-away look
local AWAY_FROM, AWAY_GROW, AWAY_SPEED = 6, 1, 3   -- m, m, m/s
local SEPARATION = 250        -- m: the group's separation range

local function native(name, signature, ...)
    local ok, value = Perf.ncall(name, signature, ...)
    if ok then return value end
    return nil
end

local function alive(ped)
    return type(ped) == "string" and native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) == true
        and native("ENTITY::IS_ENTITY_DEAD", "h->b", ped) == false
end

local function u32(v)
    if type(v) ~= "number" then return nil end
    return if v < 0 then v + 4294967296 else v
end

local function distance(a, b)
    local okA, ax, ay, az = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", a, true)
    local okB, bx, by, bz = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", b, true)
    if not okA or not okB or type(az) ~= "number" or type(bz) ~= "number" then return math.huge end
    return math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2 + (az - bz) ^ 2)
end

function Keep.start(ped, label, ours, me, now, log)
    if not alive(ped) or not me then return nil, "she is not there" end
    if not ours and native("ENTITY::IS_ENTITY_A_MISSION_ENTITY", "h->b", ped) == true then
        return nil, "a game script owns her (a mission entity the scripts did not make)"
    end
    local okR, rel = Helpers.get_ped_relationship_group_hash(ped)
    local self = setmetatable({
        ped = ped, label = label, log = log or function(_) end, stopped = false, out = false,
        rel = if okR then rel else nil, relDefault = u32(native("PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH", "h->i32", ped)),
        blocked = native("PED::_GET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h->b", ped),
        group = nil, joined = false, againAt = 0, lookAt = now + LOOK_EVERY, lastD = nil, rejoins = 0,
    }, Keep)
    self:apply(me, now, "start")
    self.log(string.format("keep: %s stays with the player (ally group, events blocked, the player's group; again every %d s)",
        label, AGAIN_EVERY))
    return self
end

-- Everything again: the ally group as current and default, events blocked, the task kept, the player's group
function Keep:apply(me, now, why)
    self.againAt = now + AGAIN_EVERY
    local ped = self.ped
    Helpers.set_ped_relationship_group_hash(ped, ALLY)
    native("PED::SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH", "h,u32->", ped, ALLY)
    native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, true)
    native("PED::SET_PED_KEEP_TASK", "h,b->", ped, true)
    pcall(Helpers.set_ped_config_flag, ped, 222, true)
    if self.out then return end
    local group = Helpers.get_ped_group_index(me)
    if not group then return end
    if Helpers.get_ped_group_index(ped) ~= group then
        if Helpers.set_ped_as_group_member(ped, group) then
            if self.joined and why ~= "start" and why ~= "after the scene" then
                self.rejoins += 1
                self.log(string.format("keep: %s had left the player's group: joined again (%s; %d)", self.label, why, self.rejoins))
            end
            self.joined = true
        end
    end
    self.group = group
    pcall(Helpers.set_ped_never_leaves_group, ped, true)
    native("PED::SET_GROUP_SEPARATION_RANGE", "h,f32->", group, SEPARATION)
end

function Keep:tick(now, me, hold)
    if self.stopped or not me then return end
    if not alive(self.ped) then
        self.stopped = true
        return
    end
    if hold then   -- a scene of ours: out of the group until it is over (and its 20 s after)
        if not self.out then
            self.out = true
            pcall(Helpers.set_ped_never_leaves_group, self.ped, false)
            if self.group and Helpers.get_ped_group_index(self.ped) == self.group then
                native("PED::REMOVE_PED_FROM_GROUP", "h->", self.ped)
            end
            self.log(string.format("keep: %s out of the player's group for the scene", self.label))
        end
        return
    end
    if self.out then
        self.out = false
        self:apply(me, now, "after the scene")
        self.log(string.format("keep: %s back in the player's group after the scene", self.label))
        return
    end
    if now >= self.againAt then self:apply(me, now, "the 2 s again") end
    if now >= self.lookAt then
        self.lookAt = now + LOOK_EVERY
        local inCar = native("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", self.ped, true) == true
            or native("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", me, true) == true
        local d = distance(self.ped, me)
        local speed = native("ENTITY::GET_ENTITY_SPEED", "h->f32", self.ped)
        if not inCar and self.lastD and d > AWAY_FROM and d > self.lastD + AWAY_GROW and type(speed) == "number" and speed > AWAY_SPEED then
            self.log(string.format("keep: %s was moving away (%.1f m, %.1f m/s): called back", self.label, d, speed))
            native("TASK::CLEAR_PED_TASKS", "h,b->", self.ped, true)
            self:apply(me, now, "moving away")
        end
        self.lastD = if d < math.huge then d else nil
    end
end

function Keep:stop()
    if self.stopped then return end
    self.stopped = true
    local ped = self.ped
    if not alive(ped) then return end
    pcall(Helpers.set_ped_never_leaves_group, ped, false)
    if self.group and Helpers.get_ped_group_index(ped) == self.group then native("PED::REMOVE_PED_FROM_GROUP", "h->", ped) end
    if self.rel then Helpers.set_ped_relationship_group_hash(ped, self.rel) end
    if self.relDefault then native("PED::SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH", "h,u32->", ped, self.relDefault) end
    if type(self.blocked) == "boolean" then native("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", ped, self.blocked) end
    native("PED::SET_PED_KEEP_TASK", "h,b->", ped, false)
    self.log(string.format("keep: %s let go (her groups and events as they were)", self.label))
end

return Keep
