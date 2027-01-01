// Fork mod (01.01.2027, wish of the fork's owner, "Reserva", as a PS2 mod did): "Reserve". With it on, the attache
// case's spare board (6 x 12 cells) keeps what is left on it when the case closes (patch 0293, Sscrn/ss_pzzl.cpp):
// no question, nothing discarded; the board of each item is saved already. Off by default; the app sends
// 0x18D000 + on (CoreActivity.CASE_RESERVE). Not a cheat (the fork owner's rule: inventory is no difficulty).
#include <atomic>

extern "C" void re4_log(const char* fmt, ...);

namespace {
std::atomic<bool> gOn{false};
}

// Sscrn/ss_pzzl.cpp (patch 0293): the game's thread, the case screen
extern "C" int re4_case_reserve(void) { return gOn.load(std::memory_order_relaxed) ? 1 : 0; }

// core_api.cpp: 0x18D000 + on, any thread; 59 asks whether it is on (-1 for another number)
extern "C" int re4_case_reserve_command(int what)
{
    if (what == 0x18D000 || what == 0x18D001) {
        const bool on = what == 0x18D001;
        if (gOn.exchange(on) != on) re4_log("case reserve: %s", on ? "on" : "off");
        return 1;
    }
    return -1;
}
