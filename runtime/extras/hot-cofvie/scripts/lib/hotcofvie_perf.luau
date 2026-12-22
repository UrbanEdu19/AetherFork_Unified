-- Hot CofVIe's scripts measured (1.3.3, the performance review's tool: REVIEW-perf-2026-12-16.md, "Scripts `script perf
-- [on|off]`"). Off by default; while off nothing is timed or counted (a flag test a section, a pcall a native as before).
--
--   Perf.ncall(name, signature, ...)   the scripts' native call: pcall(vise.native.call, ...) with the same results;
--                                      while on, counted and timed by name (VISE's tables are read-only: no shim on
--                                      vise.native.call itself, so the scripts' own helpers call this)
--   Perf.store(key, value)             vise.storage.set through pcall, counted while on
--   Perf.begin() / Perf.mark(name)     the tick's sections: begin at the tick's start, mark at the end of each section
--                                      (the time since the last mark goes to that name)
--   Perf.finish(extra)                 the tick's end; every 10 s one summary line through vise.log (not the bridge):
--                                      extra() -> { [name] = number } for the table sizes and the bridge's counts
--   Perf.set(on) / Perf.on()           `script perf on|off`
--   Perf.line(extra)                   the summary now (`script perf`)
--   Perf.top(map, n, by)               the n biggest of a { [name] = { count, ms } } map (pure: the selftest)
--   Perf.selftest()                    -> a list of the failures
local Perf = {}

local on = false
local REPORT_EVERY = 10   -- s
local sections = {}       -- name -> { ms, max }
local natives = {}        -- name -> { count, ms }
local writes = 0
local ticks, tickMs, tickMax = 0, 0, 0
local markAt, tickAt = 0, 0
local windowAt = 0
local memoryAt = nil

local function clock()
    local p = vise and vise.perf
    if p and p.now_ms then
        local ok, v = pcall(p.now_ms)
        if ok and type(v) == "number" then return v end
    end
    return os.clock() * 1000
end

function Perf.on() return on end

local function clear()
    sections, natives, writes, ticks, tickMs, tickMax = {}, {}, 0, 0, 0, 0
    windowAt = clock()
end

function Perf.set(want)
    on = want == true
    clear()
    memoryAt = nil
end

function Perf.ncall(name, signature, ...)
    if not on then return pcall(vise.native.call, name, signature, ...) end
    local t0 = clock()
    local r = table.pack(pcall(vise.native.call, name, signature, ...))
    local n = natives[name]
    if not n then
        n = { count = 0, ms = 0 }
        natives[name] = n
    end
    n.count += 1
    n.ms += clock() - t0
    return table.unpack(r, 1, r.n)
end

function Perf.store(key, value)
    if on then writes += 1 end
    return pcall(vise.storage.set, key, value)
end

function Perf.begin()
    if not on then return end
    tickAt = clock()
    markAt = tickAt
end

function Perf.mark(name)
    if not on then return end
    local t = clock()
    local s = sections[name]
    if not s then
        s = { ms = 0, max = 0 }
        sections[name] = s
    end
    local d = t - markAt
    s.ms += d
    if d > s.max then s.max = d end
    markAt = t
end

-- The n biggest of a map, by "count" or "ms" (ties by name) -> { { name, value } }
function Perf.top(map, n, by)
    local list = {}
    for name, v in pairs(map) do table.insert(list, { name = name, value = v[by] or 0 }) end
    table.sort(list, function(a, b)
        if a.value ~= b.value then return a.value > b.value end
        return a.name < b.name
    end)
    while #list > n do table.remove(list) end
    return list
end

local function ours()
    local p = vise and vise.perf
    if not (p and p.stats) then return nil end
    local ok, st = pcall(p.stats)
    if not ok or type(st) ~= "table" then return nil end
    for _, s in ipairs(st.scripts or {}) do
        if type(s.name) == "string" and string.find(string.lower(s.name), "hotcofvie", 1, true) then return s end
    end
    return nil
end

function Perf.line(extra)
    local secs = math.max(0.001, (clock() - windowAt) / 1000)
    local n = math.max(1, ticks)
    local parts = { string.format("Hot CofVIe perf (%.0f s, %d ticks): tick avg %.3f ms, max %.2f ms", secs, ticks, tickMs / n, tickMax) }
    local s = ours()
    if s then
        table.insert(parts, string.format("VISE's count: avg %.3f ms, max %.2f ms, %d timers of 64, %d handlers", s.avg_ms or 0,
            s.max_ms or 0, s.timers or 0, s.handlers or 0))
        local kb = s.memory_kb or 0
        table.insert(parts, string.format("memory %.0f KB%s", kb, if memoryAt then string.format(" (%+.0f)", kb - memoryAt) else ""))
        memoryAt = kb
    end
    local sec = {}
    for _, t in ipairs(Perf.top(sections, 8, "ms")) do
        local v = sections[t.name]
        table.insert(sec, string.format("%s %.3f/%.2f", t.name, v.ms / n, v.max))
    end
    if #sec > 0 then table.insert(parts, "sections (ms a tick / max): " .. table.concat(sec, ", ")) end
    local total = 0
    for _, v in pairs(natives) do total += v.count end
    local byCount, byTime = {}, {}
    for _, t in ipairs(Perf.top(natives, 15, "count")) do table.insert(byCount, string.format("%s %.1f", t.name, t.value / n)) end
    for _, t in ipairs(Perf.top(natives, 5, "ms")) do table.insert(byTime, string.format("%s %.2f ms", t.name, t.value / secs)) end
    table.insert(parts, string.format("natives %.1f a tick (top by count: %s; by time a second: %s)", total / n, table.concat(byCount, ", "),
        table.concat(byTime, ", ")))
    table.insert(parts, string.format("storage writes %d", writes))
    if extra then
        local ok, x = pcall(extra)
        if ok and type(x) == "table" then
            local keys = {}
            for k in pairs(x) do table.insert(keys, k) end
            table.sort(keys)
            local e = {}
            for _, k in ipairs(keys) do
                local v = x[k]
                local per = string.match(k, "/s$") ~= nil
                table.insert(e, string.format("%s %s", k, if per then string.format("%.1f", v / secs) else tostring(v)))
            end
            table.insert(parts, table.concat(e, ", "))
        end
    end
    return table.concat(parts, "; ")
end

function Perf.finish(extra)
    if not on then return end
    local t = clock()
    local d = t - tickAt
    ticks += 1
    tickMs += d
    if d > tickMax then tickMax = d end
    if t - windowAt >= REPORT_EVERY * 1000 then
        pcall(vise.log, Perf.line(extra))
        clear()
    end
end

function Perf.selftest()
    local bad = {}
    local top = Perf.top({ a = { count = 3, ms = 1 }, b = { count = 9, ms = 0.5 }, c = { count = 3, ms = 4 } }, 2, "count")
    if not (#top == 2 and top[1].name == "b" and top[2].name == "a") then table.insert(bad, "top by count") end
    local byMs = Perf.top({ a = { count = 3, ms = 1 }, c = { count = 3, ms = 4 } }, 5, "ms")
    if not (#byMs == 2 and byMs[1].name == "c") then table.insert(bad, "top by time") end
    -- off: nothing counted; on: a section and its time; set clears
    local was = on
    Perf.set(false)
    Perf.begin()
    Perf.mark("x")
    local offEmpty = next(sections) == nil
    Perf.set(true)
    Perf.begin()
    Perf.mark("x")
    Perf.mark("y")
    local counted = sections.x ~= nil and sections.y ~= nil
    Perf.set(false)
    local cleared = next(sections) == nil
    Perf.set(was)
    if not (offEmpty and counted and cleared) then table.insert(bad, "sections") end
    return bad
end

return Perf
