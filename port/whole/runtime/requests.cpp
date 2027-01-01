// Fork mod (01.01.2027, the fork owner's plan, docs/fork-ideas.md "Merchant requests"): the merchant's requests.
// Step 1, the pilot's detection only: "all the crows of a room with a single grenade" (chapter 1-3, the crows by
// the church's key). No reward and no save yet: the log tells each step, the app shows a notice when it is done
// (command 66). Started with the game (aim_options.cpp, as the dodge's watch).
#include "types.h"
#include "global.h"
#include "item.h"
#include "em.h"
#include "em_sub.h"
#include "player.h"

#include <atomic>

extern "C" void re4_log(const char* fmt, ...);
extern "C" void re4_add_frame_hook(void (*hook)(unsigned));  // runtime/pad.cpp

namespace {

const u16 kCrow = 0x23;            // em23, the crow
const int kMinCrows = 5;           // a room of the pilot: at least this many crows at once
bool isGrenade(u16 id) { return id == 0x01 || id == 0x02 || id == 0x0E; }  // hand, incendiary, flash

std::atomic<bool> gStarted{false};
std::atomic<int> gNotice{0};       // 1: the pilot done (the app reads and clears it)
int gRoom = -1;
int gMost;                         // the most crows alive seen in the room
int gThrows;                       // grenades thrown in the room
int gDeadBefore;                   // crows dead before the first throw
int gAlivePrev;
bool gDone;                        // done once in this game run
bool gFailed;                      // this visit can no longer do it
int gR2Prev;

int crowsAlive()
{
    int n = 0;
    for (u32 i = 0; i < EmMgr.getArrayNum(); i++) {
        cEm* e = EmMgr.fastAt(i);
        if (e && e->isAlive() && e->id == kCrow && e->hp > 0) n++;
    }
    return n;
}

void hook(unsigned)
{
    cPlayer* pl = pPL;
    if (!pG || !pl) return;
    const int room = (int) pG->room_id;
    const int alive = crowsAlive();
    if (room != gRoom) {
        gRoom = room;
        gMost = alive;
        gThrows = 0;
        gDeadBefore = 0;
        gFailed = false;
        gAlivePrev = alive;
        gR2Prev = pl->r_no_2;
        if (alive) re4_log("requests: room %03x, chapters ended %d, %d crows", room, (int) pG->chapter, alive);
        return;
    }
    if (alive > gMost && gThrows == 0) gMost = alive;  // crows coming in before the throw
    // a throw: the grenade routine's fire state (r_no_2 2) begun with a grenade in hand
    const u16 wep = ItemMgr.weaponId();
    if (pl->r_no_0 == 0 && pl->r_no_2 == 2 && gR2Prev != 2 && isGrenade(wep)) {
        gThrows++;
        re4_log("requests: room %03x, grenade 0x%02x thrown (%d), %d of %d crows alive", room, (unsigned) wep,
                gThrows, alive, gMost);
        if (gThrows > 1 && alive > 0 && gMost >= kMinCrows && !gFailed) {
            gFailed = true;
            re4_log("requests: the crows: a second grenade, not this time");
        }
    }
    gR2Prev = pl->r_no_2;
    if (alive < gAlivePrev) {
        if (gThrows == 0) gDeadBefore += gAlivePrev - alive;
        re4_log("requests: room %03x, a crow down: %d of %d alive (grenades %d)", room, alive, gMost, gThrows);
        if (gThrows == 0 && gMost >= kMinCrows && !gFailed) {
            gFailed = true;
            re4_log("requests: the crows: one fell before the grenade, not this time");
        }
    }
    gAlivePrev = alive;
    if (!gDone && !gFailed && gMost >= kMinCrows && alive == 0 && gThrows == 1) {
        gDone = true;
        gNotice.store(1);
        re4_log("requests: the crows DONE: %d crows with one grenade, room %03x, chapters ended %d", gMost, room,
                (int) pG->chapter);
    }
}

}  // namespace

// aim_options.cpp: with the game's start
extern "C" void re4_requests_start()
{
    if (!gStarted.exchange(true)) re4_add_frame_hook(hook);
}

// core_api.cpp: 66 the notice (1 the crows done), read once
extern "C" int re4_requests_command(int what)
{
    if (what == 66) return gNotice.exchange(0);
    return -1;
}
