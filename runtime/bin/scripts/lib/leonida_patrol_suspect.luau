-- Leonida Patrol: own suspects (user wish 2026-12-13). A call no longer picks a random car out of the traffic or a
-- person standing around: dispatch makes its own suspect (VISE::_CREATE_VEHICLE / _CREATE_PED, as the backup unit),
-- a civilian car with a driver (sporty ones for speed calls) on the road near the call (made on arrival), or a person at the place of a
-- call on foot. When anything fails (model, spawn, entity not found) the old search of the traffic takes over, so a
-- call never dies because of this module. Untested in game. Log prefix: "suspect:".
--   V.spawn_suspect(me, kind, place) -> true when a job was started (false: use the old search)
--   V.update_spawn_suspect(me, dt)   every tick on duty

return function(M: any)
    local C: any, V: any = M.C, M.V
    local log, call, pos, valid = M.log, M.call, M.pos, M.valid
    local vehicle_of, driver_of, dist_between, is_dead = M.vehicle_of, M.driver_of, M.dist_between, M.is_dead
    local rand, pick, nearby_vehicles, speed = M.rand, M.pick, M.nearby_vehicles, M.speed

    C.SUSPECT_OWN = vise.storage.get("own_suspects") ~= false -- F4 switch, on by default
    C.SPAWN_BEHIND_M = 22 -- a car spawns this far behind a moving car of the traffic
    C.SPAWN_ANCHOR_MIN_M, C.SPAWN_ANCHOR_MAX_M = 35, 110
    C.SPAWN_PARKED_MIN_M = 15 -- a parked car this close to the officer is left alone
    C.SPAWN_FOOT_AHEAD_M = 45 -- a person without a place spawns this far ahead of the officer
    C.SPAWN_PREP_M = 130 -- a call on foot: the person is made at the place when the officer gets this close and waits there
    C.PRE_SNAP_M = 70 -- a waiting suspect hangs frozen until the officer is this close (ground loaded), then it is put on the ground
    C.SPAWN_GROUND_MAX_M = 5 -- a person spawning ahead of the officer: ground at most this far from the officer's height
    -- a person at a place (2026-12-17: the catalog z of Leroy's is roof height, 8.0; roof 5.46, street 2.2): the street is
    -- the LOWEST ground two probes agree on, never the ground nearest the catalog z
    C.SPAWN_GROUND_SAME_M = 0.6 -- two grounds this close are the same level
    C.SPAWN_GROUND_ABOVE_M = 1.5 -- the street is at most this far above the catalog z
    C.SPAWN_GROUND_BELOW_M = 20 -- ... and at most this far below (the catalog z was seen 17 m off)
    C.SPAWN_GROUND_MIN_Z = 0.2 -- shortcut: below this is taken for sea bed; lift it if a place really lies under sea level
    C.SPAWN_LOAD_S = 8
    C.SPAWN_FIND_S = 6
    C.SPAWN_FIND_R_M = 60 -- the spawned car is looked for this far around the spot (traffic snaps it to a lane)
    -- kinds that get a fast car
    C.SPAWN_SPORTY = { reckless = true, racing = true, hitrun = true, robbery = true, pursuit = true, fugitive = true, shooter = true }

    local pool: any = nil
    do
        local ok, p = pcall(require, "leonida_patrol_pool")
        if ok and type(p) == "table" then
            pool = p
        else
            log("suspect: pool not available, old search stays: " .. tostring(p))
        end
    end

    V.sp = nil :: any

    -- Height of the ground under (x, y), searched downwards from 1.5 m above `zref`, so a roof, a sign or a tree above the
    -- place is not taken for the ground (2026-12-14: people and cars hung over palm trees / stood on roofs). nil = not known
    -- (collision not loaded yet, typical 100+ m away) or the native failed. MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD is in
    -- natives-verified-1.0.2.1.md as v3,u64,u64->b (out f32*, out aligned vec3*); here both out pointers are buffers.
    local gz_out, gn_out = buffer.create(16), buffer.create(16)
    V.ground_broken = false
    V.ground_logged = 0
    function V.ground_z(x: number, y: number, zref: number): number?
        if V.ground_broken then
            return nil
        end
        buffer.fill(gz_out, 0, 0)
        buffer.fill(gn_out, 0, 0)
        local ok, found = pcall(vise.native.call, "MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD", "v3,buf,buf->b",
            x, y, zref + 1.5, gz_out, gn_out)
        if not ok then
            V.ground_broken = true
            log("ground: probe off for this session: " .. tostring(found))
            return nil
        end
        local gz = buffer.readf32(gz_out, 0)
        if V.ground_logged < 6 then
            V.ground_logged += 1
            log(string.format("ground: probe at (%.0f, %.0f) from z %.1f: found %s, z %.2f", x, y, zref + 1.5, tostring(found), gz))
        end
        if found ~= true or gz ~= gz or gz < -300 or gz > 3000 then
            return nil
        end
        return gz
    end

    -- Where a helper unit (tow truck, ambulance, backup car) appears. 2026-12-13: units made 40 m (tow) and 70 m (backup) behind
    -- a scene were never found ("backup: car not found"): the game's nearby lists only reach 50-66 m around the PLAYER, and the
    -- spawned vehicle can only be picked up from them. So the unit appears on a road close to the player: behind a moving
    -- traffic car (same lane = a road), else behind the officer's own / last car. x, y, z, heading, how (for the log).
    C.UNIT_ANCHOR_MIN_M, C.UNIT_ANCHOR_MAX_M, C.UNIT_BEHIND_M = 12, 28, 14
    function V.unit_spot(me: string): (number?, number?, number?, number?, string?)
        local best, best_score = nil, math.huge
        local mine = vehicle_of(me)
        for _, veh in nearby_vehicles(me) do
            local d = dist_between(me, veh)
            if veh ~= mine and not V.is_cycle(veh) and d >= C.UNIT_ANCHOR_MIN_M and d <= C.UNIT_ANCHOR_MAX_M and speed(veh) > 3 and driver_of(veh) ~= nil then
                local sc = math.abs(d - 20)
                if sc < best_score then
                    best, best_score = veh, sc
                end
            end
        end
        local how = "behind a traffic car"
        local src = best
        if src == nil then
            how = "behind your car"
            src = mine
            if src == nil then
                local ok, last = call("PLAYER::GET_PLAYERS_LAST_VEHICLE", "->h")
                if ok and last ~= nil and valid(last) and dist_between(me, last) <= 30 then
                    src = last
                end
            end
        end
        if src == nil then
            return nil, nil, nil, nil, "no road near you (no traffic, no car of yours)"
        end
        local x, y, z = pos(src)
        local ok, fx, fy = call("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", src)
        if x == nil or not ok or type(fx) ~= "number" or type(fy) ~= "number" then
            return nil, nil, nil, nil, "no position"
        end
        return (x :: number) - (fx :: number) * C.UNIT_BEHIND_M, (y :: number) - (fy :: number) * C.UNIT_BEHIND_M,
            (z :: number) + 0.5, math.atan2(-(fx :: number), fy :: number), how
    end

    -- A start point on the player's own way: about 90 m of driving back along the recorded trail, facing the way the player
    -- drove. By straight distance alone it could be a side street, and the unit had to turn round. nil = no usable trail.
    function V.trail_back(pts: { { number } }, x: number, y: number): { number }?
        local n = #pts
        if n < 2 or (pts[n][1] - x) ^ 2 + (pts[n][2] - y) ^ 2 > 60 * 60 then
            return nil
        end
        local along, found = 0, nil :: { number }?
        for i = n - 1, 1, -1 do
            local a, b = pts[i], pts[i + 1]
            local dx, dy = b[1] - a[1], b[2] - a[2]
            local seg = math.sqrt(dx * dx + dy * dy)
            along += seg
            if seg > 30 or along > 200 then
                break -- a gap (teleport, reload) or too far back
            end
            if (a[1] - x) ^ 2 + (a[2] - y) ^ 2 >= 60 * 60 then
                found = { a[1], a[2], a[3], math.deg(math.atan2(-dx, dy)) }
                if along >= 90 then
                    break
                end
            end
        end
        return found
    end

    local function hash(key: string): string
        return "0x" .. key
    end

    local function pick_car(kind: any): string?
        if pool == nil then
            return nil
        end
        local sporty = C.SPAWN_SPORTY[kind.id] == true
        local weights = if sporty
            then { { "sport", 4 }, { "muscle", 3 }, { "coupe", 2 }, { "sedan", 1 } }
            else { { "sedan", 4 }, { "compact", 2 }, { "suv", 3 }, { "pickup", 2 }, { "coupe", 1 }, { "muscle", 1 }, { "sport", 0.5 }, { "van", 1 } }
        for _ = 1, 8 do
            local total = 0
            for _, w in weights do
                total += w[2]
            end
            local roll, acc, group = rand() * total, 0, "sedan"
            for _, w in weights do
                acc += w[2]
                if roll <= acc then
                    group = w[1]
                    break
                end
            end
            local list = pool.cars[group]
            if list ~= nil and #list > 0 then
                local m = hash(pick(list))
                if not V.police_models[m] and not V.police_models[string.upper(m)] then -- never a model that is a patrol car too
                    return m
                end
            end
        end
        return nil
    end

    local function pick_ped(): string?
        if pool == nil then
            return nil
        end
        local list = if rand() < 0.6 then pool.peds_m else pool.peds_f
        if list == nil or #list == 0 then
            return nil
        end
        return hash(pick(list))
    end

    local function find_near(list: { string }, model: string, x: number, y: number, r: number, want_empty: boolean, skip: { [string]: boolean }?): string?
        for _, h in list do
            local ok_m, m = call("ENTITY::GET_ENTITY_MODEL", "h->u64", h)
            if ok_m and type(m) == "string" and m:upper() == model:upper() and not (skip ~= nil and skip[h]) then
                local hx, hy = pos(h)
                if hx ~= nil and ((hx :: number) - x) ^ 2 + ((hy :: number) - y) ^ 2 < r * r then
                    if not want_empty or driver_of(h) == nil then
                        return h
                    end
                end
            end
        end
        return nil
    end

    -- an empty car of nobody: not the officer's, not a police car, not one of the mod's own
    local function free_parked(veh: string, last: any): boolean
        if driver_of(veh) ~= nil or speed(veh) > 0.5 or veh == last then
            return false
        end
        if V.is_backup_car(veh) or (V.ghost ~= nil and V.ghost.veh == veh) then
            return false
        end
        for _, sv in V.services or {} do
            for _, u in sv.units do
                if u.car == veh then
                    return false
                end
            end
        end
        local ok, m = call("ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
        return ok and type(m) == "string" and not V.police_models[m] and not V.police_models[string.upper(m)]
    end

    -- where a car starts, the candidate nearest to the place: behind a moving car of the traffic (same lane, so it is on a
    -- road), or a parked empty car (parking lot, roadside) that the suspect takes: then the 5th value is that car. Neither:
    -- no spot, the old search of the traffic takes over (a guessed point could be off the road)
    local function car_spot(me: string, place: any?): (number?, number?, number?, number?, string?)
        local ok_l, last = call("PLAYER::GET_PLAYERS_LAST_VEHICLE", "->h")
        local best, parked, best_score = nil, false, math.huge
        for _, veh in nearby_vehicles(me) do
            local d = dist_between(me, veh)
            local moving = d >= C.SPAWN_ANCHOR_MIN_M and speed(veh) > 3 and driver_of(veh) ~= nil
            local standing = not moving and d >= C.SPAWN_PARKED_MIN_M and free_parked(veh, if ok_l then last else nil)
            if veh ~= vehicle_of(me) and not V.is_cycle(veh) and d <= C.SPAWN_ANCHOR_MAX_M and (moving or standing) then
                local vx, vy = pos(veh)
                if vx ~= nil then
                    local sc = if place ~= nil then math.sqrt(((vx :: number) - place.x) ^ 2 + ((vy :: number) - place.y) ^ 2) else math.abs(d - 70)
                    if sc < best_score then
                        best, parked, best_score = veh, standing, sc
                    end
                end
            end
        end
        if best == nil then
            return nil
        end
        local x, y, z = pos(best)
        local ok, fx, fy = call("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", best)
        if x == nil or not ok or type(fx) ~= "number" or type(fy) ~= "number" then
            return nil
        end
        if parked then
            log("suspect: car spot is a parked car")
            return x, y, z, 0.0, best
        end
        log("suspect: car spot behind a traffic car")
        return (x :: number) - (fx :: number) * C.SPAWN_BEHIND_M, (y :: number) - (fy :: number) * C.SPAWN_BEHIND_M, (z :: number) + 0.5,
            math.atan2(-(fx :: number), fy :: number)
    end

    -- samples = { { x, y, z = ground } }. The lowest one whose level a second probe confirms; nil = none (only a single
    -- low outlier, roofs above the officer, sea bed, nothing known). `ceil`: nothing higher than this is the street
    function V.pick_street(samples: { any }, zref: number, ceil: number?): any?
        local top = math.min(zref + C.SPAWN_GROUND_ABOVE_M, ceil or math.huge)
        local low = {}
        for _, p in samples do
            if p.z >= C.SPAWN_GROUND_MIN_Z and p.z >= zref - C.SPAWN_GROUND_BELOW_M and p.z <= top then
                table.insert(low, p)
            end
        end
        table.sort(low, function(a, b)
            return a.z < b.z
        end)
        for i = 1, #low - 1 do
            if low[i + 1].z - low[i].z <= C.SPAWN_GROUND_SAME_M then
                return low[i]
            end
        end
        return nil
    end

    -- street level around a place: probes on a widening spiral (the place point is inside the building, a few metres
    -- around it is still roof). x, y, ground z, or nil (not loaded, or no street found). The officer's height caps it
    V.street_at = {} :: { [any]: number }
    function V.street_spot(me: string, place: any): (number?, number?, number?)
        local samples = {}
        local turn = rand() * 6.2832
        for i = 1, 16 do
            local a, r = turn + i * 2.4, 2.0 + i * 0.75
            local x, y = place.x + math.cos(a) * r, place.y + math.sin(a) * r
            local gz = V.ground_z(x, y, place.z)
            if gz ~= nil then
                table.insert(samples, { x = x, y = y, z = gz })
            end
        end
        local _, _, mz = pos(me)
        local cap = if mz ~= nil then (mz :: number) + 1.5 else math.huge
        local best = V.pick_street(samples, place.z, cap)
        if best == nil then
            log(string.format("suspect: no street level found (%d grounds, place z %.1f, officer cap %.1f)", #samples, place.z, cap))
            return nil
        end
        V.street_at[place] = best.z
        log(string.format("suspect: street level z %.2f (place z %.1f, officer cap %.1f, %d grounds)", best.z, place.z, cap, #samples))
        return best.x, best.y, best.z
    end

    -- test menu "in front of me": 6 m (else 4 m) ahead, facing the officer, only on ground at about the officer's level
    -- shortcut: walls, fences and parked cars are not checked, needs a verified line-of-sight native if people land in them
    local function ahead_spot(me: string): (number?, number?, number?, number?)
        local px, py, pz = pos(me)
        local ok, fx, fy = call("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", me)
        if px == nil or not ok or type(fx) ~= "number" or type(fy) ~= "number" then
            return nil
        end
        for _, d in { 6, 4 } do
            local x, y = (px :: number) + (fx :: number) * d, (py :: number) + (fy :: number) * d
            local gz = V.ground_z(x, y, pz :: number)
            if gz ~= nil and math.abs(gz - (pz :: number)) <= C.SPAWN_GROUND_MAX_M then
                return x, y, gz + 1.0, math.atan2(fx :: number, -(fy :: number))
            end
        end
        return nil
    end

    local function foot_spot(me: string, place: any?): (number?, number?, number?, number?)
        if place ~= nil then
            local x, y, gz = V.street_spot(me, place)
            if x == nil then
                return nil -- never at the catalog z (roof / in the air): the old search picks a person who is there
            end
            return x, y, (gz :: number) + 1.0, rand() * 6.28
        end
        local px, py, pz = pos(me)
        if px == nil then
            return nil
        end
        local ok, fx, fy = call("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", vehicle_of(me) or me)
        if not ok or type(fx) ~= "number" or type(fy) ~= "number" then
            fx, fy = 0, 1
        end
        local tx, ty = (px :: number) + (fx :: number) * C.SPAWN_FOOT_AHEAD_M, (py :: number) + (fy :: number) * C.SPAWN_FOOT_AHEAD_M
        local gz = V.ground_z(tx, ty, pz :: number)
        if gz ~= nil and math.abs(gz - (pz :: number)) <= C.SPAWN_GROUND_MAX_M then
            return tx, ty, gz + 1.0, rand() * 6.28
        end
        -- no ground 45 m ahead at about the officer's height: a place nearer, in front of the officer
        local nx, ny = (px :: number) + (fx :: number) * 25, (py :: number) + (fy :: number) * 25
        local gz2 = V.ground_z(nx, ny, pz :: number)
        if gz2 ~= nil and math.abs(gz2 - (pz :: number)) <= C.SPAWN_GROUND_MAX_M then
            return nx, ny, gz2 + 1.0, rand() * 6.28
        end
        return tx, ty, (pz :: number) + 0.4, rand() * 6.28
    end

    -- peds made by _CREATE_PED can arrive hidden (VISE npc_director: "async-spawned peds can arrive hidden"):
    -- 2026-12-13 the person of a "Disturbance" call was invisible, only the TALK prompt floated at the bar
    local function make_visible(ped: string, snap: boolean)
        pcall(vise.native.call, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", ped, true)
        pcall(vise.native.call, "ENTITY::SET_ENTITY_ALPHA", "h,i32,b->", ped, 255, false)
        if snap then
            pcall(vise.native.call, "ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", "h,b->b", ped, false)
        end
    end

    V.make_visible = make_visible

    local function release_models(j: any)
        for _, m in { j.model, j.ped_model } do
            if m ~= nil then
                call("STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", m)
            end
        end
    end

    local function fail(me: string, j: any, why: string)
        release_models(j)
        for _, h in { j.ped, if j.parked then nil else j.car } do -- nothing of a failed try stays in the world (a parked car was there before)
            if h ~= nil and valid(h) then
                V.keep_driver(h, false)
                V.delete_entity(h)
            end
        end
        V.sp = nil
        if j.ahead then -- a test person: no old search, it would hand over some other person
            log("suspect: spawn failed (" .. why .. "), test dropped")
            V.force_mood = nil
            M.fail_call()
            return
        end
        if j.wait then
            -- made ahead of time at the place: nothing to take over now; on arrival the normal hunt runs
            log("suspect: spawn at the place failed (" .. why .. "), the hunt runs on arrival")
            V.pre_failed = true
            return
        end
        log("suspect: spawn failed (" .. why .. "), old search takes over")
        if not M.fallback(me, j.kind, j.place) then
            M.fail_call()
        end
    end

    -- wait: made at the place ahead of the officer's arrival; it stands there (V.pre) until V.use_pre_suspect
    function V.spawn_suspect(me: string, kind: any, place: any?, wait: boolean?, ahead: boolean?): boolean
        if not C.SUSPECT_OWN or pool == nil or V.sp ~= nil or V.spawn_broken then
            return false
        end
        local foot = kind.on_foot == true
        local x, y, z, h, parked
        if ahead then
            x, y, z, h = ahead_spot(me)
        elseif foot then
            x, y, z, h = foot_spot(me, place)
        else
            x, y, z, h, parked = car_spot(me, place)
        end
        V.pre_failed = false
        local ped_model = pick_ped()
        local model = if foot or parked ~= nil then nil else pick_car(kind)
        if x == nil or ped_model == nil or (not foot and parked == nil and model == nil) then
            log("suspect: no spot or model, old search")
            return false
        end
        call("STREAMING::REQUEST_MODEL", "u64->", ped_model)
        if model ~= nil then
            call("STREAMING::REQUEST_MODEL", "u64->", model)
        end
        V.sp = { kind = kind, place = place, foot = foot, model = model, ped_model = ped_model, x = x, y = y, z = z, h = h,
            phase = "load", t = 0.0, known = {}, wait = wait == true, ahead = ahead == true,
            car = parked, parked = parked ~= nil }
        log(string.format("suspect: spawning %s%s at (%.0f, %.0f)", if foot then "a person" else "a car ", if parked ~= nil then "(parked)" else tostring(model or ""), x :: number, y :: number))
        return true
    end

    function V.update_spawn_suspect(me: string, dt: number)
        local j = V.sp
        if j == nil then
            return
        end
        j.t += dt
        if j.phase == "load" then
            local ok_p, ped_ok = call("STREAMING::HAS_MODEL_LOADED", "u64->b", j.ped_model)
            local car_ok = true
            if j.model ~= nil then
                local ok_c, loaded = call("STREAMING::HAS_MODEL_LOADED", "u64->b", j.model)
                car_ok = ok_c and loaded == true
            end
            if ok_p and ped_ok == true and car_ok then
                for _, v in nearby_vehicles(me) do
                    j.known[v] = true
                end
                for _, p in V.nearby_peds(me) do
                    j.known[p] = true
                end
                local ok, taken
                if j.parked then
                    if not valid(j.car) or driver_of(j.car) ~= nil then
                        fail(me, j, "the parked car is gone or taken")
                        return
                    end
                    ok, taken = pcall(V.create_ped, j.ped_model, j.x + 2.5, j.y, j.z + 0.3, 0.0)
                    j.phase = "find_ped"
                elseif j.foot then
                    ok, taken = pcall(V.create_ped, j.ped_model, j.x, j.y, j.z, j.h)
                    j.phase = "find_ped"
                else
                    ok, taken = pcall(vise.native.call, "VISE::_CREATE_VEHICLE", "u64,v3,f32->i32", j.model, j.x, j.y, j.z, j.h)
                    j.phase = "find_car"
                end
                if ok and taken == 0 then
                    j.phase = "load" -- the queue is busy: again next tick
                    return
                end
                if not ok or taken ~= 1 then
                    fail(me, j, "create answered " .. tostring(if ok then taken else "an error"))
                    return
                end
                j.t = 0.0
            elseif j.t > C.SPAWN_LOAD_S then
                fail(me, j, "model did not load")
            end
            return
        end
        if j.phase == "find_car" then
            local cars = nearby_vehicles(me)
            local car = find_near(cars, j.model, j.x, j.y, C.SPAWN_FIND_R_M, true, j.known)
            j.cars_seen = #cars
            if car ~= nil then
                j.car = car
                call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", car, true, true)
                -- the car may have snapped to a lane: the driver appears beside where it really is
                local cx, cy, cz = pos(car)
                if cx ~= nil then
                    j.x, j.y, j.z = cx :: number, cy :: number, cz :: number
                end
                local ok, taken = pcall(V.create_ped, j.ped_model, j.x + 2.5, j.y, j.z + 0.3, 0.0)
                if ok and taken == 1 then
                    j.phase, j.t = "find_ped", 0.0
                else
                    fail(me, j, "driver refused: " .. tostring(taken))
                end
            elseif j.t > C.SPAWN_FIND_S then
                -- diagnosis: is the model in the list anywhere (any distance), how many cars does the list hold
                local anywhere = find_near(nearby_vehicles(me), j.model, pos(me), select(2, pos(me)), 100000, false, j.known)
                fail(me, j, string.format("car not found within %d m of the spot (list: %d cars, model anywhere in it: %s)",
                    C.SPAWN_FIND_R_M, j.cars_seen or 0, tostring(anywhere ~= nil)))
            end
            return
        end
        if j.phase == "find_ped" then
            local peds = V.nearby_peds(me)
            local ped = find_near(peds, j.ped_model, j.x, j.y, if j.foot then 12 else 40, false, j.known)
            j.peds_seen = #peds
            if ped ~= nil and (j.foot or j.car ~= nil) then
                if j.foot then
                    call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", ped, true, true)
                    make_visible(ped, true)
                    release_models(j)
                    V.sp = nil
                    if j.wait then
                        V.pre = { kind = j.kind, ped = ped, zref = j.z - 1.0 } -- j.z is 1 m above the probed ground
                        call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", ped, true) -- no fall through unloaded ground
                        log("suspect: person waits at the place")
                        return
                    end
                    log("suspect: person ready")
                    V.foot_found(me, j.kind, ped)
                    return
                end
                if j.car == nil or not valid(j.car) then
                    fail(me, j, "car vanished")
                    return
                end
                call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", ped, true, true)
                if j.parked then
                    call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", j.car, true, true)
                end
                make_visible(ped, false)
                V.keep_driver(ped, true)
                call("PED::SET_PED_INTO_VEHICLE", "h,h,i32->", ped, j.car, -1)
                call("VEHICLE::SET_VEHICLE_ENGINE_ON", "h,b,b,b->", j.car, true, true, false)
                j.ped = ped
                j.phase, j.t = "seat", 0.0
            elseif j.t > C.SPAWN_FIND_S then
                fail(me, j, string.format("person not found (list: %d peds, model anywhere in it: %s)", j.peds_seen or 0,
                    tostring(find_near(V.nearby_peds(me), j.ped_model, 0, 0, 1e9, false, j.known) ~= nil)))
            end
            return
        end
        if j.phase == "seat" then
            -- a frame after the seat change: the car drives off like traffic
            if j.t < 0.3 then
                return
            end
            if j.ped == nil or j.car == nil or not valid(j.ped) or not valid(j.car) or vehicle_of(j.ped) ~= j.car then
                fail(me, j, "driver did not get in")
                return
            end
            local sporty = C.SPAWN_SPORTY[j.kind.id] == true
            V.ai("release", "TASK::TASK_VEHICLE_DRIVE_WANDER", "h,h,f32,u32,b->", j.ped, j.car, if sporty then 30.0 else 17.0, C.STYLE_NORMAL, false)
            release_models(j)
            V.sp = nil
            log(string.format("suspect: car ready, model %s", if j.parked then "(parked car)" else tostring(j.model)))
            M.found(me, j.kind, j.car, j.ped)
        end
    end

    -- a waiting suspect was made 130 m away, where the ground is not loaded (2026-12-13: it hung in the air): it stays
    -- frozen, the collision at its spot is requested every tick, and once the officer is C.PRE_SNAP_M away it is put on the ground
    function V.snap_pre(me: string, force: boolean?)
        local p = V.pre
        if p == nil or p.snapped then
            return
        end
        local e = p.ped
        if e == nil or not valid(e) then
            return
        end
        local x, y, z = pos(e)
        local mx, my = pos(me)
        if x == nil or mx == nil then
            return
        end
        call("STREAMING::REQUEST_COLLISION_AT_COORD", "v3->", x, y, z)
        if not force and math.sqrt(((x :: number) - (mx :: number)) ^ 2 + ((y :: number) - (my :: number)) ^ 2) > C.PRE_SNAP_M then
            return
        end
        -- the ground under the waiting suspect, probed from the street level it was made for (not from the roof / the tree
        -- top above): not known yet = keep it frozen and ask again next tick, unless the officer is there. Anything else
        -- than that level: the person is put at the street level
        local zref = p.zref or (z :: number)
        local gz = V.ground_z(x :: number, y :: number, zref)
        if gz == nil and not force then
            return
        end
        if gz == nil or math.abs(gz - zref) > C.FOOT_LEVEL_M then
            log(string.format("suspect: ground at the waiting suspect is %s, street level %.1f used",
                if gz == nil then "unknown" else string.format("%.1f", gz), zref))
            gz = zref
        end
        call("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", e, x, y, (gz :: number) + 1.0, false, false, false, 0.0)
        log(string.format("suspect: waiting suspect set on the ground at z %.2f (was %.2f)", gz :: number, z :: number))
        p.snapped = true
        call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", e, false)
        call("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", "h,b->b", e, false)
        log("suspect: waiting suspect put on the ground")
    end

    -- the officer is at the place: the waiting suspect becomes the call's suspect. false: none (the normal hunt runs)
    V.pre = nil :: any
    V.pre_failed = false
    function V.use_pre_suspect(me: string, kind: any): boolean
        local p = V.pre
        if p == nil or p.kind ~= kind then
            return false
        end
        V.snap_pre(me, true)
        V.pre = nil
        if p.ped == nil or not valid(p.ped) or is_dead(p.ped) then
            return false
        end
        V.foot_found(me, kind, p.ped)
        return true
    end

    -- the call is over before the officer arrived: the waiting suspect goes away
    function V.drop_pre_suspect()
        local p = V.pre
        V.pre, V.pre_failed = nil, false
        if p ~= nil then
            if p.ped ~= nil and valid(p.ped) then
                V.keep_driver(p.ped, false)
                V.delete_entity(p.ped)
            end
        end
    end

    -- the job is dropped when the call goes away (end of duty, cancelled call)
    function V.cancel_spawn_suspect()
        local j = V.sp
        if j ~= nil then
            release_models(j)
            V.sp = nil
            if j.ahead then
                V.force_mood = nil
            end
        end
        V.drop_pre_suspect()
    end
end
