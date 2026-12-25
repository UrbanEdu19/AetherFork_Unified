-- Leonida Patrol: dispatch and officer radio voice clips.
-- Part of leonida_patrol.luau (moved out to stay under the script size
-- limit). The main script calls the returned function once, at the place
-- the code used to stand, with the helpers it needs.

type Record = any

return function(M: any)
    local C: any, V: any = M.C, M.V
    local vise = M.vise or vise -- tools/test_voice.luau passes a mock
    local log = M.log
    local player_ped = M.player_ped
    local pos = M.pos

    -- ---------------------------------------------------------------------------
    -- Dispatch voice: radio clips (Piper voice en_US-lessac-high + ffmpeg radio
    -- effect, made by tools/make_dispatch_voice.py) in leonida_patrol/voice/.
    -- vise.audio.play plays one sound at a time (a new call cuts the old one), so
    -- the clips of a message are queued and started one after another by length.
    -- ---------------------------------------------------------------------------
    C.VOICE_DIR = "leonida_patrol/voice/"
    C.VOICE_GAP_S = 0.06
    -- The officer's own lines ("j_" ids) come from VOICE_DIR/<jason|lucia>/ when that clip is listed here
    -- with its measured length; every other clip stays the one in VOICE_DIR. Never list a guessed length.
    C.VOICE_LEN_CHAR = {
        jason = {
            j_on_duty = 2.29, j_off_duty = 3.44, j_enroute = 3.32, j_stop = 2.59, j_tag = 0.44,
            j_end = 1.62, j_pursuit = 4.49, j_custody = 3.85, j_cmd_hands = 1.65, j_cmd_out = 3.60,
            j_cmd_still = 1.78, j_clear = 3.30, j_place_none = 0.94, j_id_1 = 4.62, j_id_2 = 4.76,
            j_id_3 = 4.92, j_id_4 = 5.21, j_a = 0.44, j_b = 0.62, j_c = 0.43,
            j_d = 1.03, j_e = 0.52, j_f = 0.65, j_g = 0.41, j_h = 1.26,
            j_j = 0.53, j_k = 0.47, j_l = 0.37, j_m = 0.46, j_n = 0.60,
            j_p = 0.35, j_r = 0.63, j_s = 0.55, j_t = 0.43, j_u = 0.70,
            j_v = 0.98, j_w = 1.49, j_x = 0.57, j_y = 0.45, j_z = 0.62,
            j_0 = 1.10, j_1 = 1.16, j_2 = 0.51, j_3 = 1.05, j_4 = 1.14,
            j_5 = 0.86, j_6 = 0.66, j_7 = 1.04, j_8 = 0.86, j_9 = 0.48,
            j_place_ambrosia = 1.02, j_place_balsero = 1.00, j_place_big_pine = 0.85, j_place_buckskin = 1.34, j_place_capri = 0.84,
            j_place_civic = 1.27, j_place_dalton = 1.12, j_place_downtown = 0.93, j_place_draper = 1.12, j_place_gloriana = 1.24,
            j_place_grayson = 0.74, j_place_hamlet = 0.78, j_place_key_lento = 1.02, j_place_la_perle = 0.90, j_place_millport = 0.90,
            j_place_mountainside = 1.19, j_place_ocean_beach = 1.04, j_place_port_gellhorn = 1.16, j_place_ranchers = 0.75, j_place_salton = 0.77,
            j_place_vice_beach = 0.92, j_place_airport = 1.37, j_place_waning_sands = 1.13, j_place_vice_city = 0.96, j_place_vice_dale = 0.89,
            j_place_leonard = 1.09,
        },
        lucia = {
            j_on_duty = 3.49, j_off_duty = 4.93, j_enroute = 4.16, j_stop = 3.14, j_tag = 0.73,
            j_end = 0.70, j_pursuit = 6.37, j_custody = 4.66, j_cmd_hands = 2.23, j_cmd_out = 6.05,
            j_cmd_still = 2.88, j_clear = 4.63, j_place_none = 1.66, j_id_1 = 7.14, j_id_2 = 6.56,
            j_id_3 = 7.36, j_id_4 = 10.20, j_a = 0.57, j_b = 0.68, j_c = 0.52,
            j_d = 0.58, j_e = 0.47, j_f = 1.66, j_g = 0.61, j_h = 0.62,
            j_j = 0.67, j_k = 0.47, j_l = 0.47, j_m = 0.41, j_n = 0.69,
            j_p = 0.43, j_r = 0.55, j_s = 0.54, j_t = 0.66, j_u = 0.78,
            j_v = 0.50, j_w = 0.65, j_x = 0.54, j_y = 0.68, j_z = 0.64,
            j_0 = 0.62, j_1 = 0.53, j_2 = 0.50, j_3 = 0.39, j_4 = 0.46,
            j_5 = 0.48, j_6 = 0.56, j_7 = 0.52, j_8 = 0.37, j_9 = 0.59,
            j_place_ambrosia = 1.00, j_place_balsero = 1.04, j_place_big_pine = 1.13, j_place_buckskin = 1.41, j_place_capri = 1.04,
            j_place_civic = 1.58, j_place_dalton = 1.51, j_place_downtown = 1.38, j_place_draper = 1.37, j_place_gloriana = 1.95,
            j_place_grayson = 0.87, j_place_hamlet = 0.78, j_place_key_lento = 1.32, j_place_la_perle = 1.41, j_place_millport = 1.02,
            j_place_mountainside = 1.70, j_place_ocean_beach = 1.08, j_place_port_gellhorn = 1.78, j_place_ranchers = 0.93, j_place_salton = 0.90,
            j_place_vice_beach = 1.00, j_place_airport = 1.81, j_place_waning_sands = 1.67, j_place_vice_city = 1.02, j_place_vice_dale = 1.28,
            j_place_leonard = 1.23,
        },
    }
    -- character hashes of PLAYER::_GET_PLAYER_CHARACTER_HASH (VISE example protagonist_switcher)
    C.VOICE_CHARS = { [0x072B3FF4] = "jason", [0xD058819F] = "lucia" }
    C.VOICE_PLACE_M = 2500 -- farther than this from every place: "near your position"
    C.VOICE_LEN = {
        -- officer in distress (11-99): panic alarm and the shouted call (tools/make_dispatch_voice.py, ONLY=j_od_)
        j_od_alarm = 1.90, j_od_1 = 2.34, j_od_2 = 3.23, j_od_3 = 3.15, j_od_4 = 2.41, j_od_5 = 3.27,
        intro_1 = 1.98,
        intro_2 = 1.73,
        kind_traffic = 1.49,
        kind_stolen = 2.35,
        kind_dui = 2.80,
        kind_fugitive = 2.47,
        kind_pursuit = 3.65,
        kind_accident = 3.15,
        j_cmd_hands = 1.71, j_cmd_out = 3.39, j_cmd_still = 1.80,
        place_none = 0.95,
        ask_1 = 2.15,
        ask_2 = 2.17,
        accept_1 = 5.69,
        accept_2 = 5.06,
        gone_1 = 4.59,
        gone_2 = 3.66,
        copy_1 = 1.61,
        copy_2 = 1.55,
        on_duty = 2.93,
        off_duty = 3.88,
        plate_clear = 2.26,
        plate_issue = 3.10,
        plate_stolen = 4.80,
        pursuit = 5.44,
        custody = 2.77,
        j_on_duty = 2.45,
        j_off_duty = 3.76,
        j_enroute = 3.26,
        j_stop = 2.78,
        j_tag = 0.21,
        j_end = 0.62,
        j_pursuit = 4.16,
        j_custody = 4.55,
        j_clear = 3.09,
        j_place_none = 0.89,
        j_a = 0.26,
        j_b = 0.44,
        j_c = 0.47,
        j_d = 0.57,
        j_e = 0.40,
        j_f = 0.65,
        j_g = 0.50,
        j_h = 0.44,
        j_j = 0.45,
        j_k = 0.43,
        j_l = 0.26,
        j_m = 0.39,
        j_n = 0.57,
        j_p = 0.30,
        j_r = 0.52,
        j_s = 0.37,
        j_t = 0.48,
        j_u = 0.66,
        j_v = 0.38,
        j_w = 0.37,
        j_x = 0.55,
        j_y = 0.46,
        j_z = 0.36,
        j_0 = 0.52,
        j_1 = 0.28,
        j_2 = 0.18,
        j_3 = 0.35,
        j_4 = 0.32,
        j_5 = 0.24,
        j_6 = 0.30,
        j_7 = 0.43,
        j_8 = 0.19,
        j_9 = 0.43,
        place_ambrosia = 1.25,
        j_place_ambrosia = 0.98,
        place_balsero = 0.96,
        j_place_balsero = 0.87,
        place_big_pine = 1.77,
        j_place_big_pine = 1.04,
        place_buckskin = 1.29,
        j_place_buckskin = 1.24,
        place_capri = 0.75,
        j_place_capri = 0.91,
        place_civic = 1.43,
        j_place_civic = 1.48,
        place_dalton = 1.30,
        j_place_dalton = 1.32,
        place_downtown = 1.03,
        j_place_downtown = 1.01,
        place_draper = 1.28,
        j_place_draper = 1.29,
        place_gloriana = 1.12,
        j_place_gloriana = 1.13,
        place_grayson = 0.84,
        j_place_grayson = 0.95,
        place_hamlet = 0.95,
        j_place_hamlet = 0.81,
        place_key_lento = 1.14,
        j_place_key_lento = 0.90,
        place_la_perle = 1.01,
        j_place_la_perle = 0.91,
        place_millport = 0.80,
        j_place_millport = 0.92,
        place_mountainside = 1.26,
        j_place_mountainside = 1.05,
        place_ocean_beach = 1.12,
        j_place_ocean_beach = 1.18,
        place_port_gellhorn = 1.29,
        j_place_port_gellhorn = 1.26,
        place_ranchers = 1.26,
        j_place_ranchers = 0.83,
        place_salton = 0.84,
        j_place_salton = 0.88,
        place_vice_beach = 1.20,
        j_place_vice_beach = 1.02,
        place_airport = 1.39,
        j_place_airport = 1.39,
        place_waning_sands = 1.27,
        j_place_waning_sands = 1.17,
        place_vice_city = 1.02,
        j_place_vice_city = 1.19,
        place_vice_dale = 0.93,
        j_place_vice_dale = 1.00,
        place_leonard = 1.24,
        j_place_leonard = 1.30,
        id_clear_1 = 4.79,
        id_clear_2 = 3.88,
        id_wanted_1 = 6.40,
        id_wanted_2 = 5.60,
        id_license_1 = 3.81,
        id_clear_3 = 3.56,
        id_clear_4 = 4.16,
        id_wanted_3 = 5.93,
        id_wanted_4 = 5.20,
        id_license_2 = 4.97,
        id_license_3 = 4.19,
        id_license_4 = 4.73,
        j_id_1 = 4.68,
        j_id_2 = 5.48,
        j_id_3 = 4.81,
        j_id_4 = 5.41,
        ch_u1_1 = 3.30,
        ch_u1_2 = 4.64,
        ch_u1_3 = 3.62,
        ch_u1_4 = 4.63,
        ch_u1_5 = 3.62,
        ch_u1_6 = 3.21,
        ch_u1_7 = 3.80,
        ch_u1_8 = 4.13,
        ch_u1_9 = 3.49,
        ch_u1_10 = 5.02,
        ch_dcopy_1 = 2.78,
        ch_u2_1 = 3.44,
        ch_u2_2 = 5.16,
        ch_u2_3 = 3.40,
        ch_u2_4 = 4.41,
        ch_u2_5 = 3.73,
        ch_u2_6 = 3.03,
        ch_u2_7 = 3.94,
        ch_u2_8 = 4.39,
        ch_u2_9 = 3.30,
        ch_u2_10 = 5.00,
        ch_dcopy_2 = 2.61,
        ch_u3_1 = 3.05,
        ch_u3_2 = 4.48,
        ch_u3_3 = 3.60,
        ch_u3_4 = 4.67,
        ch_u3_5 = 3.54,
        ch_u3_6 = 3.22,
        ch_u3_7 = 3.38,
        ch_u3_8 = 3.93,
        ch_u3_9 = 3.46,
        ch_u3_10 = 4.73,
        ch_dcopy_3 = 3.07,
        ch_u4_1 = 3.68,
        ch_u4_2 = 5.33,
        ch_u4_3 = 3.62,
        ch_u4_4 = 4.88,
        ch_u4_5 = 3.81,
        ch_u4_6 = 3.64,
        ch_u4_7 = 4.12,
        ch_u4_8 = 4.40,
        ch_u4_9 = 4.13,
        ch_u4_10 = 5.57,
        ch_dcopy_4 = 3.03,
        ch_u5_1 = 3.46,
        ch_u5_2 = 4.53,
        ch_u5_3 = 3.30,
        ch_u5_4 = 4.31,
        ch_u5_5 = 3.37,
        ch_u5_6 = 3.15,
        ch_u5_7 = 3.45,
        ch_u5_8 = 3.69,
        ch_u5_9 = 3.17,
        ch_u5_10 = 5.38,
        ch_dcopy_5 = 2.78,
        ch_d1 = 3.06,
        ch_d2 = 3.54,
        ch_d3 = 3.63,
    }
    -- area names with points (districts from vise-menu's world POI catalog plus the
    -- impound places); the nearest point names the area
    C.VOICE_PLACES = {
        { "ambrosia", -2677.4, 3248.9 }, { "ambrosia", -2888.3, 4299.7 },
        { "balsero", -2863.7, 780.9 }, { "big_pine", -4700.0, -2460.5 },
        { "buckskin", -4225.3, 923.3 }, { "capri", -4377.8, -1893.2 },
        { "capri", -6477.0, 489.9 }, { "capri", -7095.4, 248.7 },
        { "civic", -1585.4, -167.4 }, { "civic", -2146.2, -776.7 },
        { "dalton", 1771.8, -887.5 }, { "downtown", 36.3, 134.9 },
        { "draper", -7412.7, 5068.4 }, { "gloriana", 672.5, -1838.8 },
        { "grayson", -5766.7, 6596.1 }, { "grayson", -7309.1, 4865.8 },
        { "hamlet", -2237.9, -3328.7 }, { "hamlet", -2678.0, -3583.6 },
        { "key_lento", -2779.9, -6201.7 }, { "la_perle", -637.0, 1944.5 },
        { "millport", -735.4, 6163.7 }, { "mountainside", -3137.5, 6953.7 },
        { "ocean_beach", 1419.7, 1321.0 }, { "port_gellhorn", -1540.5, 1195.4 },
        { "port_gellhorn", -5613.1, 5045.0 }, { "port_gellhorn", -6246.4, 3168.4 },
        { "ranchers", -1448.5, 6525.1 }, { "salton", -1327.8, -423.7 },
        { "vice_beach", 1352.7, 2245.7 }, { "vice_beach", 1344.9, 2573.6 },
        { "vice_beach", 1464.0, 381.6 }, { "airport", -2208.1, 149.9 },
        { "waning_sands", -293.0, 3651.2 }, { "vice_city", -1253.7, -1382.9 },
        { "vice_dale", -743.0, 719.2 }, { "leonard", 146.1, 4096.9 },
    }
    V.voice_enabled = vise.storage.get("dispatch_voice") ~= false
    V.voice_queue = {} :: { string }
    V.voice_wait = 0.0

    -- clip id for the area around a world point
    function V.voice_place(x: number, y: number): string
        local best, best_d = "none", C.VOICE_PLACE_M
        for _, pl in C.VOICE_PLACES do
            local d = math.sqrt((pl[2] - x) ^ 2 + (pl[3] - y) ^ 2)
            if d < best_d then
                best, best_d = pl[1], d
            end
        end
        return "place_" .. best
    end

    -- one of stem_1 .. stem_n (default 2)
    function V.voice_pick(stem: string, n: number?): string
        return stem .. "_" .. tostring(math.random(1, n or 2))
    end

    -- who the player is; anything else (cop body while on duty, native failing) keeps the last one
    V.voice_char = "jason"
    V.voice_char_wait = 0.0

    local function watch_char(dt: number)
        V.voice_char_wait -= dt
        if V.voice_char_wait > 0 then
            return
        end
        V.voice_char_wait = 1.0
        local ok, hash = pcall(vise.native.call, "PLAYER::_GET_PLAYER_CHARACTER_HASH", "i32->u32", 0)
        if not ok then
            V.voice_char_wait = math.huge
            log("dispatch voice: character check off (" .. tostring(hash) .. ")")
            return
        end
        local name = C.VOICE_CHARS[hash]
        if name ~= nil and name ~= V.voice_char then
            V.voice_char = name
            log("dispatch voice: officer is " .. name)
        end
    end

    -- the character's own clip length, nil = use the default clip
    local function own_len(id: string): number?
        local set = C.VOICE_LEN_CHAR[V.voice_char]
        return if set ~= nil then set[id] else nil
    end

    -- replace whatever is being said with these clips (append = after it)
    function V.say(ids_in: { string }, append: boolean?)
        if not V.voice_enabled then
            return
        end
        -- only clips that exist (a new call without its "kind_" clip must not
        -- switch the voice off for the session)
        local ids: { string } = {}
        for _, id in ids_in do
            if C.VOICE_LEN[id] ~= nil then
                table.insert(ids, id)
            end
        end
        if append and #V.voice_queue > 0 then
            for _, id in ids do
                table.insert(V.voice_queue, id)
            end
            return
        end
        if append and V.voice_wait > 0 then
            V.voice_queue = table.clone(ids) -- starts once the current clip is done
            return
        end
        V.voice_queue = table.clone(ids)
        V.voice_wait = 0
    end

    C.PLACE_NAMES = {
        ambrosia = "Ambrosia", balsero = "Balsero", big_pine = "Big Pine", buckskin = "Buckskin Swamp",
        capri = "Capri", civic = "Vice Civic Center", dalton = "Dalton Island", downtown = "Downtown",
        draper = "Draper Island", gloriana = "Gloriana Key", grayson = "Grayson", hamlet = "Hamlet",
        key_lento = "Key Lento", la_perle = "La Perle", millport = "Millport", mountainside = "Mountainside",
        ocean_beach = "Ocean Beach", port_gellhorn = "Port Gellhorn", ranchers = "Ranchers", salton = "Salton",
        vice_beach = "Vice Beach", airport = "Vice City Airport", waning_sands = "Waning Sands",
        vice_city = "Vice City", vice_dale = "Vice-Dale", leonard = "Leonard County",
    }

    -- the area's name around the player, for text
    function V.voice_place_name(): string
        return C.PLACE_NAMES[V.area_of(player_ped())] or "Leonida"
    end

    -- the area id around the player ("none" when far from every named place)
    function V.area_of(me: string?): string
        if me == nil then
            return "none"
        end
        local x, y = pos(me)
        if x == nil or y == nil then
            return "none"
        end
        return string.sub(V.voice_place(x :: number, y :: number), 7) -- strip "place_"
    end

    -- Jason calls the stop in (10-50, area, tag), dispatch answers with the plate
    function V.radio_stop(r: Record)
        local ids = { "j_stop", "j_place_" .. V.area_of(player_ped()), "j_tag" }
        for k = 1, #r.plate do
            local ch = string.lower(string.sub(r.plate, k, k))
            if ch ~= " " then
                table.insert(ids, "j_" .. ch)
            end
        end
        table.insert(ids, "j_end")
        table.insert(ids, V.voice_pick("copy"))
        if r.stolen then
            table.insert(ids, "plate_stolen")
        elseif r.registration ~= "Valid" or r.insurance ~= "Valid" then
            table.insert(ids, "plate_issue")
        else
            table.insert(ids, "plate_clear")
        end
        V.say(ids)
    end

    -- "Ask for ID": the officer calls a wants/warrants check (10-29) in, dispatch answers
    -- by voice (random wording), and the same words appear as text when dispatch speaks.
    V.id_reply = nil :: { wait: number, text: string }?
    function V.radio_id(r: Record)
        if r.wants_run then
            return
        end
        r.wants_run = true
        local reply, text
        if r.warrant then
            reply = V.voice_pick("id_wanted", 4)
            text = "Subject has an active warrant (" .. string.lower(r.warrant_for or "on file") .. "). Use caution."
        elseif r.license ~= "Valid" then
            reply = V.voice_pick("id_license", 4)
            text = "No warrants, but the license is " .. (if r.license == "None" then "not on file" else string.lower(r.license)) .. "."
        else
            reply = V.voice_pick("id_clear", 4)
            text = "Subject is clear. No wants or warrants."
        end
        local ask = V.voice_pick("j_id", 4)
        local wait = 3.0
        if V.voice_enabled and C.VOICE_LEN[ask] ~= nil then
            wait = (own_len(ask) or C.VOICE_LEN[ask]) + C.VOICE_GAP_S + 0.4
            V.say({ ask, reply })
        end
        V.id_reply = { wait = wait, text = text }
        log("radio id: " .. (if r.warrant then "wanted" else "clear/license") .. ", clips " .. ask .. " + " .. reply)
    end

    -- The Rust plugin ("voice" in lp.rs.pong) plays the clips on a worker thread: vise.audio.play stalled the tick
    -- 4-20 ms per clip.
    local rs_voice, rs_ping = false, 0.0
    local events: any = (vise :: any).events
    events.on("lp.rs.pong", function(ready: any)
        if not rs_voice and string.find(tostring(ready), "%f[%w_]voice%f[^%w_]") then
            rs_voice = true
            log("dispatch voice: rust plugin plays the clips")
        end
    end)
    events.on("lp.rs.voice.failed", function(path: any)
        log("dispatch voice: plugin could not play " .. tostring(path))
    end)

    -- every tick
    function V.update_voice(dt: number)
        if not rs_voice then
            rs_ping -= dt
            if rs_ping <= 0 then
                rs_ping = 5.0
                events.emit("lp.rs.ping")
            end
        end
        watch_char(dt)
        local pending = V.id_reply
        if pending ~= nil then
            pending.wait -= dt
            if pending.wait <= 0 then
                V.id_reply = nil
                M.hint("DISPATCH", pending.text, 7)
            end
        end
        if #V.voice_queue == 0 then
            return
        end
        V.voice_wait -= dt
        if V.voice_wait > 0 or not rs_voice then
            return -- queued until the plugin has answered
        end
        local id = table.remove(V.voice_queue, 1)
        local len = own_len(id)
        local own = if len ~= nil then V.voice_char .. "/" else ""
        events.emit("lp.rs.voice.play", C.VOICE_DIR .. own .. id .. ".opus")
        V.voice_wait = (len or C.VOICE_LEN[id] or 1.5) + C.VOICE_GAP_S
    end
end
