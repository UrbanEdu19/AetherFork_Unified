-- One page drawer for Hot CofVIe's phone pages (the launcher, Relationships, Club VIP, Palmline, Night Market), in
-- the look of Encrypted's handset renderer (pull request #8, plugin/phone_surface_host.inl: a 512 x 1024 page with a
-- gradient, a bold title and a count, an accent line, a portrait, rows of 51 px with the chosen one in the accent
-- colour, a status line at the foot), drawn with stock vise.ui only (rects, text, fonts, images) into the phone
-- screen's rectangle (phone_app's). The rows, the keys and the selection stay VISE's phone_app shell's; its own plain
-- draw is the fallback when vise.ui lacks what this drawer needs, or the drawer fails (said once in the log).
--
--   local Page = require("hotcofvie_page")
--   local page = Page.create({ id = "...", title = "...", look = "plain" | "palmline" | "market", rows = {...},
--                              on_back = function() ... end })
--   page.subtitle ("3 / 19"), page.portrait ("hotcofvie/portraits/<name>.jpg" or nil), page.status: set any time
--   page:set_rows(rows), page:handle_input(), page.visible, page.selected: phone_app's
--   page:draw(): from vise.ui.on_hud only
-- Pictures: vise.ui.draw_image reads under the runner's scripts folder (setup installs the portraits there); when one
-- cannot be drawn the page goes on without it and says so in the log once. Fonts: the Segoe UI faces setup installs in
-- scripts\hotcofvie\fonts\; without them the overlay's own font.
local PhoneApp = require("phone_app")

local Page = {}

local LOOKS = {
    plain = { top = { 40, 24, 48 }, bottom = { 16, 15, 26 }, accent = { 251, 157, 195 } },
    palmline = { top = { 59, 22, 51 }, bottom = { 16, 15, 26 }, accent = { 251, 157, 195 } },   -- #8's
    market = { top = { 11, 45, 50 }, bottom = { 16, 15, 26 }, accent = { 92, 231, 200 } },     -- #8's
}
local WHITE, MUTED, INK = { 249, 245, 249 }, { 213, 203, 217 }, { 25, 21, 32 }   -- #8's
local ROW, MATTE = { 38, 30, 47 }, { 20, 17, 30 }
local REGULAR, BOLD = "hotcofvie/fonts/segoeui.ttf", "hotcofvie/fonts/segoeuib.ttf"
-- Pictures (the portraits) off on VISE 0.5.0 and 0.5.2: its overlay loses track of the font atlas's descriptor slot
-- when the fonts are rebuilt (core/src/dx12_imgui_overlay.cpp rebuild_custom_fonts: ImGui 1.91.6's
-- ImGui_ImplDX12_InvalidateDeviceObjects frees the font's slot, ImGui_ImplDX12_CreateDeviceObjects writes the new atlas
-- into that same slot without taking it again), so the next picture loaded takes the font's slot: every text of the
-- overlay then draws from the picture, and the next font rebuild draws the atlas in the picture (seen 2026-12-13). It
-- waits for this VISE change: "the font atlas's SRV slot kept across a font rebuild". (Order 36) VISE v0.6.0 has it
-- (our draft pull request 261, landed by its maintainer; seen working on a patched 0.5.2 on 2026-12-14): pictures are
-- on from v0.6.0 (vise.version()), off before. Nothing else changes (a picture that draws is drawn; one that does not
-- is left out, said once).
-- VISE's version is not what vise.version().version gives (that is the Luau plugin's own runtime version, "0.2.0":
-- seen 2026-12-15, the portraits stayed off on VISE v0.6.0); its C ABI is: 1.5 in VISE v0.5.2, 1.7 in v0.6.0, the
-- release with the overlay font fix the portraits need.
local function viseAbiAtLeast(major, minor)
    local ok, info = pcall(function() return vise.version() end)
    if not ok or type(info) ~= "table" then return false end
    local a, b = tonumber(info.abi_major), tonumber(info.abi_minor)
    if not a or not b then return false end
    return a > major or (a == major and b >= minor)
end
local PICTURES = viseAbiAtLeast(1, 7)
local HINT = "Up, Down, Enter to choose; Backspace: back"

