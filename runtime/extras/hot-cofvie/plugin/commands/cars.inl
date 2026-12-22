// Commands (cmd.txt and the scripts' bridge): car scenes (core_cars.inl). Each one registered with HC_COMMAND (core_engine.inl):
// a new command of this module goes here, nothing else to edit; `help` lists them all.

// seat: moved from RunCommand (core_commands.inl) as it was
void Cmd_seat([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    // seat: whether the player sits, and where the floor in front of him is (hotcoffee pick seat reads the same)
    const SeatRead s = ReadSeat();
    Log("seat: %s%s", SeatText(s).c_str(), SeatPlaceText(s).c_str());   // the place: Order 22's double
}
HC_COMMAND("seat", "seat: whether the player sits, and where the floor in front of him is (hotcoffee pick seat reads the same)", Cmd_seat)

// carseats: moved from RunCommand (core_commands.inl) as it was
void Cmd_carseats([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    CarSeatsCommand(arg);            // carseats [<lo> <hi>] (core_cars.inl, Order 19 research)
}
HC_COMMAND("carseats", "carseats [<lo> <hi>] (core_cars.inl, Order 19 research)", Cmd_carseats)

// carenter | carleave: moved from RunCommand (core_commands.inl) as it was
void Cmd_carenter([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    CarEnterLeaveCommand(c, arg);    // carenter player|<lo> <hi> <seat> | carleave player|<lo> <hi>
}
HC_COMMAND("carenter", "carenter player|<lo> <hi> <seat> | carleave player|<lo> <hi>", Cmd_carenter)
HC_COMMAND("carleave", "", Cmd_carenter)

// carroof: moved from RunCommand (core_commands.inl) as it was
void Cmd_carroof([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    CarRoofCommand(arg);             // carroof down|up|state: a convertible's roof (tests' pictures)
}
HC_COMMAND("carroof", "carroof down|up|state: a convertible's roof (tests' pictures)", Cmd_carroof)

// carpair: moved from RunCommand (core_commands.inl) as it was
void Cmd_carpair([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    CarPairCommand();                // carpair: a car scene could start now (core_cars.inl, Order 26; a quiet ask)
}
HC_COMMAND("carpair", "carpair: a car scene could start now (core_cars.inl, Order 26; a quiet ask)", Cmd_carpair)

// carnear: moved from RunCommand (core_commands.inl) as it was
void Cmd_carnear([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    CarNearCommand(arg);             // carnear [<m>]: the nearest vehicle (core_cars.inl, Order 25 2c; a quiet ask)
}
HC_COMMAND("carnear", "carnear [<m>]: the nearest vehicle (core_cars.inl, Order 25 2c; a quiet ask)", Cmd_carnear)

// ride: moved from RunCommand (core_commands.inl) as it was
void Cmd_ride([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    RideCommand(arg);                // ride <lo> <hi> in|out (core_cars.inl, Order 25 2b: riding along)
}
HC_COMMAND("ride", "ride <lo> <hi> in|out (core_cars.inl, Order 25 2b: riding along)", Cmd_ride)

// carscene: moved from RunCommand (core_commands.inl) as it was
void Cmd_carscene([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    CarSceneCommand(arg);            // carscene <name> | stop | cam 1|2|0 (core_cars.inl, Order 25 test)
}
HC_COMMAND("carscene", "carscene <name> | stop | cam 1|2|0 (core_cars.inl, Order 25 test)", Cmd_carscene)

// carclip: moved from RunCommand (core_commands.inl) as it was
void Cmd_carclip([[maybe_unused]] std::string c, [[maybe_unused]] std::string arg, [[maybe_unused]] std::string line) {
    CarClipCommand(arg);             // carclip player|<lo> <hi>
}
HC_COMMAND("carclip", "carclip player|<lo> <hi>", Cmd_carclip)
