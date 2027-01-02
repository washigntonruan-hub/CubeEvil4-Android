// Speedrun mode (fork mod, 13.12.2026, wish of the fork's owner): the run's two clocks and its splits for the app's
// text over the picture (CoreActivity updateSpeedrun; the menu's Cheats & Mods, "Speedrun mode", off by default).
//
// - IGT: the game's own clock (main_sub.cpp GetGameTime: pG->play_time and the running part since InitGameTime /
//   SetGameTime), the one its saves keep and its screens show, with tenths: the tenths come from the same OSGetTime
//   reading as the seconds, so the whole seconds stay the game's. While the app's menu holds the game it stands
//   (runtime/instant_game.cpp gClockPaused, as before).
// - RTA: real time (a monotonic clock) from the new game's start, the loadings included; it stands while the game
//   stands for the app (core_api.cpp pausePoint: the app's menu, the app in the background), as the fork's owner asked.
// - Splits: one at each chapter's end (patch 0279's event 1, SceChapterEnd, the section that ended) and one at the
//   story's end (event 2), each with IGT and RTA; the story's end stops both clocks.
// - Kept with the saves: whenever the game folds its clock into pG->play_time (SetGameTime: the typewriter's save, the
//   chapter end's save, the app's instant slot, the app's menu) the run's RTA and splits are written to
//   <data dir>/speedrun.txt under that play time; a game loaded later (event 11 with that play time) goes on from
//   there. A save without such a line (made before the mod): RTA starts at its IGT and is marked as estimated.
//
// - Personal bests (fork mod, 13.12.2026, "like LiveSplit"): for each difficulty (Easy, Normal, Professional,
//   Berserker) and each split (the 19 chapters 1-1 .. Final and the story's end) the best RTA at that split (the run's
//   total up to there) and the best segment (that chapter alone, from the split before it of the same run), in
//   <data dir>/speedrun_pb.txt. A split shows the difference of its RTA to the best total there (as it was before this
//   split), marks a new best segment (gold) and replaces the bests it beats. A run with an estimated RTA (~) compares
//   but sets none. The app shows and clears them (commands 0x30000.., 0x30200..).
//
// - Room splits (fork mod, 13.12.2026, "like LiveSplit's autosplitter"): a split each time the game's room changes
//   (pG->room_id, stage << 8 | room: a door, a lift, an event that moves Leon), named by the room left ("r101", "#2"
//   for the second time this run left it). Personal bests for each difficulty, room and visit (the best RTA when leaving
//   it and the best time spent in it), in <data dir>/speedrun_pb_rooms.txt. Kept with the saves like the chapters' (the
//   "R" part of a V3 line: the room splits so far, when the room was entered, the visits). The chapter splits go on
//   beside them; the app shows the one the menu chose ("Split division").
//
// - LRT (fork mod, 13.12.2026, "load removed time"): RTA without the loadings, so a slower phone loses nothing to its
//   storage. A loading: the game's init steps (game.cpp GameTask: Rno0 0 gameInit, 1 gameStageInit, 2 gameRoomInit),
//   a block the game waits for (block.cpp Block.stopFlagSet), and any frame that took far longer than a frame (a read
//   that blocked the game's thread). core_api.cpp frameHook measures it once a game frame (re4_speedrun_tick); the time
//   the app holds the game counts for neither. Every split keeps its LRT too, and every best is kept twice: by RTA and
//   by LRT (the app's "Records by" chooses which it shows). Kept with the saves (V4 lines: "L <loading ms>").
//
// - Practice and speed (fork mod, 14.12.2026, wishes of the fork's owner): a game loaded from one of the practice
//   points (instant_store.cpp slots 1..3, re4_speedrun_practice_load) is a practice run: the panel shows PRACTICE and
//   the time since that point, and it sets no records. The player's speed (re4_player_speed_frame: the controlled
//   character's motion, so Leon, Ada, HUNK, Wesker and Krauser alike, at 50..150 %) is never hidden: while it is not
//   100 % the panel shows SPD, and a run that used it ("modified") sets no records either. Both are kept with the saves
//   (" P 1", " M 1" in the V4 lines), so a save made then stays marked.
//
// - Sum of best and deaths (fork mod, 14.12.2026): the sum of the best segments of a difficulty and timing (the best
//   possible run from the bests so far, LiveSplit's "sum of best"; commands 0x30E00 / 0x30F00, 43 the difficulty now)
//   and the game's own continue counters (GameContinue: pG->g_continue_cnt of the game, c_continue_cnt of the chapter,
//   shown on the result screen, kept in the save; command 44).
//
// - Random start weapon (fork mod, 14.12.2026): a new game that got a drawn weapon (runtime/random_weapon.cpp,
//   re4_speedrun_random) is a RANDOM run: the panel shows RANDOM and it sets no records; kept with the saves (" X 1").
//
// - Hits (fork mod, 14.12.2026): how often the controlled character lost life, in the run and in the chapter now (a
//   fall of pG->pl_life; falls within 20 game frames of the last one are the same hit: a grab, a blow in parts); the
//   chapter's count starts again at each chapter's end. Kept with the saves (" H <run> <chapter>"; command 48).
//
// Nothing of the game changes; the events and the frame come through runtime/achievements.cpp (patch 0279), the pause
// through core_api.cpp. The app reads it with the cheat commands 27..29 and 0x20000 + split << 2 + field (core_api.cpp).
#include "types.h"
#include "global.h"
#include "sce.h"
#include "dolphin/os.h"
#include "block.h"
#include "player.h"
#include "pl_wep.h"

#include <atomic>

#include <mutex>
#include <stdio.h>
#include <string.h>
#include <time.h>

extern GLOBAL_WK* pG;

extern "C" {
int re4_berserker_on(void);  // runtime/berserker.cpp: the game is Berserker
int re4_berserker_level(void);  // runtime/berserker.cpp (fork mod): 1..5, each its own records (difficulty 3..7)
int re4_berserker_ammo(void);  // (fork mod, 24.12.2026) Berserker V's ammunition: 0 2x, 1 1.5x, 2 1x (difficulty 7..9)
void re4_log(const char* fmt, ...);
const char* re4_data_dir(void);
int re4_instant_clock_paused(void);  // runtime/instant_game.cpp: the app's menu folded the game's clock
}

extern "C" int re4_kick_anytime(void);  // runtime/kick_anytime.cpp (fork mod)
extern "C" int re4_dodge_used(void);    // runtime/dodge.cpp (fork mod): a dodge since the last ask
extern "C" int re4_case_reserve(void);  // runtime/case_reserve.cpp (fork mod): the case's reserve on

