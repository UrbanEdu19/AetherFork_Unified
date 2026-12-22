// The Hot coffee page's option rows and its Dev page's rows: the cuddle. Each registered with HC_PAGE_ROW (core_engine.inl)
// with its place (the sort key: today's rows 100, 200, ...; a new row takes a key between two), so a feature adds
// its row here, nothing else to edit. Included right before HcMenu (core_hotcoffee.inl): the rows see what it saw.

HC_PAGE_ROW(kHcRowsDev, 200, "Force cuddle", [](hcv::ui::Page& dev) {
    dev.Toggle("Force cuddle", &g_hcCuddle)
        .Hint("A scene on the bed ends in a cuddle that holds your partner there (she does not wander off). Move or Backspace to get up");
})

HC_PAGE_ROW(kHcRowsDev, 300, "Cuddle now", [](hcv::ui::Page& dev) {
    dev.Button("Cuddle now", [] { CuddleStart(); })
        .Hint("The two of you lie together on the nearest bed (the other story character only). Move or Backspace to get up");
})
