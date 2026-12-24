// (fork mod, 23.12.2026, wish of the fork's owner: Leon's melee whenever he wants, as a PC mod does) The cheat
// "Kick anytime": with it on, patch 0287 (em10/em10.cpp cEm10::move) offers the game's own melee prompt on a Ganado
// in its normal routine, as the stagger routines do (facing the player the kick; from the side or behind the suplex
// or the kneeling kick). The kick, its damage and the Ganado's reaction are the game's. A cheat: the run it is on in
// sets no records (runtime/speedrun.cpp, as a changed speed), the app marks the panel "KICKS".
// Cheat command 58 asks it (1 on), 0x18A000 + on sets it (the app's switch, CoreActivity GAME_PREFS KICK_ANYTIME).

#include <atomic>

extern "C" void re4_log(const char* fmt, ...);

namespace {
std::atomic<bool> gOn{false};
}

extern "C" int re4_kick_anytime(void)
{
    return gOn.load(std::memory_order_relaxed) ? 1 : 0;
}

extern "C" int re4_kick_anytime_command(int what)
{
    if (what == 0x18A000 || what == 0x18A001) {
        const bool on = what & 1;
        if (gOn.exchange(on) != on) re4_log("kick anytime: %s", on ? "on" : "off");
        return 1;
    }
    return what == 58 ? re4_kick_anytime() : -1;
}
