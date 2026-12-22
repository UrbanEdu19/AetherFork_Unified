-- Where a made person lands (2026-12-14): VISE's npc_director asks the game for her at a point, and the game does not
-- always make her there. At Jack of Hearts' door a street pickup asked for inside the building came 13 to 17 m off, and
-- others came right at the point but on ledges and roofs 4 to 16 m over the street: she could not walk to the player,
-- and one fell and died. So a made person is checked where she landed: more than ACROSS m across from the point, or
-- more than LEVEL m above or below the point's level (the player's, for points round him), and she is removed and the
-- next point tried, up to TRIES; each removal is logged. Used by the street pickups and the meetup. Points round the
-- player carry his interior (0 outside): one made in another (a street pickup asked for at Jack of Hearts' door landed
-- inside its entrance room, behind the curtain: 2026-12-14) is removed the same way.
--
--   Place.around(me, distance, offRoad)  points round the player (in front of him first, then his sides, behind him,
--                                        between), at his level; offRoad: only points not on a road
--   Place.make(cast, opts, points, before, log, what, done)
--       cast: an npc_director Director; opts: its spawn_async options without x, y, z; points: { { x, y, z [, level] } }
--       (level: the height she must be near, default z); before: { [lo..hi] = true }, who stood there before (a spawn
--       that takes one of them is not ours: let alone, the next point); log(text); what: who, for the log lines;
--       nextOnTimeout: a spawn that did not arrive tries the next point too (the club's double), else it ends there.
--       done(ped, point) or done(nil, why)
-- Natives: call these from vise.on_tick only (the spawns' callbacks come from the Director's tick).
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on
local Relationships = require("hotcofvie_relationships")

local Place = {}
Place.ACROSS = 4.0   -- m, across: where the game put her from where she was asked for
Place.LEVEL = 1.2    -- m, up or down: from the point's level
Place.TRIES = 12   -- (the release check, 2026-12-14: at Jack of Hearts' door six points all landed on the ledge over the
                   -- pavement or inside; in the dev game it took the fourth or fifth of eight more than once)

local AROUND = { { 0, 1 }, { -1, 0 }, { 1, 0 }, { 0, -1 }, { -0.71, 0.71 }, { 0.71, 0.71 }, { -0.71, -0.71 }, { 0.71, -0.71 } }

local function native(name, signature, ...)
    local ok, value = Perf.ncall(name, signature, ...)
    if ok then return value end
    return nil
end

local function coords(ped)
    local ok, x, y, z = Perf.ncall("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
    if ok and type(z) == "number" then return x, y, z end
    return nil
end

function Place.around(me, distance, offRoad, offsets)   -- offsets: another order or set than AROUND (right, ahead)
    local out = {}
    local inside = native("INTERIOR::GET_INTERIOR_FROM_ENTITY", "h->i32", me)
    for _, o in ipairs(offsets or AROUND) do
        local ok, x, y, z = Perf.ncall("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", me,
            o[1] * distance, o[2] * distance, 0.0)
        if ok and type(z) == "number" and (not offRoad or native("PATH::IS_POINT_ON_ROAD", "v3->b", x, y, z) == false) then
            table.insert(out, { x, y, z, interior = if type(inside) == "number" then inside else nil })
        end
    end
    return out
end

-- Indoors: an interior or a room the game puts her in (the core's `posof` prints "room 00000000" in the open). (The
-- lead's look 2026-12-16: a street hooker was made in a shop's stockroom though the interior read 0 when she was found.)
function Place.indoors(ped)
    local hers = native("INTERIOR::GET_INTERIOR_FROM_ENTITY", "h->i32", ped)
    local room = native("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", "h->u32", ped)
    local inside = (type(hers) == "number" and hers ~= 0) or (type(room) == "number" and room ~= 0)
    return inside, string.format("interior %s, room %08X", tostring(hers), if type(room) == "number" then room else 0)
end

function Place.make(cast, opts, points, before, log, what, done, nextOnTimeout)
    local i = 0
    local lastWhy = nil   -- the last point's reason (a try that failed everywhere says it)
    local function nextPoint()
        i += 1
        local at = points[i]
        if not at or i > Place.TRIES then
            done(nil, string.format("no place where %s could be made (%d tried%s)", what, i - 1, if lastWhy then "; the last: " .. lastWhy else ""))
            return
        end
        local o = table.clone(opts)
        o.x, o.y, o.z = at[1], at[2], at[3]
        cast:spawn_async(o, function(ped, reason)
            if not ped then
                if nextOnTimeout and i < #points and i < Place.TRIES then
                    log(string.format("%s: not made at the point %d (%s): the next place", what, i, tostring(reason)))
                    nextPoint()
                    return
                end
                done(nil, tostring(reason))
                return
            end
            local lo, hi = Relationships.handle_text(ped)
            if before and before[lo .. hi] then   -- stock npc_director took someone who stood there before: not ours
                cast:untrack(ped)
                log(string.format("%s: the spawn took someone who stood there before (%s %s): refused, the next place", what, lo, hi))
                nextPoint()
                return
            end
            local x, y, z = coords(ped)
            local across = if x then math.sqrt((x - at[1]) ^ 2 + (y - at[2]) ^ 2) else math.huge
            local up = if z then z - (at[4] or at[3]) else 0
            if across > Place.ACROSS or math.abs(up) > Place.LEVEL then
                cast:delete(ped)
                log(string.format("%s: made %.1f m from where she was asked for, %.1f m %s its level: removed, the next place",
                    what, across, math.abs(up), if up >= 0 then "above" else "below"))
                nextPoint()
                return
            end
            if at.interior == 0 then   -- the player is outside: so must she be (an interior or a room: indoors)
                local inside, which = Place.indoors(ped)
                if inside then
                    cast:delete(ped)
                    lastWhy = "indoors"
                    log(string.format("%s: made indoors (%s) while the player is outside: removed, the next place", what, which))
                    nextPoint()
                    return
                end
            end
            if at.interior ~= nil then
                local hers = native("INTERIOR::GET_INTERIOR_FROM_ENTITY", "h->i32", ped)
                if type(hers) == "number" and hers ~= at.interior then
                    cast:delete(ped)
                    log(string.format("%s: made in %s while the player is %s: removed, the next place", what,
                        if hers == 0 then "the open" else "an interior (" .. hers .. ")",
                        if at.interior == 0 then "outside" else "inside (" .. at.interior .. ")"))
                    nextPoint()
                    return
                end
            end
            done(ped, at)
        end)
    end
    nextPoint()
end

return Place
