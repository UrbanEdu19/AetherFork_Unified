-- Hot CofVIe's load-time adult check of models, in lists (1.3.3; the owner, 2026-12-16: "a better more efficient low
-- impact way to do adult check?"): one question for up to Adult.CHUNK models (the core's `adultcheck list <key> ...`,
-- one answer line "adultcheck list: <n> model(s): <KEY>:<0|1> ..." in order) instead of one each: about ninety questions
-- at load became three. Nothing is kept across game sessions. A model with no verdict in the answer, or no answer at
-- all, is refused (fail closed, as before). The per-person check at every action (the core's AdultPed) is unchanged:
-- this only replaces the load-time questions about models. An older core that does not know the list form is asked
-- one model at a time, as before.
--
--   Adult.key(model)                 "0x1855814DDC316D73" -> "1855814DDC316D73" (upper case, no 0x)
--   Adult.parse(lines)               the answer's lines -> { [KEY] = true | false }, and whether it was the list's answer
--   Adult.ask(keys, run, done)       run = Bridge.run; done(key, adult, why) once per key, why nil when adult
--   Adult.selftest()                 the pure checks over a stand-in core -> a list of the failures
local Adult = {}
Adult.CHUNK = 40   -- models a question (the core takes 64 at most; 40 keep the line under 700 characters)

function Adult.key(model)
    return string.upper((string.gsub(tostring(model), "^0[xX]", "")))
end

function Adult.parse(lines)
    local verdicts, isList = {}, false
    for _, line in ipairs(lines or {}) do
        local rest = string.match(line, "^adultcheck list: (.*)$")
        if rest then
            isList = true
            for k, v in string.gmatch(rest, "(%x+):([01])") do verdicts[string.upper(k)] = v == "1" end
        end
    end
    return verdicts, isList
end

local function oneByOne(key, run, done)   -- an older core: `adultcheck model <key>`, as before
    run("adultcheck model " .. key, function(lines)
        local adult = false
        for _, line in ipairs(lines or {}) do
            if string.find(line, "adult 1", 1, true) then adult = true end
        end
        done(key, adult, if adult then nil elseif lines then "refused by the adult check" else "no answer from the adult check")
    end)
end

function Adult.ask(keys, run, done)
    local i = 1
    while i <= #keys do
        local chunk = {}
        for j = i, math.min(#keys, i + Adult.CHUNK - 1) do table.insert(chunk, keys[j]) end
        i += #chunk
        run("adultcheck list " .. table.concat(chunk, " "), function(lines)
            local verdicts, isList = Adult.parse(lines)
            if lines and not isList then
                for _, k in ipairs(chunk) do oneByOne(k, run, done) end
                return
            end
            for _, k in ipairs(chunk) do
                local v = verdicts[k]
                done(k, v == true, if v == true then nil elseif lines == nil then "no answer from the adult check"
                    elseif v == nil then "no verdict in the answer" else "refused by the adult check")
            end
        end)
    end
end

function Adult.selftest()
    local bad = {}
    local FLAGGED = "C109B0FCFA934AE2"
    -- a stand-in core: knows the list form (or not), refuses FLAGGED (cs_kat's model, one of the nine the game flags), leaves out the last key of a list, answers nothing
    -- to a list holding SILENT
    local function core(knowsList)
        local asked = {}
        local function run(command, callback)
            table.insert(asked, command)
            local list = string.match(command, "^adultcheck list ?(.*)$")
            if list then
                if not knowsList then callback({ "unknown command: " .. command }) return end
                if string.find(list, "SILENT", 1, true) then callback(nil) return end
                local parts, n = {}, 0
                for k in string.gmatch(list, "%S+") do n += 1 table.insert(parts, k) end
                local out = {}
                for idx, k in ipairs(parts) do
                    if idx < #parts or #parts == 1 then table.insert(out, k .. ":" .. (if k == FLAGGED then "0" else "1")) end
                end
                callback({ string.format("adultcheck list: %d model(s): %s", n, table.concat(out, " ")) })
                return
            end
            local key = string.match(command, "^adultcheck model (%S+)$")
            callback({ string.format("adultcheck model %s: adult %d", key, if key == FLAGGED then 0 else 1) })
        end
        return run, asked
    end
    local got = {}
    local function done(key, adult, why) got[key] = { adult = adult, why = why } end
    -- 85 keys: three questions; the last of each list has no verdict (refused); FLAGGED refused
    local keys = {}
    for i = 1, 84 do table.insert(keys, string.format("%016X", i)) end
    table.insert(keys, 10, FLAGGED)
    local run, asked = core(true)
    Adult.ask(keys, run, done)
    local answered = 0
    for _ in pairs(got) do answered += 1 end
    if #asked ~= 3 then table.insert(bad, "questions " .. #asked) end
    if answered ~= 85 then table.insert(bad, "answered " .. answered) end
    if not (got["0000000000000001"] and got["0000000000000001"].adult) then table.insert(bad, "adult") end
    if not (got[FLAGGED] and not got[FLAGGED].adult and got[FLAGGED].why == "refused by the adult check") then table.insert(bad, "flagged") end
    local last = keys[40]
    if not (got[last] and not got[last].adult and got[last].why == "no verdict in the answer") then table.insert(bad, "no verdict") end
    -- no answer at all: every key of that list refused
    got = {}
    run, asked = core(true)
    Adult.ask({ "0000000000000001", "SILENT" }, run, done)
    if not (got["0000000000000001"] and not got["0000000000000001"].adult and got["SILENT"] and not got["SILENT"].adult) then
        table.insert(bad, "silent")
    end
    -- an empty list: no question
    run, asked = core(true)
    Adult.ask({}, run, done)
    if #asked ~= 0 then table.insert(bad, "empty") end
    -- an older core: one question each, as before
    got = {}
    run, asked = core(false)
    Adult.ask({ "0000000000000002", FLAGGED }, run, done)
    if not (#asked == 3 and got["0000000000000002"] and got["0000000000000002"].adult and got[FLAGGED] and not got[FLAGGED].adult) then
        table.insert(bad, "older core")
    end
    if Adult.key("0x1855814ddc316d73") ~= "1855814DDC316D73" then table.insert(bad, "key") end
    return bad
end

return Adult
