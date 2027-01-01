// Fork mod (01.01.2027, wish of the fork's owner, an idea from the remake): "Drops stay". With it on, an item an
// enemy or a crate drops no longer vanishes after its 61 half-seconds (patch 0292, game/sce_at.cpp): it lies until
// Leon takes it or leaves the room, as before. Off by default; the app sends 0x18C000 + on (CoreActivity.DROPS_STAY).
// Not a cheat: no records stay as they are (the fork owner's rule: only the cheats set no records).
#include <atomic>

extern "C" void re4_log(const char* fmt, ...);

namespace {
std::atomic<bool> gOn{false};
}

// game/sce_at.cpp (patch 0292): the game's thread, each item dropped
extern "C" int re4_drops_stay(void) { return gOn.load(std::memory_order_relaxed) ? 1 : 0; }

// core_api.cpp: 0x18C000 + on, any thread; 59 asks whether it is on (-1 for another number)
extern "C" int re4_drops_stay_command(int what)
{
    if (what == 0x18C000 || what == 0x18C001) {
        const bool on = what == 0x18C001;
        if (gOn.exchange(on) != on) re4_log("drops stay: %s", on ? "on" : "off");
        return 1;
    }
    return -1;
}