namespace {

constexpr int kMaxSplits = 24;     // 19 chapters and the end, with room
constexpr int kMaxRecords = 300;   // the saves remembered (the oldest go first)
constexpr int kEnd = 255;          // the split of the story's end

struct Split {
    int chapter;     // CHAPTER_NO of the section that ended, kEnd for the story's end
    long long igt;   // tenths
    long long rta;   // tenths
    long long delta; // tenths: RTA minus the best total at this split before it (flags bit 0)
    int flags;       // bit 0 a best to compare with, bit 1 a new best segment (gold), bit 2 a new best total here
    long long lrt;   // tenths: LRT, and its delta and flags as RTA's
    long long deltaL;
    int flagsL;
    int kills, deaths, hits;  // (fork mod, the campaign report) the chapter's own, at its end; -1 not known
};

// The personal bests: [timing][difficulty][split] (timing 0 RTA, 1 LRT; split = CHAPTER_NO 0..18, 19 the story's
// end), tenths, -1 none
constexpr int kDiffs = 10, kPbSplits = 20;  // (fork mod) 6: Berserker IV, 7: Berserker V, 8: V 1.5x ammo, 9: V 1x
  // 0 Easy (and Very easy), 1 Normal, 2 Professional, 3 Berserker,
                                           // (fork mod) 4 Berserker II, 5 Berserker III
long long gBestTotal[2][kDiffs][kPbSplits], gBestSegment[2][kDiffs][kPbSplits];
bool gPbRead;

// The room splits' state of a run: how many, when the room now was entered, how often each room was left
constexpr int kMaxRooms = 256;
struct Rooms {
    int count;            // room splits so far
    long long entry;      // RTA tenths when the room now was entered
    long long entryL;     // LRT tenths then
    unsigned current;     // its room_id (0: not known yet)
    int rooms;            // the rooms left so far
    unsigned short room[kMaxRooms];
    unsigned char visits[kMaxRooms];
};

struct Record {
    unsigned playTime;  // pG->play_time when the game folded its clock (the save's)
    long long rtaMs;
    bool estimated;
    int splits;
    Split split[kMaxSplits];
    bool hasRooms;
    Rooms rooms;
    long long loadMs;   // the loadings so far (LRT = RTA - them)
    bool practice;      // a practice run (a practice point was loaded)
    bool modified;      // the player's speed was not 100 % in it
    bool random;        // a random start weapon (runtime/random_weapon.cpp)
    int hits, hitsChapter;  // the hits taken in the run and in the chapter then
};

// The newest room splits for the app (newest first), not kept with the saves
struct RoomSplit {
    unsigned room, visit;
    long long igt, rta, delta;
    int flags;
    long long lrt, deltaL;
    int flagsL;
};
constexpr int kRoomRing = 8;
RoomSplit gRoomRing[kRoomRing];
int gRoomRingCount;
Rooms gRooms;
// the room bests, sorted by key timing << 27 | d << 24 | room << 8 | visit: the best total and the best time in the room (tenths, -1
// none); a plain sorted table (the game's flags build this file, no node containers)
struct RoomBest {
    unsigned key;
    long long total, inRoom;
};
constexpr int kMaxRoomBests = 4096;
RoomBest gRoomBest[kMaxRoomBests];
int gRoomBests;
bool gRoomPbRead;

// the first entry with a key not below `key`
int roomBestLower(unsigned key)
{
    int lo = 0, hi = gRoomBests;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (gRoomBest[mid].key < key) lo = mid + 1; else hi = mid;
    }
    return lo;
}

void roomBestSet(unsigned key, long long total, long long inRoom)
{
    const int at = roomBestLower(key);
    if (at < gRoomBests && gRoomBest[at].key == key) {
        gRoomBest[at].total = total;
        gRoomBest[at].inRoom = inRoom;
        return;
    }
    if (gRoomBests == kMaxRoomBests) return;  // full: no new rooms (4096 is far above one difficulty's run)
    memmove(&gRoomBest[at + 1], &gRoomBest[at], sizeof(RoomBest) * (gRoomBests - at));
    gRoomBest[at].key = key;
    gRoomBest[at].total = total;
    gRoomBest[at].inRoom = inRoom;
    gRoomBests++;
}

std::mutex gLock;
bool gRun;              // a story game is on (from event 11 until the title)
bool gFinished;         // the story's end: both clocks stand at the last split
bool gEstimated;        // RTA started from the IGT of a save without a line
bool gHeld;             // the app holds the game (pausePoint)
long long gRtaMs;       // RTA up to gSince (or now while held)
long long gSince = -1;  // monotonic ms of the running part's start, -1 while held or without a run
unsigned gLastPlayTime;
int gSplits;
Split gSplit[kMaxSplits];
long long gFinalIgt;    // tenths, at the story's end
long long gLoadMs;      // the run's loadings so far (LRT = RTA - them)
long long gLastTick;    // monotonic ms of the last game frame (re4_speedrun_tick), 0 none
bool gWasLoading;       // the last game frame was a loading
bool gPractice;         // this run came from a practice point: no records
bool gPracticePending;  // the next load (event 11) is a practice point's
long long gPracticeStart = -1;  // RTA ms when the practice point was loaded
bool gModified;         // the player's speed was not 100 % in this run: no records
std::atomic<int> gSpeedPercent(100);  // the player's speed, 50..150
bool gRandom;           // this run began with a random start weapon: no records
bool gRandomPending;    // the new game now being set up got one (re4_speedrun_random, before its event 11)
int gHits, gHitsChapter;  // the hits taken: in the run, in the chapter now
int gLastLife = -1;     // pG->pl_life of the last frame (-1: take it as it is)
int gHitQuiet;          // frames left in which a fall of the life is the same hit

Record gRecord[kMaxRecords];
int gRecords = -1;      // -1: not read yet

long long nowMs()
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long) t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

long long rtaMsNow()
{
    return gRtaMs + (gSince >= 0 ? nowMs() - gSince : 0);
}

long long lrtTenths()
{
    const long long lrt = rtaMsNow() - gLoadMs;
    return (lrt < 0 ? 0 : lrt) / 100;
}

// The game's clock in tenths (GetGameTime's sum, its tenths from the same reading), -1 outside a story game
long long igtTenths()
{
    if (!pG || StaFlagChk(pG, STA_TITLE)) return -1;
    if (gFinished) return gFinalIgt;
    if (re4_instant_clock_paused()) return (long long) pG->play_time * 10;
    const OSTime t = OSGetTime();
    const long long sec = (long long) (u32) OSTicksToSeconds(t) - (long long) pG->game_start_time + pG->play_time;
    const long long tenth = (long long) ((OSTicksToMilliseconds(t) % 1000) / 100);
    return sec < 0 ? 0 : sec * 10 + tenth;
}

void path(char* out, size_t size, const char* suffix)
{
    snprintf(out, size, "%s/speedrun.txt%s", re4_data_dir(), suffix);
}

