// Part of hotcofvie_host.cpp (host_vise.inl): the bridge between the mod and VISE Luau scripts, on VISE's event bus
// (ABI 1.3, capability "events"; after the way Encrypted's pull request #8 subscribed and emitted, phone_partner_host.inl):
//   script -> mod: event "hotcofvie.cmd", a JSON string "<id>|<one cmd.txt command line>": the core runs the line on its
//                  tick through the same interpreter as cmd.txt, one a frame (queued here, at most 64 waiting);
//   mod -> script: event "hotcofvie.result", "<id>|<the lines the mod logged while it ran, joined with \n>" (4 KB at
//                  most); event "hotcofvie.script", the text of the core's `script <text>` command.
// The host and the core share these through the host's state store (the script fiber's, where VISE also delivers the
// events): "bridge_in" holds the next "<id>|<line>" for the core (taken and cleared by it), "bridge_out" its results
// and "bridge_script" its texts (each "\x1e"-separated, emitted and cleared here after the core's tick). Without the
// event bus the bridge is off and the log says so once.
vise_handle_t g_bridgeSub{};
std::deque<std::string> g_bridgeQueue;
bool g_bridgeOn = false;

// A JSON string value as UTF-8 (false when the payload is not one)
bool BridgeJsonString(vise_str_view_t v, std::string& out) {
    out.clear();
    if (!v.data || v.len < 2 || v.data[0] != '"' || v.data[v.len - 1] != '"') return false;
    for (std::size_t i = 1; i + 1 < v.len; ++i) {
        char c = v.data[i];
        if (c != '\\') { out += c; continue; }
        if (++i >= v.len - 1) return false;   // a backslash right before the closing quote
        switch (v.data[i]) {
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'u': {
            if (i + 4 >= v.len) return false;
            unsigned cp = 0;
            for (int k = 1; k <= 4; ++k) {
                const char h = v.data[i + k];
                cp = cp * 16 + (h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : 0);
            }
            i += 4;
            if (cp < 0x80) out += static_cast<char>(cp);
            else if (cp < 0x800) out += static_cast<char>(0xC0 | (cp >> 6)), out += static_cast<char>(0x80 | (cp & 0x3F));
            else out += static_cast<char>(0xE0 | (cp >> 12)), out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)),
                 out += static_cast<char>(0x80 | (cp & 0x3F));
            break;
        }
        default: return false;
        }
    }
    return true;
}

// `s` as a JSON string
std::string BridgeJsonQuote(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') out += '\\', out += static_cast<char>(c);
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) {
            char b[8];
            std::snprintf(b, sizeof b, "\\u%04X", c);
            out += b;
        } else out += static_cast<char>(c);
    }
    return out + "\"";
}

void VISE_CALL BridgeCmd(void*, vise_str_view_t, vise_str_view_t payload) {
    std::string line;
    if (!BridgeJsonString(payload, line) || line.empty()) {
        Log("bridge: a hotcofvie.cmd that is not a JSON string: left out");
        return;
    }
    if (g_bridgeQueue.size() >= 64) {
        Log("bridge: 64 commands are waiting: one left out");
        return;
    }
    g_bridgeQueue.push_back(std::move(line));
}

void BridgeSubscribe(const vise_host_api_v1* host) {
    std::int32_t events = 0;
    const char cap[] = "events";
    if (host->abi_minor < 3 || host->size < offsetof(vise_host_api_v1, emit_event) + sizeof(host->emit_event) ||
        !host->subscribe_event || !host->unsubscribe_event || !host->emit_event ||
        host->query_capability(host->ctx, vise_str_view_t{cap, sizeof cap - 1}, &events) != VISE_OK || !events) {
        Log("bridge: off: VISE has no event bus (ABI 1.3, \"events\"): scripts cannot reach the mod");
        return;
    }
    const char name[] = "hotcofvie.cmd";
    const vise_status_t st = host->subscribe_event(host->ctx, vise_str_view_t{name, sizeof name - 1}, &BridgeCmd, nullptr, &g_bridgeSub);
    if (st != VISE_OK) {
        Log("bridge: off: VISE would not subscribe hotcofvie.cmd (%d)", static_cast<int>(st));
        return;
    }
    g_bridgeOn = true;
    Log("bridge: on (scripts send hotcofvie.cmd, the mod answers hotcofvie.result and sends hotcofvie.script)");
}

void BridgeUnsubscribe(const vise_host_api_v1* host) {
    if (g_bridgeSub.id && host->unsubscribe_event) host->unsubscribe_event(host->ctx, g_bridgeSub);
    g_bridgeSub = {};
    g_bridgeOn = false;
}

// Before the core's tick: the next command for it, when it took the last one.
void BridgeBefore() {
    if (!g_bridgeOn || g_bridgeQueue.empty() || StateGet("bridge_in", nullptr, 0) > 0) return;
    const std::string& line = g_bridgeQueue.front();
    StateSet("bridge_in", line.data(), static_cast<int>(line.size()));
    g_bridgeQueue.pop_front();
}

// After the core's tick: its results and texts, each emitted as its event.
void BridgeAfter() {
    if (!g_bridgeOn) return;
    static const std::pair<const char*, const char*> kOut[] = {{"bridge_out", "hotcofvie.result"}, {"bridge_script", "hotcofvie.script"}};
    for (const auto& [key, event] : kOut) {
        const int n = StateGet(key, nullptr, 0);
        if (n <= 0) continue;
        std::string all(static_cast<std::size_t>(n), '\0');
        StateGet(key, all.data(), n);
        StateSet(key, nullptr, 0);
        for (std::size_t at = 0; at <= all.size();) {
            std::size_t end = all.find('\x1e', at);
            if (end == std::string::npos) end = all.size();
            const std::string payload = BridgeJsonQuote(all.substr(at, end - at));
            g_vise->emit_event(g_vise->ctx, vise_str_view_t{event, std::strlen(event)}, vise_str_view_t{payload.data(), payload.size()},
                               VISE_EVENT_EMIT_DEFERRED);
            at = end + 1;
        }
    }
}
