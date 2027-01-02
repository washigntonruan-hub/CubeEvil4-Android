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
#include "em10.h"
#include "block.h"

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
// the notices for the app, a bit each, read one at a time (66 returns the lowest as 1..7): 1 the crows done,
// 2 the crows paid, 3 Dr. Salvador done, 4 Dr. Salvador paid (the discount given), 5 the crows' request new,
// 6 Dr. Salvador's request new, 7 the discount used, 8 the dogs done, 9 the dogs paid, 10 the dogs' request new
std::atomic<int> gNotice{0};
void notice(int code) { gNotice.fetch_or(1 << (code - 1)); }
// (01.01.2027, step 2: the fork owner's 5,000 for the crows) a reward waits for the merchant
const u32 kCrowsReward = 5000;
// (01.01.2027, the fork owner's ok) the requests' state in the save itself: GLOBAL_WK pad_835C lies in the block the
// save keeps (0x4F80..0x8678, cGameSave::load) and no code of the game uses it (save_layout.inc: bytes, no swap);
// so it goes with each save, the practice point's copy and a new game's clear. Bytes only: 'R' 'Q', version 1,
// then one byte a request: 0 open, 1 done and owed, 2 paid. An older save's zeros: no request done.
// (01.01.2027, the second request) 1 Dr. Salvador (2 chainsaw Ganados from chapter 1-1 to the end of 1-3), 2 its
// count, 3 the case discount owed (1: 5,000 off the next attache case), 4 the requests announced (a bit each)
// (01.01.2027, the third) 5 the dogs (5 of the 7 enemy dogs, em22, of chapter 2), 6 their count
enum { kCrows = 0, kSalvador = 1, kSalvadorKills = 2, kCaseOff = 3, kAnnounced = 4, kDogs = 5, kDogKills = 6, kFish = 7, kCoupon = 8, kGarrador = 9, kTuneFree = 10, kBroken = 11, kExclusiveFree = 12, kSurvivor = 13,
    kSurvChapter = 14, kSurvDirty = 15, kBoom = 16,
    kBoomKills = 17 };
// (02.01.2027) the eighth request, a fine explosion: ten enemies whose last blow was an explosion, the whole game
// (the fork owner's wish: on Berserker 4/5 a grenade alone does not kill, so a shot first and the explosion to end
// it counts too). An explosion is a kill within five seconds of a grenade thrown (the case's grenades going down,
// as the crows count it) or a kill whose damage kind (cDmgInfo::m_Wep) is one of the radius explosions
// (PlWepHitCheck3 0x14/0x18/0x24/0x25, the mines 0x0E/0x1C); each kill's kind is logged to check it on the device.
// Crows, fish and Leon's dog are no enemies here. Paid at the next shop with 5,000 pesetas.
const int kBoomNeed = 10;
const u32 kBoomReward = 5000;
bool gBoomAlive[256];
int gBoomGren = -1, gBoomWindow = 0;
// (02.01.2027) the seventh request, the survivor: the first sub-chapter played from its start to its end without a
// heal (Leon's life rising, or Ashley's while hers stays the same most), any in the game (the fork owner's wish: as a
// remake request stays open to the end). kSurvChapter holds the watched sub-chapter + 1 (0 none: the first seen is
// joined midway and does not count), kSurvDirty 1 once healed in it. Paid at the next shop with 5,000 pesetas.
const u32 kSurvivorReward = 5000;
int gLastLife = -1, gLastAshley = -1, gLastAshleyMax = -1;
// (02.01.2027) the sixth request, the Broken Butterfly found: taken from the ground (patch 0298, not bought) in
// chapter 4-1 (chapters ended 10, where it lies; announced there, lost past it); paid at the next shop with the first
// exclusive tune-up free, on any weapon, kept to the end of the game (kExclusiveFree 1 while unused).
const int kBrokenButterfly = 0x29;
// (02.01.2027) the fifth request, the Garrador with the pistols only: kill a Garrador (EM1C "ClawMan": 0x1B type 10,
// 0x1C types 10 and 13) in chapter 3 (3-1 to 3-4, chapters ended 6..9) that took no damage but while a pistol was
// in hand (the weapons of the Handgun's ammunition: Handgun, Punisher, Red9, Blacktail, Matilda); the merchant pays
// with a free tune-up, the next ordinary one (kTuneFree 1 while unused; the exclusive is not ordinary).
// (02.01.2027) the fourth request, the big fish: sell a Black Bass (L) (0x97, em27 type 1) in chapter 2 (2-1 to
// 2-3); the merchant pays it with a coupon, 20 % off the next purchase (kCoupon 1 while unused). Announced with bit 8.
const int kBigFish = 0x97;
const int kCouponPercent = 20;
const int kDogsNeed = 5;
const u32 kDogsReward = 7000;
const int kSalvadorNeed = 2;
const int kCaseDiscount = 5000;
u8* state()
{
    u8* b = pG->pad_835C;
    if (b[0] != 'R' || b[1] != 'Q' || b[2] != 1) {
        memset(b, 0, 32);  // (02.01.2027) 29 state bytes; saves of before only ever wrote the first 13, the rest was 0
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
// (02.01.2027, the crash entering the village: its fault address 0x20008000600038, above 4 GB) a new stage's REL
// recreates the heaps before the room number changes; the enemy list's array is not yet the new one, and an entry
// read then points nowhere. Every enemy the game keeps lies below 4 GB (ARM64 way A): an entry above is none, and
// a list of more entries than it can hold is not read at all.
bool listReady()
{
    const u32 n = EmMgr.getArrayNum();
    if (n == 0 || n > 1024) return false;
    const unsigned long first = (unsigned long) EmMgr.fastAt(0), last = (unsigned long) EmMgr.fastAt(n - 1);
    return first && !(first >> 32) && !(last >> 32);
}
bool usable(cEm* e) { return e && !((unsigned long) e >> 32) && e->isAlive(); }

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
        const bool crow = usable(e) && e->id == kCrow;
        const bool alive = crow && e->hp > 0;
        if (gWasAlive[i] && crow && e->hp <= 0) (*killed)++;
        gWasAlive[i] = alive;
        if (alive) n++;
    }
    return n;
}

