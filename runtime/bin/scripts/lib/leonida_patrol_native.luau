-- Leonida Patrol: bridge to our own native plugin (plugins/leonida_native.asi, source in Modding/LeonidaNative).
-- Luau cannot give weapons itself (the async give native needs a script task token). The plugin does it:
-- we write a command into our own storage (key "native_cmd", file scripts/.data/leonida_patrol.json) and the
-- plugin picks it up within ~100 ms. The result is read from game state (HAS_PED_GOT_WEAPON), so the mod
-- works the same when the plugin is missing: the job just times out with a log line.
-- Untested in game (2026-12-11). Log prefix: "native:".

return function(M: any)
    local C: any, V: any = M.C, M.V
    local log, call, valid, pos, dist_between = M.log, M.call, M.valid, M.pos, M.dist_between
    local is_cop_quiet = M.is_cop_quiet
    local hint = M.hint

    -- Verified weapon keys (vise-menu kCuratedWeaponKits, 1.0.2.1).
    C.NATIVE_WEAPONS = {
        pistol = { key = 0x5875B5DC, name = "Klose K17", ammo = 120 },
        smg = { key = 0x9B877501, name = "Vom Feuer VF5", ammo = 250 },
        shotgun = { key = 0x2E40179C, name = "Girardi AZ1200", ammo = 80 },
        knife = { key = 0x4969611C, name = "Combat Knife", ammo = 1 },
        -- Research Library keys (Kerosene + ViceHook lists), untested in game. The Duke 556 is the game's M4.
        rifle = { key = 0x298D4E30, name = "Duke 556", ammo = 240 },
        baton = { key = 0x304358ED, name = "Baton", ammo = 1 },
        -- the script give refuses it for Jason and Lucia: it goes through the inventory (plugin 0.4.17)
        taser = { key = 0xF591E1D5, name = "Coil Shocker", ammo = 20, via = "inv" },
    }
    C.NATIVE_GIVE_TIMEOUT_S = 8

    V.native_seq = tonumber(vise.storage.get("native_seq")) or 0
    V.native_jobs = {} :: { any }
    V.native_test_want = false
    V.native_ping_want = false
    V.native_fight_want = false
    V.native_fights = {} :: { any }
    C.NATIVE_FIGHT_S = 5.0

    -- HAS_PED_GOT_WEAPON alone misses some weapons. vise-menu accepts either one,
    -- so do we (2026-12-12).
    local function owns_weapon(ped: string, key: number): boolean
        local ok, has = call("WEAPON::HAS_PED_GOT_WEAPON", "h,u32,i32,b->b", ped, key, 0, false)
        if ok and has == true then
            return true
        end
        local okc, carry = call("WEAPON::IS_PED_CARRYING_WEAPON", "h,u32->b", ped, key)
        return okc and carry == true
    end

    local function send(cmd: any)
        V.native_seq += 1
        cmd.seq = V.native_seq
        vise.storage.set("native_seq", V.native_seq)
        vise.storage.set("native_cmd", cmd)
    end
    V.send_native = send -- the measurement log writes through the plugin (see leonida_patrol_measure.luau)

    -- VISE::_CREATE_PED; when it says 0 (VISE 0.8.0 does not find its task token) the plugin spawns instead.
    -- Same answer as VISE: 1 = asked for. The ped is found by its model, as before.
    V.spawn_seq = tonumber(vise.storage.get("native_spawn_seq")) or 0
    function V.create_ped(model: string, x: number, y: number, z: number, heading: number): number
        local taken = vise.native.call("VISE::_CREATE_PED", "u64,v3,f32->i32", model, x, y, z, heading)
        if taken ~= 0 or type(model) ~= "string" then
            return taken
        end
        call("STREAMING::REQUEST_MODEL", "u64->", model)
        V.spawn_seq += 1
        vise.storage.set("native_spawn_seq", V.spawn_seq)
        vise.storage.set("native_spawn" .. (V.spawn_seq % 4),
            { seq = V.spawn_seq, model = model, x = x, y = y, z = z, h = heading })
        log("native: VISE gave 0, ped asked from the plugin (spawn " .. V.spawn_seq .. ")")
        return 1
    end

    -- Ask the plugin to put a weapon into a ped's inventory. Returns false if there is nothing to do.
    -- opts (all optional): fight = true -> the ped attacks `target` (default: the officer) for C.NATIVE_FIGHT_S seconds
    -- fit: "swap" (default) throws out what is in the weapon's carry class, "keep" only takes a free place.
    -- once armed; target = ped handle; on_done = function(has) called once the weapon is there (or the wait ran out).
    -- timeout = seconds to wait (default C.NATIVE_GIVE_TIMEOUT_S); with it the weapon is not taken in hand blindly.
    function V.native_give(ped: string, id: string, opts: any?): boolean
        opts = opts or {}
        local w = C.NATIVE_WEAPONS[id]
        if w == nil or not valid(ped) then
            return false
        end
        if owns_weapon(ped, w.key) then
            log("native: ped already has " .. w.name)
            table.insert(V.native_jobs, { ped = ped, id = id, t = 0.0, fight = opts.fight == true, target = opts.target, on_done = opts.on_done, seconds = opts.seconds, timeout = opts.timeout })
            return true
        end
        local via = if V.story_ped == nil then w.via else nil -- an officer body takes the normal give
        send({ op = "give", ped = M.hex(ped), item = string.format("%08X", w.key), fit = opts.fit or "swap", via = via,
            qty = if via ~= nil then w.ammo else nil })
        table.insert(V.native_jobs, { ped = ped, id = id, t = 0.0, fight = opts.fight == true, target = opts.target, on_done = opts.on_done, seconds = opts.seconds, timeout = opts.timeout })
        log("native: give " .. w.name .. " requested (seq " .. tostring(V.native_seq) .. ")")
        return true
    end

    -- A plain inventory item (same give as the weapons); takes a free place only.
    -- qty: counted items (consumables) only, plugin 0.4.16
    function V.native_item(ped: string, item: number, qty: number?)
        send({ op = "give", ped = M.hex(ped), item = string.format("%08X", item), fit = "keep", qty = qty })
        log(string.format("native: give item %08X requested (seq %d)", item, V.native_seq))
    end

    -- Any native by hash through the plugin (op "call", plugin 0.3.0). args = "h:<32 hex> i:-1 u:7 f:1.5 b:1 q:<hex>",
    -- no pointer arguments. The return value only appears in the log ("leonida_native: call seq N ... ret 0x...").
    function V.native_call(hash: string, args: string)
        send({ op = "call", hash = hash, args = args })
        log("native: call " .. hash .. " " .. args .. " (seq " .. tostring(V.native_seq) .. ")")
    end

    -- The uniform on the player's own body: dst = a copy of the player as they are now, own = their own clothes (says what
    -- is body), src = a copy of an officer (the clothes). Item lists: .data/leonida_native_uniform_list.txt.
    function V.native_uniform(own: number, dst: number, src: number, pieces: string?)
        send({ op = "uniform", own = own, dst = dst, src = src, pieces = pieces or "" })
        log(string.format("native: uniform own %d, officer %d -> %d (seq %d)", own, src, dst, V.native_seq))
    end

    function V.native_ping()
        send({ op = "ping" })
        V.native_call_test_t = 0.6 -- then one harmless call: GET_ENTITY_HEALTH of the player (the log shows 'call ... ret')
        log("native: ping sent (seq " .. tostring(V.native_seq) .. "), look for 'leonida_native: ping' in the log")
    end

    local function arm(ped: string, w: any)
        -- ammo to the maximum, then take the weapon in hand (same steps vise-menu does after a give)
        local okt, ammo_type = call("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", "h,u32->u32", ped, w.key)
        if okt and type(ammo_type) == "number" and ammo_type ~= 0 then
            call("WEAPON::SET_PED_AMMO_BY_TYPE", "h,u32,i32,u32->", ped, ammo_type, w.ammo, 0)
        end
        call("WEAPON::SET_CURRENT_PED_WEAPON", "h,u32,b,i32,b,b,i32->", ped, w.key, true, 0, false, false, 4)
    end

    V.native_arm = function(ped: string, id: string)
        arm(ped, C.NATIVE_WEAPONS[id])
    end
    function V.native_has(ped: string, id: string): boolean
        return owns_weapon(ped, C.NATIVE_WEAPONS[id].key)
    end

    -- Experiment (user approved 2026-12-12): the armed ped attacks the officer for a few seconds.
    -- TASK_COMBAT_PED signature is unverified; V.ai switches group "combat" off on an error.
    -- true while this ped has a fight task from us (other code must not give it new orders: the partner's follow/cover
    -- tasks overwrote the combat task, 2026-12-12: in_combat=false after 2 s, the partner only drew the gun)
    function V.native_fighting(ped: string): boolean
        for _, f in V.native_fights do
            if f.ped == ped then
                return true
            end
        end
        return false
    end

    local function start_fight(j: any, me: string, has: boolean)
        if j.on_done ~= nil then
            pcall(j.on_done, has)
        end
        if not j.fight then
            return
        end
        -- one fight task per ped: a second click only restarts the timer
        for _, f in V.native_fights do
            if f.ped == j.ped then
                f.t = 0.0
                log("native: fight already running for this ped")
                return
            end
        end
        local target = j.target or me
        if not valid(target) then
            log("native: fight target is gone")
            return
        end
        local ok = V.ai("combat", "TASK::TASK_COMBAT_PED", "h,h,u32,i32,i32,i32->", j.ped, target, 0, 16, 6000, 0)
        log("native: fight task " .. (ok and "started" or "FAILED (group combat now off)"))
        if ok then
            table.insert(V.native_fights, { ped = j.ped, target = target, t = 0.0, logged = false, dur = j.seconds })
        end
    end

    -- Controls off while a locker panel is open (not the pause menu). Action hashes as in ui_kit_game's BLOCK list, plus
    -- walking. PAD::DISABLE_CONTROL_ACTION lasts one tick: call it every tick.
    C.LOCKER_BLOCK = {
        0x4D8FB4C1, 0xFDA83190, 0x8FD015D8, 0xD27782E3, 0x7065027D, 0xB4E465B5, -- move
        0xD9D0E1C0, 0x8FFC75D6, 0xDB096B85, 0xDE794E3E, 0x06052D11, -- jump, sprint, duck, cover, dive
        0x07CE1E61, 0xF84FA74F, 0xB2F377E8, 0xE30CD707, -- attack, aim, melee, reload
        0xAC4BD4F1, 0x9469BE68, 0xD0842EDF, 0xF78D7337, -- weapon wheel, draw, next, previous
        0xCEFD9220, 0xB73BCA77, 0xF19BE385, 0x7DCA9C75, 0x4CF871D0, 0x972F8D1E, -- enter, context, talk, phone, character
        0x7F8D09B8, 0x9959A6F0, -- camera
    }
    -- On duty: the character wheel is blocked. Holding D-pad Right / Down (Lucia / Jason) is NOT stopped by this: the
    -- control scan (2026-12-21) found only TALK/CONTEXT/DETONATE/WEAPON_SPECIAL_TWO/FRONTEND_* on right and DROP_WEAPON/
    -- SNIPER_ZOOM_OUT_SECONDARY/FRONTEND_DOWN on down, and blocking all of them changed nothing.
    C.DUTY_BLOCK = { 0x972F8D1E }
    function V.block_duty()
        for _, h in C.DUTY_BLOCK do
            call("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 0, h, false)
        end
    end

    -- Diagnosis (test tools switch "Control scan"): each time the set of pressed actions changes the log lists which
    -- game actions of the table below are pressed (PAD::IS_CONTROL_PRESSED i32,u32->b, verified-high in the Library).
    -- Names are joaat of GTA V style INPUT_* names; no hit = the game uses a name that is not in the list.
    C.CTL_NAMES = {
        { 0x406ADFAE, "ACCURATE_AIM" },
        { 0x3BF3DCBE, "ACTION" },
        { 0xF84FA74F, "AIM" },
        { 0xA4F1006B, "ARREST" },
        { 0x07CE1E61, "ATTACK" },
        { 0x0283C582, "ATTACK2" },
        { 0x593DB489, "CELLPHONE_CAMERA_DOF" },
        { 0xD7E274E7, "CELLPHONE_CAMERA_EXPRESSION" },
        { 0x5AC1805E, "CELLPHONE_CAMERA_FOCUS_LOCK" },
        { 0xE18CC57A, "CELLPHONE_CAMERA_GRID" },
        { 0x6A440BFE, "CELLPHONE_CAMERA_SELFIE" },
        { 0xDD833287, "CELLPHONE_CANCEL" },
        { 0x82196002, "CELLPHONE_DOWN" },
        { 0xBE354011, "CELLPHONE_EXTRA_OPTION" },
        { 0x3ABBE990, "CELLPHONE_LEFT" },
        { 0xD2C28BB4, "CELLPHONE_OPTION" },
        { 0xD25EFDCD, "CELLPHONE_RIGHT" },
        { 0x47CD0F3B, "CELLPHONE_SCROLL_BACKWARD" },
        { 0xCB4E1798, "CELLPHONE_SCROLL_FORWARD" },
        { 0xDC264018, "CELLPHONE_SELECT" },
        { 0xD2EE3B1E, "CELLPHONE_UP" },
        { 0x602C900E, "CHANGE_CHARACTER" },
        { 0x6A793686, "CHARACTER_SWAP" },
        { 0x7444A036, "CHARACTER_SWITCH" },
        { 0x972F8D1E, "CHARACTER_WHEEL" },
        { 0x7A9093DE, "CINEMATIC_SLOWMO" },
        { 0xAF564CC9, "COMPANION_SWITCH" },
        { 0xB73BCA77, "CONTEXT" },
        { 0xF19BE385, "CONTEXT_SECONDARY" },
        { 0xD51B784F, "CONTEXT_Y" },
        { 0xDE794E3E, "COVER" },
        { 0x58A6093D, "COVER_PEEK" },
        { 0x2CD5343E, "CREATOR_ACCEPT" },
        { 0x3F4DC0EF, "CREATOR_DELETE" },
        { 0x339F3730, "CREATOR_LS" },
        { 0x446258B6, "CREATOR_LT" },
        { 0x85D24405, "CREATOR_MENU_TOGGLE" },
        { 0xD8CF0C95, "CREATOR_RS" },
        { 0x3C3DD371, "CREATOR_RT" },
        { 0x9D2AEA88, "CURSOR_ACCEPT" },
        { 0x27568539, "CURSOR_CANCEL" },
        { 0x8BDE7443, "CURSOR_SCROLL_DOWN" },
        { 0x62800C92, "CURSOR_SCROLL_UP" },
        { 0xD6C4ECDC, "CURSOR_X" },
        { 0xE4130778, "CURSOR_Y" },
        { 0x73846677, "DETONATE" },
        { 0x06052D11, "DIVE" },
        { 0x4E42696E, "DROP_AMMO" },
        { 0x7DBCD016, "DROP_WEAPON" },
        { 0xDB096B85, "DUCK" },
        { 0xCEFD9220, "ENTER" },
        { 0x7BF65AC8, "ENTER_CHEAT_CODE" },
        { 0xC7B5340A, "FRONTEND_ACCEPT" },
        { 0xFB56DD5B, "FRONTEND_AXIS_X" },
        { 0x091178D0, "FRONTEND_AXIS_Y" },
        { 0x156F7119, "FRONTEND_CANCEL" },
        { 0x4AF4D473, "FRONTEND_DELETE" },
        { 0x05CA7C52, "FRONTEND_DOWN" },
        { 0x3E32FCEE, "FRONTEND_ENDSCREEN_ACCEPT" },
        { 0xC79BDE9F, "FRONTEND_ENDSCREEN_EXPAND" },
        { 0xE885EF16, "FRONTEND_LB" },
        { 0x9EDC8D65, "FRONTEND_LEADERBOARD" },
        { 0xA65EBAB4, "FRONTEND_LEFT" },
        { 0x43CDA5B0, "FRONTEND_LS" },
        { 0x51104035, "FRONTEND_LT" },
        { 0xD82E0BD2, "FRONTEND_PAUSE" },
        { 0x4A903C11, "FRONTEND_PAUSE_ALTERNATE" },
        { 0x17BEC168, "FRONTEND_RB" },
        { 0x5734A944, "FRONTEND_RDOWN" },
        { 0xDEB34313, "FRONTEND_RIGHT" },
        { 0x3D23549A, "FRONTEND_RIGHT_AXIS_X" },
        { 0xEB4130DF, "FRONTEND_RIGHT_AXIS_Y" },
        { 0x39336A4F, "FRONTEND_RLEFT" },
        { 0x5B48F938, "FRONTEND_RRIGHT" },
        { 0x7DA48D2A, "FRONTEND_RS" },
        { 0x6FED71BC, "FRONTEND_RT" },
        { 0xD7DE6B1E, "FRONTEND_RUP" },
        { 0x171910DC, "FRONTEND_SELECT" },
        { 0x064D1698, "FRONTEND_SOCIAL_CLUB" },
        { 0xBDB8D6F3, "FRONTEND_SOCIAL_CLUB_SECONDARY" },
        { 0x6319DB71, "FRONTEND_UP" },
        { 0x6DB8C62F, "FRONTEND_X" },
        { 0x7C0162C0, "FRONTEND_Y" },
        { 0x43DBF61F, "GAME_MENU_ACCEPT" },
        { 0x308588E6, "GAME_MENU_CANCEL" },
        { 0x4403F97F, "GAME_MENU_DOWN" },
        { 0xAD7FCC5B, "GAME_MENU_LEFT" },
        { 0xFBD7B3E6, "GAME_MENU_OPTION" },
        { 0x65F9EC5B, "GAME_MENU_RIGHT" },
        { 0xCBD5B26E, "GAME_MENU_TAB_LEFT" },
        { 0x110AD1D2, "GAME_MENU_TAB_RIGHT" },
        { 0x911CB09E, "GAME_MENU_UP" },
        { 0x580C4473, "HUD_SPECIAL" },
        { 0xCC510E59, "INTERACTION_MENU" },
        { 0xD9D0E1C0, "JUMP" },
        { 0x9959A6F0, "LOOK_BEHIND" },
        { 0x6175BEAA, "LOOK_DOWN" },
        { 0x8ED92E16, "LOOK_DOWN_ONLY" },
        { 0x7CA9B5D1, "LOOK_LEFT" },
        { 0x08F8BC6D, "LOOK_LEFT_ONLY" },
        { 0xA987235F, "LOOK_LR" },
        { 0x4E192A3D, "LOOK_RIGHT" },
        { 0xA1EB1353, "LOOK_RIGHT_ONLY" },
        { 0xD2047988, "LOOK_UD" },
        { 0xE0DD1739, "LOOK_UP" },
        { 0xC0651D40, "LOOK_UP_ONLY" },
        { 0xE31C6A41, "MAP" },
        { 0x5A8F3D3F, "MELEE_ATTACK1" },
        { 0x48C899B2, "MELEE_ATTACK2" },
        { 0x1BFC061D, "MELEE_ATTACK_ALTERNATE" },
        { 0x72C288E6, "MELEE_ATTACK_HEAVY" },
        { 0x215BD5F2, "MELEE_ATTACK_LIGHT" },
        { 0xB5EEEFB7, "MELEE_BLOCK" },
        { 0x95B605F9, "MOVE_DOWN" },
        { 0xD27782E3, "MOVE_DOWN_ONLY" },
        { 0xF1F1F91D, "MOVE_LEFT" },
        { 0x7065027D, "MOVE_LEFT_ONLY" },
        { 0x4D8FB4C1, "MOVE_LR" },
        { 0xB6334FAC, "MOVE_RIGHT" },
        { 0xB4E465B4, "MOVE_RIGHT_ONLY" },
        { 0xFDA83190, "MOVE_UD" },
        { 0x8795C4ED, "MOVE_UP" },
        { 0x8FD015D8, "MOVE_UP_ONLY" },
        { 0x9720FCEE, "MP_TEXT_CHAT_ALL" },
        { 0x8142FA92, "MP_TEXT_CHAT_CREW" },
        { 0x7098AC73, "MP_TEXT_CHAT_FRIENDS" },
        { 0x9098AD9D, "MP_TEXT_CHAT_TEAM" },
        { 0xE8342FF2, "MULTIPLAYER_INFO" },
        { 0x7F8D09B8, "NEXT_CAMERA" },
        { 0xFD0F0C2C, "NEXT_WEAPON" },
        { 0xAC4BD4F1, "OPEN_WHEEL_MENU" },
        { 0x272BD8BA, "PARACHUTE_BRAKE_LEFT" },
        { 0x948B3EA7, "PARACHUTE_BRAKE_RIGHT" },
        { 0xEBF53058, "PARACHUTE_DEPLOY" },
        { 0xFFBFF139, "PARACHUTE_DETACH" },
        { 0xC675B8BD, "PARACHUTE_PRECISION_LANDING" },
        { 0x2574FAB0, "PARACHUTE_SMOKE" },
        { 0x8EC920BF, "PARACHUTE_TURN_LR" },
        { 0x4CF871D0, "PHONE" },
        { 0xE6360A8E, "PICKUP" },
        { 0xCC1075A7, "PREV_WEAPON" },
        { 0x4BC9DABB, "PUSH_TO_TALK" },
        { 0x964B5966, "RADIO_WHEEL" },
        { 0xF9FA6BC8, "RADIO_WHEEL_LR" },
        { 0x14C7291D, "RADIO_WHEEL_UD" },
        { 0x49AC1263, "RAPPEL_JUMP" },
        { 0x43295289, "RAPPEL_LONG_JUMP" },
        { 0x8CABB45D, "RAPPEL_SMASH_WINDOW" },
        { 0xE30CD707, "RELOAD" },
        { 0xDCA6978E, "REPLAY_START_STOP_RECORDING" },
        { 0x8991A70B, "REPLAY_START_STOP_RECORDING_SECONDARY" },
        { 0x5D4CBC22, "SCALED_LOOK_LR" },
        { 0x1863BE3D, "SCALED_LOOK_UD" },
        { 0xF1111E4A, "SCRIPTED_FLY_LR" },
        { 0xAEB4B1DE, "SCRIPTED_FLY_UD" },
        { 0x9C5E030C, "SCRIPTED_FLY_ZDOWN" },
        { 0x639B9FC9, "SCRIPTED_FLY_ZUP" },
        { 0xE624C062, "SCRIPT_LB" },
        { 0x1F8EEF84, "SCRIPT_LEFT_AXIS_X" },
        { 0x5418D8AB, "SCRIPT_LEFT_AXIS_Y" },
        { 0xAADDC975, "SCRIPT_LS" },
        { 0x2B314A1E, "SCRIPT_LT" },
        { 0xB1DA5574, "SCRIPT_PAD_DOWN" },
        { 0x1AF81D9E, "SCRIPT_PAD_LEFT" },
        { 0x82A9B758, "SCRIPT_PAD_RIGHT" },
        { 0x0DC15ADD, "SCRIPT_PAD_UP" },
        { 0x91E9231C, "SCRIPT_RB" },
        { 0x37933367, "SCRIPT_RDOWN" },
        { 0xA6B769E9, "SCRIPT_RIGHT_AXIS_X" },
        { 0x27A5EBC0, "SCRIPT_RIGHT_AXIS_Y" },
        { 0xA4DB0458, "SCRIPT_RLEFT" },
        { 0x22A3B800, "SCRIPT_RRIGHT" },
        { 0xD04E9FE2, "SCRIPT_RS" },
        { 0x26E9CD17, "SCRIPT_RT" },
        { 0x771D6E13, "SCRIPT_RUP" },
        { 0xC8722109, "SCRIPT_SELECT" },
        { 0x8E8B08CB, "SELECT_CHARACTER_FRANKLIN" },
        { 0x159200B6, "SELECT_CHARACTER_JASON" },
        { 0xFCA14582, "SELECT_CHARACTER_LUCIA" },
        { 0xEA9256B8, "SELECT_CHARACTER_MICHAEL" },
        { 0xDFB2B3B8, "SELECT_CHARACTER_MULTIPLAYER" },
        { 0xB00CC093, "SELECT_CHARACTER_TREVOR" },
        { 0xD0842EDF, "SELECT_NEXT_WEAPON" },
        { 0xF78D7337, "SELECT_PREV_WEAPON" },
        { 0x080B8809, "SELECT_WEAPON" },
        { 0x05EEA9D0, "SELECT_WEAPON_AUTO_RIFLE" },
        { 0x184960E3, "SELECT_WEAPON_HANDGUN" },
        { 0x3D1675C3, "SELECT_WEAPON_HEAVY" },
        { 0x109E6852, "SELECT_WEAPON_MELEE" },
        { 0x76D3EA05, "SELECT_WEAPON_SHOTGUN" },
        { 0xCEF1BB48, "SELECT_WEAPON_SMG" },
        { 0x96C61FDF, "SELECT_WEAPON_SNIPER" },
        { 0xC41ECEF8, "SELECT_WEAPON_SPECIAL" },
        { 0x1F6EEB0F, "SELECT_WEAPON_UNARMED" },
        { 0xCDC4E4E9, "SKIP_CUTSCENE" },
        { 0x7ABC6A66, "SNIPER_ZOOM" },
        { 0xA5BDCD3C, "SNIPER_ZOOM_IN_ONLY" },
        { 0x6BE9C207, "SNIPER_ZOOM_IN_SECONDARY" },
        { 0x430593AA, "SNIPER_ZOOM_OUT_ONLY" },
        { 0x8A7B8833, "SNIPER_ZOOM_OUT_SECONDARY" },
        { 0xCEE12B50, "SPECIAL_ABILITY" },
        { 0x52E60A8B, "SPECIAL_ABILITY_PC" },
        { 0x6328239B, "SPECIAL_ABILITY_SECONDARY" },
        { 0x8FFC75D6, "SPRINT" },
        { 0x3AC8E200, "SWAP_CHARACTER" },
        { 0x970EED9E, "SWITCH_CHARACTER" },
        { 0x162F5C9A, "SWITCH_CHARACTER_QUICK" },
        { 0x1B4FFDDF, "SWITCH_PLAYER" },
        { 0xCC0871F9, "SWITCH_PROTAGONIST" },
        { 0x7DCA9C75, "TALK" },
        { 0x0AF99998, "THROW_GRENADE" },
        { 0x5B9FD4E2, "VEH_ACCELERATE" },
        { 0xD7CAFCEF, "VEH_AIM" },
        { 0xF4330038, "VEH_ATTACK" },
        { 0xF1C341BA, "VEH_ATTACK2" },
        { 0x6E1F639B, "VEH_BRAKE" },
        { 0x535B7CDF, "VEH_CAR_JUMP" },
        { 0x7D4F3EC3, "VEH_CINEMATIC_DOWN_ONLY" },
        { 0x299E7EC1, "VEH_CINEMATIC_LR" },
        { 0x92A0331C, "VEH_CINEMATIC_UD" },
        { 0x643B8F29, "VEH_CINEMATIC_UP_ONLY" },
        { 0xD3D76761, "VEH_CIN_CAM" },
        { 0xC61611E6, "VEH_DROP_PROJECTILE" },
        { 0x5B3690F2, "VEH_DUCK" },
        { 0xFEFAB9B4, "VEH_EXIT" },
        { 0xACACDA35, "VEH_FLY_BOMB_BAY" },
        { 0xB72B7528, "VEH_FLY_COUNTER" },
        { 0x084DFF95, "VEH_FLY_THROTTLE_DOWN" },
        { 0x7232BAB3, "VEH_FLY_THROTTLE_UP" },
        { 0x31589AD1, "VEH_FLY_YAW_LEFT" },
        { 0xBD143FC6, "VEH_FLY_YAW_RIGHT" },
        { 0xB985AA5E, "VEH_GRAPPLING_HOOK" },
        { 0xB6F3E4FE, "VEH_GUN_LR" },
        { 0x482560EE, "VEH_GUN_UD" },
        { 0x65D24C98, "VEH_HANDBRAKE" },
        { 0xF1301666, "VEH_HEADLIGHT" },
        { 0x63A0D258, "VEH_HORN" },
        { 0x63424080, "VEH_HOTWIRE_LEFT" },
        { 0x91D96701, "VEH_HOTWIRE_RIGHT" },
        { 0xAA56B926, "VEH_JUMP" },
        { 0xCAE9B017, "VEH_LOOK_BEHIND" },
        { 0x39CCABD5, "VEH_MOUSE_CONTROL_OVERRIDE" },
        { 0x16D73E1D, "VEH_MOVE_DOWN_ONLY" },
        { 0x9DF54706, "VEH_MOVE_LEFT_ONLY" },
        { 0xF1E2852C, "VEH_MOVE_LR" },
        { 0x97A8FD98, "VEH_MOVE_RIGHT_ONLY" },
        { 0x8A81C00C, "VEH_MOVE_UD" },
        { 0xDEBD7EF6, "VEH_MOVE_UP_ONLY" },
        { 0x22E0F7E7, "VEH_NEXT_RADIO" },
        { 0xF7FA2DDC, "VEH_NEXT_RADIO_TRACK" },
        { 0xEE2804D0, "VEH_PASSENGER_AIM" },
        { 0x27AD4433, "VEH_PASSENGER_ATTACK" },
        { 0x9785CE13, "VEH_PREV_RADIO" },
        { 0x0A94C4FF, "VEH_PREV_RADIO_TRACK" },
        { 0x4915AC0A, "VEH_RADIO_WHEEL" },
        { 0x9A1AB6A4, "VEH_ROCKET_BOOST" },
        { 0x3E7CF9A4, "VEH_ROOF" },
        { 0x889A626F, "VEH_SELECT_NEXT_WEAPON" },
        { 0x0C97BAC7, "VEH_SELECT_PREV_WEAPON" },
        { 0xC7083798, "VEH_SHUFFLE" },
        { 0x493919DB, "VEH_SPECIAL" },
        { 0x5EC33578, "VEH_SPECIAL_ABILITY_FRANKLIN" },
        { 0x4AA1560E, "VEH_STUNT_UD" },
        { 0x3CF77E69, "VEH_TRANSFORM" },
        { 0x733901F3, "WEAPON_SPECIAL" },
        { 0x50BA1A77, "WEAPON_SPECIAL_TWO" },
        { 0xD14898A0, "WEAPON_WHEEL_LR" },
        { 0xC70843F0, "WEAPON_WHEEL_NEXT" },
        { 0x8601EC91, "WEAPON_WHEEL_PREV" },
        { 0xDD1F39CD, "WEAPON_WHEEL_UD" },
        { 0x24978A28, "WHISTLE" },
    }
    V.ctl_scan = false
    local scan_last = ""
    function V.scan_controls()
        local hits = {}
        for _, e in C.CTL_NAMES do
            for _, group in { 0, 2 } do
                local ok, down = call("PAD::IS_CONTROL_PRESSED", "i32,u32->b", group, e[1])
                if not ok then
                    V.ctl_scan = false
                    log("control scan: native failed, scan off")
                    return
                end
                if down == true then
                    table.insert(hits, string.format("%s(g%d)", e[2], group))
                end
            end
        end
        local pads = (if vise.input.pad_is_down("DPAD_RIGHT") then " [D-pad right]" else "")
            .. (if vise.input.pad_is_down("DPAD_DOWN") then " [D-pad down]" else "")
        local line = table.concat(hits, " ") .. pads
        if line ~= scan_last then -- only when something changes
            scan_last = line
            log("control scan: " .. (if line == "" then "(nothing pressed)" else line))
        end
    end

    function V.block_controls()
        for _, h in C.LOCKER_BLOCK do
            call("PAD::DISABLE_CONTROL_ACTION", "i32,u32,b->", 0, h, false)
        end
    end

    -- Weapon store close-up: the officer takes the selected weapon in hand, the camera moves up to the hand.
    -- The store panel calls V.closeup(id) every tick it is open; silence ends the close-up (any way it closed).
    -- A weapon shown but not carried is taken away again by handing out the loadout anew.
    local CLOSE_LONG = { shotgun = true, smg = true, rifle = true, baton = true }
    local close: any = nil
    local want_id: string? = nil
    local want_age = 1.0
    V.closeup_live = false -- the store leaves a window in its backdrop
    V.closeup_dirty = false -- a buy or equip in the store: hand out the loadout when it closes

    function V.closeup(id: string)
        want_id, want_age = id, 0.0
    end

    local function camera_off(cam: any)
        call("CAMERA::RENDER_SCRIPT_CAMS", "b,b,i32,b,b,i32->", false, true, 600, true, false, 0)
        call("CAMERA::SET_CAM_ACTIVE", "i32,b->", cam, false)
        call("CAMERA::DESTROY_CAM", "i32,b->", cam, false)
    end

    -- Test tools only (user-approved 2026-12-18): a part on the held weapon, and an inspect animation.
    -- _ADD_WEAPON_OBJECT_COMPONENTS is unverified; array layout read from the game code (ReverseEngineering/FINDINGS.md).
    -- slot-mod ids (struct a5791c62, mapped to models via presets), NOT model or component hashes: unknown ones are dropped
    local PARTS = {
        { "suppressor", 0xa789560f }, { "flashlight", 0x7fdafdbc }, { "holo sight", 0x3fb2591a }, { "long magazine", 0xc341b5d9 },
    }
    local CLIPS = { "base", "idle_a", "enter", "exit", "idle_b" }
    local INSPECT = vise.joaat("ambient@iteminteraction@inspection@weapons@shortarms@revolver@righthand@male@1h")
    local part_at, clip_at = 0, 0
    local anim_wait: number? = nil

    -- a script array: count at +0x08, stride at +0x10, items from +0x28
    function V.part_array(hash: number): buffer
        local a = buffer.create(0x30)
        buffer.writeu32(a, 0x08, 1)
        buffer.writeu32(a, 0x10, 4)
        buffer.writeu32(a, 0x28, hash)
        return a
    end

    -- part test with diagnosis (plugin 0.4.22): read the list, 1.5 s later change it, 1.5 s later read again
    local job: any = nil
    local ASK = "A789560F 7FDAFDBC 3FB2591A C341B5D9 82896332"

    local function run_job(dt: number)
        if job == nil then
            return
        end
        job.t += dt
        if job.step == 1 and job.t >= 1.5 then
            job.step = 2
            if job.part[1] == "long magazine" then -- the stock magazine holds the slot (_REMOVE is unverified)
                local ran, removed = call("0x6F96CA1470CDD36D", "h,sbuf->b", job.gun, V.part_array(0x82896332))
                log("weapon test: remove stock magazine call " .. tostring(ran) .. ", result " .. tostring(removed))
            end
            local done, added = call("0x7EB4D8252084C7E1", "h,sbuf->b", job.gun, V.part_array(job.part[2]))
            log("weapon test: " .. job.part[1] .. " call " .. tostring(done) .. ", result " .. tostring(added))
            hint("WEAPON TEST", job.part[1] .. ": sent", 4)
        elseif job.step == 2 and job.t >= 3.0 then
            send({ op = "wparts", weapon = M.hex(job.gun), ask = ASK, tag = "after " .. job.part[1] })
            job = nil
        end
    end

    function V.weapon_test(me: string, dt: number)
        run_job(dt)
        local want = V.weapon_test_want
        V.weapon_test_want = nil
        if want == "part" then
            local ok, gun = call("WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX", "h,i32->h", me, 0)
            if not (ok and valid(gun)) then
                log("weapon test: no weapon in hand (" .. tostring(gun) .. ")")
                return
            end
            part_at = part_at % #PARTS + 1
            local part = PARTS[part_at]
            log("weapon test: adding " .. part[1])
            send({ op = "wparts", weapon = M.hex(gun), ask = ASK, tag = "before " .. part[1] })
            job = { gun = gun, part = part, t = 0.0, step = 1 }
        elseif want == "anim" then
            clip_at = clip_at % #CLIPS + 1
            anim_wait = 3.0
            V.ai("anim", "STREAMING::REQUEST_ANIM_DICT", "u32->", INSPECT)
        end
        if anim_wait ~= nil then
            anim_wait -= dt
            local ok, loaded = call("STREAMING::HAS_ANIM_DICT_LOADED", "u32->b", INSPECT)
            if ok and loaded then
                anim_wait = nil
                local played = V.play_anim(me, INSPECT, vise.joaat(CLIPS[clip_at]), 6000, 0)
                log("weapon test: clip " .. CLIPS[clip_at] .. " sent " .. tostring(played))
                hint("WEAPON TEST", "animation clip: " .. CLIPS[clip_at], 4)
            elseif anim_wait <= 0 then
                anim_wait = nil
                log("weapon test: animation dictionary did not load")
                hint("WEAPON TEST", "animation did not load", 4)
            end
        end
    end

    local function held_weapon(me: string): string?
        local ok, gun = call("WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX", "h,i32->h", me, 0)
        return if ok and valid(gun) then gun else nil
    end

    -- The store takes the real weapon object (with its parts) out of the hand and freezes it in the air in front of
    -- the officer. On close the loadout is handed out anew, which replaces it.
    -- the place: ahead of the officer at chest height; fx, fy = the way the officer faces
    local function float_spot(me: string): any
        local ok_p, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", me, true)
        local ok_f, fx, fy = call("ENTITY::GET_ENTITY_FORWARD_VECTOR", "h->v3", me)
        if not (ok_p and ok_f) then
            return nil
        end
        return { x = x + fx * 1.8, y = y + fy * 1.8, z = z + 0.35, fx = fx, fy = fy }
    end

    -- broadside: the barrel (the model's X axis) along the officer's forward
    local function float_weapon(gun: string, a: any)
        call("ENTITY::DETACH_ENTITY", "h,b,b->", gun, false, false)
        call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", gun, true)
        call("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", gun, a.x, a.y, a.z, false, false, false, 0.0)
        call("ENTITY::SET_ENTITY_ROTATION", "h,v3,i32,b->", gun, 0.0, 0.0, math.atan2(-a.fx, a.fy) + math.pi / 2, 2, true) -- radians
    end

    -- to the officer's right of the weapon, looking left at it; the pitch puts it into the design's window
    local function float_view(a: any, long: boolean): (number, number, number, number, number)
        local far, along = if long then 1.15 else 0.58, if long then -0.08 else 0.0 -- from screenshots
        local x = a.x + a.fx * along + a.fy * far
        local y = a.y + a.fy * along - a.fx * far
        return x, y, a.z, -0.115, math.atan2(a.fy, a.fx)
    end

    function V.update_closeup(me: string, dt: number)
        -- a reload with the camera up leaves it behind: its handle is in storage
        if close == nil then
            local left = vise.storage.get("closeup_cam")
            if type(left) == "number" and left > 0 then
                camera_off(left)
                vise.storage.set("closeup_cam", 0)
                log("closeup: removed the camera of an earlier load")
            end
        end
        want_age += dt
        if want_id == nil or want_age > 0.5 then -- the store is closed
            if close ~= nil then
                if close.cam ~= nil then
                    camera_off(close.cam)
                    vise.storage.set("closeup_cam", 0)
                end
                for h in close.hidden or {} do -- an object the game uses again must not stay invisible
                    if valid(h) then
                        call("ENTITY::SET_ENTITY_VISIBLE", "h,b->", h, true)
                    end
                end
                -- off duty the weapons are gone already and must stay gone
                if (close.gave or close.gun ~= nil or V.closeup_dirty) and M.on_duty() then
                    V.request_loadout()
                end
                close, V.closeup_live, V.closeup_dirty = nil, false, false
                V.closeup_gun, V.closeup_gun_id = nil, nil
                log("closeup: done")
            end
            want_id = nil
            return
        end
        if close == nil then
            close = { id = "", t = 0.0, gave = false }
        end
        local v = close
        if v.id ~= want_id then
            v.id, v.t, v.asked, v.armed = want_id, 0.0, false, 0
        end
        v.t += dt
        if v.t > 0.35 then -- not for every card scrolled past
            if V.native_has(me, v.id) then
                -- twice: a late give of the card before may have taken the hand
                if v.armed == 0 or (v.armed == 1 and v.t > 1.8) then
                    V.native_arm(me, v.id)
                    v.armed += 1
                end
            elseif not v.asked then
                v.asked, v.gave = true, true
                V.native_give(me, v.id, {}) -- "swap": only one weapon of a carry class fits
            end
        end
        if v.anchor == nil then
            if v.t < 1.0 then
                return -- time to draw the weapon
            end
            v.anchor = float_spot(me)
            if v.anchor == nil then
                return
            end
        end
        local long = CLOSE_LONG[v.id] == true
        local x, y, z, pitch, yaw = float_view(v.anchor, long)
        if v.cam == nil then
            local ok, cam = call("CAMERA::CREATE_CAMERA_WITH_PARAMS", "u32,v3,v3,f32,b,i32->i32",
                C.SHOW_CAM_HASH, x, y, z, pitch, 0.0, yaw, 45.0, true, 2)
            if not ok or type(cam) ~= "number" or cam <= 0 then
                return
            end
            v.cam = cam
            vise.storage.set("closeup_cam", cam)
            call("CAMERA::SET_CAM_ACTIVE", "i32,b->", cam, true)
            call("CAMERA::RENDER_SCRIPT_CAMS", "b,b,i32,b,b,i32->", true, true, 800, true, false, 0)
            V.closeup_live = true
        else
            call("CAMERA::SET_CAM_COORD", "i32,v3,b->", v.cam, x, y, z, false)
            call("CAMERA::SET_CAM_ROT", "i32,v3,i32,b->", v.cam, pitch, 0.0, yaw, 2, false)
        end
        local gun = held_weapon(me)
        -- once detached the game may not report it as held any more: keep the handle and keep placing it
        if gun ~= nil and v.gun ~= gun then
            -- the weapon of the card before, if the game left it hanging there
            if v.gun ~= nil and valid(v.gun) then
                call("ENTITY::SET_ENTITY_VISIBLE", "h,b->", v.gun, false)
                v.hidden = v.hidden or {}
                v.hidden[v.gun] = true
                log("closeup: the weapon before is still there, hidden")
            end
            v.gun = gun
            V.closeup_gun, V.closeup_gun_id = gun, v.id
            -- the game may hand back an object an earlier card hid
            call("ENTITY::SET_ENTITY_VISIBLE", "h,b->", gun, true)
            if v.hidden then
                v.hidden[gun] = nil
            end
            if V.fit_mods ~= nil then
                V.fit_mods(v.id, gun) -- while it is still in the hand
            end
            log("closeup: weapon taken out of the hand and floated")
        end
        if v.t > 3.0 and v.warned ~= v.id and V.closeup_gun_id ~= v.id then
            v.warned = v.id
            log("closeup: no new weapon object for " .. v.id .. ", held " .. tostring(gun) .. ", shown " .. tostring(v.gun))
        end
        if v.gun ~= nil and valid(v.gun) then
            float_weapon(v.gun, v.anchor)
        end
    end

    function V.update_native(me: string, dt: number)
        if V.native_call_test_t ~= nil then
            V.native_call_test_t -= dt
            if V.native_call_test_t <= 0 then
                V.native_call_test_t = nil
                V.native_call("0x158C3F087DC97878", "h:" .. M.hex(me))
            end
        end
        if V.modscan_want then
            V.modscan_want = false
            pcall(V.modscan, me)
        end
        V.weapon_test(me, dt)
        if V.mod_tick ~= nil then
            V.mod_tick(me, dt)
        end
        if V.modtest_want ~= nil then
            local w = V.modtest_want
            V.modtest_want = nil
            local ok, err = pcall(V.modtest_run, me, w)
            if not ok then
                log("modtest: ERROR: " .. tostring(err))
            end
        end
        if V.part_want ~= nil then
            local at = V.part_want
            V.part_want = nil
            local ok, err = pcall(V.part_toggle, me, at)
            if not ok then
                log("part: ERROR: " .. tostring(err))
            end
        end
        if V.modcmp ~= nil then
            local ok, err = pcall(V.modcmp_tick, me, dt)
            if not ok then
                V.modcmp = nil
                log("modcmp: ERROR: " .. tostring(err))
            end
        end
        if V.modtest_auto ~= nil then
            local ok, err = pcall(V.modtest_auto_tick, me, dt)
            if not ok then
                V.modtest_auto = nil
                log("modtest: ERROR, run ended: " .. tostring(err))
            end
        end
        if V.modscan_job ~= nil then
            pcall(V.modscan_tick)
        end
        if V.native_ping_want then
            V.native_ping_want = false
            V.native_ping()
        end
        if V.native_test_want or V.native_fight_want then
            local mode = V.native_fight_want -- true: attacks the officer, "ped": attacks another person nearby
            V.native_test_want = false
            V.native_fight_want = false
            -- the nearest persons within 25 m (never the player, never a cop)
            local mx, my, mz = pos(me)
            local first: string? = nil
            local second: string? = nil
            local d1, d2 = 25.0, 25.0
            if mx ~= nil then
                for _, h in V.nearby_peds(me) do
                    if h ~= V.group_ped and V.is_person(me, h) and not is_cop_quiet(h) then
                        local d = dist_between(me, h)
                        if d ~= nil and d < d1 then
                            second, d2 = first, d1
                            first, d1 = h, d
                        elseif d ~= nil and d < d2 then
                            second, d2 = h, d
                        end
                    end
                end
            end
            if first == nil then
                log("native: test, no ped within 25 m")
            elseif mode == "ped" and second == nil then
                log("native: test, need two people within 25 m")
            else
                log("native: test, giving a pistol to a ped " .. string.format("%.1f", d1) .. " m away" ..
                    (if mode == "ped" then ", it attacks another person" else ", it attacks you"))
                V.native_give(first, "pistol", { fight = mode ~= false, target = if mode == "ped" then second else nil })
            end
        end

        local fights = V.native_fights
        for i = #fights, 1, -1 do
            local f = fights[i]
            f.t += dt
            local stop = not valid(f.ped) or f.t >= (f.dur or C.NATIVE_FIGHT_S)
            if valid(f.ped) and not f.logged and f.t >= 2.0 then
                f.logged = true
                local ok, inc = call("PED::IS_PED_IN_COMBAT", "h,h->b", f.ped, f.target or me)
                log("native: fight check at 2 s: in_combat=" .. tostring(ok and inc))
            end
            if stop then
                if valid(f.ped) then
                    call("TASK::CLEAR_PED_TASKS_IMMEDIATELY", "h,b,b->", f.ped, false, false)
                end
                log("native: fight over")
                table.remove(fights, i)
            end
        end

        local jobs = V.native_jobs
        for i = #jobs, 1, -1 do
            local j = jobs[i]
            j.t += dt
            local w = C.NATIVE_WEAPONS[j.id]
            local done = false
            if not valid(j.ped) then
                done = true
                log("native: " .. w.name .. " job dropped (ped gone)")
            else
                if owns_weapon(j.ped, w.key) then
                    arm(j.ped, w)
                    log("native: " .. w.name .. " given and armed after " .. string.format("%.1f", j.t) .. " s")
                    start_fight(j, me, true)
                    done = true
                elseif j.timeout ~= nil and j.t >= j.timeout then
                    log("native: " .. w.name .. " did not arrive within " .. tostring(j.timeout) .. " s")
                    start_fight(j, me, false)
                    done = true
                elseif j.t >= C.NATIVE_GIVE_TIMEOUT_S then
                    -- The check was unreliable once (2026-12-12: ped held the pistol, check said no): arm anyway.
                    arm(j.ped, w)
                    log("native: " .. w.name .. " not confirmed by HAS_PED_GOT_WEAPON after " ..
                        tostring(C.NATIVE_GIVE_TIMEOUT_S) .. " s, armed anyway (see 'leonida_native:' lines)")
                    start_fight(j, me, false)
                    done = true
                end
            end
            if done then
                table.remove(jobs, i)
            end
        end
    end
end
