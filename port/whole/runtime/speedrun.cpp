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
// Nothing of the game changes; the events and the frame come through runtime/achievements.cpp (patch 0279), the pause
// through core_api.cpp. The app reads it with the cheat commands 27..29 and 0x20000 + split << 2 + field (core_api.cpp).
#include "types.h"
#include "global.h"
#include "sce.h"
#include "dolphin/os.h"

#include <mutex>
#include <stdio.h>
#include <string.h>
#include <time.h>

extern GLOBAL_WK* pG;

extern "C" {
int re4_berserker_on(void);  // runtime/berserker.cpp: the game is Berserker
void re4_log(const char* fmt, ...);
const char* re4_data_dir(void);
int re4_instant_clock_paused(void);  // runtime/instant_game.cpp: the app's menu folded the game's clock
}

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
};

// The personal bests: [difficulty][split] (split = CHAPTER_NO 0..18, 19 the story's end), tenths, -1 none
constexpr int kDiffs = 4, kPbSplits = 20;  // 0 Easy (and Very easy), 1 Normal, 2 Professional, 3 Berserker
long long gBestTotal[kDiffs][kPbSplits], gBestSegment[kDiffs][kPbSplits];
bool gPbRead;

// The room splits' state of a run: how many, when the room now was entered, how often each room was left
constexpr int kMaxRooms = 256;
struct Rooms {
    int count;            // room splits so far
    long long entry;      // RTA tenths when the room now was entered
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
};

