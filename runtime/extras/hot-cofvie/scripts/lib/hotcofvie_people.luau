-- People and places for Hot CofVIe's scripts: data only, no code. From Encrypted's pull request #8 (its
-- hotcofvie_directory.luau: "Profile names, model IDs and pickup coordinates from VISF"; the body item ids "from the
-- supplied VISF profiles (GPL-3.0-or-later)"), made one list of people.
--
-- people: one record each:
--   id        a short name of our own (unique)
--   name      as the profile shows it
--   model     the 64-bit model key, hex (the core's `adultcheck model` checks it before anyone is made)
--   tags      date (the dating app's profiles), escort (the escort ads), dancer (an escort ad at one of the clubs:
--             the club script takes its dancers from them)
--   price     $ (0: none)
--   home      the spot they are found at, a name in `spots`
--   portrait  hotcofvie/portraits/<portrait>.jpg
--   body      { nipples, areolas, vulva }: catalogue item ids (Body details' kinds); "item:variant" names a variant
--             (the Base one when none is named). Order 20 (2026-12-14, all 28 people surveyed with a settled look):
--             every nipple and areola style here holds on every model but Vicki's nipple C4F3ABEA (refused on Chloe,
--             it reset Vicki's look; the only one with no drawable of its own): Chloe now has 768F20FB (Mandy's,
--             which Nicole wears with the same Tan areolas). Vicki has her own C4F3ABEA again (2026-12-14: with her
--             model's outfit held her look no longer resets, and 768F20FB was refused on her). The five vulva items VISF listed (2B55A578,
--             CDA1A082, F4E0C036, 1EE1EFB2, 0D0F4C0D) are not this game's (no catalogue record but 1EE1EFB2, all five
--             refused by the build on every model): every profile now has 5BA5864B, the one vulva item the game has
--             (Base, v2, v3, v4), which held on all 27 bodies
-- no_profile: models (32-bit, upper hex, as the core logs them) whose profile body items are never put on, and why (the
-- meetup says so in one line and leaves her as she is). 2026-12-14: one build took 13 of Pricilla Pace's own items off
-- for good (`lookcheck`) until her model's own outfit was held from before our first change (hotcofvie_hold.luau): with
-- it nothing was lost, and her model came off the list. Vicki's look reset after a build in the survey: hers stays until
-- the survey has run on her with the hold.
-- tone (Order 27, 2026-12-14): each profile's skin tone, a name in `tones`. tones: per tone the body details the tone
-- table gives (after VISF by fxceless, ideas only: CREDITS.md), "item:variant" (v2 9D90363B, v4 C152FDC0, Base when
-- none is named): `nipples` and `vulva` in place of the profile's own (her areola stays hers); `sources`: the models
-- that own those items, whose outfit is requested and held (VISE::_REQUEST_MODEL_OUTFIT, scripts/lib/hotcofvie_hold.luau)
-- before the build, so the items' records are loaded (the game refused the vulva items on every body without them,
-- Order 20). A tone is used only once every source is held and loaded; else the profile's own `body` (it held on every
-- model but Vicki's, Order 20). source_outfits: each source model's own outfits (32-bit, every one of them requested
-- and held, up to 16: a model's parts may sit in different outfits of it; what `bodydetails outfits <model>` lists, or
-- `lookcheck` / `script outfit probe <model>` reads for a ped of that model).
-- (2026-12-15) A tone's vulva is put on only when the tone says `proven = true` (seen held in the game), named with the
-- plain type 44E21C90 (no ":type", as Modmee puts every bare layer on): proven for olive (2B55A578 held on Valeria with its source loaded and the core's
-- content tag on), deep brown (CDA1A082) and fair (F4E0C036) the same evening with the same source outfit 13B56228;
-- light and tan keep the type VISF's table gave until a look shows them, and she keeps her own. The
-- sources are the parts' owner models (the 32-bit owner names in Modmee's notes are the joaat of these model names,
-- checked against VISE's ped catalogue): 0x0C336006DF2628F4 a_f_y_aa_nudist_nude_mixed_mid_00 (owns 2B55A578,
-- CDA1A082, F4E0C036, 1EE1EFB2), 0x72E5748E3C59FCC6 a_f_y_aa_nudistswingersexy_nude_mixed_mid_00 (2B55A578 too),
-- 0x701B45ECE9EEF895 ex_discowmls_f_00 (0D0F4C0D); a man's tones (557EEA34, 1D30F999, F0B420A0, 0E675C06):
-- 0xA254064956BBA3AB a_m_o_aa_nudisthippie_nude_mixed_mid_00 (not used yet: a man's tone pick is not built).
-- spots: the named places (x, y, z: where the player stands, the middle of the ped a metre over the floor); a club's
-- is inside it, on the main floor by the stage (measured in the game, 2026-12-13: Encrypted's spots are the doors,
-- kept in `doors`); clubs: the spots that are clubs; club_prices: $ for the tip's scene in the game's VIP (scene;
-- dance: the private dance's, unused since it was taken out on 2026-12-14) (Encrypted's: $1,000 and $500); jason_place: a meetup place; venues: meetup places; street_spots: pickups (at the
-- clubs' doors); roles: people the scripts find or make by their model, not named profiles (each model goes through the
-- core's `adultcheck model` at load, and is left out when refused): street_service and hooker, the street's paid
-- services (hotcofvie_street.luau): models (`men = true`: the ones Lucia's player is offered), services ($ per service),
-- price ($, the fallback), hours ({ from, to }: 22 to 5 is 22:00 to 05:00; none: any hour), per_spot (hookers a spot), off
-- (not used yet). hooker_levels and hooker_areas (1.3.3): at their own comments, before street_spots.
-- Left out: "Kat" (model 0xC109B0FCFA934AE2): the core's adult check refuses that model.

local spots = {
    ["Ajax Gym"] = { 1407.91, 1776.23, 7.40 },
    ["Venus Fitness"] = { 1599.93, 365.84, 4.30 },
    ["Zenith Gym"] = { -817.72, -566.52, 4.92 },
    ["Dynamix Fitness"] = { -367.27, 1510.53, 5.42 },
    ["Ocean Beach"] = { 1564.53, 216.90, 3.10 },
    ["Jack of Hearts"] = { -685.30, 1224.50, 3.30 },
    ["Delights"] = { -6363.88, 3586.02, 7.63 },
    ["NINE1NINE"] = { -679.29, 472.23, 3.66 },
}

local doors = {
    ["Jack of Hearts"] = { -676.60, 1231.90, 2.80 },
    ["Delights"] = { -6361.24, 3588.36, 7.80 },
    ["NINE1NINE"] = { -669.54, 472.70, 4.91 },
}

return {
    spots = spots,
    doors = doors,
    clubs = { "Jack of Hearts", "Delights", "NINE1NINE" },
    jason_place = { name = "Jason's place", spot = { -2325.00, -5529.00, 6.00 } },   -- #8's (Jason's driveway)
    club_prices = { dance = 1000, scene = 500 },
    people = {
        { id = "valeria", name = "Valeria", model = "0x34AC974D6DDD663E", tags = { "date" }, price = 0, home = "Ajax Gym", portrait = "valeria",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
        { id = "imani", name = "Imani", model = "0xD02DDECB51E0265D", tags = { "date" }, price = 0, home = "Venus Fitness", portrait = "imani",
          body = { "42d6759a", "b3acd627", "5ba5864b" }, tone = "deep_brown" },
        { id = "kira", name = "Kira", model = "0x71458D0B04B43BE6", tags = { "date" }, price = 0, home = "Zenith Gym", portrait = "kira",
          body = { "1e0360b1", "7998a2d4", "5ba5864b" }, tone = "fair" },
        { id = "chloe", name = "Chloe", model = "0xAC4BAF73C30F4990", tags = { "date" }, price = 0, home = "Ocean Beach", portrait = "chloe",
          body = { "768f20fb", "b6eb5ca8", "5ba5864b" }, tone = "tan" },
        { id = "brianna", name = "Brianna", model = "0x21B70666A2511C22", tags = { "date" }, price = 0, home = "Ocean Beach", portrait = "brianna",
          body = { "42d6759a", "b3339615", "5ba5864b" }, tone = "deep_brown" },
        { id = "camila", name = "Camila", model = "0x21B70666A2511C22", tags = { "date" }, price = 0, home = "Ocean Beach", portrait = "camila",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
        { id = "bailey", name = "Bailey", model = "0x34E708A23009DDB6", tags = { "date" }, price = 0, home = "Venus Fitness", portrait = "bailey",
          body = { "768f20fb", "5b0d65be", "5ba5864b" }, tone = "light" },
        { id = "andy", name = "Andy", model = "0xF2E14BD4FCEBB54F", tags = { "date" }, price = 0, home = "Dynamix Fitness", portrait = "andy",
          body = { "1e0360b1", "7998a2d4", "5ba5864b" }, tone = "fair" },
        { id = "priya", name = "Priya", model = "0x2916A0D48994052D", tags = { "date" }, price = 0, home = "Dynamix Fitness", portrait = "priya",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
        { id = "mei", name = "Mei", model = "0x5398651FC7A6673A", tags = { "date" }, price = 0, home = "Zenith Gym", portrait = "mei",
          body = { "1e0360b1", "7998a2d4", "5ba5864b" }, tone = "fair" },
        { id = "elena", name = "Elena", model = "0x99582C974D63C7FF", tags = { "date" }, price = 0, home = "Ajax Gym", portrait = "elena",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
        { id = "nia", name = "Nia", model = "0x71458D0B04B43BE6", tags = { "date" }, price = 0, home = "Venus Fitness", portrait = "nia",
          body = { "42d6759a", "b3acd627", "5ba5864b" }, tone = "deep_brown" },
        { id = "sofia", name = "Sofia", model = "0x71458D0B04B43BE6", tags = { "date" }, price = 0, home = "Ajax Gym", portrait = "sofia",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
        { id = "gabriela", name = "Gabriela", model = "0x4693EC1A4F1DEA29", tags = { "date" }, price = 0, home = "Venus Fitness", portrait = "gabriela",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
        { id = "skylar", name = "Skylar", model = "0x201823EAD37CAABA", tags = { "date" }, price = 0, home = "Ocean Beach", portrait = "skylar",
          body = { "768f20fb", "5b0d65be", "5ba5864b" }, tone = "light" },
        { id = "tasha", name = "Tasha", model = "0x201823EAD37CAABA", tags = { "date" }, price = 0, home = "Dynamix Fitness", portrait = "tasha",
          body = { "42d6759a", "b3acd627", "5ba5864b" }, tone = "deep_brown" },
        { id = "zoe", name = "Zoe", model = "0x3E2B31C15C7BD04D", tags = { "date" }, price = 0, home = "Ajax Gym", portrait = "zoe",
          body = { "42d6759a", "b3339615", "5ba5864b" }, tone = "deep_brown" },
        { id = "monique", name = "Monique", model = "0x58130CFE9073CD8A", tags = { "date" }, price = 0, home = "Dynamix Fitness", portrait = "monique",
          body = { "42d6759a", "b3339615", "5ba5864b" }, tone = "deep_brown" },
        { id = "aanya", name = "Aanya", model = "0x5398651FC7A6673A", tags = { "date" }, price = 0, home = "Zenith Gym", portrait = "aanya",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
        { id = "pricilla-pace", name = "Pricilla Pace", model = "0x60C2ED33168CA0AB", tags = { "escort", "dancer" }, price = 300, home = "Jack of Hearts", portrait = "ad-pricilla",
          body = { "768f20fb", "5b0d65be", "5ba5864b" }, tone = "light" },
        { id = "monalisa", name = "MonaLi$a", model = "0x79E5A5477516F1E9", tags = { "escort", "dancer" }, price = 250, home = "Jack of Hearts", portrait = "ad-monalisa",
          body = { "42d6759a", "b3acd627", "5ba5864b" }, tone = "deep_brown" },
        { id = "vicki", name = "Vicki", model = "0x63073D1EE4A0783A", tags = { "escort", "dancer" }, price = 200, home = "Delights", portrait = "ad-vicki",
          body = { "c4f3abea", "b6eb5ca8", "5ba5864b" }, tone = "tan" },
        { id = "lexi-campbell", name = "Lexi Campbell", model = "0xEF81C48F4BD40ADD", tags = { "escort", "dancer" }, price = 250, home = "Jack of Hearts", portrait = "ad-lexi",
          body = { "42d6759a", "b3acd627", "5ba5864b" }, tone = "deep_brown" },
        { id = "zaria", name = "Zaria", model = "0x8382622E13384057", tags = { "escort", "dancer" }, price = 225, home = "Jack of Hearts", portrait = "ad-zaria",
          body = { "42d6759a", "b3339615", "5ba5864b" }, tone = "deep_brown" },
        { id = "vanessa", name = "Vanessa", model = "0xA1CB1F3B634536DA", tags = { "escort", "dancer" }, price = 225, home = "Jack of Hearts", portrait = "ad-vanessa",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
        { id = "jada-watts", name = "Jada Watts", model = "0xFFC7A298FA5E0088", tags = { "escort", "dancer" }, price = 200, home = "Jack of Hearts", portrait = "ad-jada",
          body = { "42d6759a", "b3acd627", "5ba5864b" }, tone = "deep_brown" },
        { id = "malena", name = "Malena", model = "0x4280DAAFAEE27BD2", tags = { "escort", "dancer" }, price = 275, home = "Jack of Hearts", portrait = "ad-malena",
          body = { "1e0360b1", "7998a2d4", "5ba5864b" }, tone = "fair" },
        { id = "nicole", name = "Nicole", model = "0x56B067BC55B53E42", tags = { "escort", "dancer" }, price = 180, home = "Delights", portrait = "ad-nicole",
          body = { "768f20fb", "b6eb5ca8", "5ba5864b" }, tone = "tan" },
        { id = "serena", name = "Serena", model = "0xE40E6405A4E8DE3C", tags = { "escort", "dancer" }, price = 350, home = "NINE1NINE", portrait = "ad-serena",
          body = { "c13281a0", "7998a2d4", "5ba5864b" }, tone = "olive" },
    },
    venues = {
        { name = "Frank's Waffles", spot = { -1210.5, -1228.1, 4.3 } },
        { name = "Rosita's Cuban Cafe", spot = { -1291.5, 402.7, 5.1 } },
        { name = "Key Lento Mini-Mart", spot = { -2798.0, -6294.3, 5.0 } },
        { name = "Janjak's Garage", spot = { -1250.5, 1201.7, 5.1 } },
        { name = "Alpha Gas Station", spot = { -5281.3, 3579.3, 65.3 } },
        { name = "Ajax Gym", spot = spots["Ajax Gym"] },
        { name = "Ocean Beach", spot = spots["Ocean Beach"] },
        { name = "Paradise RV Park", spot = { -4043.7, -3123.8, 7.5 } },
    },
    tones = {
        light = { vulva = "1ee1efb2:9d90363b", sources = { "0x60C2ED33168CA0AB", "0x0C336006DF2628F4" } },
        tan = { nipples = "c4f3abea", vulva = "0d0f4c0d", sources = { "0x63073D1EE4A0783A", "0x701B45ECE9EEF895" } },
        deep_brown = { vulva = "cda1a082", proven = true, sources = { "0x0C336006DF2628F4" } },   -- held in the game 2026-12-15
        olive = { vulva = "2b55a578", proven = true, sources = { "0x0C336006DF2628F4" } },   -- held in the game 2026-12-15
        fair = { vulva = "f4e0c036", proven = true, sources = { "0x0C336006DF2628F4" } },   -- held in the game 2026-12-15
    },
    -- the outfits seen on a ped of each source model (Pricilla Pace's model, 2026-12-14: two spawns, two outfits);
    source_outfits = {
        ["0x60C2ED33168CA0AB"] = { 0x3F4D392B, 0x31979DC0 },
        -- read in the game with `script outfit probe` (2026-12-14, one spawn each)
        ["0x0C336006DF2628F4"] = { 0x13B56228 },
        ["0x63073D1EE4A0783A"] = { 0xC9754ACF },
        ["0x701B45ECE9EEF895"] = { 0x92E1ECB4 },
    },
    -- models whose people get no profile (model's last 8 hex digits = the reason). None now: Vicki's model (E4A0783A)
    -- was here for a look reset at noon on 2026-12-14; with her model's outfit held (hotcofvie_hold.luau) her 35
    -- items stayed and the two styles held (37 in use, the same 6 s later; seen in the game that evening)
    no_profile = {},
    -- (Order 43) the market app's shown name (the owner, 2026-12-14: "After Dark" in place of "Night Market"; its id
    -- `market`, its files and its settings keys are unchanged): "Night Market" turns it back
    market_name = "After Dark",
    roles = {
        -- (1.3.2, the owner: "STREET hookups are only supposed to be on foot ... interaction with any vagrant (to be changed
        -- in future) out in world to pay for services (handjob/blowjob/sex) and only have those options" and "add hookers
        -- to game for the hooker pickup stuff"). Two roles, each with `services` ($ per service: hand, oral, sex; `price`
        -- is the fallback) and `men = true` on the models Lucia's player is offered (the others are Jason's):
        --   street_service  the game's own vagrants, anywhere, at any hour: whoever the player holds the focus key on within
        --                   3 m is offered the three services (the owner will widen the list later). Models and keys from
        --                   VISE's ped catalogue.
        --   hooker          made by the scripts at the street spots in the role's hours (22:00 to 05:00), up to 2 a spot,
        --                   standing still: four nightlife models of the catalogue for Jason's player, four men for Lucia's
        --                   (names and keys checked against VISE's ped catalogue, none of the nine the adult check
        --                   refuses; each model is still checked at load). The Hot coffee page's "Street hookers" option
        --                   (saved `hookers`) turns them off.
        street_service = { price = 100, services = { hand = 50, oral = 100, sex = 200 }, models = {
            { model = "0x7A9F50487FF0AF05", name = "a_f_x_aa_vagrant_mixed_mixed_low_00" },
            { model = "0xBD08A3FB1A6619E2", name = "a_f_x_aa_vagrantshirtless_mixed_mixed_low_00" },
            { model = "0xE020EF3A1A48776F", name = "a_m_x_aa_vagrant_mixed_mixed_low_00", men = true },
            { model = "0xF1F759215C74173A", name = "a_m_x_aa_vagrantshirtless_mixed_mixed_low_00", men = true },
        } },
        hooker = { price = 120, services = { hand = 60, oral = 120, sex = 250 }, hours = { 22, 5 }, per_spot = 2, models = {
            { model = "0x42F8BE656D5B90EA", name = "a_f_y_aa_nightlife_sexy_mixed_mid_00" },
            { model = "0x8050969BEB47098F", name = "a_f_y_aa_localnightlife_sexy_mixed_mid_00" },
            { model = "0x46F6AEB31BF1C3B7", name = "a_f_y_aa_sugarbaby_nightlife_mixed_mid_00" },
            { model = "0x8B01C97D337A33A0", name = "a_f_y_aa_touristglamtwerk_sexy_mixed_mid_00" },
            { model = "0x6BF4635CB7E301F1", name = "a_m_y_aa_nightlife_sexy_mixed_mid_00", men = true },
            { model = "0x8722B2CE665EBC7D", name = "a_m_y_aa_localnightlife_sexy_mixed_mid_00", men = true },
            { model = "0xF404154F7CFDECAE", name = "a_m_y_aa_nightlife_casual_mixed_mid_00", men = true },
            { model = "0xB2E0D4CE7C575834", name = "a_m_y_aa_localnightlife_casual_mixed_mid_00", men = true },
        } },
    },
    -- (1.3.3, the owner 2026-12-16: "create more hookers not near clubs ... different levels of hookers. Less attractive and more
    -- cheap clothed ones in poor areas to higher class fancy dressed ones in parts of the upscale city and then random ones
    -- around other areas ... dynamically spawn them in around parts of the map depending on if player in range or not")
    -- hooker_levels: the three levels of the street's hookers (hotcofvie_street.luau). Per level:
    --   services  $ per service (hand, oral, sex); the `street` level has none here and takes the `hooker` role's (today's 60 / 120 / 250)
    --   hours     { from, to }: 20 to 6 is 20:00 to 06:00 (the `street` level takes the `hooker` role's 22 to 5)
    --   near      how many may stand near the player at once, in an area of this level (outside every area: 1); the owner
    --             2026-12-16: "spawn in most like 2-3 hookers in an area at once": cheap 3, street and upscale 2
    --   models    the level's models, each through the core's `adultcheck model` at load (`men = true`: Lucia's player is offered
    --             them). The `street` level's list is only the EXTRA models: the `hooker` role's four stay the street spots' and
    --             are the level's first four too. LOOKS WERE JUDGED FROM THE MODEL NAMES ONLY (the name's wealth words: shabby /
    --             poorrural / trailerpark / townersstreet for cheap; nightlife / tourist / beachpop for the middle; touristglam /
    --             refined / bigshot / corporate / countryclub / high quality for upscale): they need a look in the game.
    hooker_levels = {
        cheap = { services = { hand = 30, oral = 60, sex = 120 }, hours = { 20, 6 }, near = 3, models = {
            { model = "0x1855814DDC316D73", name = "a_f_x_aa_genpopshabby_casual_mixed_low_00" },
            { model = "0x71AC77A32783D779", name = "a_f_x_aa_genpoppoorrural_mixed_mixed_low_00" },
            { model = "0xA8C8F280C3E37979", name = "a_f_x_aa_genpoppoorrural_mixed_mixed_low_01" },
            { model = "0x9EFD162BA8F1B7BD", name = "a_f_x_aa_genpoppoorrural_mixed_mixed_low_02" },
            { model = "0x1D63DA0DCFA98A51", name = "a_f_x_aa_trailerpark_mixed_mixed_low_00" },
            { model = "0x5E5E9B0D7F28EAC6", name = "a_f_x_aa_trailerparkcity_mixed_mixed_low_00" },
            { model = "0x567A4C8DC191462D", name = "a_f_x_aa_townersstreet_casual_mixed_low_00" },
            { model = "0xAC9A0A25B567AAB7", name = "a_f_x_aa_genpopbasic_mixed_mixed_low_00" },
            { model = "0xB18C7DFA250214B5", name = "a_f_x_aa_genpop_casual_mixed_low_00" },
            { model = "0x26FC822C3A026846", name = "a_m_x_aa_genpopshabby_casual_mixed_low_00", men = true },
            { model = "0x571CB5EC54825BA3", name = "a_m_x_aa_genpopbasic_mixed_mixed_low_00", men = true },
            { model = "0x964E50D3F75B1144", name = "a_m_x_aa_trailerpark_mixed_mixed_low_00", men = true },
            { model = "0xA93C2854E630F77B", name = "a_m_x_aa_trailerparkcity_mixed_mixed_low_00", men = true },
            { model = "0xB91AE03110098C9E", name = "a_m_x_aa_townersstreet_casual_mixed_low_00", men = true },
            { model = "0x09F52475B7518AE5", name = "a_m_x_aa_genpop_casual_mixed_low_00", men = true },
            { model = "0x7A6604249727B63F", name = "a_m_x_aa_tourist_casual_mixed_low_00", men = true },
            { model = "0x0323EA959DAF6D5C", name = "a_m_x_aa_activewear_casual_mixed_low_00", men = true },
        } },
        street = { near = 2, models = {
            { model = "0x8CFEEB080B4BD49E", name = "a_f_y_aa_tourist_sexy_mixed_mid_00" },
            { model = "0xF40449ACF1E3BEE4", name = "a_f_y_aa_touristbeachpop_sexy_mixed_mid_00" },
            { model = "0xCC485E52964117DD", name = "a_f_y_aa_localbeachpop_sexy_mixed_mid_00" },
            { model = "0x307FDBB5E2D7B09B", name = "a_f_y_aa_localnightlife_casual_mixed_mid_00" },
            { model = "0x462CA4008CE9CB29", name = "a_f_y_aa_nightlife_casual_mixed_mid_00" },
            { model = "0xD9A837F1D496EC8B", name = "a_m_y_aa_tourist_sexy_mixed_mid_00", men = true },
            { model = "0x72EAD4A78A790245", name = "a_m_y_aa_touristbeachpop_sexy_mixed_mid_00", men = true },
            { model = "0x885AFD55813398D7", name = "a_m_y_aa_localbeachpop_sexy_mixed_mid_00", men = true },
        } },
        upscale = { services = { hand = 150, oral = 300, sex = 600 }, hours = { 22, 5 }, near = 2, models = {
            { model = "0x5937DFEB3631FAB4", name = "a_f_y_aa_touriststreetglamrefined_mixed_mixed_mid_00" },
            { model = "0xFBC6586561543E14", name = "a_f_y_aa_touristglam_sexy_mixed_mid_00" },
            { model = "0x41E316B4BA5C867B", name = "a_f_y_aa_sugarbaby_beachpop_mixed_high_00" },
            { model = "0x05FE32FB3876D61D", name = "a_f_m_aa_corporate_formal_mixed_high_00" },
            { model = "0x7CA631FEDD1F9B70", name = "a_f_m_aa_touristhigh_mixed_mixed_high_00" },
            { model = "0x99639DB7E96597F0", name = "a_f_x_aa_daywearcountryclubelegant_mixed_mixed_high_00" },
            { model = "0x33306C8F7A86F8F4", name = "a_f_x_aa_daywearcountryclubcasual_mixed_mixed_high_00" },
            { model = "0x7059B405E39238C3", name = "a_m_m_aa_bigshot_nightlife_mixed_high_00", men = true },
            { model = "0x32EDCFD0174003E8", name = "a_m_m_aa_bigshot_beachpop_mixed_high_00", men = true },
            { model = "0x37E46824DE0001A9", name = "a_m_m_aa_corporate_formal_mixed_high_00", men = true },
            { model = "0x65A0119E29FDFD3D", name = "a_m_y_aa_touristglamrefined_mixed_mixed_mid_00", men = true },
            { model = "0xE3A0F6A3A5986648", name = "a_m_y_aa_hypebeast_casual_mixed_high_00", men = true },
            { model = "0xC0234446BB032630", name = "a_m_x_aa_daywearcountryclubelegant_mixed_mixed_high_00", men = true },
            { model = "0xFD8BE3600D59CC8B", name = "a_m_m_aa_touristhigh_mixed_mixed_high_00", men = true },
            { model = "0xA5899E852304550D", name = "a_m_y_aa_touristeuro_nightlife_mixed_mid_00", men = true },
        } },
    },
    -- hooker_areas: named circles on the map { name, x, y, r (m), level = "cheap" | "street" | "upscale" | "none" }: the level of
    -- the hookers made round a player inside one (the smallest circle he is in; "none": no dynamic hookers there). The game has
    -- no zone native we can rely on (VISE's notes: the old ZONE:: natives are gone, the districts load from the game's files),
    -- so the places are ours: in the game stand where an area should be and type `script street here <level> [radius]`: the log
    -- gives the line to paste below (radius 120 m unless given). Outside every circle: the `street` level, one hooker at a
    -- time and only now and then. A street spot's hookers (street_spots) take the level of the circle the spot is in.
    -- The six spots' circles keep today's behaviour (the middle level); the three clubs' doors are left at it too: nothing in
    -- the data says the clubs' streets are upscale.
    hooker_areas = {
        { name = "Jack of Hearts", x = -676.6, y = 1231.9, r = 120, level = "street" },
        { name = "Delights", x = -6361.2, y = 3588.4, r = 120, level = "street" },
        { name = "NINE1NINE", x = -669.5, y = 472.7, r = 120, level = "street" },
        { name = "Alpha Gas Station", x = -5281.3, y = 3579.3, r = 120, level = "street" },
        { name = "Rosita's Cuban Cafe", x = -1291.5, y = 402.7, r = 120, level = "street" },
        { name = "Xero Gas Station", x = -708.5, y = 1150.1, r = 120, level = "street" },
        -- Hooker areas, first table (the lead, 2026-12-16), by the owner's rule: "anything with garbage cans around houses or garbage on
        -- ground in high density or trailers should have low income. Where the sky scrapers are should have high income. Then vary
        -- throughout city others. Avoid suburbs. Gas stations and other locations ... mixed or random."
        -- Classes are from the NAMES of places in VISE's world POI catalogue and Kerosene's locations list (pawn / payday / liquor / motel /
        -- trailer / junkyard clusters = cheap; towers and condos = upscale; suburbs = none). Seen in the game: the Port Gellhorn trailer and
        -- the Rockridge strip look poor; the rest is unverified by eye. The six spots' own circles (r 120, street) stay and win inside these.
        { name = "Port Gellhorn town", x = -6400.0, y = 3500.0, r = 600, level = "cheap" },
        { name = "Port Gellhorn trailer park", x = -6800.0, y = 3947.0, r = 300, level = "cheap" },
        { name = "Kingfishers trailer", x = -3494.0, y = -4514.0, r = 250, level = "cheap" },
        { name = "La Perle (Donnie's trailer, pawn, liquor)", x = -680.0, y = 1790.0, r = 330, level = "cheap" },
        { name = "Buddy's Auto Scrap", x = -2502.0, y = 607.0, r = 200, level = "cheap" },
        { name = "Hamlet south (junkyard, pawn)", x = -2520.0, y = -3450.0, r = 400, level = "cheap" },
        { name = "Rockridge (payday, pawn, liquor)", x = -1170.0, y = 1000.0, r = 450, level = "cheap" },
        { name = "Little Cuba (payday, pawn)", x = -1240.0, y = 400.0, r = 350, level = "cheap" },
        { name = "Southside (payday, pawn, liquor)", x = -1760.0, y = -2120.0, r = 400, level = "cheap" },
        { name = "Crosstown (pawn, liquor)", x = -720.0, y = 950.0, r = 380, level = "cheap" },
        { name = "Salton south (pawn, liquor)", x = -1400.0, y = -520.0, r = 300, level = "cheap" },
        { name = "Ambrosia (liquor, motel)", x = -3000.0, y = 4350.0, r = 500, level = "cheap" },
        { name = "Manatee Motel", x = -3028.0, y = -4114.0, r = 200, level = "cheap" },
        { name = "Starlet Motel", x = -5346.0, y = 3466.0, r = 200, level = "cheap" },
        { name = "Watson Bay motels", x = -5000.0, y = -3300.0, r = 400, level = "cheap" },
        { name = "Downtown towers", x = -560.0, y = 50.0, r = 550, level = "upscale" },
        { name = "Downtown south condos", x = -650.0, y = -650.0, r = 350, level = "upscale" },
        { name = "Downtown east", x = 36.0, y = 135.0, r = 300, level = "upscale" },
        { name = "High Tower", x = -10.0, y = -930.0, r = 300, level = "upscale" },
        { name = "South Shore towers", x = -700.0, y = -1380.0, r = 300, level = "upscale" },
        { name = "Peacock Bay condos", x = -1250.0, y = -2060.0, r = 250, level = "upscale" },
        { name = "Gemini Tower", x = -310.0, y = 925.0, r = 200, level = "upscale" },
        { name = "Decor District (Infinity Tower)", x = -300.0, y = 2215.0, r = 350, level = "upscale" },
        { name = "Alpha Tower", x = 12.0, y = 2336.0, r = 200, level = "upscale" },
        { name = "Ocean Beach strip", x = 1930.0, y = 650.0, r = 500, level = "upscale" },
        { name = "Ocean Beach south towers", x = 1800.0, y = -230.0, r = 250, level = "upscale" },
        { name = "Ocean Beach north (Seville Tower)", x = 1800.0, y = 1680.0, r = 250, level = "upscale" },
        { name = "Vice Beach north condos", x = 1650.0, y = 2300.0, r = 400, level = "upscale" },
        { name = "Waning Sands", x = -181.0, y = 4024.0, r = 400, level = "upscale" },
        { name = "Vespucci Mansion", x = 489.0, y = 1212.0, r = 200, level = "upscale" },
        { name = "Emerald Springs (suburb)", x = -3371.0, y = 2798.0, r = 700, level = "none" },
        { name = "Vice-Dale west (suburb)", x = -4418.0, y = 229.0, r = 900, level = "none" },
        { name = "Kelly south (suburb)", x = -5308.0, y = 1098.0, r = 700, level = "none" },
        { name = "Capri (suburb)", x = -6843.0, y = 368.0, r = 900, level = "none" },
    },
    street_spots = {
        { name = "Jack of Hearts", spot = doors["Jack of Hearts"] },
        { name = "Delights", spot = doors["Delights"] },
        { name = "NINE1NINE", spot = doors["NINE1NINE"] },
        { name = "Alpha Gas Station", spot = { -5281.3, 3579.3, 65.3 } },
        { name = "Rosita's Cuban Cafe", spot = { -1291.5, 402.7, 5.1 } },
        { name = "Xero Gas Station", spot = { -708.5, 1150.1, 3.2 } },
    },
}
