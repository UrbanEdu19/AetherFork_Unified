-- Hot CofVIe's made people (1.3.3; the lead's order: "one place that makes, holds, lets go and removes a made person,
-- with the adult check in front and the scene holds built in: three libs do this today"). Every person a script makes
-- (the street's hookers first; the club's doubles and the meetups' people to follow) goes through here:
--
--   local made = Made.owner("street", log)        an owner: its own npc_director cast, its people, its log
--   made:make(opts, points, before, what, done, o)  Place.make (hotcofvie_place.luau: the points tried in turn, the made
--                                        person checked on level ground), then the core's adult check of THAT person
--                                        (`adultcheck ped`; o.adult == false leaves it out, for a model just checked at
--                                        load); refused or no answer: removed (fail closed). done(rec | nil, why) runs
--                                        on the scripts' tick (natives allowed), rec = { ped, lo, hi, key, owner, what,
--                                        answer = the core's lines (her sex is in them) }. done runs exactly once for
--                                        every make: the making's answer, or after Made.limit(opts, points) s without one
--                                        (one made later is removed), or an error (logged); never after close
--   made:letGo(rec, now, o)              she walks off: at once, or STILL_AFTER s after a scene's end (o.afterScene),
--                                        o.onWander(rec) first (the owner's own settings put back); removed once out of
--                                        sight 2 s, or o.goneAfter (GONE_AFTER) s later; never while she sits in a
--                                        vehicle (o.car; o.whileInCar(rec, now) each tick meanwhile: the owner asks her
--                                        out); o.onGone(rec, why) once she is removed, by any way (dead, gone, closed)
--   made:remove(rec, why, force)         removed now; refused (false) while a scene plays or in the STILL_AFTER s after
--                                        one (she may be in it), unless force (the owner closing, the option off at once)
--   made:forget(rec) / made:close()      no longer ours without removing / every one removed (the script stops)
--   made:holds(rec)                      she is still ours (made and not removed: one let go counts until she is gone)
--   Made.sceneStarted() / Made.sceneEnded(now)   from the core's "hotcoffee started|ended" (hotcofvie.luau)
--   Made.held(now)                       a scene plays or ended within STILL_AFTER s
--   Made.tick(now, dt)                   every tick: the owners' casts, the deferred callbacks, the leaving ones, the dead
--   Made.status()                        one line per owner (`script made`)
--   Made.registered(owner)               the owner is ticked (owners are kept in a list: a later owner of the same name,
--                                        as the script selftest's street, never displaces one; close takes one out)
--   Made.selftest()                      the pure checks over stand-ins -> a list of the failures
local Bridge = require("hotcofvie_bridge")
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on
local Relationships = require("hotcofvie_relationships")
local Place = require("hotcofvie_place")
local Npcs = require("npc_director")

local Made = {}
Made.STILL_AFTER = 20   -- s after a scene's end: nothing of ours moves or removes a made person
Made.GONE_AFTER = 60    -- s: one let go is removed after this at the latest
Made.OFF_SCREEN = 2     -- s out of sight before one let go is removed
Made.SLACK = 15         -- s past the making's own time limits before a making without an answer ends (the adult check's 5 s, ticks)

-- The owners, in the order made. (2026-12-16, the lead's look: the dynamic hookers made nobody and said nothing) This was
-- name -> owner: the script selftest's Street.new made a second "street" owner, which displaced the live one, whose cast
-- was never ticked again, so its makings never answered. An owner is never displaced now; close takes it out.
local owners = {}
local later = {}    -- callbacks for the tick (answers come as events: natives from the tick only)
local scene = { on = false, endedAt = nil }
local clock = 0     -- the scripts' time at the last tick (Made.tick)

local Owner = {}
Owner.__index = Owner

-- The natives and the bridge (the selftest gives stand-ins)
local deps = {
    native = function(name, signature, ...)
        local ok, value = Perf.ncall(name, signature, ...)
        if ok then return value end
        return nil
    end,
    run = function(command, callback) return Bridge.run(command, callback) end,
    make = function(cast, opts, points, before, log, what, done, nextOnTimeout)
        return Place.make(cast, opts, points, before, log, what, done, nextOnTimeout)
    end,
    tries = function() return Place.TRIES end,
    cast = function() return Npcs.Director.new({ prune_dead_on_tick = true, default_cleanup_mode = "delete" }) end,
    handle = function(ped) return Relationships.handle_text(ped) end,
}

function Made.holdAt(on, endedAt, now)
    return on == true or (type(endedAt) == "number" and type(now) == "number" and now - endedAt < Made.STILL_AFTER)
end
function Made.held(now) return Made.holdAt(scene.on, scene.endedAt, now) end
function Made.sceneStarted() scene.on = true end
function Made.sceneEnded(now)
    scene.on = false
    scene.endedAt = now
end

function Made.owner(name, log)
    local o = setmetatable({ name = name, log = log or function(_) end, cast = deps.cast(), people = {}, count = 0, made = 0,
        refused = 0, removed = 0, tries = {}, late = 0 }, Owner)
    table.insert(owners, o)
    return o
end

function Made.registered(o)
    return table.find(owners, o) ~= nil
end

-- s a making may take before it ends without an answer: each point's own time limit (opts.timeout_ms, the cast's), as
-- many points as are tried, and SLACK
function Made.limit(opts, points)
    local per = if type(opts) == "table" and type(opts.timeout_ms) == "number" and opts.timeout_ms > 0 then opts.timeout_ms / 1000 else 12
    local n = math.max(1, math.min(if type(points) == "table" then #points else 1, deps.tries() or 12))
    return per * n + Made.SLACK
end

local function alive(ped)
    return type(ped) == "string" and deps.native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) == true
        and deps.native("ENTITY::IS_ENTITY_DEAD", "h->b", ped) == false
end

function Owner:add(ped, what)
    local lo, hi = deps.handle(ped)
    local rec = { ped = ped, lo = lo, hi = hi, key = lo .. hi, owner = self.name, what = what, phase = "held" }
    self.people[rec.key] = rec
    self.count += 1
    return rec
end

-- One making: done runs once (the answer, the time limit, an error); the cast's callbacks are pcall'd by npc_director,
-- so nothing raised in them would ever be seen: everything here is caught and said
function Owner:make(opts, points, before, what, done, o)
    o = o or {}
    local try = { at = clock, limit = Made.limit(opts, points), ended = false, what = what }
    self.tries[try] = true
    local function finish(rec, why)
        if try.ended then return end
        try.ended = true
        self.tries[try] = nil
        local ok, err = pcall(done, rec, why)
        if not ok then self.log(string.format("%s: after a making (%s): %s", self.name, what or "a made person", tostring(err))) end
    end
    try.finish = finish
    local ok, err = pcall(deps.make, self.cast, opts, points, before, self.log, what, function(ped, why)
        local okCb, errCb = pcall(function()
            if try.ended then   -- the making ran past its limit (already answered) or the owner closed: one made now is not kept
                if ped then
                    self.late += 1
                    if deps.native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) == true then pcall(self.cast.delete, self.cast, ped) end
                    if not try.closed then
                        self.log(string.format("%s: %s made after its making had ended: removed", self.name, what or "a made person"))
                    end
                end
                return
            end
            if not ped then
                finish(nil, why)
                return
            end
            self.made += 1
            local rec = self:add(ped, what)
            if o.adult == false then
                finish(rec, nil)
                return
            end
            -- the core's check of this very person (her model passed at load; the person is what plays): fail closed
            deps.run(string.format("adultcheck ped %s %s", rec.lo, rec.hi), function(lines)
                local adult = false
                for _, l in ipairs(lines or {}) do
                    if string.match(l, "^adultcheck ped %x+ %x+: adult 1") then adult = true end
                end
                rec.answer = lines
                table.insert(later, function()
                    if try.ended then return end   -- the owner closed, or the making's limit answered it
                    if not self.people[rec.key] then   -- dead or out of the world before the answer (the owner's tick)
                        finish(nil, "she was gone before the adult check answered")
                        return
                    end
                    if not adult then
                        self.refused += 1
                        self:remove(rec, "the adult check refused this person" .. (if lines then "" else " (no answer)"), true)
                        finish(nil, "refused by the adult check")
                        return
                    end
                    finish(rec, nil)
                end)
            end)
        end)
        if not okCb then finish(nil, "an error: " .. tostring(errCb)) end   -- (the owner's line says it: one line a making)
    end, o.nextOnTimeout)
    if not ok then finish(nil, "the making could not start: " .. tostring(err)) end
end

-- The makings past their limit end now (no answer from the cast: one it makes later is removed); the owner's line says it
function Owner:overdue(now)
    for try in pairs(table.clone(self.tries)) do
        if now - try.at > try.limit then try.finish(nil, string.format("no answer from the making in %.0f s", try.limit)) end
    end
end

function Owner:forget(rec, why)
    if rec and self.people[rec.key] then
        self.people[rec.key] = nil
        self.count -= 1
        if rec.onGone then
            local ok, err = pcall(rec.onGone, rec, why)
            if not ok then self.log(self.name .. ": after a removal: " .. tostring(err)) end
        end
    end
end

function Owner:holds(rec) return rec ~= nil and rec.key ~= nil and self.people[rec.key] == rec end

function Owner:remove(rec, why, force)
    if not rec or not self.people[rec.key] then return true end
    if not force and Made.held(clock) then return false end
    if rec.ped and deps.native("ENTITY::DOES_ENTITY_EXIST", "h->b", rec.ped) == true then pcall(self.cast.delete, self.cast, rec.ped) end
    self:forget(rec, why)
    self.removed += 1
    if why then self.log(string.format("%s: %s %s %s removed (%s)", self.name, rec.what or "a made person", rec.lo, rec.hi, why)) end
    return true
end

function Owner:letGo(rec, now, o)
    if not rec or not self.people[rec.key] then return end
    o = o or {}
    rec.phase = "leaving"
    rec.wanderAt = if o.afterScene then now + Made.STILL_AFTER else now
    rec.goneAfter = o.goneAfter or Made.GONE_AFTER
    rec.goneAt = rec.wanderAt + rec.goneAfter
    rec.onWander, rec.car, rec.wandering, rec.offScreenSince = o.onWander, o.car, false, nil
    rec.onGone, rec.whileInCar = o.onGone, o.whileInCar
end

function Owner:close()
    for try in pairs(self.tries) do try.ended, try.closed = true, true end   -- no answers after close
    self.tries = {}
    for _, rec in pairs(table.clone(self.people)) do self:remove(rec, nil, true) end
    pcall(self.cast.cleanup, self.cast, "delete")
    local i = table.find(owners, self)
    if i then table.remove(owners, i) end
end

function Owner:tick(now)
    for _, rec in pairs(table.clone(self.people)) do
        if not alive(rec.ped) then
            local exists = deps.native("ENTITY::DOES_ENTITY_EXIST", "h->b", rec.ped) == true
            if exists then pcall(self.cast.delete, self.cast, rec.ped) end
            self:forget(rec, if exists then "dead" else "no longer in the world")
            self.log(string.format("%s: %s %s %s %s", self.name, rec.what or "a made person", rec.lo, rec.hi,
                if exists then "dead: removed" else "no longer in the world"))
        elseif rec.phase == "leaving" and now >= rec.wanderAt and not Made.held(now) then
            if rec.car and deps.native("PED::IS_PED_IN_ANY_VEHICLE", "h,b->b", rec.ped, false) == true then
                rec.goneAt = math.max(rec.goneAt, now + 10)   -- never removed from a vehicle (the owner gets her out)
                if rec.whileInCar then pcall(rec.whileInCar, rec, now) end
            else
                if not rec.wandering then
                    rec.wandering = true
                    if rec.onWander then pcall(rec.onWander, rec) end
                    pcall(Npcs.set_ambient_wander, rec.ped, {})
                    self.log(string.format("%s: %s %s %s walks off", self.name, rec.what or "a made person", rec.lo, rec.hi))
                end
                local onScreen = deps.native("ENTITY::IS_ENTITY_ON_SCREEN", "h->b", rec.ped) == true
                if onScreen then rec.offScreenSince = nil elseif not rec.offScreenSince then rec.offScreenSince = now end
                if now > rec.goneAt or (rec.offScreenSince and now - rec.offScreenSince > Made.OFF_SCREEN) then
                    self:remove(rec, if now > rec.goneAt then rec.goneAfter .. " s" else "out of sight", true)
                end
            end
        end
    end
end

function Made.tick(now, dt)
    clock = now
    for _, o in ipairs(table.clone(owners)) do   -- the casts' async making
        local ok, err = pcall(o.cast.tick, o.cast, dt or 0)
        if not ok then pcall(vise.log, "Hot CofVIe made: " .. o.name .. ": the cast: " .. tostring(err)) end
    end
    local run = later
    later = {}
    for _, f in ipairs(run) do
        local ok, err = pcall(f)
        if not ok then pcall(vise.log, "Hot CofVIe made: a callback failed: " .. tostring(err)) end
    end
    for _, o in ipairs(table.clone(owners)) do
        local ok, err = pcall(o.tick, o, now)
        if not ok then pcall(vise.log, "Hot CofVIe made: " .. o.name .. ": " .. tostring(err)) end
        local okO, errO = pcall(o.overdue, o, now)
        if not okO then pcall(vise.log, "Hot CofVIe made: " .. o.name .. ": " .. tostring(errO)) end
    end
end

function Made.status()
    local lines = {}
    for _, o in ipairs(owners) do
        local leaving, making = 0, 0
        for _, rec in pairs(o.people) do if rec.phase == "leaving" then leaving += 1 end end
        for _ in pairs(o.tries) do making += 1 end
        table.insert(lines, string.format("made: %s: %d now (%d leaving); %d made, %d refused by the adult check, %d removed; %d making%s",
            o.name, o.count, leaving, o.made, o.refused, o.removed, making, if o.late > 0 then ", " .. o.late .. " made late (removed)" else ""))
    end
    table.sort(lines)
    if #lines == 0 then lines[1] = "made: nobody made yet" end
    table.insert(lines, "made: a scene " .. (if scene.on then "plays" elseif scene.endedAt then "ended" else "has not played"))
    return lines
end

-- The pure checks: a stand-in game (natives, the bridge, the making, the cast)
function Made.selftest()
    local bad = {}
    local saved = { deps = table.clone(deps), owners = owners, later = later, scene = table.clone(scene) }
    local world, deleted, onScreen, inCar = {}, {}, {}, {}
    local answers = {}   -- [lo..hi] = "adult 1" | "adult 0" | nil (no answer)
    deps.native = function(name, _sig, ped)
        if name == "ENTITY::DOES_ENTITY_EXIST" then return world[ped] == true end
        if name == "ENTITY::IS_ENTITY_DEAD" then return false end
        if name == "ENTITY::IS_ENTITY_ON_SCREEN" then return onScreen[ped] == true end
        if name == "PED::IS_PED_IN_ANY_VEHICLE" then return inCar[ped] == true end
        return nil
    end
    deps.run = function(command, callback)
        local lo, hi = string.match(command, "^adultcheck ped (%x+) (%x+)$")
        local a = answers[lo .. hi]
        callback(if a then { "adultcheck ped " .. lo .. " " .. hi .. ": " .. a .. " (model 1, female)" } else nil)
    end
    local nextPed = 0
    deps.make = function(_cast, _opts, _points, _before, _log, _what, done)
        nextPed += 1
        local ped = string.format("P%d", nextPed)
        world[ped] = true
        done(ped, nil)
    end
    deps.cast = function() return { delete = function(_, ped) world[ped] = nil table.insert(deleted, ped) end, cleanup = function() end,
        tick = function() end } end
    deps.handle = function(ped) return "0A" .. string.sub(ped, 2), "0B" end
    owners, later, scene = {}, {}, { on = false, endedAt = nil }
    local savedClock = clock
    clock = 0
    local ok, err = pcall(function()
        local o = Made.owner("test", function(_) end)
        local got = {}
        answers["0A10B"] = "adult 1"
        answers["0A20B"] = "adult 0"
        o:make({}, {}, nil, "a test person", function(rec, why) got[1] = { rec = rec, why = why } end)
        o:make({}, {}, nil, "a test person", function(rec, why) got[2] = { rec = rec, why = why } end)
        o:make({}, {}, nil, "a test person", function(rec, why) got[3] = { rec = rec, why = why } end)   -- no answer
        if got[1] or got[2] then table.insert(bad, "answered before the tick") end
        Made.tick(1)
        if not (got[1] and got[1].rec and got[1].rec.ped == "P1") then table.insert(bad, "adult made") end
        if not (got[2] and not got[2].rec and world["P2"] == nil) then table.insert(bad, "refused removed") end
        if not (got[3] and not got[3].rec and world["P3"] == nil) then table.insert(bad, "no answer removed") end
        if o.count ~= 1 then table.insert(bad, "count " .. o.count) end
        -- the scene hold: no removal while a scene plays and in the 20 s after; force removes
        local rec = got[1].rec
        Made.sceneStarted()
        Made.tick(5)
        if o:remove(rec, "test", false) or world["P1"] == nil then table.insert(bad, "removed in a scene") end
        Made.sceneEnded(10)
        Made.tick(25)
        if o:remove(rec, "test", false) then table.insert(bad, "removed 15 s after a scene") end
        -- let go after the scene: walks off at 30, removed once out of sight for 2 s
        o:letGo(rec, 10, { afterScene = true })
        onScreen["P1"] = true
        Made.tick(29)
        if rec.wandering then table.insert(bad, "walked off early") end
        Made.tick(31)
        if not rec.wandering or world["P1"] == nil then table.insert(bad, "walk off") end
        onScreen["P1"] = false
        Made.tick(32)
        Made.tick(34.5)
        if world["P1"] ~= nil or o.count ~= 0 then table.insert(bad, "out of sight") end
        -- in a car: never removed while she sits in it, the owner asked each tick; once out, gone and said once
        answers["0A40B"] = "adult 1"
        local r4
        o:make({}, {}, nil, "a test person", function(r) r4 = r end)
        Made.tick(40)
        if not (r4 and r4.answer and string.find(r4.answer[1], "female", 1, true)) then table.insert(bad, "answer kept") end
        inCar["P4"] = true
        local asks, gone = 0, {}
        o:letGo(r4, 40, { car = true, goneAfter = 10, whileInCar = function() asks += 1 end,
            onGone = function(_, why) table.insert(gone, why) end })
        Made.tick(200)
        if world["P4"] == nil or asks ~= 1 then table.insert(bad, "removed from a car") end
        inCar["P4"] = false
        onScreen["P4"] = true
        Made.tick(201)
        Made.tick(212)   -- seen all the while: goneAfter (10 s past the last car tick) removes her
        if world["P4"] ~= nil or #gone ~= 1 or gone[1] ~= "10 s" then table.insert(bad, "after the car: " .. tostring(gone[1])) end
        -- close: every one removed, a scene or not
        answers["0A50B"] = "adult 1"
        o:make({}, {}, nil, "a test person", function() end)
        Made.tick(205)
        Made.sceneStarted()
        o:close()
        if world["P5"] ~= nil or o.count ~= 0 then table.insert(bad, "close") end
        -- (2026-12-16, the dynamic hookers' silence) a second owner of one name (the script selftest's street) never stops
        -- the first one's cast; close takes the right one out
        local standInMake, ticks = deps.make, { 0, 0 }
        local function countingCast(i)
            return function() return { delete = function(_, ped) world[ped] = nil end, cleanup = function() end,
                tick = function() ticks[i] += 1 end } end
        end
        deps.cast = countingCast(1)
        local first = Made.owner("street", function(_) end)
        deps.cast = countingCast(2)
        local second = Made.owner("street", function(_) end)
        Made.tick(300)
        if ticks[1] ~= 1 or ticks[2] ~= 1 then table.insert(bad, "an owner of the same name stopped the first one's cast") end
        second:close()
        Made.tick(301)
        if ticks[1] ~= 2 or ticks[2] ~= 1 or Made.registered(second) or not Made.registered(first) then
            table.insert(bad, "close took the wrong owner out")
        end
        -- a making the cast never answers ends once, after its limit (2 points of 2 s + SLACK = 19 s); one made later is
        -- removed and answers nothing more
        local hold
        deps.make = function(_c, _o, _p, _b, _l, _w, cb) hold = cb end
        local slow = {}
        first:make({ timeout_ms = 2000 }, { { 0, 0, 0 }, { 1, 1, 1 } }, nil, "a slow one", function(rec, why)
            table.insert(slow, { rec = rec, why = why })
        end)
        Made.tick(310)
        if #slow ~= 0 then table.insert(bad, "a making ended before its limit") end
        Made.tick(321)
        if #slow ~= 1 or slow[1].rec or not string.find(slow[1].why or "", "no answer", 1, true) then
            table.insert(bad, "a making without an answer did not end once")
        end
        world["LATE"] = true
        hold("LATE", nil)
        Made.tick(322)
        if #slow ~= 1 or world["LATE"] ~= nil or first.late ~= 1 then table.insert(bad, "one made after the limit") end
        -- an error in the owner's callback is said, not raised, and the callback runs once
        deps.make = function(_c, _o, _p, _b, _l, _w, cb) cb(nil, "no place") end
        local said, calls = {}, 0
        local errs = Made.owner("errors", function(t) table.insert(said, t) end)
        local okE = pcall(function()
            errs:make({}, {}, nil, "x", function()
                calls += 1
                error("boom")
            end)
        end)
        if not okE or calls ~= 1 or not (said[1] and string.find(said[1], "boom", 1, true)) then table.insert(bad, "an error in the callback") end
        errs:close()
        -- one gone (dead, out of the world) before her adult check answered: answered as not made
        deps.make = standInMake
        answers["0A" .. (nextPed + 1) .. "0B"] = "adult 1"
        local gone
        first:make({}, {}, nil, "a gone one", function(rec, why) gone = { rec = rec, why = why } end)
        world["P" .. nextPed] = nil
        first:tick(330)
        Made.tick(331)
        if not (gone and not gone.rec and string.find(gone.why or "", "gone", 1, true)) then table.insert(bad, "gone before the answer") end
        first:close()
        if not (Made.holdAt(true, nil, 0) and Made.holdAt(false, 100, 119.9) and not Made.holdAt(false, 100, 120)
            and not Made.holdAt(false, nil, 5)) then table.insert(bad, "hold") end
    end)
    if not ok then table.insert(bad, "raised: " .. tostring(err)) end
    for k, v in pairs(saved.deps) do deps[k] = v end
    owners, later, scene, clock = saved.owners, saved.later, saved.scene, savedClock
    return bad
end

return Made
