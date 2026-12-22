-- Hot CofVIe's bridge to the mod's core (plugin/bridge_host.inl, plugin/core_commands.inl BridgeTick): a script asks
-- the core to run one command, as cmd.txt's commands run, and gets back the lines the mod logged while it ran.
--
--   Bridge.run(command, callback): event hotcofvie.cmd "<id>|<command>"; the core's answer, event hotcofvie.result
--   "<id>|<lines>", calls callback(lines) with the lines (a table of strings), or callback(nil) after 5 s without one.
--   "quiet <command>": the same, the command's lines kept out of the mod's log file (for what a script asks often);
--   only for a command that asks and changes nothing (nearby, where, interior, hcstate, partner of, onscreen, tipkey,
--   carnear): any other runs as usual, in the log.
--
-- (2026-12-16, the lead's look: the scripts died at load with "Luau timer limit exceeded" once the hooker levels added
-- 40 models to the load's adult checks) At most Bridge.MAX_OUT commands are out at once: each one out holds one of the
-- 64 timers VISE gives a script (its 5 s wait), and the core keeps 64 waiting at most and runs one a frame. The rest
-- wait here, in order, and go out as answers (or the 5 s) free a place. A command for which no timer can be had waits
-- for the next free place; with none out at all it is answered as no answer (callback(nil): every caller fails closed
-- on nil). Nothing here ever raises an error into the caller's tick.
--
-- The callback runs when the answer comes (an event, not a tick): call natives from vise.on_tick only.
-- Bridge.newQueue(env, max): the same over a stand-in (the selftest): env.emit(payload), env.after(ms, fn) -> timer,
-- env.cancel(timer), env.log(text), env.prefix. Bridge.selftest() -> a list of the failures (empty: all well).
local Bridge = {}
Bridge.MAX_OUT = 24
Bridge.WAIT_MS = 5000

local Queue = {}
Queue.__index = Queue

function Bridge.newQueue(env, max)
    return setmetatable({ env = env, max = max or Bridge.MAX_OUT, waiting = {}, out = 0, pending = {}, first = 1, last = 0,
        nextId = 0, said = false, sent = 0 }, Queue)
end

function Queue:finish(id, lines)
    local entry = self.waiting[id]
    if entry == nil then return end
    self.waiting[id] = nil
    self.out -= 1
    local ok, err = pcall(entry.callback, lines)
    if not ok then pcall(self.env.log, "Hot CofVIe bridge: a callback failed: " .. tostring(err)) end
    self:pump()
end

-- Out now; false: no timer could be had (left for the next free place)
function Queue:send(p)
    local ok, timer = pcall(self.env.after, Bridge.WAIT_MS, function() self:finish(p.id, nil) end)
    if not ok then
        if not self.said then
            self.said = true
            pcall(self.env.log, "Hot CofVIe bridge: no timer for a command (" .. tostring(timer) .. "): it waits for a free place")
        end
        return false
    end
    self.waiting[p.id] = { callback = p.callback, timer = timer }
    self.out += 1
    self.sent += 1
    local sent, err = pcall(self.env.emit, p.id .. "|" .. p.command)
    if not sent then
        pcall(self.env.cancel, timer)
        pcall(self.env.log, "Hot CofVIe bridge: a command could not be sent: " .. tostring(err))
        self:finish(p.id, nil)
    end
    return true
end

function Queue:pump()
    if self.pumping then return end   -- (a finish inside a send: the loop below goes on)
    self.pumping = true
    while self.out < self.max and self.first <= self.last do
        local p = self.pending[self.first]
        if not self:send(p) then
            if self.out > 0 then break end   -- a place frees when one of those is answered
            self.pending[self.first], self.first = nil, self.first + 1   -- nothing out, no timer: answered as no answer
            local ok, err = pcall(p.callback, nil)
            if not ok then pcall(self.env.log, "Hot CofVIe bridge: a callback failed: " .. tostring(err)) end
        else
            self.pending[self.first], self.first = nil, self.first + 1
        end
    end
    self.pumping = false
end

function Queue:run(command, callback)
    self.nextId += 1
    local id = (self.env.prefix or "q") .. "-" .. tostring(self.nextId)
    self.last += 1
    self.pending[self.last] = { id = id, command = command, callback = callback or function(_) end }
    self:pump()
    return id
end

-- The core's answer (the payload of hotcofvie.result)
function Queue:answer(payload)
    if type(payload) ~= "string" then return end
    local bar = string.find(payload, "|", 1, true)
    if not bar then return end
    local id = string.sub(payload, 1, bar - 1)
    local entry = self.waiting[id]
    if entry == nil then return end
    pcall(self.env.cancel, entry.timer)
    local lines = {}
    for line in string.gmatch(string.sub(payload, bar + 1), "[^\n]+") do
        table.insert(lines, line)
    end
    self:finish(id, lines)
end

-- The pure checks over a stand-in (the script selftest): N commands, a few answered a tick, one answer that never
-- comes, timers that run out; -> a list of the failures
function Bridge.selftest()
    local bad = {}
    local timers, active, most, emitted, clock = {}, 0, 0, {}, 0
    local limit = 64
    local env = {
        prefix = "t",
        log = function(_) end,
        emit = function(payload) table.insert(emitted, payload) end,
        after = function(ms, fn)
            if active >= limit then error("Luau timer limit exceeded") end
            active += 1
            most = math.max(most, active)
            local t = { at = clock + ms, fn = fn, live = true }
            table.insert(timers, t)
            return t
        end,
        cancel = function(t) if t.live then t.live, active = false, active - 1 end end,
    }
    local function fire(now)   -- the timers due by now (VISE's own timer tick)
        clock = now
        for _, t in ipairs(timers) do
            if t.live and t.at <= now then
                t.live, active = false, active - 1
                t.fn()
            end
        end
    end
    local q = Bridge.newQueue(env, 24)
    local got, calls = {}, 0
    for i = 1, 100 do
        q:run("adultcheck model " .. i, function(lines)
            calls += 1
            got[i] = if lines then lines[1] else "nil"
        end)
    end
    if #emitted ~= 24 or q.out ~= 24 then table.insert(bad, "first wave " .. #emitted) end
    local served, never = 0, "t-7"   -- the 7th is never answered
    local tick = 0
    while served < #emitted and tick < 500 do   -- the core: 5 answers a tick
        tick += 1
        for _ = 1, 5 do
            served += 1
            local payload = emitted[served]
            if payload == nil then break end
            local id = string.match(payload, "^([^|]+)|")
            if id ~= never then q:answer(id .. "|adult 1") end
        end
        if q.out > 24 then table.insert(bad, "more than 24 out") break end
    end
    fire(Bridge.WAIT_MS + 1)   -- the one never answered runs out
    if calls ~= 100 then table.insert(bad, "callbacks " .. calls) end
    if got[7] ~= "nil" or got[8] ~= "adult 1" or got[100] ~= "adult 1" then table.insert(bad, "answers") end
    if most > 24 or q.out ~= 0 or q.first <= q.last then table.insert(bad, "timers " .. most .. ", out " .. q.out) end
    -- a script that has used up its timers: nothing raises, every callback still answered once (nil when nothing is out)
    timers, active, most, emitted, clock, limit = {}, 0, 0, {}, 0, 3
    local q2 = Bridge.newQueue(env, 24)
    local calls2, nils = 0, 0
    local ok = pcall(function()
        for i = 1, 10 do
            q2:run("nearby " .. i, function(lines)
                calls2 += 1
                if lines == nil then nils += 1 end
            end)
        end
    end)
    if not ok then table.insert(bad, "raised") end
    local done, rounds = 0, 0
    repeat   -- each answer frees a place: the next goes out
        rounds += 1
        local upto = #emitted
        for k = done + 1, upto do q2:answer(string.match(emitted[k], "^([^|]+)|") .. "|x") end
        done = upto
    until done == #emitted or rounds > 50
    if calls2 ~= 10 or nils ~= 0 or most > 3 then table.insert(bad, "few timers: " .. calls2 .. " answered, " .. nils .. " nil, most " .. most) end
    -- no timer at all and nothing out: each answered as no answer at once, nothing raises
    timers, active, most, emitted, clock, limit = {}, 0, 0, {}, 0, 0
    local q3 = Bridge.newQueue(env, 24)
    local nils3 = 0
    local ok3 = pcall(function()
        for i = 1, 5 do q3:run("nearby " .. i, function(lines) if lines == nil then nils3 += 1 end end) end
    end)
    if not ok3 or nils3 ~= 5 or #emitted ~= 0 then table.insert(bad, "no timers: " .. nils3 .. " nil") end
    -- (1.3.3, J) a scene's start: the answer says started (at once), or getting ready and then the core's event says
    -- started or notstarted; another event does not end it (Bridge.run swapped for the test, put back)
    local runWas = Bridge.run
    local answer = nil
    Bridge.run = function(_, cb) cb(answer) end
    local got = {}
    answer = { "hotcoffee: Doggy1 started (4 beats a loop, 2.10 s), stamina own 30.0 / 30.0" }
    Bridge.runStart("hotcoffee pick floor", function(name) got.fast = name end)
    answer = { "hotcoffee: Doggy1 getting ready (3 dictionaries, the undress)" }
    Bridge.runStart("hotcoffee pick floor", function(name) got.later = name or "none" end)
    local before = got.later
    Bridge.startEvent("hotcoffee ended finished")   -- not its word
    Bridge.startEvent("hotcoffee started Doggy1")
    Bridge.runStart("hotcoffee pick floor", function(name) got.refused = name or "none" end)
    Bridge.startEvent("hotcoffee notstarted not ready in 12 s")
    Bridge.run = runWas
    if not (got.fast == "Doggy1" and before == nil and got.later == "Doggy1" and got.refused == "none") then
        table.insert(bad, "a scene's start")
    end
    return bad
end

-- ---- the real one, over VISE's events and timers ----
local queue = Bridge.newQueue({
    prefix = (string.gsub(tostring({}), "^table: ", "")),   -- this script's own: two scripts' ids never meet
    log = function(text) vise.log(text) end,
    emit = function(payload) vise.events.emit("hotcofvie.cmd", payload) end,
    after = function(ms, fn) return vise.timer.after(ms, fn) end,
    cancel = function(timer) vise.timer.cancel(timer) end,
})

vise.events.on("hotcofvie.result", function(payload)
    queue:answer(payload)
end)

function Bridge.run(command, callback)
    return queue:run(command, callback)
end

-- (1.3.3, the lead's J) A scene's start (`hotcoffee pick ...`): done(name) with the scene's name, or done(nil). The core
-- may answer "hotcoffee: <name> getting ready" (it loads the clips and undresses without waiting on its fiber): its word
-- then comes as the event "hotcoffee started <name>" or "hotcoffee notstarted <why>" (Bridge.startEvent, which
-- hotcofvie.luau feeds every core event), within the core's 12 s; 20 s without one: done(nil). One start at a time.
local starting = {}   -- { done, timer }
function Bridge.runStart(command, done)
    Bridge.run(command, function(lines)
        local name, ready = nil, false
        for _, l in ipairs(lines or {}) do
            name = name or string.match(l, "^hotcoffee: (.-) started %(%d+ beats")
            if string.match(l, "^hotcoffee: .- getting ready") then ready = true end
        end
        if name or not ready then
            done(name)
            return
        end
        local w = { done = done }
        local ok, timer = pcall(vise.timer.after, 20000, function()
            for i, x in ipairs(starting) do
                if x == w then
                    table.remove(starting, i)
                    pcall(w.done, nil)
                    break
                end
            end
        end)
        w.timer = if ok then timer else nil
        table.insert(starting, w)
    end)
end

function Bridge.startEvent(payload)
    if #starting == 0 or type(payload) ~= "string" then return end
    local name = string.match(payload, "^hotcoffee started (.+)$")
    if not name and not string.match(payload, "^hotcoffee notstarted") then return end
    local w = table.remove(starting, 1)
    if w.timer then pcall(vise.timer.cancel, w.timer) end
    local ok, err = pcall(w.done, name)
    if not ok then pcall(vise.log, "Hot CofVIe bridge: a start's callback failed: " .. tostring(err)) end
end

-- (1.3.3, `script perf`) the commands sent so far, out now (each holds a timer), waiting here
function Bridge.stats()
    return { sent = queue.sent, out = queue.out, waiting = queue.last - queue.first + 1 }
end

return Bridge
