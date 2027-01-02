// (fork mod, 29.12.2026, the fork owner's ideas, port/docs/fork-ideas.md "Panel and HUD") Four readings for the
// app, all optional there and none of them changing the game or marking a run:
//  61: the drop indicator: the game's own ammo points (em_sub.cpp GetBulletPoint: handgun 1 a round in the village,
//      half from the castle on; shotgun 2 a shell; TMP and Chicago 1 in 5; +5; above 150 no ammo drops) | 1 << 16
//      while the handgun has 59 rounds or fewer (GetDropBullet then mostly gives handgun ammo); -1 outside a game;
//  62: the live hit ratio: the game's own counters (global.h c_/g_hit_cnt, c_/g_shot_cnt, as option.cpp's result
//      screens round them): the game's percent | the chapter's << 8 | 1 << 16 when the game has shots | 1 << 17 when
//      the chapter has; -1 outside a game;
//  63: the reserve ammo of the weapon held (the remake's "22 / 837"): the magazine (12 bits) | the rounds of its ammo
//      in the case << 12, 1 << 30 an endless weapon; -1 with none to show (no weapon, one without ammo, Ashley's
//      part, an event).
//  65: the group leaders of the room still alive (runtime/enemy_random.cpp), -1 outside a game;
//  64: the reload timer (the fork owner's way of timing it, 29.12.2026: aim, press reload, stop when the reload is over
//      and the laser is back): the frames of the last reload measured | the weapon's item id << 16 | its reload
//      level (0..2) << 28; | 1 << 30 while one is being timed; -1 before the first. Each one is logged too.
// And re4_core_room_enemies for the minimap's red dots (a group leader gold, a Plaga orange), as minimap.cpp's
// pickups: a snapshot the game thread takes every 5th frame once the app asked. All readings any thread.
#include "types.h"
#include "global.h"
#include "item.h"
#include "em.h"
#include "em_sub.h"
#include "player.h"
#include "pl_wep.h"
#include "block.h"

#include <pthread.h>
#include <string.h>

extern "C" void re4_add_frame_hook(void (*fn)(unsigned frame));
extern "C" void re4_log(const char* fmt, ...);
extern "C" int re4_enemy_leader(const void* em);  // runtime/enemy_random.cpp
extern "C" int re4_enemy_special(const void* em);  // runtime/enemy_random.cpp
extern "C" int re4_enemy_leaders_alive(void);     // runtime/enemy_random.cpp
bool re4_hb_enemy(const cEm* e);                  // runtime/health_bars.cpp
bool re4_hb_plaga(cEm* e);                        // runtime/health_bars.cpp