-- (2026-12-14) On the handset: when the main script says the phone is up and knows where its glass is on this window
-- (Page.place = { up = true, rect = { x, y, w, h } in 0..1 of the window }), the page fills that rectangle, opaque,
-- with a dark edge, as an app in the phone; else the panel as before, in phone_app's rectangle (VISE's default, measured for 16:9: on
-- other window shapes it lands beside the handset).
Page.place = { up = false, rect = nil, quad = nil }   -- quad (2026-12-15): the glass's four corners, see drawPage

local said = {}
local function once(key, text)
    if said[key] then return end
    said[key] = true
    vise.log("Hot CofVIe page: " .. text)
end

local function capable()
    local ui = vise.ui
    return type(ui) == "table" and type(ui.draw_rect) == "function" and type(ui.draw_text) == "function"
        and type(ui.push_clip_rect) == "function" and type(ui.pop_clip_rect) == "function"
        and type(ui.measure_text) == "function" and type(ui.viewport_size) == "function"
end

local fonts = {}   -- "path@px" -> handle, or false when it did not load
local function font(path, px)
    if type(vise.ui.load_font) ~= "function" then return nil end
    px = math.clamp(math.floor(px / 2 + 0.5) * 2, 6, 128)   -- even sizes: fewer atlases
    local key = path .. "@" .. px
    if fonts[key] == nil then
        local ok, handle = pcall(vise.ui.load_font, path, px)
        fonts[key] = if ok and handle then handle else false
        if not fonts[key] then once("font:" .. path, "the font " .. path .. " did not load: the overlay's own font draws") end
    end
    return fonts[key] or nil
end

local function col(c, a)
    return c[1] / 255, c[2] / 255, c[3] / 255, a or 1
end

-- `run` with font `f` pushed; until the overlay has built that font's atlas (push_font says false: a new size takes a
-- frame) with the overlay's own font, else the text draws as garbage (2026-12-13, the first page with a new size)
local function withFont(f, run)
    if f and type(vise.ui.push_font) == "function" then
        local ok, pushed = pcall(vise.ui.push_font, f)
        if ok and pushed then
            local done, a, b = pcall(run)
            vise.ui.pop_font()
            if not done then error(a, 0) end
            return a, b
        end
    end
    return run()
end

local function measure(text, f)
    local w = withFont(f, function()
        local ok, width = pcall(vise.ui.measure_text, text)
        return if ok then width else nil
    end)
    return if type(w) == "number" then w else #text * 7
end

-- `text` cut to `width` (with "...")
local function fit(text, width, f)
    text = tostring(text or "")
    if measure(text, f) <= width then return text end
    local cut = text
    while #cut > 0 and measure(cut .. "...", f) > width do cut = string.sub(cut, 1, -2) end
    return cut .. "..."
end

local function draw(x, y, text, c, f)
    local r, g, b, a = col(c)
    withFont(f, function() vise.ui.draw_text(x, y, text, r, g, b, a) end)
end

-- up to `lines` lines of `text` within `width`
local function wrap(text, width, f, lines)
    local out, line = {}, ""
    for word in string.gmatch(text, "%S+") do
        local try = if line == "" then word else line .. " " .. word
        if measure(try, f) <= width or line == "" then
            line = try
        else
            table.insert(out, line)
            line = word
            if #out == lines then break end
        end
    end
    if #out < lines and line ~= "" then table.insert(out, line) end
    if #out == lines and line ~= "" and out[#out] ~= line then out[#out] = fit(out[#out] .. " " .. line, width, f) end
    return out
end

local failedPictures = {}