// (01.01.2027, the second request) the chainsaw Ganados (Dr. Salvador: an em10 Ganado, 0x10..0x17 or 0x20, with the
// weapon kind 4, as patch 0287 tells them), a kill when its hp falls to 0
bool gSawAlive[kSlots];
bool gDogAlive[kSlots];
// (01.01.2027) the enemy dogs (em22) of chapter 2 (chapters ended 3..5: 2-1 to 2-3), a kill when the hp falls to 0
bool gGarAlive[kSlots];
bool gGarDirty[kSlots];
int gGarHp[kSlots];
bool garrador(cEm* e)
{
    return (e->id == 0x1B && e->type == 10) || (e->id == 0x1C && (e->type == 10 || e->type == 13));
}
bool pistolInHand()
{
    const int w = (int) ItemMgr.weaponId();
    return w && WeaponId2BulletId((ITEM_ID) w, 0) == WeaponId2BulletId((ITEM_ID) 0x23, 0);
}
void garradors()
{
    const bool counting = state()[kGarrador] == 0 && pG->chapter >= 6 && pG->chapter <= 9;
    const u32 num = EmMgr.getArrayNum() < (u32) kSlots ? EmMgr.getArrayNum() : (u32) kSlots;
    for (u32 i = 0; i < num; i++) {
        cEm* e = EmMgr.fastAt(i);
        const bool gar = usable(e) && garrador(e);
        if (!gar) {
            gGarAlive[i] = false;
            continue;
        }
        if (!gGarAlive[i]) {  // first seen: clean, at its life
            gGarAlive[i] = e->hp > 0;
            gGarDirty[i] = false;
            gGarHp[i] = e->hp;
            continue;
        }
        if (e->hp < gGarHp[i] && !pistolInHand()) {
            if (!gGarDirty[i]) re4_log("requests: the Garrador hit with weapon 0x%02x, not a pistol",
                                       (unsigned) ItemMgr.weaponId());
            gGarDirty[i] = true;
        }
        gGarHp[i] = e->hp;
        if (e->hp <= 0) {
            gGarAlive[i] = false;
            if (!counting) continue;
            if (gGarDirty[i]) {
                re4_log("requests: a Garrador down, but not with the pistols only");
                continue;
            }
            state()[kGarrador] = 1;
            re4_log("requests: a Garrador down with the pistols only (chapters ended %d)", (int) pG->chapter);
            notice(15);
        }
    }
}