namespace {

bool inGame()
{
    return pG && pPL && !StaFlagChk(pG, STA_TITLE);
}

int dropReading()
{
    if (!inGame()) return -1;
    const int points = GetBulletPoint();
    const int handgun = (int) ItemMgr.bulletNumTotal(4);
    return (points < 0 ? 0 : points > 0x7FFF ? 0x7FFF : points) | (handgun <= 59 ? 1 << 16 : 0);
}

int percent(u32 hit, u32 shot)
{
    return shot ? (int) ((f32) hit * 100.0f / (f32) shot + 0.5f) : 0;
}

int accuracyReading()
{
    if (!inGame()) return -1;
    const int game = percent(pG->g_hit_cnt, pG->g_shot_cnt), chapter = percent(pG->c_hit_cnt, pG->c_shot_cnt);
    return (game & 0xFF) | (chapter & 0xFF) << 8 | (pG->g_shot_cnt ? 1 << 16 : 0) | (pG->c_shot_cnt ? 1 << 17 : 0);
}

int reserveReading()
{
    if (!inGame() || pG->pl_type == 1) return -1;  // Ashley's part: no gun
    if (StaFlagChk(pG, STA_EVENT)) return -1;
    const u16 id = ItemMgr.weaponId();
    cItem* w = ItemMgr.weapon();
    if (!w || id == 0 || id == 0xFFFF) return -1;
    const u16 ammo = WeaponId2BulletId((ITEM_ID) id, 0);
    if (ammo == 0xFFFF || ammo == 0xFF || ammo == 0 && id != 0x29 && id != 0x2A && id != 0x2B) return -1;  // 0xFF: knife, grenades, Rocket Launcher; 0 the magnums' ammo
    if (WeaponId2ChargeNum((ITEM_ID) id, w->getBulletLevel() + 1) == 0x8000) return 1 << 30;
    int mag = (int) ItemMgr.bulletNum();
    int reserve = (int) ItemMgr.bulletNumTotal(ammo);
    if (mag > 0xFFF) mag = 0xFFF;
    if (reserve > 0x3FFFF) reserve = 0x3FFFF;
    return mag | reserve << 12;
}

// The reload timer: from the frame the player's weapon routine enters its reload state to the first frame after it the laser is drawn
// again (cObjWep::F_ON_LASER_SIGHT_D). A reload left without aiming (the laser not back within 5 seconds) is not
// counted. Game frames: 30 a second.
int gReloadLast = -1;
bool gReloadTiming, gReloadHooked;
unsigned gReloadStart, gReloadEnd;
u16 gReloadWep;
int gReloadLevel;

void reloadHook(unsigned frame)
{
    // (02.01.2027, the crash entering the village on Normal and Professional, fault 0x20008000600038: the build's
    // map put the pc here) while a room change rebuilds the stage's heaps (RoomNo_next named, room_id not yet
    // following, or the room being built) pPL->Wep is a stale pointer; every object the game keeps lies below 4 GB
    // (ARM64 way A), so one above is none
    const bool changing = !pG || pG->RoomNo_next != pG->room_id || pG->Rno0 <= 2 || Block.stopFlagSet != 0;
    const unsigned long wp = inGame() && !changing ? (unsigned long) pPL->Wep : 0;
    const unsigned long mp = wp && !(wp >> 32) ? (unsigned long) pPL->Wep->m_pWep : 0;
    cObjWep* w = mp && !(mp >> 32) ? (cObjWep*) mp : nullptr;
    if (!w) {
        if (gReloadTiming) re4_log("reload timer: no weapon any more, not counted");
        gReloadTiming = false;
        return;
    }
    // the player's weapon routine (r_no_0 0, r_no_1 6) in its reload state (r_no_2 4: pl_handgun, pl_rifle,
    // pl_shotgun, pl_machine); the weapon object's own S_RELOAD is not what the guns use (the first build waited on it)
    const bool routine = pPL->r_no_0 == 0 && pPL->r_no_1 == 6;
    const bool reloading = routine && pPL->r_no_2 == 4;
    if (!gReloadTiming) {
        if (reloading) {
            gReloadTiming = true;
            gReloadStart = frame;
            gReloadEnd = 0;
            gReloadWep = ItemMgr.weaponId();
            cItem* it = ItemMgr.weapon();
            gReloadLevel = it ? (it->lv >> 4) & 0xF : 0;
            re4_log("reload timer: weapon 0x%02x level %d: reload started", (unsigned) gReloadWep, gReloadLevel + 1);
        }
        return;
    }
    if (reloading) return;
    if (!gReloadEnd) gReloadEnd = frame;
    // ready to shoot again: the laser drawn, or (a rifle's scope has no laser) the aim held in the set state
    // (r_no_2 1: pl_handgun "set", pl_rifle looking through the scope)
    const bool laser = w->flag.check(cObjWep::F_ON_LASER_SIGHT_D);
    if (laser || (routine && pPL->r_no_2 == 1)) {
        const unsigned n = frame - gReloadStart;
        gReloadTiming = false;
        gReloadLast = (int) (n > 0xFFFF ? 0xFFFF : n);
        re4_log("reload timer: weapon 0x%02x level %d: %u frames to %s (%.2f s; the reload move %u frames)",
                (unsigned) gReloadWep, gReloadLevel + 1, n, laser ? "the laser" : "the aim", n / 30.0f,
                gReloadEnd - gReloadStart);
    } else if (frame - gReloadEnd > 150) {
        gReloadTiming = false;  // not aiming after it: not counted
        re4_log("reload timer: weapon 0x%02x: no aim within 5 s after the reload (state %u/%u/%u), not counted",
                (unsigned) gReloadWep, (unsigned) pPL->r_no_0, (unsigned) pPL->r_no_1, (unsigned) pPL->r_no_2);
    }
}

int reloadReading()
{
    if (!gReloadHooked) {
        gReloadHooked = true;
        re4_add_frame_hook(reloadHook);
        re4_log("reload timer: on (the player's reload state, the laser or the aim; 29.12.2026 build 3)");
    }
    if (gReloadLast < 0 && !gReloadTiming) return -1;
    return (gReloadLast < 0 ? 0 : gReloadLast) | (int) (gReloadWep & 0xFFF) << 16 | (gReloadLevel & 3) << 28 |
           (gReloadTiming ? 1 << 30 : 0);
}

// The enemies for the minimap: x, z, y, kind (1 an enemy, 2 a group leader, 3 a Plaga, 4 a special one) each
const int kMaxFoes = 64;
pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
float gFoes[kMaxFoes * 4];
int gFoeCount;
unsigned gFoeRoom = 0xFFFF;
bool gWanted, gHooked;

void hook(unsigned frame)
{
    if (frame % 5 != 0) return;
    float got[kMaxFoes * 4];
    int n = 0;
    unsigned room = 0xFFFF;
    if (inGame()) {
        room = pG->room_id;
        // (02.01.2027) a list between two stages' heaps points above 4 GB: not read then (runtime/requests.cpp)
        const u32 nArr = EmMgr.getArrayNum();
        const bool ready = nArr > 0 && nArr <= 1024 && !((unsigned long) EmMgr.fastAt(0) >> 32) &&
                           !((unsigned long) EmMgr.fastAt(nArr - 1) >> 32);
        for (u32 i = 0; ready && i < nArr && n < kMaxFoes; i++) {
            cEm* e = EmMgr.fastAt(i);
            if (!e || !e->isAlive() || e->hp <= 0 || !re4_hb_enemy(e)) continue;
            if ((cEm*) e == (cEm*) pPL || e == pSUB) continue;
            got[n * 4 + 0] = e->pos.x;
            got[n * 4 + 1] = e->pos.z;
            got[n * 4 + 2] = e->pos.y;
            got[n * 4 + 3] = re4_enemy_leader(e) ? 2.0f : re4_enemy_special(e) ? 4.0f : re4_hb_plaga(e) ? 3.0f : 1.0f;
            n++;
        }
    }
    pthread_mutex_lock(&gLock);
    memcpy(gFoes, got, (size_t) n * 4 * sizeof(float));
    gFoeCount = n;
    gFoeRoom = room;
    pthread_mutex_unlock(&gLock);
}

}  // namespace

extern "C" {

int re4_hud_extra_command(int what)
{
    switch (what) {
    case 61: return dropReading();
    case 62: return accuracyReading();
    case 63: return reserveReading();
    case 64: return reloadReading();
    case 65: return inGame() ? re4_enemy_leaders_alive() : -1;  // (30.12.2026) the panel's "LEADER x2"
    }
    return 0;
}

// The room's living enemies for the minimap: up to `max` into `out` (x, z, y, kind each, world units), info[0] 0,
// info[1] = the room; returns the count. The first call starts the snapshots (game thread, every 5th frame).
int re4_core_room_enemies(float* out, int max, unsigned* info)
{
    pthread_mutex_lock(&gLock);
    if (!gWanted) {
        gWanted = true;
        if (!gHooked) {
            gHooked = true;
            re4_add_frame_hook(hook);
        }
    }
    const int n = gFoeCount < max ? gFoeCount : max;
    if (out && n > 0) memcpy(out, gFoes, (size_t) n * 4 * sizeof(float));
    if (info) {
        info[0] = 0;
        info[1] = gFoeRoom;
    }
    pthread_mutex_unlock(&gLock);
    return n;
}

}  // extern "C"