-- (2026-12-15, the owner: "phone apps not overlayed in phone") The handset is held tilted and seen in perspective: its
-- glass is a slanted four-sided shape on the window (16:9, on foot: the left and right edges lean 9 degrees, the top
-- edge 3, the bottom 8), and an upright rectangle over it covered the bezel and stood out past the handset. vise.ui
-- draws upright only (rects, text, pictures), so on the glass the page is laid out along the glass's own edges
-- (Page.place.quad: its four corners, 0..1 of the window): every fill is drawn as thin level bands cut to the slanted
-- shape, every text and the portrait stand upright at their place on the slanted grid.
-- (`to`: a second colour { r, g, b }: the fill runs from the first at the top to it at the bottom, band by band. The
-- page's gradient as 32 slanted boxes of their own left hair-thin gaps where two met, the home screen showing through.)
local function fillQuad(ui, q, r, g, b, a, band, to)
    local ymin = math.min(q[2], q[4], q[6], q[8])
    local ymax = math.max(q[2], q[4], q[6], q[8])
    local y = ymin
    local r0, g0, b0 = r, g, b
    while y < ymax do
        local h = math.min(band, ymax - y)
        local yc = y + h / 2
        if to then
            local t = (yc - ymin) / (ymax - ymin)
            r, g, b = r0 + (to[1] - r0) * t, g0 + (to[2] - g0) * t, b0 + (to[3] - b0) * t
        end
        local xl, xr = nil, nil
        for e = 0, 3 do
            local x1, y1 = q[e * 2 + 1], q[e * 2 + 2]
            local n = ((e + 1) % 4) * 2
            local x2, y2 = q[n + 1], q[n + 2]
            if (y1 <= yc and y2 > yc) or (y2 <= yc and y1 > yc) then
                local x = x1 + (x2 - x1) * (yc - y1) / (y2 - y1)
                if xl == nil or x < xl then xl = x end
                if xr == nil or x > xr then xr = x end
            end
        end
        if xl and xr > xl then ui.draw_rect(xl, y, xr - xl, h + 0.5, r, g, b, a) end
        y += band
    end
end

local function drawPage(page)
    local ui = vise.ui
    local glass = Page.place.up and (Page.place.quad ~= nil or Page.place.rect ~= nil)
    local quad = nil   -- the glass's corners in pixels: left top, right top, right bottom, left bottom
    local rect
    local vw, vh = ui.viewport_size()
    if glass and Page.place.quad and type(ui.draw_line) == "function" then
        local q = Page.place.quad
        quad = { q[1] * vw, q[2] * vh, q[3] * vw, q[4] * vh, q[5] * vw, q[6] * vh, q[7] * vw, q[8] * vh }
        local x0, x1 = math.min(quad[1], quad[7]), math.max(quad[3], quad[5])
        local y0, y1 = math.min(quad[2], quad[4]), math.max(quad[6], quad[8])
        rect = { x = x0, y = y0, w = x1 - x0, h = y1 - y0 }
    elseif glass and Page.place.rect then
        local r = Page.place.rect
        rect = { x = r[1] * vw, y = r[2] * vh, w = r[3] * vw, h = r[4] * vh }
    else
        glass = false
        rect = PhoneApp.screen_pixels()
    end
    local W, H = rect.w, rect.h
    local s = math.min(W / 512, H / 1024)
    local x, y = rect.x + (W - 512 * s) / 2, rect.y + (H - 1024 * s) / 2
    local band = math.max(2, (vh or 720) / 360)
    if quad then   -- the page's 512 x 1024 fills the glass: the text's and the portrait's scale the smaller of its two
        local top = math.sqrt((quad[3] - quad[1]) ^ 2 + (quad[4] - quad[2]) ^ 2)
        local bottom = math.sqrt((quad[5] - quad[7]) ^ 2 + (quad[6] - quad[8]) ^ 2)
        local left = math.sqrt((quad[7] - quad[1]) ^ 2 + (quad[8] - quad[2]) ^ 2)
        local right = math.sqrt((quad[5] - quad[3]) ^ 2 + (quad[6] - quad[4]) ^ 2)
        s = math.min((top + bottom) / 2 / 512, (left + right) / 2 / 1024)
    end
    -- a place of the page's 512 x 1024 on the window
    local function at(px, py)
        if not quad then return x + px * s, y + py * s end
        local u, v = px / 512, py / 1024
        local lx, ly = quad[1] + (quad[7] - quad[1]) * v, quad[2] + (quad[8] - quad[2]) * v
        local rx, ry = quad[3] + (quad[5] - quad[3]) * v, quad[4] + (quad[6] - quad[4]) * v
        return lx + (rx - lx) * u, ly + (ry - ly) * u
    end
    -- a filled box of the page (px, py, w, h in its 512 x 1024)
    -- (`fine`: bands a third as high, for the rows and the portrait's frame, whose slanted edges show; a box lower than
    -- three bands is one thick line along its middle: bands broke the accent line into dashes)
    local function box(px, py, w, h, r, g, b, a, fine)
        if not quad then
            ui.draw_rect(x + px * s, y + py * s, w * s, math.max(h * s, 1), r, g, b, a)
            return
        end
        local by = if fine then math.max(1, band / 3) else band
        if h * s < by * 3 then
            local x1, y1 = at(px, py + h / 2)
            local x2, y2 = at(px + w, py + h / 2)
            ui.draw_line(x1, y1, x2, y2, r, g, b, a, math.max(h * s, 1.5))
            return
        end
        local x1, y1 = at(px, py)
        local x2, y2 = at(px + w, py)
        local x3, y3 = at(px + w, py + h)
        local x4, y4 = at(px, py + h)
        fillQuad(ui, { x1, y1, x2, y2, x3, y3, x4, y4 }, r, g, b, a, by)
    end
    local look = LOOKS[page.look] or LOOKS.plain
    local accent = look.accent

    ui.push_clip_rect(rect.x, rect.y, W, H)
    local ok, err = pcall(function()
        -- on the glass: the whole of it, opaque (the page's own colours above it), so it reads as an app in the phone
        if glass and not quad then ui.draw_rect(rect.x, rect.y, W, H, col(look.bottom, 1)) end
        -- the gradient, in bands
        local bands = 32
        if quad then
            local tr, tg, tb = col(look.top)
            local br, bg, bb = col(look.bottom)
            fillQuad(ui, quad, tr, tg, tb, 1, band, { br, bg, bb })
        end
        for i = 0, (if quad then -1 else bands - 1) do
            local t = i / (bands - 1)
            local c = {
                look.top[1] + (look.bottom[1] - look.top[1]) * t,
                look.top[2] + (look.bottom[2] - look.top[2]) * t,
                look.top[3] + (look.bottom[3] - look.top[3]) * t,
            }
            local r, g, b = col(c)
            ui.draw_rect(if glass then rect.x else x, y + 1024 * i / bands * s, if glass then W else 512 * s,
                1024 * s / bands + 1, r, g, b, if glass then 1 else 0.97)
        end
        -- the title, the count, the accent line
        local titleF = font(BOLD, (if page.look == "market" then 34 else 41) * s)
        local smallF = font(REGULAR, 25 * s)
        local subtitle = tostring(page.subtitle or "")
        local tx, ty = at(34, 65)
        draw(tx, ty, fit(page.title, (if subtitle ~= "" then 300 else 440) * s, titleF), WHITE, titleF)
        if subtitle ~= "" then
            local w = measure(subtitle, smallF)
            local sx, sy = at(473, 81)
            draw(sx - math.min(w, 125 * s), sy, fit(subtitle, 125 * s, smallF), MUTED, smallF)
        end
        box(36, 154, 440, math.max(2 / s, 3), col(accent))
        -- the portrait (1:2, fitted by height in #8's 440 x 384 frame)
        local portrait = page.portrait
        if portrait and not PICTURES then
            once("pictures", "no portraits on this VISE: its overlay loses the font atlas when a picture is loaded after a "
                .. "font rebuild (VISE before v0.6.0, dx12_imgui_overlay.cpp): the pages go without them")
            portrait = nil
        end
        local hasPortrait = portrait ~= nil and not failedPictures[portrait]
        if hasPortrait then
            local mr, mg, mb, ma = col(MATTE)
            box(36, 185, 440, 384, mr, mg, mb, ma, true)
            local cx, cy = at(256, 185 + 192)
            local drawn = type(ui.draw_image) == "function"
                and ui.draw_image(portrait, cx - 96 * s, cy - 192 * s, 192 * s, 384 * s, 1, 1, 1, 1) == true
            if not drawn then
                failedPictures[portrait] = true
                once("picture:" .. portrait, "the picture " .. portrait .. " was not drawn (not there, or this overlay "
                    .. "draws no pictures): the page goes on without it")
            end
        end
        -- the rows
        local rowF, rowBoldF = font(REGULAR, 26 * s), font(BOLD, 26 * s)
        local detailF = font(REGULAR, 23 * s)
        local rows = page.rows or {}
        local visible = if hasPortrait then 5 else 8
        local selected = page.selected or 1
        local offset = if selected > visible then selected - visible else 0
        local top = if hasPortrait then 588 else 196
        for i = offset + 1, math.min(#rows, offset + visible) do
            local row = rows[i]
            local rowY = top + (i - offset - 1) * 59
            local chosen = i == selected and row.kind ~= "info" and row.kind ~= "header"
            local fill = if chosen then accent else ROW
            local fr, fg, fb, fa = col(fill, if row.kind == "info" then 0.55 else 1)
            box(36, rowY, 440, 51, fr, fg, fb, fa, true)
            local detail = row.detail
            if row.kind == "toggle" then detail = if row.value == true then "ON" else "OFF" end
            if row.kind == "choice" and row.choices and type(row.value) == "number" then detail = row.choices[row.value] end
            detail = if detail ~= nil and detail ~= "" then tostring(detail) else nil
            local f = if chosen then rowBoldF else rowF
            local lx, ly = at(48, rowY + 8)
            draw(lx, ly, fit(row.label, (if detail then 278 else 411) * s, f), if chosen then INK
                elseif row.kind == "info" then MUTED else WHITE, f)
            if detail then
                local d = fit(detail, 128 * s, detailF)
                local dx, dy = at(460, rowY + 11)
                draw(dx - measure(d, detailF), dy, d, if chosen then INK else MUTED, detailF)
            end
        end
        if #rows > offset + visible then
            local mx, my = at(460, top + visible * 59 - 6)
            draw(mx, my, "...", MUTED, detailF)
        end
        -- the status line
        local statusF = font(REGULAR, 23 * s)
        local status = tostring(page.status or "")
        if status == "" then status = HINT end
        for n, line in ipairs(wrap(status, 437 * s, statusF, 3)) do
            local lx, ly = at(38, 924 + (n - 1) * 27)
            draw(lx, ly, line, MUTED, statusF)
        end
        -- on the glass: a dark edge round it, as the glass's own edge
        if quad then
            local e = math.max(2, s * 512 * 0.012)
            for k = 0, 3 do
                local n = ((k + 1) % 4) * 2
                ui.draw_line(quad[k * 2 + 1], quad[k * 2 + 2], quad[n + 1], quad[n + 2], 0.03, 0.03, 0.04, 1, e)
            end
        elseif glass then
            local e = math.max(3, math.floor(math.min(W, H) * 0.02))
            local er, eg, eb = 0.03, 0.03, 0.04
            ui.draw_rect(rect.x, rect.y, W, e, er, eg, eb, 1)
            ui.draw_rect(rect.x, rect.y + H - e, W, e, er, eg, eb, 1)
            ui.draw_rect(rect.x, rect.y, e, H, er, eg, eb, 1)
            ui.draw_rect(rect.x + W - e, rect.y, e, H, er, eg, eb, 1)
        end
    end)
    ui.pop_clip_rect()
    if not ok then error(err, 0) end
end

-- (2026-12-14) One line of ours in the game's prompt list, in its look (the owner's play, the VIP booth: bottom right,
-- upper case, the key in a white rounded box): one slot above where the game's list reaches with three lines, so it
-- never covers one of the game's (720p: the game's lines at 610, 645, 690; ours at 575). From vise.ui.on_hud only.
-- prompt_line(text, key): text and the key's name (e.g. "T")
function Page.prompt_line(text, key)
    if not capable() then return end
    local ui = vise.ui
    local vw, vh = ui.viewport_size()
    if not vw or not vh or vw <= 0 or vh <= 0 then return end
    local cy = vh * 0.799                      -- the line's middle
    local box = math.max(12, vh * 0.026)       -- the key's square
    local bx = vw * 0.979 - box                -- its left edge (its right edge where the game's keys end)
    local f = font(BOLD, vh * 0.025)
    local label = string.upper(tostring(text))
    local w = measure(label, f)
    local th = vh * 0.025
    local tx, ty = bx - vw * 0.008 - w, cy - th * 0.62
    -- the game's prompt text has a dark stroke round every letter (the owner, 2026-12-14): ours drawn eight times
    -- round it in black, a soft shadow under it, then the white
    local e = math.max(1, vh / 720 * 1.25)
    withFont(f, function()
        ui.draw_text(tx + e, ty + e * 1.6, label, 0, 0, 0, 0.55)
        for _, o in ipairs({ { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { -0.7, -0.7 }, { 0.7, -0.7 }, { -0.7, 0.7 }, { 0.7, 0.7 } }) do
            ui.draw_text(tx + o[1] * e, ty + o[2] * e, label, 0, 0, 0, 0.9)
        end
        ui.draw_text(tx, ty, label, 1, 1, 1, 1)
    end)
    ui.draw_rect(bx - e, cy - box / 2 - e, box + 2 * e, box + 2 * e, 0, 0, 0, 0.9, box * 0.22 + e)   -- the key's box, edged too
    ui.draw_rect(bx, cy - box / 2, box, box, 1, 1, 1, 1, box * 0.22)
    local kf = font(BOLD, box * 0.72)
    local k = string.upper(tostring(key))
    local kw = measure(k, kf)
    withFont(kf, function() ui.draw_text(bx + (box - kw) / 2, cy - box * 0.42, k, 0.05, 0.05, 0.06, 1) end)
end

-- RESEARCH (research/phone-native, 2026-12-16): a page as one line for the core's native page renderer
-- (plugin/core_rphone.inl, `rphone model ...`), which draws it into the picture the game shows as a phone app's screen:
-- what drawPage draws (title, count, portrait, rows with their detail as drawPage shows it, the chosen row, status),
-- "k=v" fields joined by "|", each value percent-encoded (%, |, = and control characters); app=<the page's id after
-- "hotcofvie."> (its colours and logo in the phone); a row is r=<kind>, l=<label> and, when there are, d=<detail> and
-- i=<an app's logo> (row.icon: the launcher's rows). Changes nothing; the overlay drawer above is untouched.
local function enc(s)
    return (string.gsub(tostring(s or ""), "[%%|=%c]", function(c) return string.format("%%%02X", string.byte(c)) end))
end

function Page.model(page)
    local app = string.match(tostring(page.id or ""), "^hotcofvie%.(.+)$") or ""
    local parts = { "app=" .. enc(app), "look=" .. enc(page.look or "plain"), "title=" .. enc(page.title), "sub=" .. enc(page.subtitle),
        "pic=" .. enc(page.portrait), "status=" .. enc(page.status), "sel=" .. tostring(math.floor(tonumber(page.selected) or 0)) }
    for _, row in ipairs(page.rows or {}) do
        local detail = row.detail
        if row.kind == "toggle" then detail = if row.value == true then "ON" else "OFF" end
        if row.kind == "choice" and row.choices and type(row.value) == "number" then detail = row.choices[row.value] end
        table.insert(parts, "r=" .. enc(row.kind or "action"))
        table.insert(parts, "l=" .. enc(row.label))
        if detail ~= nil and detail ~= "" then table.insert(parts, "d=" .. enc(detail)) end
        if row.icon then table.insert(parts, "i=" .. enc(row.icon)) end
    end
    return table.concat(parts, "|")
end

Page.broken = false   -- the drawer failed once: the plain shell draws from then on

function Page.create(opts)
    local app = PhoneApp.create_app({ id = opts.id, title = opts.title, rows = opts.rows, on_back = opts.on_back })
    app.look = opts.look or "plain"
    app.portrait = nil
    app.status = nil
    local plain = app.draw
    app.draw = function(self)
        if not self.visible then return end
        if not Page.broken and capable() then
            local ok, err = pcall(drawPage, self)
            if ok then return end
            Page.broken = true
            once("broken", "the page drawer failed (" .. tostring(err) .. "): VISE's plain phone shell draws the pages")
        elseif not Page.broken then
            once("capable", "this overlay lacks what the page drawer needs: VISE's plain phone shell draws the pages")
        end
        plain(self)
    end
    return app
end

return Page
