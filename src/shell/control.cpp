// Tests steer the game through a port of this computer (only with --control-port): one line of JSON for each question, one for the answer. tools/gamerun.py asks.
// Also save states for tests: all of the game's memory in one file, taken and put back between two steps of the game.
#include "shell.h"
#include "../native/native.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>

namespace shell {
namespace {
Pad held; int for_refreshes = -1; uint32_t refreshes = 0;       // for_refreshes: then everything is let go
std::string wanted_op, last_op; int wanted_slot = 0; bool last_ok = false;

std::string text(const std::string& q, const char* key) {      // the value of a key, without its quotes
    const std::string k = std::string("\"") + key + "\":"; size_t a = q.find(k); if (a == q.npos) return {}; a += k.size(); while (a < q.size() && q[a] == ' ') ++a;
    if (a < q.size() && q[a] == '"') { std::string v; for (++a; a < q.size() && q[a] != '"'; ++a) { if (q[a] == '\\' && a + 1 < q.size()) ++a; v += q[a]; } return "$" + v; }      // $: it had quotes
    size_t b = a; while (b < q.size() && q[b] != ',' && q[b] != '}') ++b; return q.substr(a, b - a);
}
bool has(const std::string& q, const char* key) { return !text(q, key).empty(); }
uint32_t number(const std::string& q, const char* key, uint32_t otherwise = 0) {       // in quotes: hexadecimal
    const std::string v = text(q, key); if (v.empty()) return otherwise; if (v == "true") return 1; if (v == "false") return 0;
    return v[0] == '$' ? uint32_t(std::strtoul(v.c_str() + 1, nullptr, 16)) : uint32_t(std::strtoll(v.c_str(), nullptr, 10));
}
std::string hex(const uint8_t* p, size_t n) { std::string s; char b[3]; for (size_t i = 0; i < n; ++i) { std::snprintf(b, sizeof b, "%02x", p[i]); s += b; } return s; }

std::string state_file(int slot) { return options.cards + "/state" + std::to_string(slot) + ".atst"; }
struct Part { void* p; size_t n; };
std::vector<Part> parts() { return {{memory, MemoryBytes}, {fast_memory, FastBytes}, {registers.gte_data, sizeof registers.gte_data}, {registers.gte_ctrl, sizeof registers.gte_ctrl}, {pictures, 0x100000}}; }
bool keep(int slot) {
    std::FILE* f = std::fopen(state_file(slot).c_str(), "wb"); if (!f) return false; bool ok = std::fwrite("ATST0001", 8, 1, f) == 1; for (const Part& p : parts()) ok &= std::fwrite(p.p, p.n, 1, f) == 1; const int next = atl::test_step + 1; std::fwrite(&next, 4, 1, f); return std::fclose(f) == 0 && ok;
}
bool bring_back(int slot) {
    std::FILE* f = std::fopen(state_file(slot).c_str(), "rb"); if (!f) return false; char head[8]; size_t all = 0; for (const Part& p : parts()) all += p.n;
    std::vector<uint8_t> b(all); const bool ok = std::fread(head, 8, 1, f) == 1 && !std::memcmp(head, "ATST0001", 8) && std::fread(b.data(), b.size(), 1, f) == 1 && std::fread(&atl::test_from, 4, 1, f) == 1; std::fclose(f); if (!ok) return false;
    const uint8_t* from = b.data(); for (const Part& p : parts()) { std::memcpy(p.p, from, p.n); from += p.n; }
    restart_clock(); atl::state_loaded(); return true;
}

std::string answer(const std::string& q) {
    const std::string cmd = text(q, "cmd"); char b[128];
    if (cmd == "$frame") { std::snprintf(b, sizeof b, "{\"ok\":true,\"frame\":%u}", refreshes); return b; }
    if (cmd == "$press" || cmd == "$set_input") {
        held = Pad(); if (has(q, "buttons")) held.buttons = uint16_t(number(q, "buttons")); if (has(q, "connected")) held.there = number(q, "connected") != 0;
        const char* const axes[4] = {"lx", "ly", "rx", "ry"}; for (int i = 0; i < 4; ++i) held.stick[i] = uint8_t(number(q, axes[i], 128)); for_refreshes = cmd == "$press" ? int(number(q, "frames", 4)) : -1; return "{\"ok\":true}";
    }
    if (cmd == "$clear_input") { held = Pad(); for_refreshes = -1; return "{\"ok\":true}"; }
    const uint32_t a = number(q, "addr") & 0x1fffffff;
    if (cmd == "$read_ram") { const uint32_t n = number(q, "len", 4); if (a > MemoryBytes || n > MemoryBytes - a) return "{\"ok\":false}"; return "{\"ok\":true,\"hex\":\"" + hex(memory + a, n) + "\"}"; }
    if (cmd == "$write_bulk") {
        const std::string h = text(q, "hex"); if (h.empty() || a > MemoryBytes || h.size() / 2 > MemoryBytes - a) return "{\"ok\":false}";
        for (size_t i = 1; i + 1 < h.size(); i += 2) memory[a + i / 2] = uint8_t(std::strtoul(h.substr(i, 2).c_str(), nullptr, 16)); return "{\"ok\":true}";
    }
    if (cmd == "$vram_peek") {
        const uint32_t x = number(q, "x"), y = number(q, "y"), w = number(q, "w"), h = number(q, "h"); if (x + w > 1024 || y + h > 512) return "{\"ok\":false}";
        std::string s; for (uint32_t j = 0; j < h; ++j) for (uint32_t i = 0; i < w; ++i) { std::snprintf(b, sizeof b, "%04x", pictures[(y + j) * 1024 + x + i]); s += b; } return "{\"ok\":true,\"hex\":\"" + s + "\"}";
    }
    if (cmd == "$savestate") { wanted_op = text(q, "op").substr(1); wanted_slot = int(number(q, "slot")); last_op.clear(); return "{\"ok\":true}"; }
    if (cmd == "$savestate_status") return "{\"ok\":true,\"last_ok\":" + std::string(last_ok ? "true" : "false") + ",\"last_op\":\"" + last_op + "\"}";
    if (cmd == "$turbo") { in_a_hurry = number(q, "enabled") != 0; return "{\"ok\":true}"; }
    if (cmd == "$quit") return "";
    return "{\"ok\":false,\"error\":\"unknown\"}";
}
}

void control() {                                        // at every refresh
    ++refreshes; if (for_refreshes >= 0 && for_refreshes-- == 0) held = Pad();
    static const SOCKET door = [] {
        WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w)) return INVALID_SOCKET; const SOCKET s = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(u_short(options.control_port)); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        u_long yes = 1; if (s == INVALID_SOCKET || bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) || listen(s, 8) || ioctlsocket(s, FIONBIO, &yes)) { std::fprintf(stderr, "[shell] the control port can't be opened\n"); return INVALID_SOCKET; } return s;
    }();
    if (door == INVALID_SOCKET) return;
    for (SOCKET s; (s = accept(door, nullptr, nullptr)) != INVALID_SOCKET;) {
        u_long no = 0; ioctlsocket(s, FIONBIO, &no); DWORD limit = 500; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&limit), sizeof limit);
        std::string q; char b[4096]; for (int n; q.find('\n') == q.npos && (n = recv(s, b, sizeof b, 0)) > 0;) q.append(b, size_t(n));
        const std::string to = q.find('\n') == q.npos ? "{\"ok\":false}" : answer(q), line = (to.empty() ? std::string("{\"ok\":true}") : to) + "\n";
        for (size_t at = 0; at < line.size();) { const int n = send(s, line.data() + at, int(line.size() - at), 0); if (n <= 0) break; at += size_t(n); }
        closesocket(s); if (to.empty()) leave();
    }
}
Pad test_pad() { return held; }
}

namespace atl {
void step_boundary() {                                  // between two steps nothing of the game is under way in our functions
    using namespace shell; if (wanted_op.empty()) return;
    last_ok = wanted_op == "save" ? keep(wanted_slot) : bring_back(wanted_slot); last_op = wanted_op; wanted_op.clear();
}
}