// speedrun.txt: one save a line, "<play time> <RTA ms> <estimated> <splits> [<chapter> <IGT> <RTA>]..."
void readRecords()
{
    if (gRecords >= 0) return;
    gRecords = 0;
    char file[512];
    path(file, sizeof(file), "");
    FILE* f = fopen(file, "r");
    if (!f) return;
    char line[8192];
    while (gRecords < kMaxRecords && fgets(line, sizeof(line), f)) {
        Record& r = gRecord[gRecords];
        int est = 0, used = 0;
        // "V2 ..." (the personal bests' delta and flags with each split), else the first form
        const bool v4 = line[0] == 'V' && line[1] == '4' && line[2] == ' ';
        const bool v3 = v4 || (line[0] == 'V' && line[1] == '3' && line[2] == ' ');
        const bool v2 = v3 || (line[0] == 'V' && line[1] == '2' && line[2] == ' ');
        const char* from = v2 ? line + 3 : line;
        if (sscanf(from, "%u %lld %d %d%n", &r.playTime, &r.rtaMs, &est, &r.splits, &used) != 4) continue;
        if (r.splits < 0 || r.splits > kMaxSplits) continue;
        r.estimated = est != 0;
        const char* p = from + used;
        bool ok = true;
        for (int i = 0; i < r.splits && ok; i++) {
            int n = 0;
            Split& sp = r.split[i];
            sp.delta = 0;
            sp.flags = 0;
            sp.deltaL = 0;
            sp.flagsL = 0;
            sp.kills = sp.deaths = sp.hits = -1;
            if (v4) {
                ok = sscanf(p, " %d %lld %lld %lld %d %lld %lld %d%n", &sp.chapter, &sp.igt, &sp.rta, &sp.delta,
                            &sp.flags, &sp.lrt, &sp.deltaL, &sp.flagsL, &n) == 8;
            } else if (v2) {
                ok = sscanf(p, " %d %lld %lld %lld %d%n", &sp.chapter, &sp.igt, &sp.rta, &sp.delta, &sp.flags, &n) == 5;
            } else {
                ok = sscanf(p, " %d %lld %lld%n", &sp.chapter, &sp.igt, &sp.rta, &n) == 3;
            }
            if (!v4) sp.lrt = sp.rta;  // before the LRT: no loadings known
            p += n;
        }
        r.hasRooms = false;
        if (ok && v3) {  // " R <count> <entry> <current> <rooms> [<room> <visits>]..."
            int n = 0;
            Rooms& rm = r.rooms;
            rm.entryL = -1;
            const bool got = v4 ? sscanf(p, " R %d %lld %lld %u %d%n", &rm.count, &rm.entry, &rm.entryL, &rm.current,
                                         &rm.rooms, &n) == 5
                                : sscanf(p, " R %d %lld %u %d%n", &rm.count, &rm.entry, &rm.current, &rm.rooms, &n) == 4;
            if (rm.entryL < 0) rm.entryL = rm.entry;
            if (got && rm.rooms >= 0 && rm.rooms <= kMaxRooms) {
                p += n;
                r.hasRooms = true;
                for (int i = 0; i < rm.rooms && r.hasRooms; i++) {
                    unsigned room = 0, visits = 0;
                    r.hasRooms = sscanf(p, " %u %u%n", &room, &visits, &n) == 2;
                    rm.room[i] = (unsigned short) room;
                    rm.visits[i] = (unsigned char) (visits > 255 ? 255 : visits);
                    p += n;
                }
            }
        }
        r.loadMs = 0;
        r.practice = r.modified = r.random = false;
        r.hits = r.hitsChapter = 0;
        if (ok && v4) {
            const char* l = strstr(p, " L ");
            if (l) sscanf(l, " L %lld", &r.loadMs);
            r.practice = strstr(p, " P 1") != nullptr;
            r.modified = strstr(p, " M 1") != nullptr;
            r.random = strstr(p, " X 1") != nullptr;
            const char* h = strstr(p, " H ");
            if (h) sscanf(h, " H %d %d", &r.hits, &r.hitsChapter);
            // (fork mod) " K <splits> [<kills> <deaths> <hits>]...": each chapter's own for the campaign report
            const char* k = strstr(p, " K ");
            int kn = 0, used2 = 0;
            if (k && sscanf(k, " K %d%n", &kn, &used2) == 1 && kn == r.splits) {
                k += used2;
                for (int i = 0; i < kn; i++) {
                    Split& sp = r.split[i];
                    if (sscanf(k, " %d %d %d%n", &sp.kills, &sp.deaths, &sp.hits, &used2) != 3) break;
                    k += used2;
                }
            }
        }
        if (ok) gRecords++;
    }
    fclose(f);
    re4_log("speedrun: %d saves with RTA and splits read", gRecords);
}

void writeRecords()
{
    char file[512], tmp[520];
    path(file, sizeof(file), "");
    path(tmp, sizeof(tmp), ".tmp");
    FILE* f = fopen(tmp, "w");
    if (!f) {
        re4_log("speedrun: %s not written", tmp);
        return;
    }
    for (int i = 0; i < gRecords; i++) {
        const Record& r = gRecord[i];
        fprintf(f, "V4 %u %lld %d %d", r.playTime, r.rtaMs, r.estimated ? 1 : 0, r.splits);
        for (int k = 0; k < r.splits; k++) {
            const Split& sp = r.split[k];
            fprintf(f, " %d %lld %lld %lld %d %lld %lld %d", sp.chapter, sp.igt, sp.rta, sp.delta, sp.flags, sp.lrt,
                    sp.deltaL, sp.flagsL);
        }
        const Rooms& rm = r.rooms;  // (always written in V4; an old line read without them has them from its start)
        fprintf(f, " R %d %lld %lld %u %d", r.hasRooms ? rm.count : 0, rm.entry, rm.entryL, rm.current,
                r.hasRooms ? rm.rooms : 0);
        for (int k = 0; r.hasRooms && k < rm.rooms; k++) {
            fprintf(f, " %u %u", (unsigned) rm.room[k], (unsigned) rm.visits[k]);
        }
        fprintf(f, " L %lld", r.loadMs);
        if (r.practice) fputs(" P 1", f);
        if (r.modified) fputs(" M 1", f);
        if (r.random) fputs(" X 1", f);
        if (r.hits || r.hitsChapter) fprintf(f, " H %d %d", r.hits, r.hitsChapter);
        if (r.splits > 0) {
            fprintf(f, " K %d", r.splits);
            for (int k = 0; k < r.splits; k++) fprintf(f, " %d %d %d", r.split[k].kills, r.split[k].deaths, r.split[k].hits);
        }
        fputc('\n', f);
    }
    fclose(f);
    rename(tmp, file);
}

// The run as it stands, under the play time the game just folded (a save keeps that play time)
void keep(unsigned playTime)
{
    readRecords();
    int at = -1;
    for (int i = 0; i < gRecords; i++) {
        if (gRecord[i].playTime == playTime) at = i;
    }
    if (at < 0) {
        if (gRecords == kMaxRecords) {
            memmove(&gRecord[0], &gRecord[1], sizeof(Record) * (kMaxRecords - 1));
            gRecords--;
        }
        at = gRecords++;
    }
    Record& r = gRecord[at];
    r.playTime = playTime;
    r.rtaMs = rtaMsNow();
    r.estimated = gEstimated;
    r.splits = gSplits;
    memcpy(r.split, gSplit, sizeof(Split) * gSplits);
    r.hasRooms = true;
    r.rooms = gRooms;
    r.loadMs = gLoadMs;
    r.practice = gPractice;
    r.modified = gModified;
    r.random = gRandom;
    r.hits = gHits;
    r.hitsChapter = gHitsChapter;
    writeRecords();
}

void startClock()
{
    gSince = gHeld || gFinished ? -1 : nowMs();
}