int grenades();
bool explosionKind(int k)
{
    // (02.01.2027, the first test: eight village kills by grenades all of kind 0x13, none counted; with the endless
    // ammunition cheat the case's grenades never go down) the player's explosions are the kinds pl_wep.cpp hits
    // through GetWepTargetListBomb (0x12, 0x13, 0x14, 0x16, 0x17, 0x29, 0x2D); the others the radius explosions and
    // the mines
    switch (k) {
    case 0x12: case 0x13: case 0x14: case 0x16: case 0x17: case 0x29: case 0x2D:
    case 0x18: case 0x24: case 0x25: case 0x0E: case 0x1C:
        return true;
    }
    return false;
}
void booms()
{
    u8* st = state();
    if (st[kBoom] != 0) return;
    const int g = grenades();
    if (gBoomGren >= 0 && g < gBoomGren) gBoomWindow = 150;  // a grenade thrown: five seconds of explosion
    else if (gBoomWindow > 0) gBoomWindow--;
    gBoomGren = g;
    const u32 num = EmMgr.getArrayNum() < 256u ? EmMgr.getArrayNum() : 256u;
    for (u32 i = 0; i < num; i++) {
        cEm* e = EmMgr.fastAt(i);
        const bool foe = usable(e) && e->id != kCrow && e->id != 0x27 && e->id != 0x21;
        if (!foe) {
            gBoomAlive[i] = false;
            continue;
        }
        if (e->hp > 0) {
            gBoomAlive[i] = true;
            continue;
        }
        if (!gBoomAlive[i]) continue;
        gBoomAlive[i] = false;
        const int kind = e->dmg.m_Wep;
        const bool boom = gBoomWindow > 0 || explosionKind(kind);
        re4_log("requests: a kill, enemy %02x, damage kind %02x%s", (unsigned) e->id, (unsigned) kind,
                boom ? ", an explosion" : "");
        if (!boom) continue;
        if (++st[kBoomKills] >= kBoomNeed) {
            st[kBoom] = 1;
            re4_log("requests: ten kills by explosion");
            notice(26);
            return;
        }
    }
}

void survivor()
{
    u8* st = state();
    if (st[kSurvivor] != 0) return;
    const int ch = (int) pG->chapter;
    if (st[kSurvChapter] != (u8)(ch + 1)) {
        // a sub-chapter ended: the one watched was the one before and it was played clean from its start
        if (st[kSurvChapter] != 0 && (int) st[kSurvChapter] - 1 == ch - 1 && st[kSurvDirty] == 0) {
            st[kSurvivor] = 1;
            re4_log("requests: sub-chapter %d played without a heal", ch - 1);
            notice(23);
            return;
        }
        // the first one seen (the request switched on, or an older save) is joined midway: it does not count
        // (a new game's 1-1 counts from its start: no sub-chapter before it, Leon at full life)
        const bool fromStart = (st[kSurvChapter] != 0 && (int) st[kSurvChapter] - 1 == ch - 1) ||
                               (st[kSurvChapter] == 0 && ch == 0 && pG->pl_life == pG->pl_life_max);
        st[kSurvChapter] = (u8)(ch + 1);
        st[kSurvDirty] = fromStart ? 0 : 1;
        gLastLife = gLastAshley = gLastAshleyMax = -1;
    }
    const int life = (int) pG->pl_life, ash = (int) pG->ashley_life, ashMax = (int) pG->ashley_life_max;
    const bool healed = (gLastLife >= 0 && life > gLastLife && gLastLife > 0) ||
                        (gLastAshley > 0 && ash > gLastAshley && ashMax == gLastAshleyMax);
    if (healed && st[kSurvDirty] == 0) {
        st[kSurvDirty] = 1;
        re4_log("requests: a heal in sub-chapter %d (Leon %d -> %d, Ashley %d -> %d)", ch, gLastLife, life,
                gLastAshley, ash);
    }
    gLastLife = life;
    gLastAshley = ash;
    gLastAshleyMax = ashMax;
}

