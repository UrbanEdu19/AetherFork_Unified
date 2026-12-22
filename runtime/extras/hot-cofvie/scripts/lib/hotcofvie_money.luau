-- Money for Hot CofVIe's scripts: VISE's VISE::_ADD_CASH on the wallet (the pathset PLAYER_CURRENCY, 0x96F2DE61, as
-- VISE's Luau cookbook and Encrypted's pull request #8 use it). It returns the new balance, or -1 while there is no
-- wallet (a save loading); it is there only on the game build it was checked against (1.0.2.1).
--
--   Money.balance()             the wallet, or nil when it cannot be read
--   Money.charge(amount, what)  take amount; true only when the balance before and after say it was taken
--   Money.give(amount, what)    give amount; the same check
--   Money.moved()               the sum of our own moves since the script loaded (the club tells the game's payments,
--                               its VIP's $1,000, from ours by it)
--   Money.as_game(delta, what)  a test's stand-in for the game's own payment: moves the wallet without counting it as
--                               ours (`club vip test`); true when confirmed
--
-- Natives: call these from vise.on_tick only.
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on
local Money = {}

local WALLET = 0x96F2DE61
local moved = 0   -- our own moves (charge, give), as the wallet took them

local function add(delta)
    local ok, value = Perf.ncall("VISE::_ADD_CASH", "u32,i64->i64", WALLET, delta)
    if not ok then return nil end
    if type(value) == "string" then value = tonumber(value) end
    if type(value) == "number" and value >= 0 then return value end
    return nil
end

function Money.balance()
    return add(0)
end

local function move(delta, what, game)
    local before = add(0)
    if before == nil or before + delta < 0 then return false end
    local after = add(delta)
    if after ~= nil and not game then moved += after - before end
    local again = add(0)
    local ok = after ~= nil and after == before + delta and again == after
    vise.log(string.format("Hot CofVIe money: %s %d for %s: %s -> %s (%s)", if delta < 0 then "charge" else "give",
        math.abs(delta), tostring(what or "?"), tostring(before), tostring(after), if ok then "confirmed" else "not confirmed"))
    return ok
end

function Money.charge(amount, what)
    if type(amount) ~= "number" or amount <= 0 then return false end
    return move(-math.floor(amount), what)
end

function Money.give(amount, what)
    if type(amount) ~= "number" or amount <= 0 then return false end
    return move(math.floor(amount), what)
end

function Money.moved()
    return moved
end

function Money.as_game(delta, what)
    if type(delta) ~= "number" or delta == 0 then return false end
    return move(math.floor(delta), "(as the game) " .. tostring(what or "?"), true)
end

return Money
