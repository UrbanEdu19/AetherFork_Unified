-- Leonida Patrol: the F4 page "Leonida Patrol: Places": saved positions and teleport to a station.
-- "Save my position" writes x, y, z and the heading to storage "saved_places" and to the log ("position:"), so that a
-- place can be used in the mod later.
-- One menu entry per station you marked (the built-in one too). menu_bridge cannot remove entries, so the slots
-- stay and an unused one reads "(no station)". Entries are added a couple per call (every one costs VM steps).
-- The jump itself runs on the tick: coordinates of the station, the car if you sit in one, a short freeze while
-- the game loads the ground (collision request) so nobody falls through the map.

return function(M: any)
    local C: any, V: any = M.C, M.V
    local log, hint, call, valid, pos = M.log, M.hint, M.call, M.valid, M.pos
    local vehicle_of = M.vehicle_of

    C.TP_FREEZE_S = 2.5 -- hold still this long at the target while the ground loads
    C.TP_LIFT_M = 0.6 -- arrive a little above the station's z

    C.PLACES_MAX = 100

    V.place_want = nil :: string? -- "save" / "drop": F4 buttons, done on the tick
    function V.update_places(me: string)
        local want = V.place_want
        if want == nil then
            return
        end
        V.place_want = nil
        local list: any = vise.storage.get("saved_places")
        if type(list) ~= "table" then
            list = {}
        end
        local last = list[#list]
        if want == "drop" then
            if last == nil then
                hint("POSITION", "No position is saved.", 4)
                return
            end
            table.remove(list, #list)
            vise.storage.set("saved_places", list)
            log("position: " .. tostring(last.n) .. " deleted")
            hint("POSITION", string.format("Position %d deleted.", last.n), 4)
            return
        end
        if #list >= C.PLACES_MAX then
            hint("POSITION", "The list is full. Delete the last position first.", 5)
            return
        end
        local car = vehicle_of(me)
        local ent = car or me
        local x, y, z = pos(ent)
        local ok, fx, fy = call("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", ent)
        if x == nil or not ok or type(fx) ~= "number" or type(fy) ~= "number" then
            hint("POSITION", "Your position could not be read. Try again.", 4)
            return
        end
        local h = math.atan2(-fx, fy) -- radians, as the spawn natives want it
        local n = if last ~= nil then last.n + 1 else 1
        local area = C.PLACE_NAMES[V.area_of(me)] or "Leonida"
        table.insert(list, { n = n, x = x, y = y, z = z, h = h, area = area, car = car ~= nil })
        vise.storage.set("saved_places", list)
        log(string.format("position: %d = { x = %.2f, y = %.2f, z = %.2f, h = %.3f } %s%s", n, x :: number, y :: number, z :: number, h,
            area, if car ~= nil then ", in a car" else ", on foot"))
        hint("POSITION", string.format("Position %d saved: %.1f, %.1f, %.1f (%s)", n, x :: number, y :: number, z :: number, area), 8)
    end

    V.tp_want = nil :: number?
    V.tp_page = nil :: any
    V.tp_slots = 0
    V.tp_labels = {} :: { [number]: string }
    V.tp_accum = 0.0

    local function label_for(i: number): string
        local list = M.get_stations()
        local s = list[i]
        if s == nil then
            return "Teleport: (no station)"
        end
        return "Teleport: " .. M.station_name(s)
    end

    -- keeps the menu page in step with the station list; called from the tick once the main page exists
    function V.tp_sync(dt: number)
        V.tp_accum += dt
        if V.tp_accum < 0.5 then
            return
        end
        V.tp_accum = 0.0
        if V.tp_page == nil then
            V.tp_page = V.places_page -- made by the menu module
            return
        end
        local n = #M.get_stations()
        local added = 0
        while V.tp_slots < n and added < 2 do
            V.tp_slots += 1
            local i = V.tp_slots
            local text = label_for(i)
            V.tp_labels[i] = text
            V.tp_page:add_action("tp_" .. tostring(i), text, "Jumps to this station, with your car if you sit in one.", function()
                V.tp_want = i -- done in the tick (menu_bridge swallows errors in callbacks)
                log("teleport: menu click, slot " .. tostring(i))
            end)
            added += 1
        end
        if added > 0 then
            return
        end
        for i = 1, V.tp_slots do
            local text = label_for(i)
            if V.tp_labels[i] ~= text then
                V.tp_labels[i] = text
                V.tp_page:set_label("tp_" .. tostring(i), text)
                return -- one change per call
            end
        end
    end

    -- The Rust plugin (plugins/leonida_rs.asi) does the jump. This module also says once when it does not answer.
    local rs_ready, rs_ping, rs_waited = false, 0.0, 0.0
    local rs_job: any = nil
    -- the pong carries the names of the plugin's ready modules
    vise.events.on("lp.rs.pong", function(ready: any)
        if not rs_ready and string.find(tostring(ready), "%f[%w_]teleport%f[^%w_]") then
            rs_ready = true
            log("teleport: rust plugin ready")
        end
    end)

    -- Hamlet PD gate remote (leonida_rs gate.rs): the hint stays on screen as long as the player is at the gate
    local gate_toast: any = nil
    local function gate_hint(me: string)
        local x, y = pos(me)
        if x == nil or y == nil then
            return
        end
        local dx, dy = x + 2684.6, y + 3561.5
        if M.on_duty() and dx * dx + dy * dy < 30 * 30 then
            if gate_toast == nil and rs_ready then
                gate_toast = hint("HAMLET PD GATE", "You have the remote for this gate.", 1e9,
                    { key = "gate", label = "Open / close gate" })
            end
        elseif gate_toast ~= nil then
            gate_toast.expires = 0
            gate_toast = nil
        end
    end

    function V.update_teleport(me: string, dt: number)
        gate_hint(me)
        if not rs_ready then
            rs_waited += dt
            if rs_waited >= 15 and rs_waited - dt < 15 then
                log("rust plugin not answering: plugins\\leonida_rs.asi is missing or was not loaded")
                hint("LEONIDA PATROL", "leonida_rs.asi is not loaded. Reinstall the mod and restart the game.", 10)
            end
            rs_ping -= dt
            if rs_ping <= 0 then
                rs_ping = 5.0
                vise.events.emit("lp.rs.ping")
            end
        end
        if V.gate_want and rs_ready then
            V.gate_want = nil
            vise.events.emit("lp.rs.gate", V.hex(me))
        end
        if V.gate_toggle then
            V.gate_toggle = nil
            if rs_ready then vise.events.emit("lp.rs.gate.toggle", V.hex(me)) end
        end
        if rs_job ~= nil then
            rs_job.t += dt
            if not valid(rs_job.ent) then
                vise.events.emit("lp.rs.tp.cancel")
                rs_job = nil
            elseif rs_job.t >= C.TP_FREEZE_S then
                rs_job = nil
            end
            return
        end
        local want = V.tp_want
        if want == nil then
            return
        end
        V.tp_want = nil
        log("teleport: handling slot " .. tostring(want) .. ", stations " .. tostring(#M.get_stations()))
        local s = M.get_stations()[want]
        if s == nil then
            log("teleport: no station in slot " .. tostring(want))
            return
        end
        local ent = vehicle_of(me) or me
        local x, y, z = s.x, s.y, s.z + C.TP_LIFT_M
        if not rs_ready then
            hint("TELEPORT", "Needs leonida_rs.asi, which is not loaded.", 4)
            return
        end
        vise.events.emit("lp.rs.tp", string.format("%s %.2f %.2f %.2f %d", V.hex(ent), x, y, z, math.floor(C.TP_FREEZE_S * 1000)))
        rs_job = { ent = ent, t = 0.0 }
        log("teleport: to " .. M.station_name(s))

    end
end
