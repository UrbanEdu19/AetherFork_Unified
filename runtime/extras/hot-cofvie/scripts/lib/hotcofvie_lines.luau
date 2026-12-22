-- Hot CofVIe's lines for the scripts (1.3.3, the lead's item I; DESIGN-dialogue.md): the core's table (lines\en.ini in the
-- mod folder, plugin/core_lines.inl), read at load in pages (`quiet lines page <n>`: the bridge answers 4 KB at most) and
-- picked the core's way: <key>.<kind> first, then <key>; a variant at random, never the one picked last for that key;
-- {name} {call} {price} {n} {reason} {s} filled from the caller's values. No sentence anyone says is kept in the scripts.
--
--   Lines.load(run, done)          run = Bridge.run; done(keys, pages) once every page is in (no answer: done(0, 0))
--   Lines.text(key, kind, vars)    the line, filled from vars ({ name = ..., price = ... }); "" when there is none (said
--                                  once through the log given to Lines.setLog)
--   Lines.say(key, kind, vars)     the same, shown on the mod's line at the top right (`say`); "" is not shown
--   Lines.loaded() -> bool         Lines.setLog(fn)
--   Lines.parse(lines, into) -> the page count from one answer (nil: not an answer of `lines page`)
--   Lines.choose(n, last, roll)    the index (1..n) never `last` when there is another
--   Lines.selftest() -> a list of the failures
local Bridge = require("hotcofvie_bridge")

local Lines = {}

local tbl = {}      -- key -> { variants }
local last = {}     -- key found -> the index picked last
local said = {}     -- the missing keys said once
local loaded = false
local log = function(_) end

function Lines.setLog(fn) log = fn or function(_) end end
function Lines.loaded() return loaded end

local function trim(s) return (string.gsub(s, "^%s*(.-)%s*$", "%1")) end

local function split(value)
    local out = {}
    for part in string.gmatch(value .. "|", "([^|]*)|") do
        local t = trim(part)
        if t ~= "" then table.insert(out, t) end
    end
    return out
end

function Lines.parse(lines, into)
    local pages = nil
    for _, l in ipairs(lines or {}) do
        local n = string.match(l, "^lines: page %d+ of (%d+)$")
        if n then pages = tonumber(n) end
        local k, v = string.match(l, "^lines: ([%w%._]+) = (.+)$")
        if k then
            local vars = split(v)
            if #vars > 0 then into[k] = vars end
        end
    end
    return pages
end

function Lines.load(run, done)
    local got = {}
    local function page(i)
        run("quiet lines page " .. i, function(lines)
            local pages = Lines.parse(lines, got)
            if pages == nil then   -- no answer (an older core, or none)
                done(0, 0)
                return
            end
            if i + 1 < pages then
                page(i + 1)
                return
            end
            tbl, last, said, loaded = got, {}, {}, true
            local n = 0
            for _ in pairs(got) do n += 1 end
            done(n, pages)
        end)
    end
    page(0)
end

function Lines.choose(n, lastI, roll)
    if n <= 1 then return 1 end
    if lastI == nil or lastI < 1 or lastI > n then return (roll % n) + 1 end
    local i = (roll % (n - 1)) + 1
    if i >= lastI then i += 1 end
    return i
end

-- The line from a table (the selftest gives its own); missing: "" and true
function Lines.pickFrom(t, lastOf, key, kind, vars, roll)
    local found, v = key, nil
    if kind and kind ~= "" then
        v = t[key .. "." .. kind]
        if v then found = key .. "." .. kind end
    end
    if not v then
        v = t[key]
        found = key
    end
    if not v then return "", true end
    local i = Lines.choose(#v, lastOf[found], roll)
    lastOf[found] = i
    local s = v[i]
    for name, value in pairs(vars or {}) do
        s = string.gsub(s, "{" .. name .. "}", (string.gsub(tostring(value), "%%", "%%%%")))
    end
    return s, false
end

function Lines.text(key, kind, vars)
    local s, missing = Lines.pickFrom(tbl, last, key, kind, vars, math.random(0, 999999))
    if missing then
        local k = key .. "/" .. tostring(kind or "")
        if not said[k] then
            said[k] = true
            log("lines: no line for " .. key .. (if kind then " / " .. kind else "") .. (if loaded then "" else " (the lines are not loaded yet)"))
        end
    end
    return s
end

function Lines.say(key, kind, vars)
    local s = Lines.text(key, kind, vars)
    if s ~= "" then Bridge.run("say " .. s) end
    return s
end

function Lines.selftest()
    local bad = {}
    local t = {}
    local pages = Lines.parse({ "lines: page 0 of 2", "lines: a.b.lucia = One | Two | Three", "lines: a.b = Plain {name}",
        "lines: c = It is {price}, {name}.", "noise", "lines: d =  |  " }, t)
    if not (pages == 2 and t["a.b.lucia"] and #t["a.b.lucia"] == 3 and t["a.b"] and t.c and t.d == nil) then table.insert(bad, "parse") end
    if Lines.parse({ "something else" }, {}) ~= nil then table.insert(bad, "not an answer") end
    -- never the same twice in a row, all reached; the kind first, then the key; the names filled ($ and % kept)
    local lastOf, prev, repeat_, seen = {}, nil, false, {}
    for r = 1, 60 do
        local s = Lines.pickFrom(t, lastOf, "a.b", "lucia", nil, (r * 7919) % 1000)
        if s == prev then repeat_ = true end
        prev = s
        seen[s] = true
    end
    local n = 0
    for _ in pairs(seen) do n += 1 end
    if repeat_ or n ~= 3 then table.insert(bad, "variants") end
    local plain = Lines.pickFrom(t, {}, "a.b", "made", { name = "Ana" }, 1)
    local price = Lines.pickFrom(t, {}, "c", nil, { price = "$60", name = "100%" }, 1)
    local none, missing = Lines.pickFrom(t, {}, "zzz", "lucia", nil, 1)
    if plain ~= "Plain Ana" or price ~= "It is $60, 100%." or none ~= "" or not missing then table.insert(bad, "pick") end
    for lastI = 1, 4 do
        for roll = 0, 11 do
            if Lines.choose(4, lastI, roll) == lastI then table.insert(bad, "choose") break end
        end
    end
    -- loading in pages: two pages asked in turn, then loaded; no answer: nothing
    local asked = {}
    local answers = { ["quiet lines page 0"] = { "lines: page 0 of 2", "lines: x = X" }, ["quiet lines page 1"] = { "lines: page 1 of 2", "lines: y = Y" } }
    local got = nil
    local wasT, wasL, wasS, wasLoaded = tbl, last, said, loaded
    Lines.load(function(cmd, cb) table.insert(asked, cmd) cb(answers[cmd]) end, function(keys, p) got = { keys, p } end)
    local ok = got and got[1] == 2 and got[2] == 2 and #asked == 2 and tbl.x and tbl.y and loaded
    tbl, last, said, loaded = wasT, wasL, wasS, wasLoaded
    local gone = nil
    Lines.load(function(_, cb) cb(nil) end, function(keys, p) gone = { keys, p } end)
    if not ok or not (gone and gone[1] == 0 and gone[2] == 0) then table.insert(bad, "load") end
    return bad
end

return Lines
