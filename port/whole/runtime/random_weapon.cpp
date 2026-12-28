// Random start weapon (fork mod, 14.12.2026, wish of the fork's owner, as the randomizers of the PC version have it;
// patch 0282). While the app's switch is on (CoreActivity RANDOM_WEAPON: cheat command 0x183000 + on, 45 reads it), a
// new game of the story (cItemMgr::gameInit, Leon's start set) puts a weapon drawn from the cheat page's "Into the
// case" list (runtime/cheats.cpp kPicks: each of them put in, equipped and fired on every disc kind) in place of the
// handgun; never the endless rocket launcher (0x6D). The handgun may come again, then with its own levels drawn.
// - Its tune levels are drawn within the game's own (WeaponId2MaxLevel: each stat from level 1 to its highest), and
//   now and then (1 in 8, where the weapon has one) the merchant's exclusive tune-up (merchant.cpp: the level above the
//   table's highest that its last tables sell). The merchant goes on from there as usual.
// - Its magazine is full; its ammo (one base magazine more) takes the place of the handgun's 20 rounds; the disposable
//   rocket launcher (0x35) has its one rocket and nothing more.
// - The knife stays (it is no item), so is the first aid spray; nothing else of the start set changes.
// - The speedrun mode marks the run RANDOM and sets no records with it (runtime/speedrun.cpp re4_speedrun_random).
// A new round after a clear and every load keep the case of their save: nothing is drawn then.
#include "types.h"
#include "global.h"
#include "item.h"
#include "player.h"
#include "puzzle.h"

#include <atomic>
#include <time.h>

extern GLOBAL_WK* pG;

extern "C" {
void re4_log(const char* fmt, ...);
void re4_speedrun_random(void);  // runtime/speedrun.cpp: this new game's run is a RANDOM one
}

namespace {

std::atomic<int> gOn(0);

struct Choice {
    u16 id;
    const char* name;
    s8 exStat;   // the stat of the merchant's exclusive tune-up (0 fire, 1 speed, 2 reload, 3 capacity), -1 none
    u8 exLevel;  // its level (1-based)
};

// The "Into the case" weapons (cheats.cpp kPicks) without the endless rocket launcher, with the exclusive tune-ups
// of merchant.cpp's tables (level_r22a, level_r301, level_r305, level_r31d, level_ext_normal/sw500/tompson)
const Choice kChoices[] = {
    {0x23, "Handgun", 0, 7},           {0x21, "Punisher", 0, 7},  {0x25, "Red9", 0, 7},
    {0x27, "Blacktail", 0, 7},         {0x30, "TMP", 0, 7},       {0x2C, "Shotgun", 0, 7},
    {0x94, "Riot Gun", 0, 7},          {0x2D, "Striker", 3, 7},   {0x2E, "Rifle", 0, 7},
    {0x2F, "Rifle (semi-auto)", -1, 0}, {0x29, "Broken Butterfly", 0, 7}, {0x2A, "Killer7", 0, 4} /* (fork mod, patch 0291) its new exclusive */,
    {0x36, "Mine Thrower", 0, 4},      {0x35, "Rocket Launcher", -1, 0},  {0x03, "Matilda", 3, 7},
    {0x37, "Handcannon", 0, 7},
    // (fork mod, 26.12.2026, the fork owner's wish) the Chicago Typewriter again: left out on 19.12.2026 (no ammo for
    // it dropped, a drawn one was dead weight after its magazine); its ammo now drops in the TMP's slot (patch 0290,
    // re4_chicago_slot below)
    {0x34, "Chicago Typewriter", 0, 7},
};
constexpr int kChoiceCount = sizeof(kChoices) / sizeof(kChoices[0]);

unsigned gSeed;

unsigned next()
{
    if (gSeed == 0) {
        struct timespec t;
        clock_gettime(CLOCK_MONOTONIC, &t);
        gSeed = (unsigned) (t.tv_nsec ^ (t.tv_sec * 2654435761u)) | 1;
    }
    gSeed ^= gSeed << 13;
    gSeed ^= gSeed >> 17;
    gSeed ^= gSeed << 5;
    return gSeed;
}

// 0 .. n - 1
int below(int n)
{
    return n <= 1 ? 0 : (int) (next() % (unsigned) n);
}

// One drawn weapon's levels, magazine and ammo (one base magazine more; the handgun keeps its 20, the disposable rocket
// launcher its one rocket)
void tune(const Choice& c, cItem* p, bool exclusiveToo, int caseSize)
{
    int level[4];
    for (int s = 0; s < 4; s++) {
        int most = WeaponId2MaxLevel(c.id, s);
        if (most < 1) most = 1;
        level[s] = 1 + below(most);
    }
    // (fork mod, 26.12.2026, the fork owner's report: a drawn Handcannon with its exclusive read 99.9 but was not
    // endless) the Handcannon's and the Chicago Typewriter's exclusive is two things at the merchant (level_ext_normal /
    // level_ext_tompson): the top firepower and capacity level 7, endless ammo (0x8000). Both now, and rare: 1 in 144
    // when one of them is drawn (about 1 in 800 games of Berserker IV / V each, both about 1 in a million); the
    // other weapons' exclusive stays 1 in 8
    const bool endless = c.id == 0x37 || c.id == 0x34;
    const bool exclusive = exclusiveToo && c.exStat >= 0 && below(endless ? 144 : 8) == 0;
    if (exclusive) level[(int) c.exStat] = c.exLevel;
    if (exclusive && endless) level[3] = 7;
    p->setPowerLevel(level[0] - 1);
    p->setSpeedLevel(level[1] - 1);
    p->setReloadLevel(level[2] - 1);
    p->setBulletLevel(level[3] - 1);
    // the magazine full (as the shop and the cheats fill it)
    const u16 full = WeaponId2ChargeNum(c.id, p->getBulletLevel() + 1);
    if (full != 0xFF) p->bullet = (u16) ((p->bullet & 0xE000) | (full & 0x1FFF));
    int spare = 0;
    if (c.id != 0x23 && c.id != 0x35 && !(endless && exclusive)) {  // (an endless one needs no spare ammo)
        const u16 bullet = WeaponId2BulletId(c.id, 0);
        const u16 base = WeaponId2ChargeNum(c.id, 1);
        if (bullet != 0xFF && bullet != 0xFFFF && base != 0xFF && base != 0 && base < 0x1000) {
            spare = base;
            const int most = itemMaxNum(bullet);
            if (most > 0 && spare > most) spare = most;
            if (PutInCase(bullet, (u16) spare, caseSize) != 1) spare = 0;
        }
    }
    re4_log("random weapon: %s, levels %d/%d/%d/%d%s, %d rounds loaded, %d spare", c.name, level[0], level[1], level[2],
            level[3], exclusive ? " (exclusive)" : "", p->bullet & 0x1FFF, spare);
}

}  // namespace

