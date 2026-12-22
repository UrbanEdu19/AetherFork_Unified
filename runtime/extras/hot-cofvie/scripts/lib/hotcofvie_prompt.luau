-- Our prompt line (Order 26, 2026-12-14, the owner: controls for every device): the one row of the game's kind our
-- scripts show in the world (the club's Tip for more, the street's Pay for services, the car scene's start). It was a
-- key of our own (T) drawn in Segoe: a pad player could not press it, and it did not look like the game's.
--
--   * Bound to a PAD BUTTON (keys.ini tip_key, DpadDown by default; the core's `tipkey` says which, core_pad.inl):
--     pressed by that button on a pad (vise.input.pad_just_pressed), or on the keyboard by the first key the runner's
--     bindings.ini gives that button (vodka: DpadDown = Down; the core reads the file again when it changes). An old
--     key in keys.ini (a letter, a digit, F1..F12: the first version's T) is still read: then that key alone.
--   * Which device: the last one used (the pad when a pad button or stick moved after the keyboard by more than
--     HOLD_OFF: vodka's keyboard is a stand-in pad, so a key's echo can show as the pad a moment later). The pad's
--     glyph then, else the key's cap.
--   * Drawn with the game's own font and button icons (VISE's game atlas through the UI kit, scripts/lib/ui_kit_draw:
--     it draws with the game's script sprites, or VISE's overlay when those are not there), falling back to the line
--     the pages drew before (hotcofvie_page.luau prompt_line) when the kit is missing or fails.
--   * Placed where the game puts its interaction rows, one row above them: the game lays its prompts out in a 16:9 box
--     centred in the window; at a box 1013 high the caps' right edge is 37.5 px inside the box's right edge, rows are
--     48 px apart, the game's top row 153 px above the box's bottom, the words end 13 px left of the cap (measured by
--     Persistent Bodyguard, Apiz Pudin; the device rule and the keyboard keys of pad buttons after VISF, fxceless:
--     ideas only, CREDITS.md).
--
--   * (Order 35, 2026-12-14) Each press says so in the mod's log, once, at the end of its tick: on a line shown then
--     'prompt: DOWN pressed (the key) on "Hot coffee"'; on a line held back then (Prompt.hold: the phone up, the menu
--     open, no partner beside him...) 'prompt: DOWN pressed (the key): "Hot coffee" not taken: the phone is up'. A press
--     with no line of ours shown or held back says nothing (the game's own use of the button); the same refusal again
--     within REFUSED_QUIET says nothing either (the menu's own Down, pressed over and over). A key pressed while the
--     game's window is not in front is not seen at all (VISE reads the keyboard only then; vodka too).
--
--   Prompt.tick(now)       once a tick, first (the scripts' ticks read Prompt.pressed() after it)
--   Prompt.show(text)      this tick's line (one at a time: the last asked wins)
--   Prompt.hold(text, why) a line that belongs here but is not shown this tick, and why (for the press log; a line
--                          shown this tick wins)
--   Prompt.pressed()       the button (or its key) was pressed this tick
--   Prompt.taken()         (Order 60) a line was shown or held back this tick already (a later one yields to it)
--   Prompt.draw(dt)        once a tick, last: draws this tick's line (and logs this tick's press)
--   Prompt.fallback()      -> text, cap: the line to draw the old way (from vise.ui.on_hud), or nil
--   Prompt.capName()       the key's or the button's name, for log lines
--   Prompt.setLog(fn)      where the press lines go (the mod's log)
--   Prompt.sceneRows(line) (Order 42) the core's "scenerows pad|keys|<button or key>:<what>|..." (or "scenerows off"):
--                          the scene's button rows, drawn bottom right in the game's look (the lowest on the game's
--                          own top row, 48 px apart going up: the game's prompts are off in a scene), dropped 3 s
--                          after the core's last word (it says them again every 2 s)
--   Prompt.canDraw()       the UI kit is there and has not failed (the rows can be drawn here)
--   Prompt.launcherKey()   (Order 39) the key that opens the phone pages' launcher with the phone out: keys.ini's
--                          launcher, from the core's `tipkey` answer ("launcherkey: F12"); F8 until it has answered
--
-- Natives: Prompt.draw from vise.on_tick only (the UI kit's game backend draws with natives).
local Bridge = require("hotcofvie_bridge")
local Perf = require("hotcofvie_perf")   -- (1.3.3) `script perf`: the natives counted while it is on

local okDraw, Draw = pcall(require, "ui_kit_draw")
if not okDraw or type(Draw) ~= "table" or type(Draw.begin_frame) ~= "function" then Draw = nil end

local Prompt = {}

-- each pad button by bindings.ini's name: VISE's pad name and the game atlas's icon (the Xbox layout: VISE builds the
-- atlas from the game's platform_xbsx icons; the d-pad's glyphs are the same on every pad)
local BUTTONS = {
    A = { "A", "btn_a" }, B = { "B", "btn_b" }, X = { "X", "btn_x" }, Y = { "Y", "btn_y" },
    LB = { "LB", "btn_lb" }, RB = { "RB", "btn_rb" }, LS = { "LS", "btn_l3" }, RS = { "RS", "btn_r3" },
    View = { "BACK", "btn_view" }, Menu = { "START", "btn_menu" },
    DpadUp = { "DPAD_UP", "btn_dpad_up" }, DpadDown = { "DPAD_DOWN", "btn_dpad_down" },
    DpadLeft = { "DPAD_LEFT", "btn_dpad_left" }, DpadRight = { "DPAD_RIGHT", "btn_dpad_right" },
}
local PAD_WATCH = { "A", "B", "X", "Y", "LB", "RB", "DPAD_UP", "DPAD_DOWN", "DPAD_LEFT", "DPAD_RIGHT", "START", "BACK" }
local KEY_WATCH = { 0x57, 0x41, 0x53, 0x44, 0x20, 0x10, 0x11, 0x45, 0x46, 0x52, 0x51, 0x09 }   -- W A S D, Space, ...
local HOLD_OFF = 0.15   -- s: a pad press this soon after a key is the runner's echo of that key
local ASK_EVERY = 5     -- s: the button and its key asked again (keys.ini, the runner's bindings.ini)
local REFUSED_QUIET = 5 -- s: the same refusal is said once in this long
local INK = { 22, 22, 24, 1 }
local WHITE = { 255, 255, 255, 1 }

local st = {
    button = "DpadDown", pad = "DPAD_DOWN", icon = "btn_dpad_down", vk = 0x28, label = "DOWN", old = false,
    askedAt = -math.huge, asking = false, padAt = -math.huge, keyAt = -math.huge,
    now = 0, frame = 0, pressed = false, line = nil, lineFrame = -1, fallback = nil, broken = false, screenAt = -math.huge,
    held = nil, heldWhy = nil, heldFrame = -1, how = nil, log = nil, refused = nil, refusedAt = -math.huge,
    launcher = "F8", rows = nil, rowsAt = -math.huge, rowsPad = false,
    rowsGame = false, nline = nil, nlineAt = -math.huge, nlineGame = false, lineOwn = false,   -- the line as one of the game's own prompts (the core's `nline`)
}

-- The window's size from the game (the UI kit's own way, GET_ACTUAL_SCREEN_RESOLUTION), once a second: the kit lays
-- out in 1080 units high and as wide as the window's shape (its default is 16:9)
local function readScreen()
    if st.now - st.screenAt < 1 then return end
    st.screenAt = st.now
    local bw, bh = buffer.create(8), buffer.create(8)
    local ok = Perf.ncall("GRAPHICS::GET_ACTUAL_SCREEN_RESOLUTION", "buf,buf->", bw, bh)
    if not ok then return end
    local w, h = buffer.readi32(bw, 0), buffer.readi32(bh, 0)
    if w >= 320 and h >= 200 and w <= 16384 and h <= 16384 then Draw.set_screen(w, h) end
end

local function read(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, v = pcall(fn, ...)
    if ok then return v end
    return nil
end

-- The core's answer to `tipkey` (core_pad.inl TipKeyLine)
local function configure(lines)
    for _, l in ipairs(lines or {}) do
        local lk = string.match(l, "^launcherkey: (%S+)$")
        if lk then st.launcher = lk end
        local b, label, vk = string.match(l, "^tipkey: button (%S+) key (%S+) (%d+)$")
        if b and BUTTONS[b] then
            st.button, st.pad, st.icon, st.old = b, BUTTONS[b][1], BUTTONS[b][2], false
            st.vk, st.label = tonumber(vk) or 0, if label == "none" then nil else label
        else
            local name, kvk = string.match(l, "^tipkey: key (%S+) (%d+)$")
            if not name then name, kvk = string.match(l, "^tipkey: (%S+) (%d+)$") end   -- a core before Order 26
            if name then
                st.button, st.pad, st.icon, st.old = nil, nil, nil, true
                st.vk, st.label = tonumber(kvk) or 0, name
            end
        end
    end
end

local function padLast()
    return st.pad ~= nil and st.padAt > st.keyAt + HOLD_OFF
end

function Prompt.tick(now)
    st.now, st.frame = now, st.frame + 1
    if not st.asking and now - st.askedAt >= ASK_EVERY then
        st.asking, st.askedAt = true, now
        Bridge.run("quiet tipkey", function(lines)
            st.asking = false
            configure(lines)
        end)
    end
    local input = vise.input
    if read(input.pad_connected) == true then
        for _, b in ipairs(PAD_WATCH) do
            if read(input.pad_is_down, b) == true then st.padAt = now break end
        end
        for _, a in ipairs({ "LX", "LY", "RX", "RY" }) do
            local v = read(input.pad_axis, a)
            if type(v) == "number" and math.abs(v) > 0.4 then st.padAt = now break end
        end
    end
    for _, vk in ipairs(KEY_WATCH) do
        if read(input.is_key_down, vk) == true then st.keyAt = now break end
    end
    if st.vk ~= 0 and read(input.is_key_down, st.vk) == true then st.keyAt = now end
    local keyHit = st.vk ~= 0 and read(input.just_pressed, st.vk) == true
    local padHit = st.pad ~= nil and read(input.pad_just_pressed, st.pad) == true
    st.pressed = keyHit or padHit
    st.how = if keyHit then "the key" elseif padHit then "the pad" else nil
end

-- While a scene's rows are up no line of ours is shown or taken: both are drawn at the game's prompt place (the release
-- check's picture of the club's tip, 2026-12-15: "PAY FOR SERVICES ($200)" over the scene's "NEXT POSITION"), and the
-- line's button (D-pad down) is the scene's intensity.
local function rowsUp()
    return st.rows ~= nil and #st.rows > 0 and st.now - st.rowsAt <= 3
end

-- `own` (2026-12-15): drawn by this module even where the game's own prompts are used (the club's VIP booth: the
-- booth's prompt group hid other prompts there before, and a hidden game prompt would be no line at all; not seen yet)
function Prompt.show(text, own)
    if rowsUp() then return end
    st.line, st.lineFrame, st.lineOwn = text, st.frame, own == true
end

function Prompt.hold(text, why)
    st.held, st.heldWhy, st.heldFrame = text, why, st.frame
end

function Prompt.taken()
    return st.lineFrame == st.frame or st.heldFrame == st.frame
end

function Prompt.setLog(fn)
    st.log = fn
end

function Prompt.launcherKey()
    return st.launcher
end

function Prompt.canDraw()
    return Draw ~= nil and not st.broken
end

function Prompt.sceneRows(line)
    local body = string.match(tostring(line), "^scenerows (.*)$")
    if not body or body == "off" then
        st.rows = nil
        return
    end
    local parts = string.split(body, "|")
    local rows = {}
    for i = 2, #parts do
        local key, what = string.match(parts[i], "^(.-):(.*)$")
        if key then table.insert(rows, { key = key, what = what }) end
    end
    st.rows, st.rowsAt, st.rowsPad = rows, st.now, parts[1] == "pad"
    st.rowsGame = parts[1] == "game"   -- (2026-12-15) the game draws them as its own prompts (the core): not drawn here
end

function Prompt.pressed()
    if rowsUp() then return false end
    return st.pressed
end

-- The cap: the pad's button name when the pad was used last, else the key
function Prompt.capName()
    if padLast() and st.button then return st.button end
    return st.label or st.button or "?"
end

-- the pad buttons the scene's rows name -> the game atlas's icons (the shoulders and triggers drawn as pills)
local ROW_ICONS = { A = "btn_a", B = "btn_b", X = "btn_x", Y = "btn_y", LB = "btn_lb", RB = "btn_rb", LT = "btn_lt",
    RT = "btn_rt", UP = "btn_dpad_up", DOWN = "btn_dpad_down", LEFT = "btn_dpad_left", RIGHT = "btn_dpad_right" }

-- The game's prompt box: its scale and the caps' right edge (the measured geometry above)
local function promptBox()
    local W, H = Draw.width(), Draw.height()
    local bw, bh, bx, by
    if W / H >= 16 / 9 then
        bh, bw = H, H * 16 / 9
        bx, by = (W - bw) / 2, 0
    else
        bw, bh = W, W * 9 / 16
        bx, by = 0, (H - bh) / 2
    end
    local s = bh / 1013
    return s, bx + bw - 37.5 * s, by + bh   -- the scale, the caps' right edge, the box's bottom
end

-- One row at height cy: the button's icon (a pad) or the key's cap, the words to its left
local function drawRow(text, cy, s, right, icon, label)
    local capH = 26 * s
    local capW
    if icon then
        local w, h = Draw.button_size(icon, capH)
        Draw.icon(icon, right - w, cy - h / 2, w, h)
        capW = w
    else
        label = label or "?"
        local size = capH * 0.62
        capW = math.max(capH, Draw.measure(label, size, "heavy") + capH * 0.6)
        local ring = capH / 15
        Draw.round_rect(right - capW, cy - capH / 2, capW, capH, capH * 0.22, INK)
        Draw.round_rect(right - capW + ring, cy - capH / 2 + ring, capW - ring * 2, capH - ring * 2, capH * 0.18, { 249, 249, 249, 1 })
        Draw.text(label, right - capW / 2, cy - size * 0.55, { size = size, face = "heavy", color = INK, align = "center" })
    end
    local size = 24 * s
    Draw.text(string.upper(tostring(text)), right - capW - 13 * s, cy - size * 0.55,
        { size = size, face = "bold", color = WHITE, align = "right", shadow = true })
end

-- The line at the game's place, in its look: one row above the game's top row
local function drawLine(text)
    local s, right, bottom = promptBox()
    drawRow(text, bottom - (153 + 48) * s, s, right, if padLast() then st.icon else nil, st.label)
end

-- (Order 42) The scene's rows: the lowest on the game's own top row, going up
local function drawRows(rows, pad)
    local s, right, bottom = promptBox()
    local n = #rows
    for i, r in ipairs(rows) do
        local icon = if pad then ROW_ICONS[r.key] else nil
        drawRow(r.what, bottom - (153 + 48 * (n - i)) * s, s, right, icon, if icon then nil else r.key)
    end
end

-- This tick's press, said once (the lines above)
local function pressLog(text)
    if not st.pressed or type(st.log) ~= "function" then return end
    if text then
        st.log(string.format('prompt: %s pressed (%s) on "%s"', Prompt.capName(), st.how or "?", tostring(text)))
    elseif st.heldFrame == st.frame and st.held then
        local said = string.format('"%s" not taken: %s', tostring(st.held), tostring(st.heldWhy or "?"))
        if said == st.refused and st.now - st.refusedAt < REFUSED_QUIET then return end
        st.refused, st.refusedAt = said, st.now
        st.log(string.format("prompt: %s pressed (%s): %s", Prompt.capName(), st.how or "?", said))
    end
end

-- (2026-12-15, the owner: "i want native prompts in this release") The line as one of the game's own prompts, drawn by
-- the game with the key or button art the runner shows for the line's pad button (the core's `nline <button> <words>`,
-- core_nprompt.inl): said on a change and every half second while it shows (the core drops it 1.5 s after the last
-- word), `nline off` when it goes. True when the game draws it: nothing is drawn here then. The core's last answer
-- counts ("nline: game" / "nline: own"), so a core without `nline`, an older game build or a failure leave the line to
-- this module as before.
local function nativeLine(text)
    if text == nil or st.button == nil or st.lineOwn then
        if st.nline ~= nil then
            st.nline = nil
            Bridge.run("quiet nline off")
        end
        return false
    end
    text = string.upper(tostring(text))
    if text ~= st.nline or st.now - st.nlineAt >= 0.5 then
        st.nline, st.nlineAt = text, st.now
        Bridge.run("quiet nline " .. st.button .. " " .. text, function(lines)
            local game = false
            for _, l in ipairs(lines or {}) do
                if l == "nline: game" then game = true end
            end
            st.nlineGame = game
        end)
    end
    return st.nlineGame
end

function Prompt.draw(dt)
    local text = if st.lineFrame == st.frame then st.line else nil
    pcall(pressLog, text)
    st.fallback = nil
    local okNative, native = pcall(nativeLine, text)
    if okNative and native then text = nil end   -- the game draws it
    if Draw == nil or st.broken then
        st.fallback = text
        return
    end
    local ok, err = pcall(function()
        readScreen()
        Draw.begin_frame(dt)
        if st.rows and #st.rows > 0 and st.now - st.rowsAt <= 3 and not st.rowsGame then drawRows(st.rows, st.rowsPad) end
        if text then drawLine(text) end
        Draw.end_frame()
    end)
    if not ok then
        st.broken = true
        st.fallback = text
        vise.log("Hot CofVIe prompt: the UI kit failed (" .. tostring(err) .. "): the line is drawn as before")
    end
end

function Prompt.fallback()
    if st.fallback == nil then return nil end
    return st.fallback, Prompt.capName()
end

return Prompt