// The game's difficulty for the personal bests (main_sub game_mode: 1 very easy, 3 easy, 5 normal, 6 professional;
// Berserker is professional with its mark, runtime/berserker.cpp)
int difficulty()
{
    if (re4_berserker_on()) {  // 3, (fork mod) 4 II, 5 III, 6 IV, 7 V; 8, 9 V with 1.5x and 1x ammunition
        const int level = re4_berserker_level();
        return level == 5 ? 7 + re4_berserker_ammo() : 2 + level;
    }
    if (pG->game_mode == 6) return 2;
    if (pG->game_mode == 5) return 1;
    return 0;
}

int pbIndex(int chapter)
{
    return chapter == kEnd ? kPbSplits - 1 : chapter >= 0 && chapter < kPbSplits - 1 ? chapter : -1;
}

// (fork mod, 29.12.2026, the fork owner's wish, port/docs/fork-ideas.md) a run with random items or random enemies
// keeps records of its own, in speedrun_pb_random.txt and speedrun_pb_rooms_random.txt (every difficulty there as
// here): the bests in memory are read again when that changes, and written back to the files they came from
extern "C" int re4_item_random_on(void);
extern "C" int re4_enemy_random_on(void);
int pbVariantNow()
{
    return re4_item_random_on() || re4_enemy_random_on() ? 1 : 0;
}
int gPbVar, gRoomPbVar;  // the variant of the bests in memory

void pbPath(char* out, size_t size, const char* suffix)
{
    snprintf(out, size, "%s/speedrun_pb%s.txt%s", re4_data_dir(), gPbVar ? "_random" : "", suffix);
}

// speedrun_pb.txt: one best a line, "<difficulty> <split> <best total> <best segment>" (tenths, -1 none) for RTA,
// "L <difficulty> ..." for LRT
void readPb()
{
    const int variant = pbVariantNow();
    if (gPbRead && variant == gPbVar) return;
    if (gPbRead) re4_log("speedrun: %s records", variant ? "the random runs'" : "the ordinary");
    gPbVar = variant;
    gPbRead = true;
    for (int t = 0; t < 2; t++) {
        for (int d = 0; d < kDiffs; d++) {
            for (int i = 0; i < kPbSplits; i++) gBestTotal[t][d][i] = gBestSegment[t][d][i] = -1;
        }
    }
    char file[512];
    pbPath(file, sizeof(file), "");
    FILE* f = fopen(file, "r");
    if (!f) return;
    int d, i, n = 0;
    long long total, segment;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        const int t = line[0] == 'L' ? 1 : 0;
        if (sscanf(line + t, "%d %d %lld %lld", &d, &i, &total, &segment) != 4) continue;
        if (d >= 0 && d < kDiffs && i >= 0 && i < kPbSplits) {
            gBestTotal[t][d][i] = total;
            gBestSegment[t][d][i] = segment;
            n++;
        }
    }
    fclose(f);
    re4_log("speedrun: %d personal bests read", n);
}

void writePb()
{
    char file[512], tmp[520];
    pbPath(file, sizeof(file), "");
    pbPath(tmp, sizeof(tmp), ".tmp");
    FILE* f = fopen(tmp, "w");
    if (!f) {
        re4_log("speedrun: %s not written", tmp);
        return;
    }
    for (int t = 0; t < 2; t++) {
        for (int d = 0; d < kDiffs; d++) {
            for (int i = 0; i < kPbSplits; i++) {
                if (gBestTotal[t][d][i] >= 0 || gBestSegment[t][d][i] >= 0) {
                    fprintf(f, "%s%d %d %lld %lld\n", t ? "L" : "", d, i, gBestTotal[t][d][i], gBestSegment[t][d][i]);
                }
            }
        }
    }
    fclose(f);
    rename(tmp, file);
}

// One timing's comparison of a split: `value` the run's time at it, `segment` its part alone (-1 not known); the
// delta to the best total and the flags (bit 0 compared, 1 a new best segment, 2 a new best total), the bests set
bool compareOne(long long& bestTotal, long long& bestSegment, long long value, long long segment, long long& delta,
                int& flags)
{
    delta = 0;
    flags = 0;
    if (bestTotal >= 0) {
        delta = value - bestTotal;
        flags |= 1;
    }
    if (segment >= 0 && (bestSegment < 0 || segment < bestSegment)) flags |= 2;
    if (!(flags & 1) || delta < 0) flags |= 4;
    if (gEstimated || gPractice || gModified || gRandom) {  // estimated, practice, speed, random: compare, set nothing
        flags &= ~6;
        return false;
    }
    if (flags & 2) bestSegment = segment;
    if (flags & 4) bestTotal = value;
    return (flags & 6) != 0;
}

// A new split `s` (the last of gSplit): its difference to the best total there, and the bests it beats, by RTA and LRT
void comparePb(Split& s)
{
    readPb();
    s.delta = s.deltaL = 0;
    s.flags = s.flagsL = 0;
    const int i = pbIndex(s.chapter);
    if (i < 0) return;
    const int d = difficulty();
    // the segment: from the split before it of this run, when that is the chapter just before (else none)
    long long segment = -1, segmentL = -1;
    if (gSplits == 1) {
        if (i == 0) {  // 1-1 from the new game's start
            segment = s.rta;
            segmentL = s.lrt;
        }
    } else {
        const Split& before = gSplit[gSplits - 2];
        const int b = pbIndex(before.chapter);
        // the chapter just before; the end after Final (or 5-4)
        if (b >= 0 && (b == i - 1 || (i == kPbSplits - 1 && b >= kPbSplits - 3))) {
            segment = s.rta - before.rta;
            segmentL = s.lrt - before.lrt;
        }
    }
    bool changed = compareOne(gBestTotal[0][d][i], gBestSegment[0][d][i], s.rta, segment, s.delta, s.flags);
    changed |= compareOne(gBestTotal[1][d][i], gBestSegment[1][d][i], s.lrt, segmentL, s.deltaL, s.flagsL);
    if (changed) {
        writePb();
        re4_log("speedrun: personal best, difficulty %d split %d: RTA %lld/%lld, LRT %lld/%lld tenths", d, i,
                gBestTotal[0][d][i], gBestSegment[0][d][i], gBestTotal[1][d][i], gBestSegment[1][d][i]);
    }
}

void roomPbPath(char* out, size_t size, const char* suffix)
{
    snprintf(out, size, "%s/speedrun_pb_rooms%s.txt%s", re4_data_dir(), gRoomPbVar ? "_random" : "", suffix);
}

// speedrun_pb_rooms.txt: "<difficulty> <room_id> <visit> <best total> <best time in the room>" a line (tenths, -1 none)
// for RTA, "L <difficulty> ..." for LRT
void readRoomPb()
{
    const int variant = pbVariantNow();
    if (gRoomPbRead && variant == gRoomPbVar) return;
    gRoomPbVar = variant;
    gRoomBests = 0;
    gRoomPbRead = true;
    char file[512];
    roomPbPath(file, sizeof(file), "");
    FILE* f = fopen(file, "r");
    if (!f) return;
    int d;
    unsigned room, visit;
    long long total, inRoom;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        const unsigned t = line[0] == 'L' ? 1 : 0;
        if (sscanf(line + t, "%d %u %u %lld %lld", &d, &room, &visit, &total, &inRoom) != 5) continue;
        if (d >= 0 && d < kDiffs && room < 0x10000 && visit > 0 && visit < 256) {
            roomBestSet(t << 28 | (unsigned) d << 24 | room << 8 | visit, total, inRoom);
        }
    }
    fclose(f);
    re4_log("speedrun: %d room bests read", gRoomBests);
}

