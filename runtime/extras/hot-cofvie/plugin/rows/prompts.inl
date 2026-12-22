// The Hot coffee page's option rows and its Dev page's rows: the game's own prompts. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsOptions, 800, "Prompts", [](hcv::ui::Page& page) {
    // (Order 64) the scene's rows and the scripts' prompt line as the game's own prompts (core_nprompt.inl) or the mod's
    // drawing; saved as `gameprompts` (core_frame.inl), the same switch as `nprompt on|off`
    static int promptsAt = 0;
    promptsAt = nprompt::g_on ? 0 : 1;
    static const std::vector<std::string> kPromptKinds{"The game's own", "The mod's"};
    page.Choice("Prompts", &promptsAt, kPromptKinds, [] {
            nprompt::g_on = promptsAt == 0;
            if (!nprompt::g_on) nprompt::g_scene.Clear(), nprompt::g_line.Clear();
        })
        .Hint("The game's own: a scene's buttons and the Hot coffee, Pay and Tip lines drawn by the game with its key or "
              "button art (the mod's rows where it cannot). The mod's: its own rows, as before. The game's own by default");
})
