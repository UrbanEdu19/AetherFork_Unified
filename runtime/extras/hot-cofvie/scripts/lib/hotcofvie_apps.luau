-- The phone apps Palmline (the people tagged date) and Night Market (the people tagged escort, with their price),
-- rebuilt from Encrypted's pull request #8 (hotcofvie_phone.luau: createApp, showMeetup, showVenues) on our page drawer
-- and the meetup (hotcofvie_meet.luau). They have no tiles of their own: the phone's home screen has room for one more
-- app, so the mod's one tile opens the launcher (scripts/hotcofvie.luau), which lists them.
--
-- A page shows one profile at a time (portrait, name, home spot, "n / N"): Like profile / Text to book, Next,
-- Previous; then where to meet (her home, Jason's place, here, the map pin, a venue). While a meetup is on, both
-- pages show it: its state, and Cancel, or once she is with the player Chat, Spend time together, Ask, a scene and
-- Send home.
--
--   Apps.new(meet, rel, Page, back, open)   back(): the launcher (a page's Back); open(page): shows a page (her
--                                           phone contact's call opens her app's page)
--   apps.pages.palmline / apps.pages.market: the pages (hotcofvie_page.luau)
--   apps:refresh(page)                rebuild a page's rows (when it is opened, and every second while it shows)
local Apps = {}
Apps.__index = Apps

local function action(label, run) return { kind = "action", label = label, on_select = run } end
local function info(label, detail) return { kind = "info", label = label, detail = detail } end

local function dollars(amount)
    local s = tostring(math.floor(amount or 0))
    local out = s:reverse():gsub("(%d%d%d)", "%1,"):reverse()
    return "$" .. out:gsub("^,", "")
end

local function tagged(profile, tag)
    for _, t in ipairs(profile.tags or {}) do
        if t == tag then return true end
    end
    return false
end

-- an app's shown name (Order 43: the market's is the people data's market_name)
local function appName(data, key)
    return if key == "market" then tostring((data or {}).market_name or "Night Market") else "Palmline"
end

function Apps.new(meet, rel, Page, back, open)
    local self = setmetatable({ meet = meet, rel = rel, pages = {}, state = {}, open = open }, Apps)
    for _, key in ipairs({ "palmline", "market" }) do
        local page = Page.create({ id = "hotcofvie." .. key, title = appName(meet.data, key),
            look = key, on_back = back })
        page.app = key
        self.pages[key] = page
        self.state[key] = { index = 1, mode = "browse", profile = nil }
    end
    meet.onCall = function(profile)   -- her phone contact: her app's page
        local key = if tagged(profile, "escort") then "market" else "palmline"
        if self.open then self.open(self.pages[key]) end
    end
    return self
end

-- The people of an app: those the adult check passed (rel.people), tagged date or escort
function Apps:profiles(key)
    local out = {}
    if not self.ready then return out end   -- until the adult check has answered for every one of them
    for _, p in ipairs(self.rel.people or {}) do
        if tagged(p, if key == "market" then "escort" else "date") then table.insert(out, p) end
    end
    return out
end

function Apps:refresh(page)
    local key, st, meet = page.app, self.state[page.app], self.meet
    local again = function() self:refresh(page) end
    page.status = if meet.message ~= "" then meet.message else nil
    local m = meet:state()
    -- a new list (another mode, the meetup's next phase) starts at its first choice
    local layout = if m then "meet:" .. m.phase .. ":" .. tostring(m.agreed) else st.mode
    if page.layout ~= layout then
        page.layout = layout
        page.selected = 0
    end
    if m then   -- the meetup, on both pages
        page.portrait = "hotcofvie/portraits/" .. m.profile.portrait .. ".jpg"
        page.subtitle = appName(self.meet.data, m.app)
        local rows = { info(m.profile.name, m.words) }
        if m.phase == "joined" then
            table.insert(rows, action("Chat", function() meet:talk(false); again() end))
            table.insert(rows, action("Spend time together", function() meet:talk(true); again() end))
            table.insert(rows, action("Ask", function() meet:ask(function() again() end); again() end))
            if m.agreed then table.insert(rows, action("A scene", function() meet:scene(function() again() end) end)) end
            table.insert(rows, action("Send home", function() meet:sendHome(); again() end))
        elseif m.phase ~= "ended" then
            table.insert(rows, action("Cancel meetup", function() meet:cancel(); again() end))
        end
        page:set_rows(rows)
        return
    end
    local list = self:profiles(key)
    if #list == 0 then
        page.portrait, page.subtitle = nil, ""
        page:set_rows({ info("Nobody here yet", "the people load once a save is in") })
        return
    end
    st.index = (st.index - 1) % #list + 1
    local profile = list[st.index]
    page.portrait = "hotcofvie/portraits/" .. profile.portrait .. ".jpg"
    page.subtitle = string.format("%d / %d", st.index, #list)
    if st.mode == "browse" or st.profile ~= profile then
        st.mode = "browse"
        local function browse(delta)
            st.index = (st.index - 1 + delta) % #list + 1
            meet.message = ""
            again()
        end
        page:set_rows({
            info(profile.name, if key == "market" then dollars(profile.price) else "Match"),
            info(profile.home or ""),
            action(if key == "market" then "Text to book" else "Like profile", function()
                st.mode, st.profile = "where", profile
                meet.message = if key == "market" then "Choose where to be picked up." else "Match made. Choose where to meet."
                again()
            end),
            action("Next profile", function() browse(1) end),
            action("Previous profile", function() browse(-1) end),
        })
        return
    end
    local rows = { info(profile.name, if key == "market" then dollars(profile.price) else "Match") }
    local places = meet:places(profile)
    local function book(place)
        local ok, words = meet:book(profile, place, key)
        if ok then st.mode, st.profile = "browse", nil end
        meet.message = words
        again()
    end
    if st.mode == "where" then
        for _, place in ipairs(places) do
            if not place.venue then
                table.insert(rows, action(if place.here then "Meet me here" elseif place.pin then "Meet at my map pin"
                    else "Meet at " .. place.name, function() book(place) end))
            end
        end
        table.insert(rows, action("Choose a venue", function() st.mode = "venues"; again() end))
    else
        for _, place in ipairs(places) do
            if place.venue then table.insert(rows, action(place.name, function() book(place) end)) end
        end
    end
    table.insert(rows, action("Back to profiles", function() st.mode, st.profile = "browse", nil; again() end))
    page:set_rows(rows)
end

return Apps