void writeRoomPb()
{
    char file[512], tmp[520];
    roomPbPath(file, sizeof(file), "");
    roomPbPath(tmp, sizeof(tmp), ".tmp");
    FILE* f = fopen(tmp, "w");
    if (!f) {
        re4_log("speedrun: %s not written", tmp);
        return;
    }
    for (int i = 0; i < gRoomBests; i++) {
        const RoomBest& e = gRoomBest[i];
        fprintf(f, "%s%u %u %u %lld %lld\n", (e.key >> 28) ? "L" : "", (e.key >> 24) & 15, (e.key >> 8) & 0xFFFF,
                e.key & 0xFF, e.total, e.inRoom);
    }
    fclose(f);
    rename(tmp, file);
}

// A new room: the run's room state starts there (a new game, a load without its room state)
void roomsStart(long long entryTenths)
{
    memset(&gRooms, 0, sizeof(gRooms));
    gRooms.entry = entryTenths;
    gRooms.entryL = lrtTenths();
    gRooms.current = pG->room_id;
    gRoomRingCount = 0;
}

// The room left (`from`) for `to`: its split, compared with and setting its bests (difficulty, room, visit)
void roomSplit(unsigned from)
{
    int at = -1;
    for (int i = 0; i < gRooms.rooms; i++) {
        if (gRooms.room[i] == from) at = i;
    }
    if (at < 0 && gRooms.rooms < kMaxRooms) {
        at = gRooms.rooms++;
        gRooms.room[at] = (unsigned short) from;
        gRooms.visits[at] = 0;
    }
    if (at >= 0 && gRooms.visits[at] < 255) gRooms.visits[at]++;
    RoomSplit s;
    s.room = from;
    s.visit = at >= 0 ? gRooms.visits[at] : 1;
    s.igt = igtTenths();
    s.rta = rtaMsNow() / 100;
    s.lrt = lrtTenths();
    readRoomPb();
    bool changed = false;
    for (unsigned t = 0; t < 2; t++) {
        const unsigned key = t << 28 | (unsigned) difficulty() << 24 | from << 8 | s.visit;
        const int at2 = roomBestLower(key);
        const bool known = at2 < gRoomBests && gRoomBest[at2].key == key;
        long long bestTotal = known ? gRoomBest[at2].total : -1, bestIn = known ? gRoomBest[at2].inRoom : -1;
        const long long value = t ? s.lrt : s.rta, inRoom = value - (t ? gRooms.entryL : gRooms.entry);
        if (compareOne(bestTotal, bestIn, value, inRoom >= 0 ? inRoom : -1, t ? s.deltaL : s.delta,
                       t ? s.flagsL : s.flags)) {
            roomBestSet(key, bestTotal, bestIn);
            changed = true;
        }
    }
    if (changed) writeRoomPb();
    memmove(&gRoomRing[1], &gRoomRing[0], sizeof(RoomSplit) * (kRoomRing - 1));
    gRoomRing[0] = s;
    if (gRoomRingCount < kRoomRing) gRoomRingCount++;
    gRooms.count++;
    gRooms.entry = s.rta;
    gRooms.entryL = s.lrt;
}

}  // namespace

