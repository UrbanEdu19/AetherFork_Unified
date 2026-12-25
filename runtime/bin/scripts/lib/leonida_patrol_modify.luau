-- Leonida Patrol: "Modify Weapon" (design by ChatGPT, 2560 x 1440). Parts are bought once and kept in the armory
-- storage (mods[weapon] = { owned[part], on[slot] }) and mounted again on every new weapon object.
-- Part ids are slot-mod ids (struct a5791c62), the only kind _ADD_WEAPON_OBJECT_COMPONENTS takes.
-- Part of leonida_patrol.luau; the main script calls the returned function once with the helpers it needs.

return function(M: any)
    local C: any, V: any = M.C, M.V
    local log, call, hint, valid = M.log, M.call, M.hint, M.valid

    C.CONTROLS.ui_alt = { "Space", "X" }

    -- ids from the game data, matched through the weapon presets (only clear matches); prices and ranks are made up.
    -- A part is { icon id, name, price, mod, description, rank }. The first one is the factory choice.
    local function P(id: string, name: string, price: number?, mod: number?, desc: string, rank: number?): any
        return { id = id, name = name, price = price, mod = mod, desc = desc, rank = rank }
    end
    local function none(icon: string, name: string, desc: string): any
        return P(icon, name, nil, nil, desc)
    end
    local function muzzle(...: any): any
        return { id = "muzzle", text = "MUZZLE", parts = { none("standard_muzzle", "Standard", "Uses the factory muzzle."), ... } }
    end
    local function light(...: any): any
        return { id = "light", text = "LIGHT", parts = { none("none", "None", "Leaves the light mount empty."), ... } }
    end
    local function sight(...: any): any
        return { id = "sight", text = "SIGHT", parts = { none("iron_sights", "Iron Sights", "Uses the factory sights."), ... } }
    end
    local function grip(...: any): any
        return { id = "grip", text = "GRIP", parts = { none("none", "None", "No front grip."), ... } }
    end
    -- stock = the factory part's own id; also = other ids that may sit in the slot and have to come off first
    local function magazine(stock: number, also: { number }, ...: any): any
        return { id = "magazine", text = "MAGAZINE", also = also,
            parts = { P("standard_magazine", "Standard", nil, stock, "Uses the factory magazine."), ... } }
    end
    local function barrel(stock: number, ...: any): any
        return { id = "barrel", text = "BARREL",
            parts = { P("short_barrel", "Standard", nil, stock, "Uses the factory barrel."), ... } }
    end
    -- front handguard; a front grip needs a rail to sit on
    local function handguard(stock: number, ...: any): any
        return { id = "handguard", text = "RAIL",
            parts = { P("short_barrel", "Standard", nil, stock, "Uses the factory handguard."), ... } }
    end
    local RAIL = "Handguard with rails for a front grip."
    local LIGHT, DOT, HOLO ="Lights up dark areas.", "Adds a single aiming dot.", "Adds a ring reticle."
    local QUIET, KICK = "Softens the sound of each shot.", "Helps control muzzle rise."

    C.WEAPON_MODS = {
        pistol = { slots = {
            muzzle(P("suppressor", "Suppressor", 150, 0xa789560f, QUIET), P("compensator", "Compensator", 95, 0xfa359386, KICK)),
            light(P("flashlight", "Flashlight", 60, 0x7fdafdbc, LIGHT)),
            sight(P("red_dot", "Red Dot", 120, 0x4d521c5e, DOT), P("holo_sight", "Holo Sight", 220, 0x3fb2591a, HOLO, 5)),
            magazine(0x82896332, {}, P("extended_magazine", "Extended Magazine", 200, 0xc341b5d9, "Holds more rounds.")),
        } },
        shotgun = { slots = {
            muzzle(P("compensator", "Choke", 120, 0x433e203a, "Keeps the spread tight.")),
            sight(P("red_dot", "Red Dot", 140, 0x48c419ae, DOT)),
            grip(P("vertical_grip", "Angled Grip", 90, 0xbcde28dd, "Adds an angled front grip.")),
            barrel(0x9a6a41bf, P("short_barrel", "Second Barrel", 160, 0x9345b376, "Changes the barrel.")),
        } },
        smg = { slots = {
            muzzle(P("suppressor", "Suppressor", 220, 0x935a2d71, QUIET)),
            light(P("flashlight", "Flashlight", 80, 0x9c85ada2, LIGHT)),
            sight(P("red_dot", "Red Dot", 140, 0x4b37022e, DOT), P("holo_sight", "Holo Sight", 240, 0x7579a82d, HOLO, 7)),
            magazine(0xfa3c2134, { 0xf111bdc7 }, P("extended_magazine", "Second Magazine", 180, 0xaaaa9af9, "Another magazine.")),
            handguard(0x2457d75e, P("short_barrel", "Rail Handguard", 150, 0xdb9cc5e9, RAIL)),
            grip(P("vertical_grip", "Angled Grip", 90, 0xf3a382f8, "Adds an angled front grip."),
                P("vertical_grip", "Angled Grip II", 110, 0x6a8af0cd, "A second angled grip.")),
        } },
        rifle = { slots = {
            muzzle(P("suppressor", "Suppressor", 260, 0xf70aeb6b, QUIET), P("suppressor", "Suppressor II", 320, 0xdcc9b6e9, QUIET),
                P("compensator", "Compensator", 150, 0x9ba8a4f5, KICK), P("compensator", "Muzzle Brake", 180, 0xc0256dee, KICK)),
            light(P("flashlight", "Flashlight", 90, 0x8d265c55, LIGHT), P("flashlight", "Flashlight II", 120, 0x77d431b1, LIGHT)),
            sight(P("red_dot", "Red Dot", 160, 0xbac978de, DOT), P("holo_sight", "Holo Sight", 260, 0x799a1cb0, HOLO),
                P("scope", "Scope", 320, 0xc46e2fae, "Magnifies the sight picture."),
                P("scope", "Long Scope", 380, 0xcefbb8b9, "Magnifies further.", 9)),
            magazine(0x2b2bf784, { 0x4fe8c0f5, 0xe353389d, 0xd5149c20, 0x468e5a36 },
                P("extended_magazine", "Extended Magazine", 220, 0x58e0fedb, "Holds more rounds.")),
            handguard(0xd4afb193, P("short_barrel", "Rail Handguard", 180, 0x4482f9b0, RAIL),
                P("short_barrel", "Second Handguard", 150, 0xf83a78a8, "Changes the handguard.")),
            grip(P("vertical_grip", "Vertical Grip", 110, 0x53f74b88, "Adds an upright front grip."),
                P("vertical_grip", "Angled Grip", 110, 0x9308ffa4, "Adds an angled front grip.")),
            barrel(0x276d19eb, P("short_barrel", "Second Barrel", 200, 0xeda1a655, "Changes the barrel."),
                P("short_barrel", "Third Barrel", 220, 0x3bf0c2f2, "Changes the barrel.")),
        } },
    }

    -- two parts may share an icon: ownership goes by the part id, so a repeat gets its mod id appended
    for _, def in C.WEAPON_MODS do
        local taken: { [string]: boolean } = {}
        for _, slot in def.slots do
            for _, part in slot.parts do
                part.icon = part.id
                -- the factory part counts too: a bought part with its id would read back as "Standard"
                if part.price ~= nil and taken[part.icon] then
                    part.id = string.format("%s_%08x", part.icon, part.mod)
                end
                taken[part.icon] = true
            end
        end
    end

    V.mods_off = false -- true after a failed native call

    local function saved(weapon: string): any
        local a = V.armory
        a.mods = a.mods or {}
        a.mods[weapon] = a.mods[weapon] or { owned = {}, on = {} }
        local s = a.mods[weapon]
        s.owned, s.on = s.owned or {}, s.on or {}
        return s
    end

    local function mounted(weapon: string, slot: any): any
        local id = saved(weapon).on[slot.id]
        for _, part in slot.parts do
            if part.id == id then
                return part
            end
        end
        return slot.parts[1] -- the factory choice is first
    end

    local function part_call(hash: string, gun: string, mod: number)
        local ok = call(hash, "h,sbuf->b", gun, V.part_array(mod))
        if not ok then
            V.mods_off = true
            log("modify: part native failed, weapon mods off")
        end
    end

    -- the list is not readable from Luau: take off every other part of the slot, then put the wanted one on
    local function apply(weapon: string, gun: string)
        for _, slot in C.WEAPON_MODS[weapon].slots do
            if saved(weapon).on[slot.id] == nil then
                continue -- never chosen: leave the factory state alone
            end
            local want = mounted(weapon, slot)
            for _, mod in slot.also or {} do
                if not V.mods_off then
                    part_call("0x6F96CA1470CDD36D", gun, mod)
                end
            end
            for _, part in slot.parts do
                if part.mod ~= nil and part ~= want and not V.mods_off then
                    part_call("0x6F96CA1470CDD36D", gun, part.mod) -- _REMOVE_WEAPON_OBJECT_COMPONENTS
                end
            end
            if want.mod ~= nil and not V.mods_off then
                part_call("0x7EB4D8252084C7E1", gun, want.mod) -- _ADD_WEAPON_OBJECT_COMPONENTS
            end
        end
    end

    function V.fit_mods(weapon: string, gun: string)
        if C.WEAPON_MODS[weapon] ~= nil and not V.mods_off then
            apply(weapon, gun)
        end
    end

    -- the held weapon's object and its model (u64; not the joaat of the model's name, so it is learned, not typed in)
    -- floated: the store's detached weapon, which is no longer the held one
    local function held(me: string, floated: string?): (string?, string?)
        local ok, gun = true, floated
        if floated == nil then
            ok, gun = call("WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX", "h,i32->h", me, 0)
        end
        if not (ok and valid(gun)) then
            return nil, nil
        end
        local ok_m, model = call("ENTITY::GET_ENTITY_MODEL", "h->u64", gun)
        return gun, if ok_m then tostring(model) else nil
    end

    local last_gun: string? = nil
    local again: number? = nil

    -- every tick: a weapon drawn anew is a new object without our parts
    function V.mod_tick(me: string, dt: number)
        if V.mods_off or not M.on_duty() then
            last_gun = nil
            return
        end
        -- the Modify panel has had this weapon in the officer's hand for a while: that is its model
        local p = V.panel
        local floated = p ~= nil and p.id == "modify" and V.closeup_gun_id == p.weapon.id
        local gun, model = held(me, if floated then V.closeup_gun else nil)
        if gun == nil or model == nil then
            last_gun = nil
            return
        end
        if p ~= nil and p.id == "modify" and p.t > 2.5 and saved(p.weapon.id).model ~= model then
            saved(p.weapon.id).model = model
            vise.storage.set("armory", V.armory)
            V.mods_dirty = true
            log("modify: " .. p.weapon.id .. " model is " .. model)
        end
        if again ~= nil then
            again -= dt
        end
        if gun == last_gun and not V.mods_dirty and (again == nil or again > 0) then
            return
        end
        for weapon in C.WEAPON_MODS do
            local mine = saved(weapon)
            if mine.model == model and next(mine.owned) ~= nil then
                apply(weapon, gun)
                -- once more shortly after a new object: it may not take parts in its first frame
                again = if gun ~= last_gun then 0.5 else nil
                log("modify: parts mounted on " .. weapon)
            end
        end
        last_gun, V.mods_dirty = gun, false
    end

    -- ---------------------------------------------------------------------
    -- The panel
    -- ---------------------------------------------------------------------
    local function state(p: any, slot: any, part: any): string
        if mounted(p.weapon.id, slot) == part then
            return "equipped"
        end
        if part.price == nil or saved(p.weapon.id).owned[part.id] then
            return "owned"
        end
        return if p.rank < (part.rank or 1) then "locked" elseif V.pay < part.price then "poor" else "price"
    end

    local function pick(p: any)
        local slot = C.WEAPON_MODS[p.weapon.id].slots[p.slot]
        local part = slot.parts[p.sel]
        local st = state(p, slot, part)
        if st == "locked" or st == "poor" then
            p.shake = M.clock_s()
            return
        end
        if st == "equipped" then
            return
        end
        local s = saved(p.weapon.id)
        if st == "price" then
            V.pay -= part.price
            vise.storage.set("duty_pay", V.pay)
            s.owned[part.id] = true
            log(string.format("modify: bought %s for $%d, $%d left", part.id, part.price, V.pay))
        end
        s.on[slot.id] = part.id
        vise.storage.set("armory", V.armory)
        V.mods_dirty = true
    end

    local function step(p: any, dt: number): boolean
        p.t += dt
        if p.leave or not M.on_duty() then
            return false
        end
        local I = V.UI.input
        V.block_controls()
        V.closeup(p.weapon.id) -- keeps the camera up
        local slots = C.WEAPON_MODS[p.weapon.id].slots
        local parts = slots[p.slot].parts
        if I.pressed("left") or I.pressed("right") then
            p.slot = (p.slot - 1 + (if I.pressed("left") then -1 else 1)) % #slots + 1
            p.sel = 1
        elseif I.pressed("up") then
            p.sel = (p.sel - 2) % #parts + 1
        elseif I.pressed("down") then
            p.sel = p.sel % #parts + 1
        elseif I.pressed("accept") then
            pick(p)
        elseif I.pressed("back") then
            if V.open_panel("store", p.rank) then
                V.panel.sel = p.card
                return true
            end
            return false
        end
        return true
    end

    local PER_PAGE = 4

    -- smaller than the design: the header shrinks into the top corners, the lower panel towards the bottom middle
    local K = 0.8
    local function fit(x: number, y: number): (number, number)
        if y < 500 then
            return if x < 1280 then x * K else 2560 - (2560 - x) * K, y * K
        end
        return 1280 + (x - 1280) * K, 1440 - (1440 - y) * K
    end

    local function paint(p: any, is_top: boolean)
        if not is_top then
            return
        end
        local Draw = V.UI.draw
        local function at(x: number, y: number): (number, number)
            return V.store_at(fit(x, y))
        end
        local function box(x: number, y: number, w: number, h: number, c: any, r: number?)
            local bx, by = fit(x, y)
            V.store_box(bx, by, w * K, h * K, c, if r then r * K else nil)
        end
        local function write(text: string, x: number, y: number, cap: number, c: any, align: string?, face: string?)
            local wx, wy = fit(x, y)
            V.store_write(text, wx, wy, cap * K, c, align, face)
        end
        -- a line of the design: text of `size` px centred in a box of height h
        local function line(text: string, x: number, y: number, h: number, size: number, c: any, align: string?, face: string?)
            local cap = size * 0.72
            write(text, x, y + (h - cap) / 2, cap, c, align, face)
        end
        Draw.set_alpha(math.clamp(p.t / 0.14, 0, 1))
        if V.closeup_live then
            local _, top = at(0, 228)
            local _, bottom = at(0, 816)
            Draw.rect(0, 0, Draw.width(), top, C.G_D)
            Draw.rect(0, bottom, Draw.width(), Draw.height() - bottom, C.G_D)
        else
            Draw.rect(0, 0, Draw.width(), Draw.height(), C.G_D)
        end
        local slots = C.WEAPON_MODS[p.weapon.id].slots
        local slot = slots[p.slot]
        local parts = slot.parts
        local part = parts[p.sel]
        local st = state(p, slot, part)

        box(90, 84, 9, 124, C.G_C, 4)
        line("MODIFY WEAPON", 127, 71, 96, 76, C.G_W)
        line(string.upper(p.weapon.text), 128, 165, 56, 42, C.G_C)
        line("DUTY PAY", 2468, 70, 48, 35, C.G_M, "right")
        local short = p.shake ~= nil and M.clock_s() - p.shake < 0.8
        line(V.money(V.pay), 2470, 114, 108, 86, if short then C.G_H else C.G_C, "right")

        local w = 1692 / #slots - 16
        for i, s in slots do
            local on = i == p.slot
            local x = 90 + (i - 1) * (w + 16)
            box(x, 840, w, 78, C.G_S, 10)
            line(s.text, x + 98, 855, 52, 36, if on then C.G_C else C.G_M)
            if on then
                box(x, 915, w, 5, C.G_C, 2)
            end
        end

        local first = (p.sel - 1) // PER_PAGE * PER_PAGE
        for i = first + 1, math.min(first + PER_PAGE, #parts) do
            local row = parts[i]
            local rs = state(p, slot, row)
            local on = i == p.sel
            local y = 944 + (i - first - 1) * 76
            box(90, y, 1676, 68, if on then C.G_P else C.G_S, 9)
            line(row.name, 194, y + 8, 48, 34, if on then C.G_INK else C.G_W, nil, "plain")
            local word = if rs == "equipped" then "EQUIPPED" elseif rs == "owned" then "OWNED"
                elseif rs == "locked" then "RANK " .. tostring(row.rank) elseif rs == "poor" then "TOO EXPENSIVE" else nil
            if word ~= nil then
                local col = if on then C.G_INK elseif rs == "equipped" then C.G_C elseif rs == "owned" then C.G_M else C.G_H
                line(word, 1470, y + 14, 44, 30, col, "right")
            end
            line(V.money(row.price or 0), 1728, y + 12, 48, 36, if on then C.G_INK else C.G_W, "right")
        end

        box(1830, 840, 640, 400, C.G_S, 18)
        line(string.upper(part.name), 1872, 868, 68, if #part.name > 12 then 40 else 51, C.G_W)
        line(V.money(part.price or 0), 2428, 872, 60, 44, C.G_C, "right")
        box(1872, 952, 556, 2, C.G_T)
        line(part.desc, 2150, 1090, 48, 30, C.G_W, "center", "plain")
        line(string.format("%02d / %02d", p.sel, #parts), 1872, 1168, 44, 31, C.G_M)

        box(90, 1276, 2380, 2, C.G_T)
        line("LEFT / RIGHT  Slot     UP / DOWN  Part", 90, 1312, 56, 35, C.G_M, nil, "plain")
        local back = { key = "ui_back", label = "Back" }
        local rx, ry = at(2420, 1340)
        local bx = rx - V.draw_prompt(back, 0, ry - 16, 32 * K, true)
        V.draw_prompt(back, bx, ry - 16, 32 * K)
        if st == "price" or st == "owned" then
            local accept = { key = "ui_ok", label = if st == "price" then "Buy" else "Equip" }
            V.draw_prompt(accept, bx - 32 - V.draw_prompt(accept, 0, ry - 16, 32 * K, true), ry - 16, 32 * K)
        end
        V.draw_mod_images(p)
        Draw.set_alpha(1)
    end

    -- the design's icons, drawn last inside paint
    function V.draw_mod_images(p: any)
        local function image(name: string, x: number, y: number, size: number, c: any)
            local ix, iy = V.store_at(fit(x, y))
            V.picture("leonida_patrol/mods/" .. name .. ".png", ix, iy, size * 0.75 * K, size * 0.75 * K, { c[1], c[2], c[3], 1 })
        end
        local slots = C.WEAPON_MODS[p.weapon.id].slots
        local w = 1692 / #slots - 16
        for i, s in slots do
            image("slots/" .. s.id, 90 + (i - 1) * (w + 16) + 22, 850, 56, if i == p.slot then C.G_C else C.G_M)
        end
        local parts = slots[p.slot].parts
        local first = (p.sel - 1) // PER_PAGE * PER_PAGE
        for i = first + 1, math.min(first + PER_PAGE, #parts) do
            image("parts/" .. parts[i].icon, 111, 949 + (i - first - 1) * 76, 58, if i == p.sel then C.G_INK else C.G_W)
        end
        image("parts/" .. parts[p.sel].icon, 2090, 966, 120, C.G_W)
    end

    -- from the store, for a weapon that is owned and has parts
    function V.open_modify(weapon: any, card: number, rank: number): boolean
        if V.mods_off or C.WEAPON_MODS[weapon.id] == nil or not V.armory.owned[weapon.id] then
            return false
        end
        return V.panel_open({ id = "modify", weapon = weapon, card = card, rank = rank, slot = 1, sel = 1,
            step = step,
            paint = function(p: any, is_top: boolean)
                V.record(paint, p, is_top)
            end })
    end
end