extern "C" {

int re4_berserker_new_level(void);  // runtime/berserker.cpp: the starting game's level 1..4, 0 none

// Patch 0282 (item.cpp cItemMgr::gameInit, a new game's start set for Leon, the handgun armed). (fork mod, 19.12.2026,
// wish of the fork's owner) Berserker IV starts with three different weapons drawn from the list instead (each with
// its own levels and ammo, the first armed): part of the level, so its run is no RANDOM one and keeps its records; a
// weapon the case has no room for is left out.
void re4_random_weapon_start(void)
{
    if (!pG) return;
    const bool kit = re4_berserker_new_level() >= 4;  // IV and V (the marker is not set yet on a new game)
    if (!gOn.load() && !kit) return;
    const int want = kit ? 3 : 1;
    // (fork mod, 19.12.2026, wish of the fork's owner) Berserker IV starts with the medium case (0x7D, the first the
    // merchant sells; he then offers the large one next, merchant.cpp stockNum), so the three weapons fit: the small
    // case's item out, the medium's in, as set_ada swaps them; SubScreenRoomInit sizes the board from it, and the
    // start set's pieces keep their places (the medium board is the larger one)
    const int caseSize = kit ? 1 : 0;
    if (kit) {
        ItemMgr.dump(0x7C);
        ItemMgr.get(0x7D, 0);
    }
    int drawn[3] = {-1, -1, -1};
    for (int k = 0; k < want; k++) {
        int i;
        bool again;
        do {
            i = below(kChoiceCount);
            again = false;
            for (int j = 0; j < k; j++) again = again || drawn[j] == i;
        } while (again);
        drawn[k] = i;
    }
    const Choice& c = kChoices[drawn[0]];
    cItem* gun = ItemMgr.search(0x23);
    cItem* ammo = ItemMgr.search(0x04);
    cItem* p = gun;
    if (c.id != 0x23) {
        // the handgun and its rounds out (the kit puts them back if it draws the handgun later), the drawn weapon
        // into the case where there is room (as a found one)
        const bool armed = gun && ItemMgr.weapon() == gun;
        if (gun) ItemMgr.dumpAll(gun);
        if (ammo) ItemMgr.dumpAll(ammo);
        if (armed) ItemMgr.arm(0);
        p = PutInCase(c.id, 1, caseSize) == 1 ? ItemMgr.search(c.id) : 0;
        if (!p) {  // no room (not with the start set): the handgun and its rounds as before
            re4_log("random weapon: %s does not fit, the handgun stays", c.name);
            if (PutInCase(0x23, 1, caseSize) == 1) p = ItemMgr.search(0x23);
            PutInCase(0x04, 20, caseSize);
            if (p) ItemMgr.arm(p);
            return;
        }
    }
    if (!p) return;
    tune(c, p, true, caseSize);
    ItemMgr.arm(p);
    pG->weapon_no = WeaponId2WeaponNo(ItemMgr.weaponId());
    pG->weapon_type = WeaponId2WeaponType(ItemMgr.weaponId());
    // (fork mod, 26.12.2026, the fork owner's report: a start game came with two weapons, the third did not fit the
    // case) a drawn weapon without room is drawn anew from those not tried yet, until one fits or none is left
    bool tried[kChoiceCount] = {};
    for (int k = 0; k < want; k++) tried[drawn[k]] = true;
    for (int k = 1; k < want; k++) {
        cItem* q = 0;
        for (;;) {
            const Choice& o = kChoices[drawn[k]];
            if (o.id == 0x23) {
                q = ItemMgr.search(0x23);
                if (!q && PutInCase(0x23, 1, caseSize) == 1) q = ItemMgr.search(0x23);
                if (q) PutInCase(0x04, 20, caseSize);
            } else if (PutInCase(o.id, 1, caseSize) == 1) {
                q = ItemMgr.search(o.id);
            }
            if (q) break;
            int free = 0;
            for (int i = 0; i < kChoiceCount; i++) free += tried[i] ? 0 : 1;
            re4_log("random weapon: %s does not fit, %s", o.name, free ? "another drawn" : "left out");
            if (!free) break;
            int pickNo = below(free);
            for (int i = 0; i < kChoiceCount; i++) {
                if (tried[i]) continue;
                if (pickNo-- == 0) {
                    drawn[k] = i;
                    break;
                }
            }
            tried[drawn[k]] = true;
        }
        if (!q) continue;
        tune(kChoices[drawn[k]], q, true, caseSize);
    }
    if (gOn.load() && !kit) re4_speedrun_random();
    if (kit) re4_log("random weapon: Berserker IV's three start weapons drawn, the medium case");
}

// Patch 0290 (em_sub.cpp GetDropBullet, the TMP's slot of the random ammo drop; fork mod, 26.12.2026, the fork owner's
// wish): the Chicago Typewriter's ammo (0x6A) drops there while Leon carries a Chicago without endless ammo (a drawn
// one, random_weapon above): with a TMP too half of the slot's drops, without all of them; 5 to 15 rounds (Berserker V
// doubles a pick-up as for every ammo). An endless Chicago (bought after a clear) gets none, so its drops stay the TMP's.
int re4_chicago_finite(void)
{
    cItem* c = ItemMgr.search(0x34);
    return c && WeaponId2ChargeNum(0x34, c->getBulletLevel() + 1) != 0x8000;
}

void re4_chicago_slot(int* id, int* num)
{
    if (!re4_chicago_finite()) return;
    const bool tmp = ItemMgr.num(0x30) || ItemMgr.num(0x31) || ItemMgr.num(0x32) || ItemMgr.num(0x33) || ItemMgr.num(0x3E);
    if (tmp && below(2)) return;
    *id = 0x6A;
    *num = 5 + below(11);
}

// The app's switch: 0x183000 + on sets it, 45 reads it (core_api.cpp)
int re4_random_weapon_command(int what)
{
    if (what == 0x183000 || what == 0x183001) {
        const int on = what & 1;
        if (gOn.exchange(on) != on) re4_log("random weapon: %s", on ? "on" : "off");
        return 1;
    }
    if (what == 45) return gOn.load();
    return -1;
}
}
