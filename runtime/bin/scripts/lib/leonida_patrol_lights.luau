-- Leonida Patrol: emergency lights and siren, light bar kept on while the player is out.
-- Part of leonida_patrol.luau (moved out to stay under the script size
-- limit). The main script calls the returned function once, at the place
-- the code used to stand, with the helpers it needs.

return function(M: any)
    local C: any, V: any = M.C, M.V
    local log = M.log
    local call = M.call
    local valid = M.valid
    local dist_between = M.dist_between
    local vehicle_of = M.vehicle_of
    local is_dead = M.is_dead
    local hint = M.hint
    local pos = M.pos

    -- ---------------------------------------------------------------------------
    -- Emergency lights and siren (separately)
    -- ---------------------------------------------------------------------------

    -- The game ties the siren sound to the light bar: SET_VEHICLE_SIREN turns both
    -- on, SET_VEHICLE_HAS_MUTED_SIRENS silences the sound and keeps the lights.
    -- Signatures as vise-menu 0.3.2 calls them (natives.hpp: Vehicle, bool).
    V.siren_sound = false -- the player's choice, kept across cars
    V.mute_veh = nil -- car whose siren is kept muted (lights only)
    V.mute_timer = 0.0
    -- the game turns the light bar off when the player gets out; keep it on
    -- (siren muted while nobody is inside, the player's choice back on return)
    V.lights_veh = nil -- car whose lights the player switched on
    V.lights_left = false -- player is out of that car
    V.lights_tries = 0
    V.lights_timer = 0.0
    V.lights_out_s = 0.0 -- seconds since the player got out
    C.LIGHTS_KEEP_M = 250

    -- The game darkens the light bar when the driver gets out, and while nobody sits
    -- at the wheel it ignores every switch (2026-12-11: SET_VEHICLE_SIREN "off ->
    -- car says true"; SET_SIREN_WITH_NO_DRIVER and SET_SIREN_BYPASS_MP_DRIVER_CHECK
    -- ran without error and changed nothing, so they are gone). With the patrol
    -- partner in the car, the partner slides behind the wheel and the bar is
    -- restarted with a driver present (off, then on at the next check:
    -- SET_VEHICLE_SIREN is a toggle). Back to the passenger side when the player
    -- comes within C.WHEEL_BACK_M; getting in restarts the bar once more.
    C.WHEEL_BACK_M = 3.5
    V.lights_restart_veh = nil :: string? -- second half of a restart due
    V.wheel_pending = false -- partner just took the wheel: restart at the next check

    function V.partner_in(veh: string): any
        local p: any = V.partner
        if p ~= nil and valid(p.ped) and not is_dead(p.ped) and vehicle_of(p.ped) == veh then
            return p
        end
        return nil
    end

    -- the game stops the engine when the player gets out, and with the engine off the
    -- bar stays dark although IS_VEHICLE_SIREN_ON says true (seen 2026-12-11)
    -- SET_VEHICLE_ENGINE_ON "h,b,b,b->" and SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED
    -- "h,b->" (both verified): the lit car keeps its engine when the player gets out.
    V.engine_kept = nil :: string?
    function V.engine_on(veh: string)
        call("VEHICLE::SET_VEHICLE_ENGINE_ON", "h,b,b,b->", veh, true, true, false)
        log("lights: engine on")
    end

    -- a car from the shop was never started: engine on before its lights (GET_IS_VEHICLE_ENGINE_RUNNING "h->b")
    function V.engine_start(veh: string)
        local ok, runs = call("VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING", "h->b", veh)
        log("lights: engine runs: " .. (if ok then tostring(runs) else "?"))
        if not ok or runs ~= true then
            V.engine_on(veh)
        end
    end

    function V.restart_lights(veh: string, why: string)
        local st = V.bar
        if st ~= nil and st.veh == veh and st.pattern > 0 then
            -- new light bar path (state native): just set the pattern again
            pcall(vise.native.call, "VEHICLE::_SET_EMERGENCY_VEHICLE_SIREN_STATE", "h,i32,i32,i32->", veh, st.pattern, 0, 0)
            log("lights: restart (" .. why .. "), pattern " .. st.pattern)
            return
        end
        call("VEHICLE::_SET_VEHICLE_SPECIAL_LIGHTS", "h,b->", veh, false) -- toggle: off
        local _, now = call("VEHICLE::IS_VEHICLE_SIREN_ON", "h->b", veh)
        V.lights_restart_veh = veh
        log("lights: restart (" .. why .. "), off -> car says " .. tostring(now))
    end

    -- the partner leaves the wheel for a free passenger seat
    function V.partner_off_wheel(p: any, veh: string)
        for _, seat in { 0, 1, 2 } do
            local ok, free = call(C.SEAT_FREE_NATIVE, "h,i32->b", veh, seat)
            if ok and free == true then
                call("PED::SET_PED_INTO_VEHICLE", "h,h,i32->", p.ped, veh, seat)
                p.at_wheel = false
                log("lights: partner back to seat " .. seat)
                return
            end
        end
    end

    -- Alone in the car (no partner): a hidden officer takes the wheel. VISE::_CREATE_PED
    -- ("u64,v3,f32->i32", VISE 0.4.0 cookbook §10) spawns him behind the car; he is found
    -- in the nearby list by model and distance, made a mission entity, invisible and
    -- invincible, seated at -1, and deleted (ENTITY::DELETE_ENTITY) when the player
    -- comes back within C.WHEEL_BACK_M, goes off duty, or the script unloads.
    C.GHOST_MODEL = "0x48FA43A3052A9F80" -- vise-validate: model-hash; s_m_x_kl_policedispatch_00 (Key Lento officer)
    C.GHOST_SPAWN_M = 6 -- player at least this far from the car
    C.GHOST_WAIT_S = 6 -- give up looking for the spawned ped after this
    C.GHOST_TRIES = 3 -- spawns per exit from the car
    V.ghost = nil :: any -- { ped, veh } or { asked, veh, x, y, z, waited }
    V.ghost_tries = 0
    V.ghost_broken = false

    function V.drop_ghost(why: string)
        local g = V.ghost
        if g == nil then
            return
        end
        V.ghost = nil
        if g.ped ~= nil and valid(g.ped) then
            V.keep_driver(g.ped, false)
            local ok, err = V.delete_entity(g.ped)
            log("lights: hidden driver removed (" .. why .. ")" .. (if ok then "" else ": " .. tostring(err)))
        end
    end

    local function ghost_seat(g: any, ped: string)
        g.ped = ped
        call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", ped, true, true)
        call("ENTITY::SET_ENTITY_VISIBLE", "h,b->", ped, false)
        call("ENTITY::SET_ENTITY_INVINCIBLE", "h,b->", ped, true)
        V.keep_driver(ped, true)
        local ok, free = call(C.SEAT_FREE_NATIVE, "h,i32->b", g.veh, -1)
        if ok and free == true then
            call("PED::SET_PED_INTO_VEHICLE", "h,h,i32->", ped, g.veh, -1)
            V.wheel_pending = true -- restart at the next check, the seat change shows a frame later
            log("lights: hidden driver at the wheel to keep the bar on")
        else
            V.drop_ghost("driver seat taken")
        end
    end

    -- every 0.5 s while the player is out of the lit car, alone
    local function update_ghost(me: string, veh: string, d: number)
        local g = V.ghost
        if g ~= nil and g.veh ~= veh then
            V.drop_ghost("other car")
            g = nil
        end
        if g == nil then
            if V.show ~= nil or V.ghost_broken or V.ghost_tries >= C.GHOST_TRIES or V.lights_out_s < 1.0 or d < C.GHOST_SPAWN_M then
                return
            end
            local x, y, z = pos(veh)
            local okf, fx, fy = call("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", veh)
            if x == nil or not okf or type(fx) ~= "number" or type(fy) ~= "number" then
                return
            end
            local sx, sy = (x :: number) - fx * 3.5, (y :: number) - fy * 3.5
            local ok, taken = pcall(V.create_ped,
                C.GHOST_MODEL, sx, sy, z, 0.0)
            if not ok then
                V.ghost_broken = true
                log("lights: hidden driver off for this session: " .. tostring(taken))
                return
            end
            if taken == 1 then
                V.ghost_tries += 1
                V.ghost = { veh = veh, x = sx, y = sy, z = z, waited = 0 }
                log("lights: hidden driver asked for")
            end
            return
        end
        if g.ped ~= nil then
            if not valid(g.ped) or is_dead(g.ped) then
                V.ghost = nil
            elseif d <= C.WHEEL_BACK_M then
                V.drop_ghost("player back at the car") -- make room: the player is about to get in
            elseif V.wheel_pending then
                V.wheel_pending = false
                V.engine_on(veh)
                V.restart_lights(veh, "hidden driver")
            end
            return
        end
        -- spawned: find him in the nearby list
        g.waited += 0.5
        for _, h in V.nearby_peds(me) do
            local ok_m, model = call("ENTITY::GET_ENTITY_MODEL", "h->u64", h)
            if ok_m and type(model) == "string" and model:upper() == C.GHOST_MODEL:upper() and vehicle_of(h) == nil then
                local px, py = pos(h)
                if px ~= nil and ((px :: number) - g.x) ^ 2 + ((py :: number) - g.y) ^ 2 < 16 then
                    ghost_seat(g, h)
                    return
                end
            end
        end
        if g.waited >= C.GHOST_WAIT_S then
            V.ghost = nil
            log("lights: hidden driver not found after " .. C.GHOST_WAIT_S .. " s")
        end
    end

    -- every 0.5 s while on duty
    function V.keep_lights(me: string)
        local veh = V.lights_veh
        if veh == nil then
            V.drop_ghost("lights off")
            return
        end
        if not valid(veh) or dist_between(me, veh) > C.LIGHTS_KEEP_M then
            V.lights_veh = nil
            V.drop_ghost("car left behind")
            return
        end
        if V.lights_restart_veh == veh then
            V.lights_restart_veh = nil
            local ok, on = call("VEHICLE::IS_VEHICLE_SIREN_ON", "h->b", veh)
            if ok and on ~= true then
                call("VEHICLE::_SET_VEHICLE_SPECIAL_LIGHTS", "h,b->", veh, true) -- toggle: on
            end
            local _, now = call("VEHICLE::IS_VEHICLE_SIREN_ON", "h->b", veh)
            log("lights: restart, on -> car says " .. tostring(now))
            return
        end
        if vehicle_of(me) == veh then
            V.drop_ghost("player in the car")
            if V.engine_kept ~= veh then
                V.engine_kept = veh
                call("VEHICLE::SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED", "h,b->", veh, true)
                log("lights: engine kept on when the player gets out")
            end
            if V.lights_left then
                V.lights_left = false
                V.ghost_tries = 0
                local ok, on = call("VEHICLE::IS_VEHICLE_SIREN_ON", "h->b", veh)
                if ok and on == true then
                    if V.bar == nil or V.bar.veh ~= veh then
                        call("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", "h,b->", veh, not V.siren_sound)
                        V.mute_veh = if V.siren_sound then nil else veh
                    end
                    V.restart_lights(veh, "back in") -- the bar went dark when the driver left
                else
                    V.lights_veh = nil -- the player switched them off on the way in
                end
            end
            return
        end
        if not V.lights_left then
            V.lights_left, V.lights_out_s = true, 0.0
            log("lights: player out of the lit car")
        end
        V.lights_out_s += 0.5
        if V.bar == nil or V.bar.veh ~= veh then
            call("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", "h,b->", veh, true)
        end
        local p = V.partner_in(veh)
        local d = dist_between(me, veh)
        if p == nil then
            -- test 2026-12-19: with the state light bar no hidden driver, only the engine stays on and the pattern is
            -- sent again after the exit (the game may darken the bar late). The old siren toggle still needs the driver.
            if V.bar ~= nil and V.bar.veh == veh and V.bar.pattern > 0 then
                if V.lights_out_s == 1.0 or V.lights_out_s == 3.0 then
                    V.engine_on(veh)
                    V.restart_lights(veh, "no driver")
                end
                return
            end
            update_ghost(me, veh, d)
            return
        end
        V.drop_ghost("partner in the car")
        if p.at_wheel then
            if V.wheel_pending then
                V.wheel_pending = false
                V.engine_on(veh)
                V.restart_lights(veh, "partner at the wheel")
            elseif d <= C.WHEEL_BACK_M then
                V.partner_off_wheel(p, veh) -- make room: the player is about to get in
            end
            return
        end
        if V.show == nil and V.lights_out_s >= 1.0 and d > C.WHEEL_BACK_M + 1 then
            local ok, free = call(C.SEAT_FREE_NATIVE, "h,i32->b", veh, -1)
            if ok and free == true then
                call("PED::SET_PED_INTO_VEHICLE", "h,h,i32->", p.ped, veh, -1)
                p.at_wheel = true
                V.wheel_pending = true -- the seat change shows a frame later
                log("lights: partner takes the wheel to keep the bar on")
            end
        end
    end

    -- ---------------------------------------------------------------------------
    -- Light bar and siren: ONE state (V.bar), three keys.
    --   Q          lights on / off                              (V.want_lights)
    --   Shift+Q    next light pattern                           (V.want_pattern)
    --   Alt tap    siren sound on / off, only with lights on    (V.want_siren)
    --   pad: RB + D-pad Up = Q, RB + D-pad Down = Alt; L3 (the game's own button) once = Q, twice = lights + siren.
    -- A key only changes V.bar and sets the car to it. V.update_bar then looks at the car twice a second: when the game
    -- darkened the bar (or lit it) against the state, the car is set to the state again (3 tries, then it gives up until
    -- the car agrees once). The natives and their order are the ones confirmed in game (2026-12-14 .. 12-20):
    -- _SET_EMERGENCY_VEHICLE_SIREN_STATE (pattern 0..5), SET_VEHICLE_HAS_MUTED_SIRENS (sound), the siren sound needs the
    -- flag switch (_SET_VEHICLE_SPECIAL_LIGHTS) and the pattern 0.3 s later.
    -- ---------------------------------------------------------------------------
    C.DOUBLE_TAP_S = 0.35
    C.BAR_CHECK_S = 0.5 -- how often the car is compared with the state
    C.BAR_SETTLE_S = 1.5 -- after we set the car, it has this long to show it
    C.BAR_FIX_MAX = 3
    V.l3_taps = 0
    V.l3_timer = 0.0
    V.bar = nil :: any -- { veh, pattern 0..5, sound, set_t, fixes }
    V.pattern_pref = nil :: number?
    V.siren_job = nil :: any -- { car, t, i }
    V.pattern_later = nil :: any -- { car, pattern, t }
    local bar_t = 0.0 -- own clock
    local check_t = 0.0
    local SIREN_STEPS = { { 0.0, "flag_on" }, { 0.3, "pattern" }, { 0.9, "read" }, { 0.95, "done" } }

    -- our state for this car; a car we have not touched takes over what it shows
    local function state_of(car: string): any
        local st = V.bar
        if st == nil or st.veh ~= car then
            local ok, lit = call("VEHICLE::IS_VEHICLE_SIREN_ON", "h->b", car)
            st = { veh = car, pattern = if ok and lit == true then (V.pattern_pref or 1) else 0, sound = false, set_t = -10.0, fixes = 0 }
            V.bar = st
        end
        return st
    end

    local function put_state(car: string, pattern: number): boolean
        local ok, err = pcall(M.state_native or vise.native.call, "VEHICLE::_SET_EMERGENCY_VEHICLE_SIREN_STATE", "h,i32,i32,i32->", car, pattern, 0, 0)
        if not ok then
            log("bar: siren state native failed: " .. tostring(err))
        end
        return ok
    end

    -- set the car to the state (lights and muted siren; the siren sound itself is start_siren)
    local function apply(car: string, st: any): boolean
        if st.pattern > 0 then
            V.pattern_pref = st.pattern
            V.engine_start(car)
        end
        if not put_state(car, st.pattern) then
            hint("PATROL", "Light bar failed (see log).", 3)
            return false
        end
        if st.pattern == 0 then
            call("VEHICLE::_SET_VEHICLE_SPECIAL_LIGHTS", "h,b->", car, false)
        else
            call("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", "h,b->", car, not st.sound)
            V.learn_car(car) -- a car with a light bar is a police car
        end
        V.siren_sound, V.mute_veh = st.sound, nil
        V.lights_veh = if st.pattern > 0 then car else nil
        V.lights_left, V.lights_tries = false, 0
        st.set_t = bar_t
        return true
    end

    local function start_siren(car: string)
        V.siren_job = { car = car, t = 0.0, i = 1 }
        V.engine_start(car)
    end

    local function bar_car(me: string): string?
        local car = vehicle_of(me)
        if car == nil then
            hint("PATROL", "Get in a police car first.", 3)
        end
        return car
    end

    local function say(st: any)
        log(string.format("bar: pattern=%d sound=%s", st.pattern, tostring(st.sound)))
        hint("PATROL", if st.pattern == 0 then "Lights off." elseif st.sound then string.format("Lights (pattern %d) and siren on.", st.pattern)
            else string.format("Lights on (pattern %d), siren off.", st.pattern), 2)
    end

    local function lights_key(me: string)
        local car = bar_car(me)
        if car == nil then
            return
        end
        local st = state_of(car)
        V.siren_job, V.pattern_later = nil, nil -- a pending step must not undo this press
        if st.pattern > 0 then
            st.pattern, st.sound = 0, false
        else
            st.pattern = V.pattern_pref or 1
        end
        if apply(car, st) then
            say(st)
        end
    end

    local function pattern_key(me: string)
        local car = bar_car(me)
        if car == nil then
            return
        end
        local st = state_of(car)
        if st.pattern == 0 then
            lights_key(me) -- bar off: lights on with the last pattern
            return
        end
        st.pattern = st.pattern % 5 + 1
        V.pattern_pref = st.pattern
        V.siren_job = nil
        -- a running bar goes dark when its pattern is changed in place: off now, the new pattern a moment later
        if put_state(car, 0) then
            V.pattern_later = { car = car, pattern = st.pattern, t = 0.25 }
            st.set_t = bar_t
            log("bar: pattern " .. st.pattern)
            hint("PATROL", string.format("Light pattern %d.", st.pattern), 2)
        end
    end

    local function siren_key(me: string)
        local car = bar_car(me)
        if car == nil or V.siren_job ~= nil then
            return
        end
        local st = state_of(car)
        if st.sound then
            -- siren off: muted, the bar stays (re-muted each second by update_bar)
            call("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", "h,b->", car, true)
            st.sound, V.siren_sound = false, false
            V.mute_veh, V.mute_timer = car, 1.0
            hint("PATROL", "Siren off.", 2)
        elseif st.pattern == 0 then
            hint("PATROL", "Lights first, then the siren.", 2) -- Alt never switches the light bar (user, 2026-12-19)
        else
            start_siren(car)
        end
    end

    -- every tick, with the player ped
    function V.update_bar(me: string, step: number)
        bar_t += step
        if V.want_lights then
            V.want_lights = false
            lights_key(me)
        end
        if V.want_pattern then
            V.want_pattern = false
            pattern_key(me)
        end
        if V.want_siren then
            V.want_siren = false
            siren_key(me)
        end
        -- L3: wait out the window even after two presses, the game flips its own bar on each press
        if V.l3_taps > 0 then
            V.l3_timer -= step
            if V.l3_timer <= 0 then
                local taps = V.l3_taps
                V.l3_taps = 0
                local car = vehicle_of(me)
                if car ~= nil and V.is_police_car(car) then
                    if taps == 1 then
                        lights_key(me)
                    else
                        if state_of(car).pattern == 0 then
                            lights_key(me)
                        end
                        siren_key(me)
                    end
                end
            end
        end
        -- lights only: keep the siren muted (re-applied each second)
        if V.mute_veh ~= nil then
            V.mute_timer -= step
            if V.mute_timer <= 0 then
                V.mute_timer = 1.0
                if valid(V.mute_veh) then
                    call("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", "h,b->", V.mute_veh, true)
                else
                    V.mute_veh = nil
                end
            end
        end
        -- siren sound: flag switch, then the pattern (confirmed in game 2026-12-19)
        local jb = V.siren_job
        if jb ~= nil then
            jb.t += step
            local sj = SIREN_STEPS[jb.i]
            if sj ~= nil and jb.t >= sj[1] then
                jb.i += 1
                local car, st = jb.car, V.bar
                if not valid(car) or st == nil or st.veh ~= car then
                    V.siren_job = nil
                elseif sj[2] == "flag_on" then
                    call("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", "h,b->", car, false)
                    call("VEHICLE::_SET_VEHICLE_SPECIAL_LIGHTS", "h,b->", car, true) -- siren flag on (1B9107B9A2DDFF65, VISE name is wrong)
                elseif sj[2] == "pattern" then
                    put_state(car, st.pattern)
                    st.sound, st.set_t = true, bar_t
                    V.lights_veh, V.mute_veh, V.siren_sound = car, nil, true
                    V.lights_left, V.lights_tries = false, 0
                    hint("PATROL", "Siren on.", 2)
                elseif sj[2] == "read" then
                    local _, rl = call("VEHICLE::IS_VEHICLE_SIREN_ON", "h->b", car)
                    local _, ra = call("VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON", "h->b", car)
                    log("bar: siren job, car says lights=" .. tostring(rl) .. " sound=" .. tostring(ra))
                else
                    V.siren_job = nil
                end
            end
        end
        local pl = V.pattern_later
        if pl ~= nil then
            pl.t -= step
            if pl.t <= 0 then
                V.pattern_later = nil
                local st = V.bar
                if valid(pl.car) and st ~= nil and st.veh == pl.car and st.pattern == pl.pattern then
                    put_state(pl.car, pl.pattern)
                    st.set_t = bar_t
                end
            end
        end
        -- the car against the state (the game may darken the bar on its own, e.g. on Shift or its own light button)
        check_t += step
        if check_t >= C.BAR_CHECK_S then
            check_t = 0.0
            local car, st = vehicle_of(me), V.bar
            if car ~= nil and st ~= nil and st.veh == car and V.siren_job == nil and V.pattern_later == nil and V.l3_taps == 0
                and bar_t - st.set_t >= C.BAR_SETTLE_S then
                local ok, lit = call("VEHICLE::IS_VEHICLE_SIREN_ON", "h->b", car)
                if ok then
                    if (lit == true) == (st.pattern > 0) then
                        st.fixes = 0
                    elseif st.fixes < C.BAR_FIX_MAX then
                        st.fixes += 1
                        log(string.format("bar: car says lights=%s, state is pattern %d: set again (%d)", tostring(lit), st.pattern, st.fixes))
                        if st.pattern > 0 and st.sound then
                            start_siren(car)
                        else
                            apply(car, st)
                        end
                    end
                end
            end
        end
    end
end
