-- Settings (private editor). The mod publishes its own values as storage "mod_defaults" and
-- lays storage "mod_settings" (only the changed rows, ranks by name) over them. Bad values are skipped.
return function(M)
    local C, V, log = M.C, M.V, M.log

    -- XP rewards, used by main and the modules as C.XP.<id>
    local XP = {
        { "transport", "Picked up by prisoner transport", 40 },
        { "booking", "Booked at the station", 80 },
        { "arrest", "Lawful arrest", 100 },
        { "wrongful_arrest", "Wrongful arrest", -50 },
        { "ticket_proof", "Ticket backed by a check", 50 },
        { "ticket", "Ticket without a check", 35 },
        { "ticket_contested", "Ticket that gets contested", -10 },
        { "let_go", "Let go someone you should arrest", -25 },
        { "warning", "Verbal warning", 5 },
        { "polite_stop", "Polite stop, driver was clean", 15 },
        { "force_review", "Use of force under review", -100 },
        { "deadly_force", "Unjustified deadly force", -500 },
        { "suspect_died", "Suspect did not survive", -25 },
        { "pursuit", "Pursuit ended", 50 },
        { "got_away", "Suspect got away", -15 },
        { "case_lost", "Court case dismissed", -40 },
        { "case_won", "Solid court case", 20 },
        { "officer_down", "Officer down: shooters stopped", 60 },
        { "dui_scene", "DUI arrest at an accident (tested)", 80 },
        { "dui_scene_untested", "DUI arrest at an accident (no test)", 20 },
    }
    C.XP = {}

    local function rank_name(xp_needed: number): string
        local name = C.RANKS[1].name
        for _, r in C.RANKS do
            if r.xp <= xp_needed then
                name = r.name
            end
        end
        return name
    end

    -- every editable row: section, id, shown name, the table it lives in and which key holds each field
    local rows: { any } = {}
    local function add(section: string, id: string, name: string, target: any, fields: { [string]: string })
        table.insert(rows, { section = section, id = id, name = name, t = target, f = fields })
    end

    for _, x in XP do
        C.XP[x[1]] = x[3]
        add("xp", x[1] :: string, x[2] :: string, C.XP, { value = x[1] :: string })
    end
    for _, e in C.EVENTS do
        add("xp", "event_" .. e.id, "Seen on radar: " .. e.id, e, { value = "xp" })
    end
    -- shop position: by price, until the editor says otherwise (same rule in the editor)
    local listed: { string } = {}
    for model in C.SHOP_CARS do
        table.insert(listed, model)
    end
    table.sort(listed, function(a: string, b: string): boolean
        local pa, pb = C.SHOP_CARS[a].price, C.SHOP_CARS[b].price
        return if pa ~= pb then pa < pb else a < b
    end)
    for i, model in listed do
        local car = C.SHOP_CARS[model]
        car.order = i
        add("cars", model, car.name, car, { price = "price", rank_xp = "xp", order = "order" })
    end
    for i, step in C.SHOP_OTHER do
        add("cars", "other" .. i, "Other patrol car, step " .. i, step, { price = "price", rank_xp = "xp" })
    end
    for _, w in C.ARMORY do
        add("weapons", w.id, w.text, w, { price = "price", rank = "rank" })
    end
    for weapon, def in C.WEAPON_MODS do
        for _, slot in def.slots do
            for _, part in slot.parts do
                if part.price ~= nil then
                    part.rank = part.rank or 1
                    add("parts", weapon .. "." .. part.id, weapon .. ": " .. part.name, part,
                        { price = "price", rank = "rank" })
                end
            end
        end
    end
    for _, item in C.LOCKER do
        if item.price ~= nil then
            add("shop", item.id, item.text, item, { price = "price" })
        end
    end
    add("shop", "locker_car", "Car from the locker room", C, { price = "LOCKER_CAR_PRICE" })
    add("shop", "car_part", "Police part on your car", C, { price = "SHOP_PART_PRICE" })
    add("shop", "car_paint", "Paint job", C, { price = "SHOP_PAINT_PRICE" })
    add("general", "pay_per_xp", "Duty pay ($) per XP", C, { value = "PAY_PER_XP" })
    for _, list in { C.OFFENSES, C.FOOT_OFFENSES } do
        for _, o in list do
            add("fines", o.text, o.text, o, { fine = "fine" })
        end
    end

    local defaults: any = { ranks = {}, xp = {}, cars = {}, weapons = {}, parts = {}, shop = {}, general = {}, fines = {} }
    for _, row in rows do
        local out: any = { id = row.id, name = row.name }
        for field, key in row.f do
            if field == "rank" then
                out.rank = C.RANKS[row.t[key]].name
            elseif field == "rank_xp" then
                out.rank = rank_name(row.t[key])
            else
                out[field] = row.t[key]
            end
        end
        table.insert(defaults[row.section], out)
    end
    for _, list in defaults do
        table.sort(list, function(a, b) return a.id < b.id end)
    end
    for _, r in C.RANKS do
        table.insert(defaults.ranks, { name = r.name, xp = r.xp })
    end
    vise.storage.set("mod_defaults", defaults)

    local function number(v: any, min: number): number?
        return if type(v) == "number" and v >= min and v <= 1e7 then v else nil
    end
    -- money and XP are whole numbers (only the pay factor may be a fraction)
    local function whole(v: any, min: number): number?
        local n = number(v, min)
        return if n then math.floor(n + 0.5) else nil
    end

    -- ranks: the whole list or nothing (first at 0, rising, unique names)
    local function good_ranks(list: any): { any }?
        if type(list) ~= "table" or #list == 0 then
            return nil
        end
        local out, seen, last = {}, {}, -1
        for i, r in list do
            if type(r) ~= "table" or type(r.name) ~= "string" or r.name == "" or seen[r.name] then
                return nil
            end
            local xp = whole(r.xp, 0)
            if xp == nil or xp <= last or (i == 1 and xp ~= 0) then
                return nil
            end
            seen[r.name], last = true, xp
            table.insert(out, { name = r.name, xp = xp })
        end
        return out
    end

    local saved: any = vise.storage.get("mod_settings")
    if type(saved) ~= "table" then
        saved = require("leonida_patrol_tuning") -- the released values
    end
    local old = C.RANKS
    local ranks = good_ranks(saved.ranks)
    if saved.ranks ~= nil and ranks == nil then
        log("settings: the rank list is not usable, keeping the built-in ranks")
    end
    C.RANKS = ranks or old

    local index: { [string]: number } = {}
    for i, r in C.RANKS do
        index[r.name] = i
    end
    -- a built-in requirement follows its XP into the new list: the first rank with at least that much XP
    local function by_xp(xp_needed: number): number
        for i, r in C.RANKS do
            if r.xp >= xp_needed then
                return i
            end
        end
        return #C.RANKS
    end
    if ranks ~= nil then
        for _, row in rows do
            if row.f.rank ~= nil then
                row.t.rank = by_xp(old[row.t.rank].xp)
            elseif row.f.rank_xp ~= nil then
                -- cars ask for XP: take the XP of the rank the showroom now names for them
                local need = 0
                for _, r in C.RANKS do
                    if r.xp <= row.t.xp then
                        need = r.xp
                    end
                end
                row.t.xp = need
            end
        end
    end

    local changed = 0
    for _, row in rows do
        local list = saved[row.section]
        local set = if type(list) == "table" then list[row.id] else nil
        if type(set) == "table" then
            for field, key in row.f do
                local value: any = nil
                if field == "rank" then
                    value = index[set.rank]
                elseif field == "rank_xp" then
                    local i = index[set.rank]
                    value = if i then C.RANKS[i].xp else nil
                elseif field == "value" then
                    value = if key == "PAY_PER_XP" then number(set.value, 0) else whole(set.value, -1e7)
                else
                    value = whole(set[field], 0)
                end
                if value ~= nil then
                    row.t[key] = value
                    changed += 1
                end
            end
        end
    end
    -- the locker's refuel row holds its own copy of the fuel price
    for _, item in C.LOCKER do
        if item.id == "refuel" then
            C.FUEL_PRICE = item.price
        end
    end
    V.settings_changed = changed
    if changed > 0 or ranks ~= nil then
        log(string.format("settings: %d ranks, %d changed values", #C.RANKS, changed))
    end
end