extern "C" {

// Patch 0279's events (runtime/achievements.cpp re4_achv_event), the game's thread
void re4_speedrun_event(int kind, int value)
{
    if (!pG) return;
    std::lock_guard<std::mutex> l(gLock);
    if (kind == 11) {  // a new game or a load
        readRecords();
        const bool wasRun = gRun;
        gRun = true;
        gFinished = false;
        gLastPlayTime = pG->play_time;
        const Record* found = 0;
        for (int i = 0; i < gRecords; i++) {
            if (gRecord[i].playTime == pG->play_time) found = &gRecord[i];
        }
        if (pG->play_time == 0) {
            gRtaMs = 0;
            gLoadMs = 0;
            gSplits = 0;
            gEstimated = false;
            roomsStart(0);
            re4_log("speedrun: a new run");
        } else if (found) {
            gRtaMs = found->rtaMs;
            gLoadMs = found->loadMs;
            gSplits = found->splits;
            memcpy(gSplit, found->split, sizeof(Split) * gSplits);
            gEstimated = found->estimated;
            if (found->hasRooms) {
                gRooms = found->rooms;
                gRooms.current = pG->room_id;
                gRoomRingCount = 0;
            } else {
                roomsStart(gRtaMs / 100);
            }
            re4_log("speedrun: a save of play time %u: RTA %lld ms, %d splits", pG->play_time, gRtaMs, gSplits);
        } else {
            gRtaMs = (long long) pG->play_time * 1000;
            gLoadMs = 0;
            gSplits = 0;
            gEstimated = true;
            roomsStart(gRtaMs / 100);
            re4_log("speedrun: a save of play time %u without a line: RTA from its IGT", pG->play_time);
        }
        // a practice point's load: a practice run from here, its own time from now; any other load or new game: as kept
        if (gPracticePending) {
            gPractice = true;
            gPracticeStart = gRtaMs;
        } else {
            gPractice = found && pG->play_time != 0 && found->practice;
            gPracticeStart = -1;
        }
        gPracticePending = false;
        gModified = (found && pG->play_time != 0 && found->modified) || gSpeedPercent.load() != 100;
        gRandom = pG->play_time == 0 ? gRandomPending : found && found->random;
        gRandomPending = false;
        // the hits: a new game none, a save its own (as kept), a practice point's load as the save it came from
        // (a continue after a death goes on with the run's own: GameContinue keeps the play time, SYS_CONTINUE)
        if (!(wasRun && SysFlagChk(pG, SYS_CONTINUE))) {
            const bool kept = found && pG->play_time != 0;
            gHits = kept ? found->hits : 0;
            gHitsChapter = kept ? found->hitsChapter : 0;
        }
        gLastLife = -1;
        gHitQuiet = 0;
        startClock();
        gLastTick = 0;
        gWasLoading = false;
    } else if ((kind == 1 || kind == 2) && gRun && !gFinished && gSplits < kMaxSplits) {
        Split& s = gSplit[gSplits++];
        s.chapter = kind == 2 ? kEnd : value;
        s.igt = igtTenths();
        s.rta = rtaMsNow() / 100;
        s.lrt = lrtTenths();
        // (fork mod) the chapter's own kills, deaths and hits for the campaign report (the game's counts of the chapter)
        s.kills = (int) (pG->c_kill_cnt & 0x7FFFFFFF);
        s.deaths = (int) (pG->c_continue_cnt & 0x7FFF);
        s.hits = gHitsChapter;
        comparePb(s);
        gHitsChapter = 0;  // the next chapter's hits start from none
        re4_log("speedrun: split %d (%s %d): IGT %lld, RTA %lld tenths", gSplits, kind == 2 ? "end" : "chapter", value,
                s.igt, s.rta);
        if (kind == 2) {  // the story's end: both clocks stop there
            gFinalIgt = s.igt;
            gRtaMs = s.rta * 100;
            gSince = -1;
            gFinished = true;
        }
    }
}

// Once a game frame (runtime/achievements.cpp re4_achv_frame)
void re4_speedrun_frame(void)
{
    if (!pG) return;
    std::lock_guard<std::mutex> l(gLock);
    if (!gRun) return;
    if (StaFlagChk(pG, STA_TITLE)) {  // back at the title: the run ends here (a load starts it again)
        gRun = false;
        gSince = -1;
        return;
    }
    // a room change (a door, a lift, an event): the room left gets its split (not after the story's end)
    const unsigned room = pG->room_id;
    if (room != gRooms.current && room != 0) {
        if (gRooms.current != 0 && !gFinished) roomSplit(gRooms.current);
        gRooms.current = room;
    }
    // the hits: the life fell (a hit; within 20 frames of the last fall the same one), not in a sub screen or event
    const int life = (s16) pG->pl_life;
    if (gHitQuiet > 0) gHitQuiet--;
    if (gLastLife >= 0 && life < gLastLife && pG->Rno0 == 3 && !gFinished) {
        if (gHitQuiet == 0) {
            gHits++;
            gHitsChapter++;
        }
        gHitQuiet = 20;
    }
    gLastLife = pG->Rno0 == 3 ? life : -1;  // (a room's set-up: the life as it comes)
    if (pG->play_time != gLastPlayTime) {  // the game folded its clock (a save, the app's menu ...)
        gLastPlayTime = pG->play_time;
        keep(gLastPlayTime);
    }
}

// core_api.cpp pausePoint: the app holds the game (its menu, the background) or lets it go on; the game's thread
void re4_speedrun_hold(int on)
{
    std::lock_guard<std::mutex> l(gLock);
    if (on && !gHeld) {
        if (gSince >= 0) gRtaMs += nowMs() - gSince;
        gSince = -1;
        gHeld = true;
    } else if (!on && gHeld) {
        gHeld = false;
        if (gRun) startClock();
        gLastTick = 0;  // the time held is no loading
    }
}

// core_api.cpp frameHook, once a game frame after the app's hold (the game's thread): the LRT's loadings
void re4_speedrun_tick(void)
{
    if (!pG) return;
    std::lock_guard<std::mutex> l(gLock);
    const long long now = nowMs();
    if (!gRun || gHeld || gFinished || gSince < 0 || gLastTick == 0) {
        gLastTick = now;
        gWasLoading = false;
        return;
    }
    const long long gap = now - gLastTick;
    gLastTick = now;
    if (gap <= 0) return;
    // the init steps of a game, a stage or a room, a block the game waits for
    const bool loading = pG->Rno0 <= 2 || Block.stopFlagSet != 0;
    long long load = 0;
    if (loading || gWasLoading) {
        load = gap;
    } else if (gap > 150) {  // a frame far longer than one (a read that held the game's thread): beyond a frame
        load = gap - 34;
    }
    gLoadMs += load;
    gWasLoading = loading;
    if (gSpeedPercent.load(std::memory_order_relaxed) != 100) gModified = true;
    if (re4_kick_anytime()) gModified = true;  // (fork mod) the cheat "Kick anytime": no records either
    if (re4_dodge_used()) gModified = true;    // (fork mod) the dodge: no records either
    if (re4_case_reserve()) gModified = true;  // (fork mod, the fork owner's call) the reserve: no records either
}

// runtime/random_weapon.cpp: the new game now being set up got a random start weapon (its event 11 comes next)
void re4_speedrun_random(void)
{
    std::lock_guard<std::mutex> l(gLock);
    gRandomPending = true;
}

// instant_store.cpp: a practice point (slots 1..3) was loaded; the game's load event comes next
void re4_speedrun_practice_load(void)
{
    std::lock_guard<std::mutex> l(gLock);
    gPracticePending = true;
}

// Once a game frame (runtime/health_bars.cpp's frame call), the game's thread: the controlled character's speed. Its
// motion and its weapon's play `percent` / 100 as fast as the game wants them: the game's own value (a new motion,
// the slow walk, a reload's speed) is taken up whenever it changed, then scaled; back at 100 % it gets its own again.
void re4_player_speed_frame(void)
{
    static f32 base = 1.0f, written = -1.0f, wepBase = 1.0f, wepWritten = -1.0f;
    static cPlayer* who;
    static cObjWep* wepWho;
    if (!pPL) return;
    const int percent = gSpeedPercent.load(std::memory_order_relaxed);
    // (02.01.2027) a stale weapon pointer while a room change rebuilds the heaps lies above 4 GB: none then (the
    // village crash, hud_extra.cpp reloadHook)
    const unsigned long wpw = (unsigned long) pPL->Wep;
    const unsigned long wpm = wpw && !(wpw >> 32) ? (unsigned long) pPL->Wep->m_pWep : 0;
    cObjWep* wep = wpm && !(wpm >> 32) ? (cObjWep*) wpm : nullptr;
    if (pPL != who) {  // another character (a new game, Mercenaries): nothing of ours on it yet
        who = pPL;
        written = -1.0f;
    }
    if (wep != wepWho) {
        wepWho = wep;
        wepWritten = -1.0f;
    }
    if (percent == 100) {
        if (written >= 0.0f && pPL->Motion.Seq_speed == written) pPL->Motion.Seq_speed = base;
        if (wep && wepWritten >= 0.0f && wep->Motion.Seq_speed == wepWritten) wep->Motion.Seq_speed = wepBase;
        written = wepWritten = -1.0f;
        return;
    }
    const f32 f = percent / 100.0f;
    if (pPL->Motion.Seq_speed != written) base = pPL->Motion.Seq_speed;
    pPL->Motion.Seq_speed = written = base * f;
    if (wep) {
        if (wep->Motion.Seq_speed != wepWritten) wepBase = wep->Motion.Seq_speed;
        wep->Motion.Seq_speed = wepWritten = wepBase * f;
    }
}

// (fork mod) The best possible time (49, 50; gLock held): with the run's chapter start and the best segments of this
// difficulty. Final's own split may be missing (the end's segment holds it then, as the sum of best counts it).
static int bestPossible(int t)
{
    if (!gRun || !pG || gFinished) return gFinished && gSplits > 0 ? (int) (t ? gSplit[gSplits - 1].lrt
                                                                               : gSplit[gSplits - 1].rta) : -1;
    const int cur = pG->chapter;
    if (cur < 0 || cur > CHAPTER_FINAL) return -1;
    long long start = -1;
    if (cur == 0) start = 0;
    else if (gSplits > 0 && gSplit[gSplits - 1].chapter == cur - 1) start = t ? gSplit[gSplits - 1].lrt : gSplit[gSplits - 1].rta;
    if (start < 0) return -1;
    readPb();
    const int d = difficulty();
    const long long now = t ? lrtTenths() : rtaMsNow() / 100;
    const long long* best = gBestSegment[t][d];
    long long sum = start;
    // the segment now: its time so far or its best (Final merged into the end's when it has none of its own)
    int i = cur;
    long long seg = best[i];
    if (i == CHAPTER_FINAL && seg < 0) seg = best[kPbSplits - 1], i = kPbSplits - 1;
    if (seg < 0) return -1;
    const long long elapsed = now - start;
    sum += elapsed > seg ? elapsed : seg;
    for (int j = i + 1; j < kPbSplits; j++) {
        if (j == CHAPTER_FINAL && best[j] < 0) continue;  // (held by the end's)
        if (best[j] < 0) return -1;
        sum += best[j];
    }
    return (int) sum;
}

// The app's commands (core_api.cpp re4_core_cheat_action), any thread:
//   27 IGT in tenths, 28 RTA in tenths (-1 outside a run), 29 flags: bit 0 RTA runs, bit 1 the story ended, bit 2 RTA
//   estimated, bit 3 IGT runs, bits 8..15 the splits; 0x20000 + split << 2 + field: 0 its chapter (CHAPTER_NO, 255
//   the end, given as chapter << 8 | section), 1 its IGT, 2 its RTA in tenths
int re4_speedrun_command(int what)
{
    // the player's speed, also without a run: 0x182000 + percent (50..150) sets it, 39 gives it
    if (what >= 0x182000 + 50 && what <= 0x182000 + 150) {
        const int percent = what - 0x182000;
        if (gSpeedPercent.exchange(percent) != percent) re4_log("speedrun: the player's speed %d %%", percent);
        return 1;
    }
    if (what == 39) return gSpeedPercent.load();
    // the deaths: the game's continues, of the game | of the chapter << 16 (-1 outside a game)
    if (what == 44) {
        if (!pG || !pPL || StaFlagChk(pG, STA_TITLE)) return -1;
        return (int) (pG->g_continue_cnt & 0x7FFF) | (int) (pG->c_continue_cnt & 0x7FFF) << 16;
    }
    std::lock_guard<std::mutex> l(gLock);
    // the difficulty now (0 Easy, 1 Normal, 2 Professional, 3 Berserker), -1 outside a game
    if (what == 43) return pG && pPL && !StaFlagChk(pG, STA_TITLE) ? difficulty() : -1;
    // the hits taken: of the run | of the chapter << 16 (-1 outside a run)
    if (what == 48) return gRun ? (gHits & 0x7FFF) | (gHitsChapter & 0x7FFF) << 16 : -1;
    // (fork mod, the records' backup) 54: the files were replaced (an import): read them again
    if (what == 54) {
        gPbRead = gRoomPbRead = false;
        readRecords();
        re4_log("speedrun: records read again (an import)");
        return 1;
    }
    // (fork mod, the panel's extras) 51: the pesetas now (-1 outside a game)
    if (what == 51) return pG && pPL && !StaFlagChk(pG, STA_TITLE) ? (int) (pG->peseta & 0x7FFFFFFF) : -1;
    // 49 (RTA), 50 (LRT): the best possible time, tenths: the time the chapter now began, its own time or its best
    // segment (the longer), and the best segments of the chapters after it to the end; -1 while one is not known
    if (what == 49 || what == 50) return bestPossible(what - 49);
    // the sum of best: 0x30E00 + timing << 4 + difficulty its tenths (-1 none), 0x30F00 + ... how many segments are
    // known; complete with 1-1 .. 5-4 and the end (Final's own split may be missing: the end's segment holds it then)
    if ((what >= 0x30E00 && what < 0x30E20) || (what >= 0x30F00 && what < 0x30F20)) {
        readPb();
        const int t = (what >> 4) & 1, d = what & 15;  // (fork mod, 24.12.2026: was & 3, the Berserker levels' sums)
        if (d >= kDiffs) return -1;
        long long sum = 0;
        int known = 0;
        for (int i = 0; i < kPbSplits; i++) {
            if (gBestSegment[t][d][i] >= 0) {
                sum += gBestSegment[t][d][i];
                known++;
            }
        }
        if (what >= 0x30F00) return known;
        return known ? (int) sum : -1;
    }
    // the personal bests, also without a run: 0x30000 + difficulty << 6 + split << 1 + 0 the best total, + 1 the best
    // segment (tenths, -1 none); 0x30200 + difficulty clears that difficulty's (4: all of them), 1 done
    // (+ 0x800: the LRT's bests, here and for the rooms' count; 0x140000.. the LRT's room bests)
    // (fork mod, 24.12.2026) difficulties 8 and 9 (Berserker V with 1.5x and 1x ammunition) past 0x30200's commands:
    // 0x30400 + (difficulty - 8) << 6 + split << 1, the LRT's 0x30500 + ...
    if ((what >= 0x30400 && what < 0x30400 + ((kDiffs - 8) << 6)) || (what >= 0x30500 && what < 0x30500 + ((kDiffs - 8) << 6))) {
        readPb();
        const int t = what >= 0x30500, d = 8 + ((what >> 6) & 3), i = (what >> 1) & 31;
        if (i >= kPbSplits || d >= kDiffs) return -1;
        return (int) ((what & 1) ? gBestSegment[t][d][i] : gBestTotal[t][d][i]);
    }
    if ((what >= 0x30000 && what < 0x30000 + (8 << 6)) || (what >= 0x30800 && what < 0x30800 + (8 << 6))) {
        readPb();
        const int t = what >= 0x30800, d = (what >> 6) & 7, i = (what >> 1) & 31;
        if (i >= kPbSplits) return -1;
        return (int) ((what & 1) ? gBestSegment[t][d][i] : gBestTotal[t][d][i]);
    }
    // the room bests: 0x30300 + difficulty: how many; 0x100000 + difficulty << 16 + index << 2 + 0 room_id << 8 |
    // visit, + 1 the best total, + 2 the best time in the room (in the order of room and visit)
    if ((what >= 0x30300 && what < 0x30300 + kDiffs) || (what >= 0x30B00 && what < 0x30B00 + kDiffs)) {
        readRoomPb();
        const unsigned t = what >= 0x30B00, d = (what & 0xFF);
        return roomBestLower(t << 28 | (d + 1) << 24) - roomBestLower(t << 28 | d << 24);
    }
    // (fork mod, 24.12.2026) difficulties 8 and 9: 0x1C0000 + LRT << 17 + (difficulty - 8) << 16 + index << 2 + field
    if (what >= 0x1C0000 && what < 0x200000) {
        readRoomPb();
        const unsigned t = (what >> 17) & 1, d = 8 + ((what >> 16) & 1);
        if (d >= (unsigned) kDiffs) return -1;
        const int index = (what & 0xFFFF) >> 2, field = what & 3;
        const int at = roomBestLower(t << 28 | d << 24) + index;
        if (at >= roomBestLower(t << 28 | (d + 1) << 24)) return -1;
        const RoomBest& e = gRoomBest[at];
        return field == 0 ? (int) (e.key & 0xFFFFFF) : (int) (field == 1 ? e.total : e.inRoom);
    }
    if (what >= 0x100000 && what < 0x100000 + (2 << 19)) {  // (fork mod: the LRT's at 1 << 19, eight difficulties)
        readRoomPb();
        const unsigned t = (what >> 19) & 1, d = (what >> 16) & 7;
        if (d >= (unsigned) kDiffs) return -1;
        const int index = (what & 0xFFFF) >> 2, field = what & 3;
        const int at = roomBestLower(t << 28 | d << 24) + index;
        if (at >= roomBestLower(t << 28 | (d + 1) << 24)) return -1;
        const RoomBest& e = gRoomBest[at];
        return field == 0 ? (int) (e.key & 0xFFFFFF) : (int) (field == 1 ? e.total : e.inRoom);
    }
    if (what >= 0x30200 && what <= 0x30200 + kDiffs) {
        readPb();
        readRoomPb();
        const int d = what - 0x30200;
        for (int k = 0; k < kDiffs; k++) {
            if (d != kDiffs && k != d) continue;
            for (unsigned t = 0; t < 2; t++) {
                for (int i = 0; i < kPbSplits; i++) gBestTotal[t][k][i] = gBestSegment[t][k][i] = -1;
                const int from = roomBestLower(t << 28 | (unsigned) k << 24);
                const int to = roomBestLower(t << 28 | (unsigned) (k + 1) << 24);
                memmove(&gRoomBest[from], &gRoomBest[to], sizeof(RoomBest) * (gRoomBests - to));
                gRoomBests -= to - from;
            }
        }
        writePb();
        writeRoomPb();
        re4_log("speedrun: personal bests cleared (%s)", d == kDiffs ? "all" : "one difficulty");
        return 1;
    }
    if (!gRun) return -1;
    switch (what) {
    case 27: {
        const long long t = igtTenths();
        return t < 0 ? -1 : (int) t;
    }
    case 28:
        return (int) (rtaMsNow() / 100);
    case 38:  // the practice point's time: RTA tenths since it was loaded (-1 not a practice run)
        return gPractice && gPracticeStart >= 0 ? (int) ((rtaMsNow() - gPracticeStart) / 100) : -1;
    case 33:  // LRT tenths
        return (int) lrtTenths();
    case 34: {  // LRT tenths when the chapter now began (as 32)
        const int now = pG ? pG->chapter : 0;
        if (now == 0) return 0;
        if (gSplits > 0 && (gSplit[gSplits - 1].chapter == now - 1 || gFinished)) return (int) gSplit[gSplits - 1].lrt;
        return -1;
    }
    case 30:  // the room splits so far
        return gRooms.count;
    case 31: {  // the chapter now (chapter << 8 | section, 255 << 8 after the story's end) for the panel's top line
        if (gFinished) return kEnd << 8;
        if (pG && pG->chapter > CHAPTER_FINAL) return -1;
        int chap = 0, sect = 0;
        getChapterSection(pG ? pG->chapter : 0, &chap, &sect);
        return chap << 8 | sect;
    }
    case 32: {  // RTA tenths when the chapter now began: its split before (0 for 1-1), -1 not known (a save from before)
        const int now = pG ? pG->chapter : 0;
        if (now == 0) return 0;
        if (gSplits > 0 && gSplit[gSplits - 1].chapter == now - 1) return (int) gSplit[gSplits - 1].rta;
        if (gFinished && gSplits > 0) return (int) gSplit[gSplits - 1].rta;
        return -1;
    }
    case 29: {
        int flags = gSplits << 8;
        if (gSince >= 0) flags |= 1;
        if (gFinished) flags |= 2;
        if (gEstimated) flags |= 4;
        if (!gFinished && !re4_instant_clock_paused() && !gHeld) flags |= 8;
        if (gSince >= 0 && !gWasLoading) flags |= 16;  // LRT runs (not in a loading)
        if (gPractice) flags |= 32;                      // a practice run
        if (gModified) flags |= 64;                      // the speed was changed in this run
        if (gRandom) flags |= 128;                       // a random start weapon
        return flags;
    }
    default:
        break;
    }
    // the LRT of the chapter splits (0x20400 + split << 2 + 0 LRT, 1 its delta << 3 | flags) and of the newest room
    // splits (0x20C00 + i << 2 + the same)
    if ((what >= 0x20400 && what < 0x20400 + (kMaxSplits << 2)) || (what >= 0x20C00 && what < 0x20C00 + (kRoomRing << 2))) {
        const bool room = what >= 0x20C00;
        const int i = (what - (room ? 0x20C00 : 0x20400)) >> 2, field = what & 3;
        if (i >= (room ? gRoomRingCount : gSplits)) return -1;
        const long long lrt = room ? gRoomRing[i].lrt : gSplit[i].lrt;
        long long dl = room ? gRoomRing[i].deltaL : gSplit[i].deltaL;
        const int fl = room ? gRoomRing[i].flagsL : gSplit[i].flagsL;
        if (field == 0) return (int) lrt;
        if (field != 1) return -1;
        dl = dl > 0x0FFFFFFF ? 0x0FFFFFFF : dl < -0x0FFFFFFF ? -0x0FFFFFFF : dl;
        return (int) (dl * 8) | (fl & 7);
    }
    // the newest room splits: 0x20800 + i << 2 (0 the newest) + 0 room_id << 8 | visit, 1 IGT, 2 RTA, 3 delta << 3 | flags
    if (what >= 0x20800 && what < 0x20800 + (kRoomRing << 2)) {
        const int i = (what - 0x20800) >> 2, field = what & 3;
        if (i >= gRoomRingCount) return -1;
        const RoomSplit& r = gRoomRing[i];
        if (field == 0) return (int) (r.room << 8 | r.visit);
        if (field == 3) {
            long long dl = r.delta;
            dl = dl > 0x0FFFFFFF ? 0x0FFFFFFF : dl < -0x0FFFFFFF ? -0x0FFFFFFF : dl;
            return (int) (dl * 8) | (r.flags & 7);
        }
        return (int) (field == 1 ? r.igt : r.rta);
    }
    if (what >= 0x20000 && what < 0x20000 + (kMaxSplits << 2)) {
        const int i = (what - 0x20000) >> 2, field = what & 3;
        if (i >= gSplits) return -1;
        const Split& s = gSplit[i];
        if (field == 0) {
            if (s.chapter == kEnd) return kEnd << 8;
            int chap = 0, sect = 0;
            getChapterSection(s.chapter, &chap, &sect);
            return chap << 8 | sect;
        }
        if (field == 3) {  // the delta << 3 | the flags (the delta clamped to about 74 hours)
            long long dl = s.delta;
            dl = dl > 0x0FFFFFFF ? 0x0FFFFFFF : dl < -0x0FFFFFFF ? -0x0FFFFFFF : dl;
            return (int) (dl * 8) | (s.flags & 7);
        }
        return (int) (field == 1 ? s.igt : s.rta);
    }
    // (fork mod, the campaign report) 0x21000 + split << 2 + field: 0 the chapter's kills, 1 its deaths, 2 its hits
    // (-1 not known: a split of a record from before)
    if (what >= 0x21000 && what < 0x21000 + (kMaxSplits << 2)) {
        const int i = (what - 0x21000) >> 2, field = what & 3;
        if (i >= gSplits || field > 2) return -1;
        const Split& s = gSplit[i];
        return field == 0 ? s.kills : field == 1 ? s.deaths : s.hits;
    }
    return -1;
}

}  // extern "C"
