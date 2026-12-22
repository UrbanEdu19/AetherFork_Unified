// Commands (cmd.txt and the scripts' bridge): scenes against a wall (core_wall.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// wallfind: the search a wall scene makes at its start, run at once and only logged (nothing is moved or started)
void Cmd_wallfind([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    if (HcActive()) { Log("wallfind: not now (a scene plays)"); return; }
    wall::Search s;
    if (!wall::Begin(s)) { Log("wallfind: no player"); return; }
    s.Step(1000);
    wall::LogTrace("wallfind", s);
    if (s.found) {
        Log("wallfind: the wall: %.2f m away at %.2f %.2f %.2f, outward normal %.2f %.2f; a wall scene would put its origin at %.2f %.2f %.2f, "
            "heading %.0f (nothing was moved or started)", s.dist, s.hit.x, s.hit.y, s.hit.z, s.normal.x, s.normal.y, s.origin.x, s.origin.y, s.origin.z,
            s.heading);
    } else {
        Log("wallfind: no wall (%s): a wall scene would be refused with \"%s\" (nothing was moved or started)", s.why.c_str(), kWallRefused);
    }
}
HC_COMMAND("wallfind", "wallfind: research, read only: the 12 probes a wall scene makes round the player (distance, hit, the game's normal), the wall it would choose and the origin and heading it would set; changes nothing", Cmd_wallfind)
