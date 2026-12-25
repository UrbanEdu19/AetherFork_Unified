-- Leonida Patrol: menus drawn by our own renderer (plugins/leonida_ui.asi, source plugin-ui/).
-- V.record(paint, ...) runs a panel's paint with a recording stand-in for the kit's Draw; V.ui_flush() sends what was
-- recorded this tick. Without the plugin V.record just calls the paint, so the game draws as before.
-- Part of leonida_patrol.luau; the main script calls the returned function once with the helpers it needs.

return function(M: any)
    local V: any = M.V
    local own, shown = false, false
    local cmds: { string } = {}
    local alpha = 1
    local real: any = nil

    vise.events.on("lp.ui.pong", function()
        if not own then
            own = true
            M.log("menus: drawn by leonida_ui")
        end
    end)
    vise.events.on("lp.ui.gone", function()
        own = false
        M.log("menus: leonida_ui stopped, the game draws them again")
    end)

    local function colour(c: any): string
        c = c or { 255, 255, 255, 1 }
        return string.format("%d,%d,%d,%.2f", c[1], c[2], c[3], (c[4] or 1) * alpha)
    end

    -- "|" and "~" separate fields and commands; the message is a JSON string the plugin does not unescape
    local function clean(s: any): string
        return (string.gsub(tostring(s), '[~|"\\%c]', " "))
    end

    local function rect(x: number, y: number, w: number, h: number, radius: number, c: any)
        table.insert(cmds, string.format("R|%.1f|%.1f|%.1f|%.1f|%.1f|%s", x, y, w, h, radius, colour(c)))
    end

    -- only what our panels call; sizes are cap heights in kit units (see V.cap)
    local rec: any = {
        rect = function(x, y, w, h, c)
            rect(x, y, w, h, 0, c)
        end,
        round_rect = function(x, y, w, h, r, c)
            rect(x, y, w, h, r, c)
        end,
        shape = function(name, x, y, w, h, c)
            rect(x, y, w, h, if name == "circle" then w / 2 else 0, c)
        end,
        text = function(s, x, y, o)
            table.insert(cmds, string.format("T|%.1f|%.1f|%.1f|%s|%s|%.1f|%.1f|%.1f|%s|%s", x, y, o.size,
                string.sub(o.face or "plain", 1, 1), string.sub(o.align or "left", 1, 1), o.wrap or 0,
                o.line_gap or 0, o.max_width or 0, colour(o.color), clean(s)))
        end,
        picture = function(path)
            return path
        end,
        image = function(path, x, y, w, h, c)
            table.insert(cmds, string.format("I|%.1f|%.1f|%.1f|%.1f|%s|%s", x, y, w, h, colour(c), path))
        end,
        set_alpha = function(a)
            alpha = a
        end,
        cap_size = function(n)
            return n
        end,
        -- the game font's width: a bit wider than ours, so gaps come out slightly generous
        measure = function(s, n, face)
            return real.measure(s, real.cap_size(n, face), face)
        end,
        has_icon = function()
            return false -- pad buttons are written as key caps
        end,
        width = function()
            return real.width()
        end,
        height = function()
            return real.height()
        end,
    }

    function V.record(paint: any, ...: any)
        if not own then
            paint(...)
            return
        end
        real = V.UI.draw
        V.UI.draw, V.recording, alpha = rec, true, 1
        local ok, err = pcall(paint, ...)
        V.UI.draw, V.recording = real, false
        if not ok then
            error(err, 0)
        end
    end

    -- once a tick, after the kit's tick
    function V.ui_flush()
        if #cmds > 0 then
            vise.events.emit("lp.ui.frame", table.concat(cmds, "~"))
            table.clear(cmds)
            shown = true
        elseif shown then
            shown = false
            vise.events.emit("lp.ui.frame", "")
        end
    end
end