// The newest room splits for the app (newest first), not kept with the saves
struct RoomSplit {
    unsigned room, visit;
    long long igt, rta, delta;
    int flags;
};
constexpr int kRoomRing = 8;
RoomSplit gRoomRing[kRoomRing];
int gRoomRingCount;
Rooms gRooms;
// the room bests, sorted by key d << 24 | room << 8 | visit: the best total and the best time in the room (tenths, -1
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
    char line[2048];
    while (gRecords < kMaxRecords && fgets(line, sizeof(line), f)) {
        Record& r = gRecord[gRecords];
        int est = 0, used = 0;
        // "V2 ..." (the personal bests' delta and flags with each split), else the first form
        const bool v3 = line[0] == 'V' && line[1] == '3' && line[2] == ' ';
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
            if (v2) {
                ok = sscanf(p, " %d %lld %lld %lld %d%n", &sp.chapter, &sp.igt, &sp.rta, &sp.delta, &sp.flags, &n) == 5;
            } else {
                ok = sscanf(p, " %d %lld %lld%n", &sp.chapter, &sp.igt, &sp.rta, &n) == 3;
            }
            p += n;
        }
        r.hasRooms = false;
        if (ok && v3) {  // " R <count> <entry> <current> <rooms> [<room> <visits>]..."
            int n = 0;
            Rooms& rm = r.rooms;
            if (sscanf(p, " R %d %lld %u %d%n", &rm.count, &rm.entry, &rm.current, &rm.rooms, &n) == 4 && rm.rooms >= 0
                && rm.rooms <= kMaxRooms) {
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
        fprintf(f, "%s %u %lld %d %d", r.hasRooms ? "V3" : "V2", r.playTime, r.rtaMs, r.estimated ? 1 : 0, r.splits);
        for (int k = 0; k < r.splits; k++) {
            const Split& sp = r.split[k];
            fprintf(f, " %d %lld %lld %lld %d", sp.chapter, sp.igt, sp.rta, sp.delta, sp.flags);
        }
        if (r.hasRooms) {
            const Rooms& rm = r.rooms;
            fprintf(f, " R %d %lld %u %d", rm.count, rm.entry, rm.current, rm.rooms);
            for (int k = 0; k < rm.rooms; k++) fprintf(f, " %u %u", (unsigned) rm.room[k], (unsigned) rm.visits[k]);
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
    if (re4_berserker_on()) return 3;
    if (pG->game_mode == 6) return 2;
    if (pG->game_mode == 5) return 1;
    return 0;
}

int pbIndex(int chapter)
{
    return chapter == kEnd ? kPbSplits - 1 : chapter >= 0 && chapter < kPbSplits - 1 ? chapter : -1;
}

void pbPath(char* out, size_t size, const char* suffix)
{
    snprintf(out, size, "%s/speedrun_pb.txt%s", re4_data_dir(), suffix);
}

// speedrun_pb.txt: one best a line, "<difficulty> <split> <best total> <best segment>" (tenths, -1 none)
void readPb()
{
    if (gPbRead) return;
    gPbRead = true;
    for (int d = 0; d < kDiffs; d++) {
        for (int i = 0; i < kPbSplits; i++) gBestTotal[d][i] = gBestSegment[d][i] = -1;
    }
    char file[512];
    pbPath(file, sizeof(file), "");
    FILE* f = fopen(file, "r");
    if (!f) return;
    int d, i, n = 0;
    long long total, segment;
    while (fscanf(f, "%d %d %lld %lld", &d, &i, &total, &segment) == 4) {
        if (d >= 0 && d < kDiffs && i >= 0 && i < kPbSplits) {
            gBestTotal[d][i] = total;
            gBestSegment[d][i] = segment;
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
    for (int d = 0; d < kDiffs; d++) {
        for (int i = 0; i < kPbSplits; i++) {
            if (gBestTotal[d][i] >= 0 || gBestSegment[d][i] >= 0) {
                fprintf(f, "%d %d %lld %lld\n", d, i, gBestTotal[d][i], gBestSegment[d][i]);
            }
        }
    }
    fclose(f);
    rename(tmp, file);
}

// A new split `s` (the last of gSplit): its difference to the best total there, and the bests it beats
void comparePb(Split& s)
{
    readPb();
    s.delta = 0;
    s.flags = 0;
    const int i = pbIndex(s.chapter);
    if (i < 0) return;
    const int d = difficulty();
    if (gBestTotal[d][i] >= 0) {
        s.delta = s.rta - gBestTotal[d][i];
        s.flags |= 1;
    }
    // the segment: from the split before it of this run, when that is the chapter just before (else none)
    long long segment = -1;
    if (gSplits == 1) {
        if (i == 0) segment = s.rta;  // 1-1 from the new game's start
    } else {
        const Split& before = gSplit[gSplits - 2];
        const int b = pbIndex(before.chapter);
        // the chapter just before; the end after Final (or 5-4)
        if (b >= 0 && (b == i - 1 || (i == kPbSplits - 1 && b >= kPbSplits - 3))) segment = s.rta - before.rta;
    }
    if (segment >= 0 && (gBestSegment[d][i] < 0 || segment < gBestSegment[d][i])) s.flags |= 2;
    if (!(s.flags & 1) || s.delta < 0) s.flags |= 4;
    if (gEstimated) {  // an estimated RTA compares, sets nothing
        s.flags &= ~6;
        return;
    }
    bool changed = false;
    if (s.flags & 2) {
        gBestSegment[d][i] = segment;
        changed = true;
    }
    if (s.flags & 4) {
        gBestTotal[d][i] = s.rta;
        changed = true;
    }
    if (changed) {
        writePb();
        re4_log("speedrun: personal best, difficulty %d split %d: total %lld, segment %lld tenths", d, i,
                gBestTotal[d][i], gBestSegment[d][i]);
    }
}

void roomPbPath(char* out, size_t size, const char* suffix)
{
    snprintf(out, size, "%s/speedrun_pb_rooms.txt%s", re4_data_dir(), suffix);
}

// speedrun_pb_rooms.txt: "<difficulty> <room_id> <visit> <best total> <best time in the room>" a line (tenths, -1 none)
void readRoomPb()
{
    if (gRoomPbRead) return;
    gRoomPbRead = true;
    char file[512];
    roomPbPath(file, sizeof(file), "");
    FILE* f = fopen(file, "r");
    if (!f) return;
    int d;
    unsigned room, visit;
    long long total, inRoom;
    while (fscanf(f, "%d %u %u %lld %lld", &d, &room, &visit, &total, &inRoom) == 5) {
        if (d >= 0 && d < kDiffs && room < 0x10000 && visit > 0 && visit < 256) {
            roomBestSet((unsigned) d << 24 | room << 8 | visit, total, inRoom);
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
        fprintf(f, "%u %u %u %lld %lld\n", e.key >> 24, (e.key >> 8) & 0xFFFF, e.key & 0xFF, e.total, e.inRoom);
    }
    fclose(f);
    rename(tmp, file);
}

// A new room: the run's room state starts there (a new game, a load without its room state)
void roomsStart(long long entryTenths)
{
    memset(&gRooms, 0, sizeof(gRooms));
    gRooms.entry = entryTenths;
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
    s.delta = 0;
    s.flags = 0;
    const long long inRoom = s.rta - gRooms.entry;
    readRoomPb();
    const unsigned key = (unsigned) difficulty() << 24 | from << 8 | s.visit;
    const int at2 = roomBestLower(key);
    const bool known = at2 < gRoomBests && gRoomBest[at2].key == key;
    const long long bestTotal = known ? gRoomBest[at2].total : -1;
    const long long bestIn = known ? gRoomBest[at2].inRoom : -1;
    if (bestTotal >= 0) {
        s.delta = s.rta - bestTotal;
        s.flags |= 1;
    }
    if (inRoom >= 0 && (bestIn < 0 || inRoom < bestIn)) s.flags |= 2;
    if (bestTotal < 0 || s.delta < 0) s.flags |= 4;
    if (gEstimated) {
        s.flags &= ~6;
    } else if (s.flags & 6) {
        roomBestSet(key, (s.flags & 4) ? s.rta : bestTotal, (s.flags & 2) ? inRoom : bestIn);
        writeRoomPb();
    }
    memmove(&gRoomRing[1], &gRoomRing[0], sizeof(RoomSplit) * (kRoomRing - 1));
    gRoomRing[0] = s;
    if (gRoomRingCount < kRoomRing) gRoomRingCount++;
    gRooms.count++;
    gRooms.entry = s.rta;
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
        gRun = true;
        gFinished = false;
        gLastPlayTime = pG->play_time;
        const Record* found = 0;
        for (int i = 0; i < gRecords; i++) {
            if (gRecord[i].playTime == pG->play_time) found = &gRecord[i];
        }
        if (pG->play_time == 0) {
            gRtaMs = 0;
            gSplits = 0;
            gEstimated = false;
            roomsStart(0);
            re4_log("speedrun: a new run");
        } else if (found) {
            gRtaMs = found->rtaMs;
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
            gSplits = 0;
            gEstimated = true;
            roomsStart(gRtaMs / 100);
            re4_log("speedrun: a save of play time %u without a line: RTA from its IGT", pG->play_time);
        }
        startClock();
    } else if ((kind == 1 || kind == 2) && gRun && !gFinished && gSplits < kMaxSplits) {
        Split& s = gSplit[gSplits++];
        s.chapter = kind == 2 ? kEnd : value;
        s.igt = igtTenths();
        s.rta = rtaMsNow() / 100;
        comparePb(s);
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
    }
}

// The app's commands (core_api.cpp re4_core_cheat_action), any thread:
//   27 IGT in tenths, 28 RTA in tenths (-1 outside a run), 29 flags: bit 0 RTA runs, bit 1 the story ended, bit 2 RTA
//   estimated, bit 3 IGT runs, bits 8..15 the splits; 0x20000 + split << 2 + field: 0 its chapter (CHAPTER_NO, 255
//   the end, given as chapter << 8 | section), 1 its IGT, 2 its RTA in tenths
int re4_speedrun_command(int what)
{
    std::lock_guard<std::mutex> l(gLock);
    // the personal bests, also without a run: 0x30000 + difficulty << 6 + split << 1 + 0 the best total, + 1 the best
    // segment (tenths, -1 none); 0x30200 + difficulty clears that difficulty's (4: all of them), 1 done
    if (what >= 0x30000 && what < 0x30000 + (kDiffs << 6)) {
        readPb();
        const int d = (what >> 6) & 3, i = (what >> 1) & 31;
        if (i >= kPbSplits) return -1;
        return (int) ((what & 1) ? gBestSegment[d][i] : gBestTotal[d][i]);
    }
    // the room bests: 0x30300 + difficulty: how many; 0x100000 + difficulty << 16 + index << 2 + 0 room_id << 8 |
    // visit, + 1 the best total, + 2 the best time in the room (in the order of room and visit)
    if (what >= 0x30300 && what < 0x30300 + kDiffs) {
        readRoomPb();
        const unsigned d = what - 0x30300;
        return roomBestLower((d + 1) << 24) - roomBestLower(d << 24);
    }
    if (what >= 0x100000 && what < 0x100000 + (kDiffs << 16)) {
        readRoomPb();
        const unsigned d = (what >> 16) & 3;
        const int index = (what & 0xFFFF) >> 2, field = what & 3;
        const int at = roomBestLower(d << 24) + index;
        if (at >= roomBestLower((d + 1) << 24)) return -1;
        const RoomBest& e = gRoomBest[at];
        return field == 0 ? (int) (e.key & 0xFFFFFF) : (int) (field == 1 ? e.total : e.inRoom);
    }
    if (what >= 0x30200 && what <= 0x30200 + kDiffs) {
        readPb();
        readRoomPb();
        const int d = what - 0x30200;
        for (int k = 0; k < kDiffs; k++) {
            if (d != kDiffs && k != d) continue;
            for (int i = 0; i < kPbSplits; i++) gBestTotal[k][i] = gBestSegment[k][i] = -1;
            const int from = roomBestLower((unsigned) k << 24), to = roomBestLower((unsigned) (k + 1) << 24);
            memmove(&gRoomBest[from], &gRoomBest[to], sizeof(RoomBest) * (gRoomBests - to));
            gRoomBests -= to - from;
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
        return flags;
    }
    default:
        break;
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
    return -1;
}

}  // extern "C"
