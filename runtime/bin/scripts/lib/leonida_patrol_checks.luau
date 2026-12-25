-- Leonida Patrol: checks at a traffic stop (plate, ID, questions, breath test, frisk) and the document cards.
-- Part of leonida_patrol.luau (moved out to stay under the script size
-- limit). The main script calls the returned function once, at the place
-- the code used to stand, with the helpers it needs.

type Record = any

return function(M: any)
    local C: any, V: any = M.C, M.V
    local rand_int = M.rand_int
    local pick = M.pick
    local hint = M.hint

    -- ---------------------------------------------------------------------------
    -- Checks at a stop: plate, ID, questions, breath test, frisk
    -- ---------------------------------------------------------------------------

    function V.plate_text(r: Record): string
        local t = string.format("Tag %s registered to %s. Registration: %s. Insurance: %s.", r.plate, r.owner,
            if r.registration == "Valid" then "valid" else "EXPIRED",
            if r.insurance == "Valid" then "valid" else "NONE ON FILE")
        if r.stolen then
            t ..= " VEHICLE REPORTED STOLEN."
        end
        return t
    end

    function V.run_plate(r: Record)
        r.plate_run = true
        hint("PLATE CHECK", V.plate_text(r), 9)
        V.show_registration(r)
    end

    -- ---------------------------------------------------------------------------
    -- Document cards (top right): the driver's license after "Ask for license and
    -- ID", the registration after a plate check. Built on the tick as plain text,
    -- drawn by the HUD; cleared when the stop ends.
    -- ---------------------------------------------------------------------------
    V.card = nil
    V.doc_extra = {} -- record -> { dob, dl, exp, reg_exp } (made once per driver)
    C.GAME_YEAR = 2026

    function V.doc_data(r: Record): { [string]: string }
        local d = V.doc_extra[r]
        if d ~= nil then
            return d
        end
        local m, day = rand_int(1, 12), rand_int(1, 28)
        local born = C.GAME_YEAR - r.age
        local last = string.match(r.name, "(%S+)$") or "X"
        local exp_year = if r.license == "Expired" then C.GAME_YEAR - rand_int(1, 2) else C.GAME_YEAR + rand_int(1, 6)
        local reg_year = if r.registration == "Expired" then C.GAME_YEAR - 1 else C.GAME_YEAR + 1
        d = {
            dob = string.format("%02d/%02d/%d", m, day, born),
            dl = string.format("%s%03d-%03d-%02d-%03d-%d", string.upper(string.sub(last, 1, 1)), rand_int(100, 999),
                rand_int(100, 999), born % 100, rand_int(0, 999), rand_int(0, 9)),
            exp = string.format("%02d/%02d/%d", m, day, exp_year),
            reg_exp = string.format("%02d/%02d/%d", rand_int(1, 12), rand_int(1, 28), reg_year),
        }
        V.doc_extra[r] = d
        return d
    end

    function V.show_license(r: Record)
        local d = V.doc_data(r)
        local first, last = string.match(r.name, "^(%S+)%s+(.+)$")
        local none = r.license == "None"
        local stamp, bad = "VALID", false
        if none then
            stamp, bad = "NO LICENSE", true
        elseif r.license ~= "Valid" then
            stamp, bad = string.upper(r.license), true
        end
        V.card = {
            rec = r,
            photo = true,
            band = if none then "IDENTIFICATION CARD" else "DRIVER LICENSE",
            name = string.upper((last or r.name) .. ", " .. (first or "")),
            lines = {
                r.address,
                "DOB " .. d.dob .. "   Age " .. tostring(r.age),
                (if none then "ID " else "DL ") .. d.dl,
                "EXP " .. d.exp,
            },
            stamp = stamp,
            stamp_bad = bad,
            foot_l = "Leonida DMV",
            foot_l_bad = false,
            foot_r = "Priors: " .. tostring(#r.priors),
        }
    end

    function V.show_registration(r: Record)
        local d = V.doc_data(r)
        local stamp, bad = "VALID", false
        if r.stolen then
            stamp, bad = "STOLEN", true
        elseif r.registration ~= "Valid" then
            stamp, bad = "EXPIRED", true
        elseif r.insurance ~= "Valid" then
            stamp, bad = "NO INSURANCE", true
        end
        V.card = {
            rec = r,
            photo = false,
            band = "VEHICLE REGISTRATION",
            name = "TAG " .. r.plate,
            lines = {
                "Owner: " .. r.owner,
                "Registration: " .. (if r.registration == "Valid" then "valid until " else "EXPIRED ") .. d.reg_exp,
                "Insurance: " .. (if r.insurance == "Valid" then "valid" else "NONE ON FILE"),
            },
            stamp = stamp,
            stamp_bad = bad,
            foot_l = if r.stolen then "REPORTED STOLEN" else "Leonida DMV",
            foot_l_bad = r.stolen,
            foot_r = "",
        }
    end

    -- ---------------------------------------------------------------------------
    -- Glass design (V3, 2026-12-14, design/glass/02-05/Design.md): tokens RGBA 0-255 with the alpha as 0..1 for the kit.
    -- The mock-up is absolute 2560 x 1440 pixels; V.gs() scales by the real screen height. Set C.UI_GLASS = false for the old card.
    -- ---------------------------------------------------------------------------
    C.UI_GLASS = true

    -- scale of the glass mock-up (2560 x 1440): the kit draws in its own space (Draw.height()), NOT in game pixels
    -- (screen_h made the first showroom panel twice as big, 2026-12-14)
    function V.gs(): number
        local h = V.UI.draw.height()
        return if type(h) == "number" and h > 0 then h / 1440 else 1
    end

    -- the document card in the glass look: head (icon, title, status chip), rows, footer. Same data as the old card.
    local function draw_doc_glass()
        local c = V.card
        local Draw = V.UI.draw
        local s = V.gs()
        local W = 512 * s
        local pad = 24 * s
        local x, y = Draw.width() - W - 52, (V.unit_bottom or 28) + 12
        local put = function(text: string, tx: number, ty: number, n: number, face: string, col: any, align: string?, mw: number?)
            V.put(text, tx, ty, n * s, face, col, align, mw)
        end
        local head_h = 62 * s
        local body_h = if c.photo then (18 + 124 + 18) * s else (20 + 38 + #c.lines * 31 + 8) * s
        local foot_h = 52 * s
        local H = head_h + body_h + foot_h
        Draw.round_rect(x, y, W, H, 12 * s, C.G_D)
        -- head: ID outline icon, title, status chip
        local ix, iy = x + pad, y + 18 * s
        Draw.round_rect(ix, iy, 34 * s, 26 * s, 5 * s, C.G_P)
        Draw.round_rect(ix + 2 * s, iy + 2 * s, 30 * s, 22 * s, 4 * s, C.G_INK)
        Draw.rect(ix + 7 * s, iy + 8 * s, 9 * s, 9 * s, C.G_P)
        Draw.rect(ix + 20 * s, iy + 9 * s, 8 * s, 2 * s, C.G_P)
        Draw.rect(ix + 20 * s, iy + 15 * s, 8 * s, 2 * s, C.G_P)
        local chip_col = if c.stamp_bad then C.G_H else C.G_C
        local scap = V.cap(14 * s, "bold")
        local sw = Draw.measure(c.stamp, scap, "bold", 0.6) + 24 * s + 20 * s
        local cx = x + W - pad - sw
        Draw.round_rect(cx, y + 14 * s, sw, 34 * s, 7 * s, C.G_S)
        if c.stamp_bad then
            put("!", cx + 20 * s, y + 24 * s, 14, "bold", chip_col, "center")
        else
            Draw.shape("check", cx + 10 * s, y + 24 * s, 14 * s, 14 * s, chip_col)
        end
        put(c.stamp, cx + 32 * s, y + 24 * s, 14, "bold", chip_col, nil, sw - 38 * s)
        put(c.band, ix + 46 * s, y + 21 * s, 18, "bold", C.G_W, nil, cx - ix - 56 * s)
        Draw.rect(x + 20 * s, y + head_h, W - 40 * s, 2 * s, C.G_T)
        -- body
        local by = y + head_h + 18 * s
        local tx = x + pad
        if c.photo then
            Draw.round_rect(tx, by, 100 * s, 124 * s, 8 * s, C.G_S)
            Draw.shape("circle", tx + 30 * s, by + 18 * s, 40 * s, 44 * s, C.G_T)
            Draw.round_rect(tx + 14 * s, by + 68 * s, 72 * s, 56 * s, 22 * s, C.G_T)
            tx += 120 * s
        else
            by += 2 * s
        end
        local room = x + W - pad - tx
        local ncap = if Draw.measure(c.name, V.cap(18 * s, "bold"), "bold") > room then 14 else 18
        put(c.name, tx, by, ncap, "bold", C.G_W, nil, room)
        local ly = by + 38 * s
        for _, line in c.lines do
            put(line, tx, ly, 14, "plain", C.G_M, nil, room)
            ly += (if c.photo then 27 else 31) * s -- four rows must fit beside the photo
        end
        -- footer
        local fy = y + head_h + body_h
        Draw.rect(x + 20 * s, fy, W - 40 * s, 2 * s, C.G_T)
        local fx = x + pad
        local ty = fy + 19 * s
        if c.foot_l_bad then
            Draw.shape("circle", fx, ty - 3 * s, 22 * s, 22 * s, C.G_H)
            put("!", fx + 11 * s, ty, 14, "bold", C.G_INK, "center")
            fx += 32 * s
        end
        put(c.foot_l, fx, ty, 14, if c.foot_l_bad then "bold" else "plain", if c.foot_l_bad then C.G_H else C.G_M, nil, W * 0.6)
        if c.foot_r ~= "" then
            put(c.foot_r, x + W - pad, ty, 14, "plain", C.G_M, "right")
        end
    end

    -- draws V.card top right with the UI kit (game font; called from V.kit_hud)
    local function draw_doc_classic()
        local c = V.card
        if c == nil then
            return
        end
        local UI = V.UI
        local Draw = UI.draw
        local ink = { 28, 40, 60, 1 }
        local W = 480
        local band_h, foot_h = 40, 38
        local body_h = if c.photo then 174 else 56 + #c.lines * 28
        local H = band_h + body_h + foot_h
        local x, y = Draw.width() - W - 52, (V.unit_bottom or 28) + 12 -- under the patrol computer
        Draw.rect(x, y, W, H, { 245, 240, 226, 0.97 })
        Draw.rect(x, y, W, band_h, { 31, 79, 140, 1 })
        Draw.rect(x, y + H - foot_h, W, foot_h, { 227, 220, 202, 0.97 })
        local cond = function(cap: number): number
            return Draw.cap_size(cap, "condensed")
        end
        UI.text("LEONIDA", x + 18, y + 13, { size = cond(15), face = "condensed", capline = true, tracking = 1.5 })
        UI.text(c.band, x + W - 18, y + 13, { size = cond(15), face = "condensed", capline = true, tracking = 1.5, align = "right" })
        local tx = x + 20
        local ty = y + band_h + 16
        if c.photo then
            local px, py = x + 18, ty
            Draw.rect(px, py, 100, 124, { 201, 194, 178, 1 })
            Draw.shape("circle", px + 30, py + 18, 40, 44, { 143, 135, 120, 1 })
            Draw.round_rect(px + 14, py + 68, 72, 56, 22, { 143, 135, 120, 1 })
            tx = x + 134
        end
        local ncap = if Draw.measure(c.name, cond(22), "condensed") > x + W - tx - 16 then 17 else 22
        UI.text(c.name, tx, ty + (22 - ncap), { size = cond(ncap), face = "condensed", capline = true, color = ink, max_width = x + W - tx - 16 })
        local ly = ty + 36
        local small = Draw.cap_size(14, "plain")
        for _, line in c.lines do
            UI.text(line, tx, ly, { size = small, capline = true, color = ink, max_width = x + W - tx - 16 })
            ly += 25
        end
        local scap = cond(14)
        -- stamp and footer say good / bad with a sign too (tick, "!"), not only green / red
        local mark = 18
        local sw = Draw.measure(c.stamp, scap, "condensed", 1.2) + 24 + mark + 6
        local sx, sy = x + W - sw - 16, y + band_h + body_h - 38
        Draw.round_rect(sx, sy, sw, 28, 4, if c.stamp_bad then { 166, 45, 45, 1 } else { 47, 107, 43, 1 })
        if c.stamp_bad then
            UI.text("!", sx + 12 + mark / 2, sy + 7, { size = scap, face = "condensed", capline = true, align = "center" })
        else
            Draw.shape("check", sx + 10, sy + 5, mark, mark, { 255, 255, 255, 1 })
        end
        UI.text(c.stamp, sx + 12 + mark + 6, sy + 7, { size = scap, face = "condensed", capline = true, tracking = 1.2 })
        local fy = y + H - foot_h + 12
        local fx = x + 18
        if c.foot_l_bad then
            Draw.shape("circle", fx, fy - 4, 22, 22, { 168, 30, 30, 1 })
            UI.text("!", fx + 11, fy, { size = small, face = "bold", capline = true, align = "center" })
            fx += 30
        end
        local foot_color = if c.foot_l_bad then { 168, 30, 30, 1 } else ink
        local foot_face = if c.foot_l_bad then "bold" else "plain"
        UI.text(c.foot_l, fx, fy, { size = small, capline = true, color = foot_color, face = foot_face })
        if c.foot_r ~= "" then
            UI.text(c.foot_r, x + W - 18, fy, { size = small, capline = true, color = ink, align = "right" })
        end
    end

    function V.draw_doc()
        if V.card == nil then
            return
        end
        if C.UI_GLASS then
            draw_doc_glass()
        else
            draw_doc_classic()
        end
    end

    function V.id_text(r: Record): string
        local lic = if r.license == "None" then "NO LICENSE ON FILE" elseif r.license == "Valid" then "valid"
            else string.upper(r.license)
        -- short on purpose: the card shows age and address, and the kit draws only ~360 pieces a
        -- frame (a long text lost its letters during a stop, 2026-12-11)
        local t = string.format("%s. License: %s.", r.name, lic)
        if #r.priors > 0 then
            t ..= " Priors: " .. tostring(#r.priors) .. "."
        else
            t ..= " No priors."
        end
        return t -- a warrant is not on the card: dispatch tells it (V.radio_id)
    end

    C.QUESTIONS = {
        "Do you know why I stopped you?",
        "Where are you headed?",
        "Have you been drinking tonight?",
        "Anything illegal in the car?",
        "Is this your car?",
    }

    -- the driver's answer to question `q`
    function V.answer(r: Record, kind: any, q: number): string
        local tell = if r.nervous then " (avoids eye contact)" else ""
        if q == 1 then
            if kind.violation and r.honest then
                return "Yeah... the light was already red, sorry officer."
            end
            return pick({ "No idea, officer.", "Was I speeding?", "I didn't do anything wrong." }) .. tell
        elseif q == 2 then
            return pick({ "Just heading home.", "Going to work.", "Picking up a friend.", "Grabbing some food." }) .. tell
        elseif q == 3 then
            if r.bac >= 0.05 then
                local slur = " (slurred speech, smells of alcohol)"
                return (if r.honest then "Just a couple of beers." else "No, nothing, I swear.") .. slur
            elseif r.bac > 0 then
                return "One beer with dinner, hours ago."
            end
            return "No, officer."
        elseif q == 4 then
            local item = r.contraband or r.carry
            if item ~= nil and r.honest then
                return "...there's " .. item.text .. "."
            end
            return "No, nothing." .. tell
        end
        if r.stolen then
            return (if r.honest then "It's... a friend's car." else "Yeah, it's mine.") .. " (cannot name the owner)"
        end
        return "Yes, it's mine."
    end

    function V.breath_test(r: Record)
        r.breath_tested = true
        local verdict = if r.bac >= C.LEGAL_BAC then "OVER the legal limit" else "under the legal limit"
        V.result("BREATHALYZER", string.format("%.2f %% BAC: %s (%.2f).", r.bac, verdict, C.LEGAL_BAC))
    end

    -- Saliva drug test. Whether the person is on something is rolled the first time it is needed (more likely with drugs
    -- on them or a drug call); a positive result is a reason to arrest (arrest_justified) and to cite, proven by this test.
    function V.drug_test(r: Record)
        if r.drugs == nil then
            local chance = 0.07
            if r.carry ~= nil and r.carry.arrest then
                chance += 0.4
            end
            if r.contraband ~= nil and r.contraband.arrest then
                chance += 0.3
            end
            if r.crime == "dealing" or r.crime == "drunk" then
                chance += 0.25
            end
            if r.bac >= C.LEGAL_BAC then
                chance += 0.1
            end
            r.drugs = rand_int(1, 100) <= math.floor(chance * 100)
            r.drug_kind = pick({ "cannabis", "cocaine", "opioids", "amphetamine" })
        end
        r.drug_tested = true
        if r.drugs then
            V.result("DRUG TEST", "POSITIVE for " .. r.drug_kind .. ".")
        else
            V.result("DRUG TEST", "Negative.")
        end
    end

    function V.frisk(r: Record)
        r.frisked = true
        if r.carry ~= nil then
            V.result("FRISK", "You found " .. r.carry.text .. ".")
        else
            V.result("FRISK", "Nothing on them.")
        end
    end
end
