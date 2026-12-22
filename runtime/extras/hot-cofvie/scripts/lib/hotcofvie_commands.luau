-- Hot CofVIe: the scripts' commands (org/registries). The core's "hotcofvie.script" events and `script <text>` from
-- cmd.txt: each command registered with Commands.add(name, handler) by the file that owns it; Commands.run(text) runs
-- every handler, in the order they were added (each looks at the text itself: one text may serve several, as the old
-- chain of ifs did). A lib registers its own in its file and is required by hotcofvie.luau (one sorted line per lib).
--   Commands.add(name, function(payload) ... end)   name: what `Commands.names()` lists
--   Commands.ctx.later(run)   run on the next tick (natives belong there)
--   Commands.ctx.log(text)    a line in the mod's log
--   Commands.ctx.now()        the script's time, seconds
local Commands = { ctx = {} }
local entries = {}

function Commands.add(name, handler)
    table.insert(entries, { name = name, handler = handler })
end

-- Every handler in the order added, for a text (nothing else is a command); an error stops the rest, as before
function Commands.run(payload)
    if type(payload) ~= "string" then return end
    for _, e in ipairs(entries) do e.handler(payload) end
end

function Commands.names()
    local out = {}
    for _, e in ipairs(entries) do table.insert(out, e.name) end
    return out
end

return Commands
