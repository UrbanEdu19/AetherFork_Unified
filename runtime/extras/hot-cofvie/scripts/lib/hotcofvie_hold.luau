-- A person's model outfit, held while the mod may change her look (2026-12-14, the lead's test in the game). A person the
-- game made wears one of her model's own outfits (PED::_GET_EQUIPPED_OUTFIT_FOR_PED: Pricilla Pace's 3F4D392B). Our
-- first rebuild of her look replaces it (it reads 00000000 after), the game then frees that outfit's clothes, and the
-- items of hers that only it kept loaded stay listed in every later build of ours, her keeper's put-back too, but are
-- not drawn (`lookcheck`: 13 of her own items, body items and her areola, for good). Held from before our first change
-- through VISE::_REQUEST_MODEL_OUTFIT (VISE's contract: while the request is held, that outfit's clothes stay loaded),
-- nothing was lost: the profile one style a build, then 45 of 45 in use.
--
-- The scripts hold it (our host refuses VISE's own native ids, 0x5649...; the core could do it itself after a host
-- change and a restart). Who: the people the scripts take on (a meetup's, a street pickup, the club's double) when they
-- take them on, and every person the core names as one it may change ("candidate <lo> <hi> <why>": selected, focused,
-- the Hot coffee page's partner, a profile, a survey, a first change). One log line each way:
--   outfit hold <lo> <hi>: model <m> outfit <o> held (<why>)[, loaded after N s | , not loaded after 15 s]
--   outfit hold <lo> <hi>: none to hold (<why>: she wears no outfit of her model's | refused | ...)
--   outfit hold <lo> <hi>: let go (she is gone | the scripts unload | the oldest of CAP | asked)
--
--   Hold.ped(ped, lo, hi, why, now, log)   request and hold hers, once (again: only marks her used)
--   Hold.tick(now, log)                    about once a second: the loads, and the people no longer in the world
--   Hold.release(lo, hi, why, log)         let hers go (tests)
--   Hold.releaseAll(why, log)              hers and the sources
--
-- Source models (Order 27, 2026-12-14): the model that owns a body part (the people data's tones: VISF's tone table,
-- ideas only) has its outfit requested and held while anyone wears its parts, so the parts' records are loaded when our
-- build takes them (the vulva items were refused on every body without them, Order 20). One request per source model,
-- shared; let go when none of its users is in the world any more. One log line each way:
--   outfit source <model>: outfit <o> held (<why>), loaded after N s | none to hold (<why>)
--   outfit source <model>: let go (<why>)
--   Hold.source(model, outfits, key, ped, why, now, log) -> "loaded" | "loading" | "unknown" | "refused"
--                                          model "0x...", outfits: its own outfits known (the people data's
--                                          source_outfits); key "lo hi": the user
--
-- Natives: call these from vise.on_tick only.
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on
local Hold = {}

local CAP = 24              -- people held at once (the least used let go first)
local LOAD_LONGEST = 15     -- s: a request not loaded by then is said so (and still held)
local NO_REQUEST = string.rep("\0", 16)

local held = {}   -- ["lo hi"] = { ped, req, model, outfit, at, used, why, said }
local SOURCE_OUTFITS = 16   -- a source model's outfits held at most (2026-12-15: its parts may sit in different ones)
local sources = {}   -- ["0x..."] = { reqs = { { outfit, req } }, users = { ["lo hi"] = ped }, at, why, said, loaded }
local noSource = {}  -- ["0x..."] = "unknown" | "refused": said once
local none = {}   -- ["lo hi"] = true: said once that there was none to hold

local function native(name, signature, ...)
    local ok, value = Perf.ncall(name, signature, ...)
    if ok then return value end
    return nil
end

local function letGo(key, why, log)
    local h = held[key]
    if not h then return false end
    held[key] = nil
    Perf.ncall("MISC::_RELEASE_OUTFIT_REQUEST", "h->", h.req)
    log(string.format("outfit hold %s: let go (%s)", key, why))
    return true
end

function Hold.ped(ped, lo, hi, why, now, log)
    local key = string.upper(lo) .. " " .. string.upper(hi)
    if held[key] then
        held[key].used = now
        return true
    end
    if none[key] then return false end
    if native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) ~= true then return false end
    local model = native("ENTITY::GET_ENTITY_MODEL", "h->u64", ped)
    local outfit = native("PED::_GET_EQUIPPED_OUTFIT_FOR_PED", "h->u32", ped)
    if model == nil or outfit == nil then
        log(string.format("outfit hold %s: none to hold (%s: her model or outfit was not read)", key, why))
        none[key] = true
        return false
    end
    if outfit == 0 then
        log(string.format("outfit hold %s: none to hold (%s: she wears no outfit of her model's)", key, why))
        none[key] = true
        return false
    end
    local ok, req = Perf.ncall("VISE::_REQUEST_MODEL_OUTFIT", "u64,u32->h", model, outfit)
    if not ok or req == nil or req == NO_REQUEST then
        log(string.format("outfit hold %s: none to hold (%s: model %s outfit %08X %s)", key, why, tostring(model), outfit,
            if not ok then "VISE::_REQUEST_MODEL_OUTFIT failed: " .. tostring(req) else "refused"))
        none[key] = true
        return false
    end
    -- the cap: the least used let go first
    local count, oldest, oldestAt = 0, nil, math.huge
    for k, h in pairs(held) do
        count += 1
        if h.used < oldestAt then oldest, oldestAt = k, h.used end
    end
    if count >= CAP and oldest then letGo(oldest, string.format("the least used of %d held", CAP), log) end
    held[key] = { ped = ped, req = req, model = model, outfit = outfit, at = now, used = now, why = why, said = false }
    Hold.tick(now, log)   -- loaded already (she wears it): said at once
    return true
end

local function allLoaded(s)
    for _, r in ipairs(s.reqs) do
        if native("MISC::_HAS_OUTFIT_REQUEST_LOADED", "h->b", r.req) ~= true then return false end
    end
    return true
end

local function outfitNames(s)
    local names = {}
    for _, r in ipairs(s.reqs) do table.insert(names, string.format("%08X", r.outfit)) end
    return table.concat(names, " ")
end

-- Every known outfit of a source model requested and held (up to SOURCE_OUTFITS; those the game refuses left out);
-- "loaded" once all held ones are
function Hold.source(model, outfits, key, ped, why, now, log)
    local s = sources[model]
    if s then
        s.users[key] = ped
        if not s.loaded then s.loaded = allLoaded(s) end
        return if s.loaded then "loaded" else "loading"
    end
    if noSource[model] then return noSource[model] end
    if type(outfits) ~= "table" or #outfits == 0 then
        log(string.format("outfit source %s: none to hold (%s: no outfit of that model is known yet: `script outfit probe %s`)",
            model, why, (string.gsub(model, "^0x", ""))))
        noSource[model] = "unknown"
        return "unknown"
    end
    local reqs = {}
    for _, outfit in ipairs(outfits) do
        if #reqs >= SOURCE_OUTFITS then break end
        local ok, req = Perf.ncall("VISE::_REQUEST_MODEL_OUTFIT", "u64,u32->h", model, outfit)
        if ok and req ~= nil and req ~= NO_REQUEST then table.insert(reqs, { outfit = outfit, req = req }) end
    end
    if #reqs > 0 then
        sources[model] = { reqs = reqs, users = { [key] = ped }, at = now, why = why, said = false, loaded = false }
        return Hold.source(model, outfits, key, ped, why, now, log)
    end
    log(string.format("outfit source %s: none to hold (%s: the game refused its %d known outfit(s))", model, why, #outfits))
    noSource[model] = "refused"
    return "refused"
end

local function sourceGo(model, why, log)
    local s = sources[model]
    if not s then return end
    sources[model] = nil
    for _, r in ipairs(s.reqs) do Perf.ncall("MISC::_RELEASE_OUTFIT_REQUEST", "h->", r.req) end
    log(string.format("outfit source %s: let go (%s)", model, why))
end

function Hold.tick(now, log)
    for model, s in pairs(sources) do
        for key, ped in pairs(s.users) do
            if native("ENTITY::DOES_ENTITY_EXIST", "h->b", ped) ~= true then s.users[key] = nil end
        end
        if next(s.users) == nil then
            sourceGo(model, "nobody wears its parts", log)
        elseif not s.said then
            s.loaded = s.loaded or allLoaded(s)
            if s.loaded or now - s.at > LOAD_LONGEST then
                s.said = true
                log(string.format("outfit source %s: outfit %s held (%s), %s", model, outfitNames(s), s.why,
                    if s.loaded then string.format("loaded after %.1f s", now - s.at) else string.format("not loaded after %d s", LOAD_LONGEST)))
            end
        end
    end
    for key, h in pairs(held) do
        if native("ENTITY::DOES_ENTITY_EXIST", "h->b", h.ped) ~= true then
            letGo(key, "she is gone", log)
        elseif not h.said then
            local loaded = native("MISC::_HAS_OUTFIT_REQUEST_LOADED", "h->b", h.req) == true
            if loaded or now - h.at > LOAD_LONGEST then
                h.said = true
                log(string.format("outfit hold %s: model %s outfit %08X held (%s), %s", key, tostring(h.model), h.outfit, h.why,
                    if loaded then string.format("loaded after %.1f s", now - h.at)
                    else string.format("not loaded after %d s", LOAD_LONGEST)))
            end
        end
    end
end

function Hold.release(lo, hi, why, log)
    return letGo(string.upper(lo) .. " " .. string.upper(hi), why, log)
end

function Hold.releaseAll(why, log)
    local keys, models = {}, {}
    for key in pairs(held) do table.insert(keys, key) end
    for _, key in ipairs(keys) do letGo(key, why, log) end
    for model in pairs(sources) do table.insert(models, model) end
    for _, model in ipairs(models) do sourceGo(model, why, log) end
    return #keys + #models
end

return Hold
