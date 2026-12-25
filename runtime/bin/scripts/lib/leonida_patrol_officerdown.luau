-- Leonida Patrol: officer in distress (11-99). Not a dispatch call: a random event while on duty.
-- A panic alarm goes off, the radio names a place on the map and the officer drives there (the marker and route of a
-- dispatch call, V.begin_respond). The scene is built long before the officer arrives (C.OD_BUILD_M), one car or ped
-- per step so the game does not stutter: police cruisers (dressed with the shop kit), gang cars, officers and gang
-- members behind them, frozen until the officer is near (C.OD_ENGAGE_M). Then they get different weapons and fight
-- (TASK_COMBAT_PED, the approved signature): half of the gang shoots at the officers, half at the player.
-- shortcut: a weapon every C.OD_ARM_S, because the plugin reads only the newest command (several in one tick: only the
-- last arrived, 2026-12-19). Upgrade: a command queue in the plugin.
-- shortcut: the state is lost on a script reload, the peds then stay until the game removes them.

return function(M: any)
    local C: any, V: any = M.C, M.V
    local log, hint, call, valid, is_dead = M.log, M.hint, M.call, M.valid, M.is_dead
    local pos, dist_between, rand, add_xp = M.pos, M.dist_between, M.rand, M.add_xp
    local stop_now, on_duty_now = M.stop, M.on_duty
    local nearby_vehicles, vehicle_of, pick = M.nearby_vehicles, M.vehicle_of, M.pick
    local POOL = require("leonida_patrol_pool").cars
    local GANG_WEAPONS = { "pistol", "pistol", "smg", "shotgun", "rifle" }
    local COP_WEAPONS = { "pistol", "shotgun", "rifle" }

    local GANG_MODEL = "0xB71CA950F8EADFE5" -- vise-validate: model-hash; g_m_m_polillanegra_00 (VISE ped catalog)
    local COP_FEMALE = "0x36CB5213A45139F9" -- vise-validate: model-hash; female Key Lento dispatch officer (CLAUDE.md)

    C.OD_MIN_S, C.OD_MAX_S = 900, 1800 -- between two distress calls, while on duty
    C.OD_GUNMEN_MIN, C.OD_GUNMEN_MAX = 3, 6
    C.OD_FIND_S = 10 -- arrived and nobody shows up in the nearby lists for this long: the event ends
    C.OD_LIFE_S = 180 -- the fight ends after this
    C.OD_BUILD_M = 150 -- the scene is built from this far
    C.OD_ENGAGE_M = 60 -- the shooting starts when the officer is this close
    C.OD_STEP_S = 0.15 -- one car or ped per step
    C.OD_ARM_S = 0.7 -- one weapon per step
    C.OD_FAR_M = 300 -- the player drove away: the event ends

    local function roll(): number
        return C.OD_MIN_S + rand() * (C.OD_MAX_S - C.OD_MIN_S)
    end

    -- the nearby ped of this model at (x, y) that is not claimed yet
    local function near_model(list: { string }, model: string, x: number, y: number, r: number, claimed: { [string]: boolean }): string?
        for _, h in list do
            if not claimed[h] then
                local ok, m = call("ENTITY::GET_ENTITY_MODEL", "h->u64", h)
                if ok and type(m) == "string" and m:upper() == model:upper() then
                    local hx, hy = pos(h)
                    if hx ~= nil and ((hx :: number) - x) ^ 2 + ((hy :: number) - y) ^ 2 < r * r then
                        return h
                    end
                end
            end
        end
        return nil
    end

    local function alive(list: { string }): number
        local n = 0
        for _, h in list do
            if valid(h) and not is_dead(h) then
                n += 1
            end
        end
        return n
    end

    local KIND = { id = "officerdown", title = "Officer in distress", officerdown = true }

    local function jitter(r: number): number
        return (rand() * 2 - 1) * r
    end

    -- civilian cars for the gang: never a model that is (or was made) a police car
    local function gang_model(): string
        local list = {}
        for _, kind in { "suv", "sedan", "coupe" } do
            for _, hex in POOL[kind] do
                local model = "0x" .. hex
                if not V.police_models[model] and table.find(C.PATROL_CARS, model) == nil then
                    table.insert(list, model)
                end
            end
        end
        return pick(list)
    end

    local function to_officerdown(): boolean
        return V.respond ~= nil and V.respond.kind.officerdown == true
    end

    -- the alarm and the way there
    local function dispatch(me: string): boolean
        local place = V.pick_call_place(me, nil)
        if place == nil then
            log("officerdown: no place 300 m - 1.5 km from here")
            return false
        end
        V.od_place = place
        V.begin_respond(me, KIND, place)
        -- the panic alarm, then the officer's shouted call over the radio (clips: tools/make_dispatch_voice.py)
        V.say({ "j_od_alarm", "j_od_" .. tostring(math.floor(rand() * 5) + 1) })
        hint("PANIC ALARM", "OFFICER DOWN! Shots fired at " .. place.name .. ". Get there now!", 8)
        return true
    end

    -- ground at (x, y) on the scene's level: the probe starts high enough to hit a house roof, so a spot in or
    -- against a building fails (2026-12-19: a car stood in a wall)
    local function level(e: any, x: number, y: number, r: number): boolean
        for _, o in { { 0, 0 }, { r, 0 }, { -r, 0 }, { 0, r }, { 0, -r } } do
            local gz = V.ground_z(x + o[1], y + o[2], e.z + 4.0)
            if gz == nil or math.abs(gz - e.z) > 0.9 then
                return false
            end
        end
        return true
    end

    -- the planned spot, or the first free one near it; nil = none
    local TRIES = { { 0, 0 }, { 3, 0 }, { -3, 0 }, { 0, 3 }, { 0, -3 }, { 6, 0 }, { -6, 0 }, { 0, 6 }, { 0, -6 } }
    local function free_spot(e: any, w: any): (number?, number?)
        local car = w.kind == "car"
        local cars = if car then nearby_vehicles(w.me) else {}
        for _, o in TRIES do
            local x, y = w.x + e.fx * o[1] - e.fy * o[2], w.y + e.fy * o[1] + e.fx * o[2]
            local ok = true
            for _, u in e.used do
                local need = if car and u.car then 5.5 elseif car or u.car then 2.8 else 1.8
                if (u.x - x) ^ 2 + (u.y - y) ^ 2 < need * need then
                    ok = false
                    break
                end
            end
            for _, v in cars do
                local vx, vy = pos(v)
                if vx ~= nil and ((vx :: number) - x) ^ 2 + ((vy :: number) - y) ^ 2 < 25 then
                    ok = false
                    break
                end
            end
            if ok and level(e, x, y, if car then 2.4 else 0.6) then
                return x, y
            end
        end
        return nil, nil
    end

    -- plans the scene around (sx, sy): along = metres away from the officer's side, side = to the left
    local function build(me: string, sx: number, sy: number, z: number)
        local px, py = pos(me)
        local dx, dy = sx - (px or sx - 1) :: number, sy - (py or sy) :: number
        local len = math.max(math.sqrt(dx * dx + dy * dy), 0.1)
        local fx, fy = dx / len, dy / len
        local node = if V.road_node ~= nil then V.road_node(sx, sy, z) else nil
        if node ~= nil and math.abs(node[3] - z) < 3 then -- along the road, centred on it
            local rx, ry = -math.sin(math.rad(node[4])), math.cos(math.rad(node[4]))
            if rx * fx + ry * fy < 0 then
                rx, ry = -rx, -ry
            end
            sx, sy, z, fx, fy = node[1], node[2], node[3], rx, ry
        end
        local h = math.atan2(-fx, fy)
        local ox, oy = sx - fx * 12, sy - fy * 12
        local e: any = { t = 0, close_t = 0, next_t = 0, look_t = 0, arm_t = 0, z = z, x = sx, y = sy,
            queue = {}, wants = {}, arms = {}, dress = {}, officers = {}, gunmen = {}, cars = {}, claimed = {},
            go = false, engaged = false, used = {}, fx = fx, fy = fy }
        for _, v in nearby_vehicles(me) do
            e.claimed[v] = true -- never take a car of the traffic for one of ours
        end
        local function add(kind: string, role: string, model: string, along: number, side: number, turn: number)
            table.insert(e.queue, { kind = kind, role = role, model = model, h = h + turn, me = me,
                x = ox + fx * along - fy * side, y = oy + fy * along + fx * side })
            call("STREAMING::REQUEST_MODEL", "u64->", model)
        end
        local function across(): number
            return (if rand() < 0.5 then 1.5708 else -1.5708) + jitter(0.6)
        end
        local n_off = if rand() < 0.5 then 2 else 1
        for i = 1, n_off do
            local along, side = 5 + jitter(2), (i - (n_off + 1) / 2) * 7 + jitter(1.5)
            add("car", "police", pick(C.PATROL_CARS), along, side, across())
            add("ped", "officer", if i == 2 then COP_FEMALE else C.GHOST_MODEL, along - 2.6 + jitter(0.4), side + jitter(1.5), 0)
        end
        local n_cars = 1 + math.floor(rand() * 3)
        local spots = {}
        for i = 1, n_cars do
            local along, side = 20 + jitter(3), (i - (n_cars + 1) / 2) * 7 + jitter(1.5)
            table.insert(spots, { along, side })
            add("car", "gang", gang_model(), along, side, across() + jitter(0.5))
        end
        local n_g = C.OD_GUNMEN_MIN + math.floor(rand() * (C.OD_GUNMEN_MAX - C.OD_GUNMEN_MIN + 1))
        for i = 1, n_g do
            local c = spots[(i - 1) % n_cars + 1]
            add("ped", "gunman", GANG_MODEL, c[1] + 2.8 + jitter(1), c[2] + jitter(3), 3.1416)
        end
        V.od = e
        log(string.format("officerdown: scene planned, %d officer(s), %d gang cars, %d gunmen", n_off, n_cars, n_g))
    end

    local function freeze(h: string, on: boolean)
        call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", h, on)
    end

    -- the next car or ped of the plan
    local function spawn_step(e: any, dt: number)
        e.next_t -= dt
        local w = e.queue[1]
        if w == nil or e.next_t > 0 then
            return
        end
        e.next_t = C.OD_STEP_S
        w.age = (w.age or 0) + C.OD_STEP_S
        local ok_l, loaded = call("STREAMING::HAS_MODEL_LOADED", "u64->b", w.model)
        if not ok_l or loaded ~= true then
            if w.age > 5 then
                log("officerdown: model did not load " .. w.model)
                table.remove(e.queue, 1)
            end
            return
        end
        if not w.placed then
            local x, y = free_spot(e, w)
            if x == nil or y == nil then
                log(string.format("officerdown: no free spot for a %s %s, left out", w.role, w.kind))
                table.remove(e.queue, 1)
                return
            end
            w.x, w.y, w.placed = x :: number, y :: number, true
            table.insert(e.used, { x = w.x, y = w.y, car = w.kind == "car" })
        end
        if w.kind == "car" then
            local ok, taken = pcall(vise.native.call, "VISE::_CREATE_VEHICLE", "u64,v3,f32->i32", w.model, w.x, w.y,
                e.z + 0.5, w.h)
            if ok and taken == 0 and w.age < 5 then
                return -- the game's create queue is busy
            end
        else
            V.create_ped(w.model, w.x, w.y, e.z + 0.5, w.h)
        end
        table.remove(e.queue, 1)
        table.insert(e.wants, w)
    end

    local function ready_to_fight(e: any, w: any, h: string)
        if w.role == "officer" then
            table.insert(e.arms, { ped = h, weapon = pick(COP_WEAPONS), officer = true })
        else
            table.insert(e.arms, { ped = h, weapon = pick(GANG_WEAPONS), at_me = #e.gunmen % 2 == 1 })
        end
    end

    local function setup(e: any, w: any, h: string)
        if w.kind == "car" then
            table.insert(e.cars, h)
            call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
            call("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", h, w.x, w.y, e.z + 0.3, false, false, false, 0.0)
            call("ENTITY::SET_ENTITY_HEADING", "h,f32->", h, math.deg(w.h))
            call("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "h,b,i32,b->b", h, false, 0, false)
            if w.role == "police" and V.shop_dress_fast ~= nil then
                V.shop_touched[h] = true -- the shop's own fix must not work on the same car
                local ok, job = pcall(V.shop_dress_fast, h, w.model)
                if ok and job ~= nil then
                    table.insert(e.dress, job)
                end
            end
        else
            local list = if w.role == "officer" then e.officers else e.gunmen
            table.insert(list, h)
            V.make_visible(h, false) -- spawned peds can arrive hidden (2026-12-19: invisible gunmen)
            call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
            if w.role == "officer" then
                if V.calmed ~= nil then
                    V.calmed[h] = true -- V.calm_cops leaves them alone
                end
                if V.give_armour ~= nil then
                    V.give_armour(h)
                end
            end
            if e.engaged then
                ready_to_fight(e, w, h)
            else
                freeze(h, true) -- the ground may not be loaded yet
            end
        end
    end

    local function look(me: string, e: any)
        local peds, cars = V.nearby_peds(me), nearby_vehicles(me)
        for i = #e.wants, 1, -1 do
            local w = e.wants[i]
            local car = w.kind == "car"
            local h = near_model(if car then cars else peds, w.model, w.x, w.y, if car then 60 else 10, e.claimed)
            if h ~= nil then
                e.claimed[h] = true
                table.remove(e.wants, i)
                setup(e, w, h)
            end
        end
    end

    -- the cruisers get their livery and light bar, then the lights go on (as at an accident scene)
    local function dress_step(e: any)
        local job = e.dress[1]
        if job == nil then
            return
        end
        if not valid(job.car) then
            table.remove(e.dress, 1)
            return
        end
        local ok, done = pcall(V.shop_dress_fast_step, job, 1)
        if not ok or done then
            table.remove(e.dress, 1)
            V.engine_on(job.car)
            local ok_s, on = call("VEHICLE::IS_VEHICLE_SIREN_ON", "h->b", job.car)
            if ok_s and on ~= true then
                call("VEHICLE::_SET_VEHICLE_SPECIAL_LIGHTS", "h,b->", job.car, true) -- toggle
            end
            pcall(vise.native.call, "VEHICLE::_SET_EMERGENCY_VEHICLE_SIREN_STATE", "h,i32,i32,i32->", job.car, 1, 0, 0)
            call("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", "h,b->", job.car, true)
        end
    end

    local function combat(ped: string, target: string)
        V.ai("od", "TASK::TASK_COMBAT_PED", "h,h,u32,i32,i32,i32->", ped, target, 0, 16, 6000, 0)
    end

    local function engage(e: any)
        e.engaged, e.t = true, 0
        for _, list in { e.officers, e.gunmen } do
            for _, h in list do
                if valid(h) then
                    freeze(h, false)
                end
            end
        end
        for i, h in e.gunmen do
            table.insert(e.arms, { ped = h, weapon = pick(GANG_WEAPONS), at_me = i % 2 == 0 })
        end
        for i, h in e.officers do -- an officer shoots first: put between the gang members in the queue
            table.insert(e.arms, math.min(i * 2, #e.arms + 1), { ped = h, weapon = pick(COP_WEAPONS), officer = true })
        end
        if to_officerdown() then
            V.cancel_respond(nil)
        end
        hint("OFFICER DOWN", "Shots fired, officer needs backup!", 8)
        log(string.format("officerdown: fight with %d officer(s) and %d gunmen", #e.officers, #e.gunmen))
    end

    local function arm_step(me: string, e: any, dt: number)
        e.arm_t -= dt
        local a = e.arms[1]
        if a == nil or e.arm_t > 0 then
            return
        end
        e.arm_t = C.OD_ARM_S
        table.remove(e.arms, 1)
        if not valid(a.ped) or is_dead(a.ped) then
            return
        end
        local target = me
        local others = if a.officer then e.gunmen else (if a.at_me then {} else e.officers)
        for _, h in others do
            if valid(h) and not is_dead(h) then
                target = h
                break
            end
        end
        if a.officer and target == me then
            return
        end
        V.native_give(a.ped, a.weapon, { fight = true, target = target, seconds = C.OD_LIFE_S })
    end

    local function finish(me: string, e: any, why: string)
        if e.engaged and #e.gunmen > 0 and alive(e.gunmen) == 0 and dist_between(me, e.gunmen[1]) < 80 then
            add_xp(C.XP.officer_down, "officer down: shooters stopped")
            hint("OFFICER DOWN", "The shooters are down. Secure the scene.", 6)
        else
            hint("OFFICER DOWN", "The shoot-out is over (" .. why .. ").", 5)
        end
        for _, job in e.dress do
            V.shop_dress_cancel(job)
        end
        for _, list in { e.officers, e.gunmen, e.cars } do
            for _, h in list do
                if valid(h) and h ~= vehicle_of(me) then -- you took one of the cars: it stays
                    V.delete_entity(h)
                end
            end
        end
        if to_officerdown() then
            V.cancel_respond(nil)
        end
        log("officerdown: ended (" .. why .. ")")
        V.od = nil
        V.od_timer = roll()
    end

    -- the officer arrived at the marker (V.update_respond)
    function V.od_begin(me: string)
        if V.od == nil then
            local p = V.od_place
            local x, y, z = nil :: number?, nil :: number?, nil :: number?
            if p ~= nil then
                x, y, z = V.street_spot(me, p)
            end
            if x == nil then
                x, y, z = V.unit_spot(me)
            end
            if x == nil or y == nil or z == nil then
                hint("OFFICER DOWN", "The scene is already clear.", 5)
                V.od_timer = roll()
                return
            end
            build(me, x :: number, y :: number, z :: number)
        end
        V.od.go = true
    end

    -- every tick: the timer, then the scene and the fight
    function V.update_officerdown(me: string, dt: number)
        if V.od_want == true then -- the test menu (lib/leonida_patrol_menu.luau) asks for it now
            V.od_want = false
            if not on_duty_now() then
                hint("TEST EVENT", "Go on duty first.", 5)
            elseif V.od ~= nil or V.respond ~= nil or V.scene ~= nil or stop_now() ~= nil then
                hint("TEST EVENT", "Finish the current call or fight first.", 5)
            else
                V.od_timer = nil
                if not dispatch(me) then
                    hint("TEST EVENT", "No place 300 m - 1.5 km from here.", 5)
                end
            end
        end
        local e = V.od
        if e == nil then
            if not on_duty_now() then
                return
            end
            if to_officerdown() then -- on the way: build the scene once its ground is there
                V.od_try = (V.od_try or 0) - dt
                if V.od_try <= 0 and V.place_dist(me, V.respond.place) <= C.OD_BUILD_M then
                    V.od_try = 1
                    local x, y, z = V.street_spot(me, V.respond.place)
                    if x ~= nil and y ~= nil and z ~= nil then
                        build(me, x, y, z)
                    end
                end
                return
            end
            if stop_now() ~= nil or V.event ~= nil or V.scene ~= nil or V.respond ~= nil or V.sp ~= nil then
                return
            end
            V.od_timer = (V.od_timer or roll()) - dt
            if V.od_timer <= 0 then
                V.od_timer = nil
                if not dispatch(me) then
                    V.od_timer = 120
                end
            end
            return
        end
        if not on_duty_now() then
            finish(me, e, "off duty")
            return
        end
        spawn_step(e, dt)
        dress_step(e)
        e.look_t -= dt
        if #e.wants > 0 and e.look_t <= 0 then
            e.look_t = 0.3
            look(me, e)
        end
        local px, py = pos(me)
        local d = if px ~= nil then math.sqrt(((px :: number) - e.x) ^ 2 + ((py :: number) - e.y) ^ 2) else 0
        if not e.engaged then
            if not e.go and not to_officerdown() then
                finish(me, e, "another unit took it")
            elseif e.go or d <= C.OD_ENGAGE_M then
                e.close_t += dt
                if #e.gunmen > 0 and ((#e.queue == 0 and #e.wants == 0) or e.close_t > 3) then
                    engage(e)
                elseif e.close_t > C.OD_FIND_S then
                    finish(me, e, "units did not show up")
                end
            end
            return
        end
        e.t += dt
        arm_step(me, e, dt)
        if not e.all_on_me and #e.officers > 0 and alive(e.officers) == 0 then
            e.all_on_me = true -- the officers are down: the whole gang turns on you
            for _, h in e.gunmen do
                if valid(h) and not is_dead(h) then
                    combat(h, me)
                end
            end
        end
        if e.t > C.OD_LIFE_S then
            finish(me, e, "time")
        elseif alive(e.gunmen) == 0 then
            finish(me, e, "shooters down")
        elseif d > C.OD_FAR_M then
            finish(me, e, "you left the area")
        end
    end
end