void dogs()
{
    const bool counting = state()[kDogs] == 0 && pG->chapter >= 3 && pG->chapter <= 5;
    const u32 num = EmMgr.getArrayNum() < (u32) kSlots ? EmMgr.getArrayNum() : (u32) kSlots;
    for (u32 i = 0; i < num; i++) {
        cEm* e = EmMgr.fastAt(i);
        const bool dog = usable(e) && e->id == 0x22;
        if (counting && gDogAlive[i] && dog && e->hp <= 0) {
            u8& n = state()[kDogKills];
            if (n < 255) n++;
            re4_log("requests: a dog down (%d of %d), room %03x", (int) n, kDogsNeed, (unsigned) pG->room_id);
            if (n >= kDogsNeed) {
                state()[kDogs] = 1;
                notice(8);
                re4_log("requests: the dogs DONE");
            }
        }
        gDogAlive[i] = dog && e->hp > 0;
    }
}

void salvadors()
{
    const u32 num = EmMgr.getArrayNum() < (u32) kSlots ? EmMgr.getArrayNum() : (u32) kSlots;
    for (u32 i = 0; i < num; i++) {
        cEm* e = EmMgr.fastAt(i);
        const bool saw = usable(e) && ((e->id >= 0x10 && e->id <= 0x17) || e->id == 0x20) &&
                         EM10_WK(e)->Wep_type == 4;
        if (gSawAlive[i] && saw && e->hp <= 0 && state()[kSalvador] == 0) {
            u8& n = state()[kSalvadorKills];
            if (n < 255) n++;
            re4_log("requests: Dr. Salvador down (%d of %d), room %03x", (int) n, kSalvadorNeed, (unsigned) pG->room_id);
            if (n >= kSalvadorNeed) {
                state()[kSalvador] = 1;
                notice(3);
                re4_log("requests: Dr. Salvador DONE");
            }
        }
        gSawAlive[i] = saw && e->hp > 0;
    }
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
    // (02.01.2027) not while a room is being built (the enemy list then is not the room's yet; speedrun.cpp's test),
    // and not in a new room's first second (the crash entering the village with the requests on, Berserker 5:
    // the list still read an entry the room had not set up)
    static int settle;
    if (pG->Rno0 <= 2 || Block.stopFlagSet != 0) {
        settle = 30;
        return;
    }
    // (02.01.2027, the crash entering the village still there with the list check: fault 0x20008000600038 again)
    // a room change is on from the moment the game names the next room (RoomNo_next) until the room number follows;
    // between them the stage's REL and heaps are rebuilt and the game's lists are not to be read. Should the two
    // differ in play for ten seconds (a room that never sets RoomNo_next back), the requests go on and say so once.
    static int apart;
    static bool toldApart;
    if (pG->RoomNo_next != pG->room_id) {
        if (++apart < 600) {
            settle = 30;
            return;
        }
        if (!toldApart) {
            toldApart = true;
            re4_log("requests: the next room %03x and the room %03x differ in play, the requests go on",
                    (unsigned) pG->RoomNo_next, (unsigned) pG->room_id);
        }
    } else {
        apart = 0;
    }
    if (!listReady()) {
        settle = 30;
        return;
    }
    if ((int) pG->room_id != gRoom && settle == 0) settle = 30;
    if (settle > 0) {
        if (--settle > 0) return;
        memset(gWasAlive, 0, sizeof(gWasAlive));  // the first look at the room counts no kill
        memset(gSawAlive, 0, sizeof(gSawAlive));
        memset(gDogAlive, 0, sizeof(gDogAlive));
        memset(gGarAlive, 0, sizeof(gGarAlive));
        memset(gBoomAlive, 0, sizeof(gBoomAlive));
        gBoomGren = -1;
        gLastLife = gLastAshley = gLastAshleyMax = -1;  // a room's load or a continue sets the life anew
    }
    // (01.01.2027) the deadline: the crows' request is lost once chapter 1-3 is over (chapters ended past 2)
    if (state()[kCrows] == 0 && pG->chapter > 2) {
        state()[kCrows] = 3;
        re4_log("requests: the crows expired (chapters ended %d)", (int) pG->chapter);
    }
    // (01.01.2027) Dr. Salvador: from chapter 1-1 to the end of 1-3, lost past it
    if (state()[kSalvador] == 0 && pG->chapter > 2) {
        state()[kSalvador] = 3;
        re4_log("requests: Dr. Salvador expired (chapters ended %d, %d of %d)", (int) pG->chapter,
                (int) state()[kSalvadorKills], kSalvadorNeed);
    }
    // a request new: told once, as its chapters begin
    u8& told = state()[kAnnounced];
    if (state()[kSalvador] == 0 && pG->chapter <= 2 && !(told & 2)) {
        told |= 2;
        notice(6);
    }
    if (state()[kCrows] == 0 && pG->chapter == 2 && !(told & 1)) {
        told |= 1;
        notice(5);
    }
    salvadors();
    dogs();
    garradors();
    survivor();
    booms();
    if (state()[kGarrador] == 0 && pG->chapter > 9) {
        state()[kGarrador] = 3;
        re4_log("requests: the Garrador expired");
    }
    if (state()[kBoom] == 0 && !(told & 128)) {
        told |= 128;
        notice(25);
    }
    if (state()[kSurvivor] == 0 && !(told & 64)) {
        told |= 64;
        notice(22);
    }
    if (state()[kBroken] == 0 && pG->chapter > 10) {
        state()[kBroken] = 3;
        re4_log("requests: the Broken Butterfly expired (not found in 4-1)");
    }
    if (state()[kBroken] == 0 && pG->chapter == 10 && !(told & 32)) {
        told |= 32;
        notice(18);
    }
    if (state()[kGarrador] == 0 && pG->chapter >= 6 && pG->chapter <= 9 && !(told & 16)) {
        told |= 16;
        notice(14);
    }
    // the dogs: from chapter 2-1, lost once chapter 2 is over (the church behind, chapters ended past 5)
    if (state()[kDogs] == 0 && pG->chapter > 5) {
        state()[kDogs] = 3;
        re4_log("requests: the dogs expired (%d of %d)", (int) state()[kDogKills], kDogsNeed);
    }
    if (state()[kFish] == 0 && pG->chapter > 5) {
        state()[kFish] = 3;
        re4_log("requests: the big fish expired");
    }
    if (state()[kFish] == 0 && pG->chapter >= 3 && pG->chapter <= 5 && !(told & 8)) {
        told |= 8;
        notice(11);
    }
    if (state()[kDogs] == 0 && pG->chapter >= 3 && pG->chapter <= 5 && !(told & 4)) {
        told |= 4;
        notice(10);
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
        notice(1);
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
    if (!pG || !gOn.load()) return;
    if (state()[kCrows] == 1) {
        pG->peseta += kCrowsReward;
        state()[kCrows] = 2;
        re4_log("requests: the merchant pays %u pesetas for the crows (now %u)", (unsigned) kCrowsReward,
                (unsigned) pG->peseta);
        notice(2);
    }
    if (state()[kDogs] == 1) {
        pG->peseta += kDogsReward;
        state()[kDogs] = 2;
        re4_log("requests: the merchant pays %u pesetas for the dogs (now %u)", (unsigned) kDogsReward,
                (unsigned) pG->peseta);
        notice(9);
    }
    if (state()[kBoom] == 1) {
        state()[kBoom] = 2;
        pG->peseta += kBoomReward;
        re4_log("requests: the explosions paid %u", kBoomReward);
        notice(27);
    }
    if (state()[kSurvivor] == 1) {
        state()[kSurvivor] = 2;
        pG->peseta += kSurvivorReward;
        re4_log("requests: the survivor paid %u", kSurvivorReward);
        notice(24);
    }
    if (state()[kBroken] == 1) {
        state()[kBroken] = 2;
        state()[kExclusiveFree] = 1;
        re4_log("requests: the Broken Butterfly paid: the first exclusive tune-up free");
        notice(20);
    }
    if (state()[kGarrador] == 1) {
        state()[kGarrador] = 2;
        state()[kTuneFree] = 1;
        re4_log("requests: the Garrador paid: the next ordinary tune-up free");
        notice(16);
    }
    if (state()[kSalvador] == 1) {
        state()[kSalvador] = 2;
        state()[kCaseOff] = 1;
        re4_log("requests: Dr. Salvador paid: 5,000 off the next attache case");
        notice(4);
    }
}

// merchant.cpp (patch 0295): a price the shop shows and charges; 5,000 off the next attache case while owed
static bool isCase(int id) { return id == 0x7D || id == 0x7E || id == 0x7F || id == 0xFE; }
extern "C" int re4_requests_price(int id, int price)
{
    if (!pG || !gOn.load() || price <= 0) return price;
    if (isCase(id) && state()[kCaseOff] == 1) price = price > kCaseDiscount ? price - kCaseDiscount : 0;
    // (02.01.2027) the big fish's coupon: 20 % off whatever is bought next
    if (state()[kCoupon] == 1) price -= price * kCouponPercent / 100;
    return price;
}

// merchant.cpp (patch 0295): something bought; a case uses the discount
extern "C" void re4_requests_bought(int id)
{
    if (!pG || !gOn.load()) return;
    if (state()[kCoupon] == 1) {
        state()[kCoupon] = 0;
        re4_log("requests: the coupon used (item 0x%02x)", (unsigned) id);
        notice(13);
    }
    if (!isCase(id) || state()[kCaseOff] != 1) return;
    state()[kCaseOff] = 0;
    re4_log("requests: the case discount used (item 0x%02x)", (unsigned) id);
    notice(7);
}

// Sscrn/ss_shop.cpp (patch 0297): an ordinary tune-up's price, shown and charged; 0 while the Garrador's free tune-up
// is owed (the exclusive's price is left alone: it is summed elsewhere)
extern "C" int re4_requests_tune_price(int price)
{
    if (!pG || !gOn.load() || price <= 0 || state()[kTuneFree] != 1) return price;
    return 0;
}

// Sscrn/ss_shop.cpp (patch 0297): the exclusive's price, shown and charged; 0 while the Broken's free exclusive is owed
extern "C" int re4_requests_exclusive_price(int price)
{
    if (!pG || !gOn.load() || price <= 0 || state()[kExclusiveFree] != 1) return price;
    return 0;
}

// Sscrn/ss_pzzl.cpp (patch 0298): an item from the ground placed in the case (C++ linkage: declared in the function)
void re4_requests_got(int id)
{
    if (!pG || !gOn.load() || id != kBrokenButterfly || state()[kBroken] != 0 || pG->chapter != 10) return;
    state()[kBroken] = 1;
    re4_log("requests: the Broken Butterfly found");
    notice(19);
}

// Sscrn/ss_shop.cpp (patch 0297): a tune-up bought (type 0..3 ordinary, 4 the exclusive)
extern "C" void re4_requests_tuned(int type)
{
    if (!pG || !gOn.load()) return;
    if (type == 4 && state()[kExclusiveFree] == 1) {
        state()[kExclusiveFree] = 0;
        re4_log("requests: the free exclusive used");
        notice(21);
        return;
    }
    if (type > 3 || state()[kTuneFree] != 1) return;
    state()[kTuneFree] = 0;
    re4_log("requests: the free tune-up used (type %d)", type);
    notice(17);
}

// merchant.cpp (patch 0296): the player sells to the merchant; a Black Bass (L) in chapter 2 gives the coupon
extern "C" void re4_requests_sold(int id)
{
    if (!pG || !gOn.load() || id != kBigFish || state()[kFish] != 0) return;
    if (pG->chapter < 3 || pG->chapter > 5) return;
    state()[kFish] = 2;
    state()[kCoupon] = 1;
    re4_log("requests: the big fish sold: a coupon, %d %% off the next purchase", kCouponPercent);
    notice(12);
}

// core_api.cpp: 66 the notice (1 the crows done, 2 paid), read once; 67 the crows' state (0 open, 1 owed, 2 paid,
// 3 expired; -1 without a game); 0x18E000 + on the app menu's switch
extern "C" int re4_requests_command(int what)
{
    if (what == 66) {
        int bits = gNotice.load();
        while (bits) {
            const int low = bits & -bits;
            if (gNotice.compare_exchange_weak(bits, bits & ~low)) {
                int code = 1;
                while (!(low & (1 << (code - 1)))) code++;
                return code;
            }
        }
        return 0;
    }
    if (what == 67) return pG && pPL ? (int) state()[kCrows] : -1;
    // 0x18E100 + n: request n's state; 0x18E200 + n: its count (Dr. Salvador's kills)
    if (what >= 0x18E100 && what <= 0x18E11F) return pG && pPL ? (int) state()[what - 0x18E100] : -1;
    if (what == 0x18E201) return pG && pPL ? (int) state()[kSalvadorKills] : -1;
    if (what == 0x18E205) return pG && pPL ? (int) state()[kDogKills] : -1;
    if (what == 0x18E211) return pG && pPL ? (int) state()[kBoomKills] : -1;  // (02.01.2027) the explosion kills
    if (what == 0x18E000 || what == 0x18E001) {
        const bool on = what == 0x18E001;
        if (gOn.exchange(on) != on) re4_log("requests: %s (the app's menu)", on ? "on" : "off");
        return 1;
    }
    return -1;
}
