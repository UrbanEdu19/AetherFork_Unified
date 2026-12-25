-- Part of leonida_patrol.luau; the main script calls the returned function once with the helpers it needs.
-- Station map markers, map names and saving the marked stations.
return function(M: any)
local C, V = M.C, M.V
local GameUI = M.GameUI
local log = M.log
local call = M.call
local hidden_builtins = M.hidden_builtins
local stations = M.stations
local station_blips = M.station_blips
local station_prompts = M.station_prompts
type Station = { x: number, y: number, z: number, kind: string, builtin: string? }
-- ---------------------------------------------------------------------------
-- Blips and prompts
-- ---------------------------------------------------------------------------

local function remove_blip(id: number?)
    if id ~= nil then
        V.followed[id] = nil
        GameUI.remove_blip(id)
    end
end

local function remove_prompt(p: any)
    if type(p) == "table" then
        pcall(function()
            p:remove()
        end)
    end
end

-- The map can only show the game's own blip icons, and no police icon is known
-- for 1.0.2.1, so stations get a coloured marker on the map (white = police,
-- yellow = sheriff) and our own shield / star badge on screen (see on_hud).
C.STATION_BLIP_SCALE = 1.6 -- bigger than the game's own markers, so ours stand out

-- A blip's name must be one of the game's text labels. Each station borrows the
-- label of the police impound lot nearest to it (impounds sit next to their
-- stations) and VISE::_SET_TEXT_LABEL gives that label the station's name, such
-- as "Key Lento Police Department". Places, label hashes and coordinates come
-- from VISE's world POI catalog (plugins/vise-menu/src/world_poi_catalog.hpp).
-- `full` replaces "<place> Police/Sheriff's Department" where that reads wrong.
C.IMPOUNDS = {
    { place = "Ambrosia", taken = true, label = 0x6D169DCE, x = -2888.3, y = 4299.7 },
    { place = "Capri", taken = true, label = 0x293960CF, x = -7095.4, y = 248.7 },
    { place = "Hamlet", label = 0x1A2BB80F, x = -2678.0, y = -3583.6 },
    { place = "Key Lento", label = 0x89928CB0, x = -2779.9, y = -6201.7 },
    { place = "Leonard County", label = 0x49D69AD9, x = 146.1, y = 4096.9 },
    { place = "Leonida", label = 0xD3BDF462, x = -2546.4, y = 7919.4, full = "Leonida Highway Patrol" },
    { place = "Port Gellhorn", label = 0xBBCE07EB, x = -6246.4, y = 3168.4 },
    { place = "Vice Beach", taken = true, label = 0x0BFA5526, x = 1344.9, y = 2573.6 },
    { place = "Vice Beach", label = 0x1765E4E1, x = 1464.0, y = 381.6 },
    { place = "Vice City", label = 0x6F84BD46, x = -1253.7, y = -1382.9 },
    { place = "Vice-Dale", label = 0x1AFC6C9A, x = -743.0, y = 719.2 },
}
C.IMPOUND_MATCH_M = 600 -- a station takes the name of an impound this close

local function department(kind: string): string
    return if kind == "sheriff" then "Sheriff's Department" else "Police Department"
end

-- the impound that names a station, or nil when none is close enough
local function station_impound(s: Station): any
    local own = s :: any
    if own.label ~= nil then
        return { label = own.label, full = own.name } -- a built-in station with its own name
    end
    local best, best_d = nil, C.IMPOUND_MATCH_M
    for _, imp in C.IMPOUNDS do
        local dx, dy = s.x - imp.x, s.y - imp.y
        local d = math.sqrt(dx * dx + dy * dy)
        if d < best_d and not imp.taken then
            best, best_d = imp, d
        end
    end
    return best
end

local function station_name(s: Station): string
    local imp = station_impound(s)
    if imp == nil then
        return department(s.kind)
    end
    return imp.full or (imp.place .. " " .. department(s.kind))
end

local set_labels: { number } = {} -- label hashes this script gave words

local function text_buffer(words: string): buffer
    local b = buffer.create(#words + 1) -- zero-filled, so the last byte is the NUL
    buffer.writestring(b, 0, words)
    return b
end

local function clear_station_labels()
    for _, hash in set_labels do
        pcall(vise.native.call, "VISE::_CLEAR_TEXT_LABEL", "u32->b", hash)
    end
    set_labels = {}
end

-- give every station's borrowed label the station's name (first station wins
-- when two share an impound)
local function set_station_labels()
    clear_station_labels()
    local used: { [number]: boolean } = {}
    for _, s in stations do
        local imp = station_impound(s)
        if imp ~= nil and not used[imp.label] then
            used[imp.label] = true
            local words = station_name(s)
            local ok, shown = pcall(vise.native.call, "VISE::_SET_TEXT_LABEL", "u32,buf->b", imp.label, text_buffer(words))
            if ok then
                table.insert(set_labels, imp.label)
            end
            log(string.format("map name %q: %s", words, if ok then tostring(shown) else "error " .. tostring(shown)))
        end
    end
end

local function clear_station_markers()
    for _, id in station_blips do
        remove_blip(id)
    end
    table.clear(station_blips)
    for _, p in station_prompts do
        remove_prompt(p)
    end
    table.clear(station_prompts)
end

local function refresh_station_blips()
    clear_station_markers()
    for i, s in stations do
        local id, err = GameUI.blip({
            coords = { x = s.x, y = s.y, z = s.z },
            style = C.BLIP_STYLE_WAYPOINT,
            color = if s.kind == "sheriff" then C.COLOR_YELLOW else C.COLOR_WHITE,
            scale = C.STATION_BLIP_SCALE,
            icon = if s.kind == "sheriff" then "sheriff_station" else "police_station",
        })
        if id ~= nil then
            station_blips[i] = id
            local imp = station_impound(s)
            if imp ~= nil then
                call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", id, imp.label)
            end
        end
        log(string.format("map marker %s at (%.1f, %.1f): %s", s.kind, s.x, s.y,
            if id ~= nil then "blip " .. tostring(id) else "failed: " .. tostring(err)))
    end
end

-- a save load can wipe script blips: put them back when one has gone
local function check_station_blips()
    for i, s in stations do
        local id = station_blips[i]
        local ok, bx, by = false, nil, nil
        if id ~= nil then
            ok, bx, by = call("MAP::GET_BLIP_COORDS", "i32->v3", id)
        end
        if not ok or type(bx) ~= "number" or math.abs(bx - s.x) > 5 or math.abs((by :: number) - s.y) > 5 then
            refresh_station_blips()
            return
        end
    end
end


local function save_stations()
    local list = {}
    for _, s in stations do
        if s.builtin == nil then -- built-in stations come from the mod, not the save
            table.insert(list, { x = s.x, y = s.y, z = s.z, kind = s.kind })
        end
    end
    vise.storage.set("stations", list)
    vise.storage.remove("station")
    local hidden = {}
    for id in hidden_builtins do
        table.insert(hidden, id)
    end
    table.sort(hidden)
    vise.storage.set("hidden_builtin_stations", hidden)
end

V.remove_blip = remove_blip
V.remove_prompt = remove_prompt
V.station_name = station_name
V.clear_station_labels = clear_station_labels
V.set_station_labels = set_station_labels
V.clear_station_markers = clear_station_markers
V.refresh_station_blips = refresh_station_blips
V.check_station_blips = check_station_blips
V.save_stations = save_stations
end
