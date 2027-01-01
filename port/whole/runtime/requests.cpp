// Fork mod (01.01.2027, the fork owner's plan, docs/fork-ideas.md "Merchant requests"): the merchant's requests.
// The pilot: "all the crows of a room with a single grenade" (chapter 1-3, room 109, 15 crows by the church's key),
// 5,000 pesetas the merchant pays when the shop next opens (patch 0294). The state lies in the save (below). And: the log tells each step, the app shows a notice when it is done
// (command 66). Started with the game (aim_options.cpp, as the dodge's watch).
#include "types.h"
#include "global.h"
#include "item.h"
#include "em.h"
#include "em_sub.h"
#include "player.h"

#include <atomic>
#include <string.h>

extern "C" void re4_log(const char* fmt, ...);
extern "C" void re4_add_frame_hook(void (*hook)(unsigned));  // runtime/pad.cpp

namespace {

const u16 kCrow = 0x23;            // em23, the crow
// (01.01.2027, the first test: room 109 of chapter 1-3 held 15 crows, the others 3) a room of the pilot: 10 or more
const int kMinCrows = 10;

std::atomic<bool> gStarted{false};
// (01.01.2027) the app menu's switch "Merchant's requests" (CoreActivity.REQUESTS_ON, off by default): off, nothing is
// counted and nothing paid; the state in the save stays as it is
std::atomic<bool> gOn{false};
std::atomic<int> gNotice{0};       // 1: the pilot done, 2: paid at the merchant (the app reads and clears it)
// (01.01.2027, step 2: the fork owner's 5,000 for the crows) a reward waits for the merchant
const u32 kCrowsReward = 5000;
// (01.01.2027, the fork owner's ok) the requests' state in the save itself: GLOBAL_WK pad_835C lies in the block the
// save keeps (0x4F80..0x8678, cGameSave::load) and no code of the game uses it (save_layout.inc: bytes, no swap);
// so it goes with each save, the practice point's copy and a new game's clear. Bytes only: 'R' 'Q', version 1,
// then one byte a request: 0 open, 1 done and owed, 2 paid. An older save's zeros: no request done.
enum { kCrows = 0 };
u8* state()
{
    u8* b = pG->pad_835C;
    if (b[0] != 'R' || b[1] != 'Q' || b[2] != 1) {
        memset(b, 0, 16);
        b[0] = 'R';
        b[1] = 'Q';
        b[2] = 1;
    }
    return b + 3;
}
int gRoom = -1;
int gMost;                         // the most crows alive seen in the room
int gThrows;                       // grenades thrown in the room
bool gFailed;                      // this visit can no longer do it
int gGrenades = -1;                // grenades in the case the frame before (a drop in the count is a throw)
enum { kSlots = 256 };
bool gWasAlive[kSlots];            // each enemy slot: a crow alive the frame before
int gKills;                        // crows killed in the room (hp down to 0, not the ones that leave)

// the crows alive now; a crow alive the frame before whose hp is down to 0 is a kill (one that only leaves the
// list, as the crows that fly off or wait out of sight, is none: the first test saw 3 turn to 0 and then 15)
int crowsAlive(int* killed)
{
    int n = 0;
    *killed = 0;
    const u32 num = EmMgr.getArrayNum() < (u32) kSlots ? EmMgr.getArrayNum() : (u32) kSlots;
    for (u32 i = 0; i < num; i++) {
        cEm* e = EmMgr.fastAt(i);
        const bool crow = e && e->isAlive() && e->id == kCrow;
        const bool alive = crow && e->hp > 0;
        if (gWasAlive[i] && crow && e->hp <= 0) (*killed)++;
        gWasAlive[i] = alive;
        if (alive) n++;
    }
    return n;
}

// (01.01.2027, the first test: the fire state counted 9 throws in a room) the grenades in the case, a throw
// being one less; one more (taken, or the flash a crow gives back) is none
int grenades()
{
    return (int) ItemMgr.bulletNum((ITEM_ID) 0x01) + (int) ItemMgr.bulletNum((ITEM_ID) 0x02) +
           (int) ItemMgr.bulletNum((ITEM_ID) 0x0E);
}

void hook(unsigned)
{
    cPlayer* pl = pPL;
    if (!pG || !pl || !gOn.load()) return;
    // (01.01.2027) the deadline: the crows' request is lost once chapter 1-3 is over (chapters ended past 2)
    if (state()[kCrows] == 0 && pG->chapter > 2) {
        state()[kCrows] = 3;
        re4_log("requests: the crows expired (chapters ended %d)", (int) pG->chapter);
    }
    const int room = (int) pG->room_id;
    int killed = 0;
    const int alive = crowsAlive(&killed);
    const int g = grenades();
    if (room != gRoom) {
        gRoom = room;
        gMost = alive;
        gThrows = 0;
        gKills = 0;
        gFailed = false;
        gGrenades = g;
        if (alive) re4_log("requests: room %03x, chapters ended %d, %d crows", room, (int) pG->chapter, alive);
        return;
    }
    if (alive + gKills > gMost) gMost = alive + gKills;  // crows coming in
    if (g < gGrenades) {
        gThrows += gGrenades - g;
        re4_log("requests: room %03x, a grenade thrown (%d in the room, 0x%02x in hand), %d crows alive of %d", room,
                gThrows, (unsigned) ItemMgr.weaponId(), alive, gMost);
        if (gThrows > 1 && alive > 0 && gMost >= kMinCrows && !gFailed) {
            gFailed = true;
            re4_log("requests: the crows: a second grenade, not this time");
        }
    }
    gGrenades = g;
    if (killed) {
        gKills += killed;
        re4_log("requests: room %03x, %d crow(s) killed: %d of %d, %d alive (grenades %d)", room, killed, gKills,
                gMost, alive, gThrows);
        if (gThrows == 0 && gMost >= kMinCrows && !gFailed) {
            gFailed = true;
            re4_log("requests: the crows: one fell before the grenade, not this time");
        }
    }
    if (state()[kCrows] == 0 && !gFailed && gMost >= kMinCrows && alive == 0 && gKills >= gMost && gThrows == 1) {
        state()[kCrows] = 1;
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

// Sscrn/ss_shop.cpp (patch 0294): the shop opens, the game's thread: the merchant pays what he owes
extern "C" void re4_requests_shop_open(void)
{
    if (!pG || !gOn.load() || state()[kCrows] != 1) return;
    pG->peseta += kCrowsReward;
    state()[kCrows] = 2;
    re4_log("requests: the merchant pays %u pesetas for the crows (now %u)", (unsigned) kCrowsReward,
            (unsigned) pG->peseta);
    gNotice.store(2);
}

// core_api.cpp: 66 the notice (1 the crows done, 2 paid), read once; 67 the crows' state (0 open, 1 owed, 2 paid,
// 3 expired; -1 without a game); 0x18E000 + on the app menu's switch
extern "C" int re4_requests_command(int what)
{
    if (what == 66) return gNotice.exchange(0);
    if (what == 67) return pG && pPL ? (int) state()[kCrows] : -1;
    if (what == 0x18E000 || what == 0x18E001) {
        const bool on = what == 0x18E001;
        if (gOn.exchange(on) != on) re4_log("requests: %s (the app's menu)", on ? "on" : "off");
        return 1;
    }
    return -1;
}
