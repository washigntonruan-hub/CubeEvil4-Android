// The difficulty counter (fork mod, 13.12.2026): the values for the app's text over the picture (CoreActivity
// updateDaCounter; the menu's Cheats & Mods, ENEMIES AND WORLD, "Difficulty counter", off by default):
//
//     RANK 5 (5500)     the adaptive difficulty: the rank the game uses (GLOBAL_WK::Game_level, 1..10) and, in
//                       brackets, its exact points (GLOBAL_WK::point, 0..10999; the rank is point / 1000, Normal starts
//                       at 5500; Professional keeps the rank at 10)
//     KILLS 12          the enemies killed in this chapter (GLOBAL_WK::c_kill_cnt: em_set EmSetDieCnt counts it up,
//                       sce_com SceChapterEnd clears it with the chapter's other counters, the chapter end's result
//                       screen shows it; it is in the saved block, so a loaded save goes on with its count)
//
// Nothing of the game changes: the app asks for the three values twice a second through the cheat command 26
// (core_api.cpp re4_core_cheat_action, like the play time's 25), which also reaches a core in its own process. The app
// draws the text itself (an Android TextView like the Information HUD), so no game drawing is involved.
#include "types.h"
#include "global.h"
#include "player.h"
#include "sce.h"

#include <atomic>
#include <time.h>

extern GLOBAL_WK* pG;

extern "C" void re4_log(const char* fmt, ...);

// The command 26's answer, any thread: -1 outside a game (no game state, the title), else the three values packed:
// bits 0..13 the points (0..10999), bits 14..17 the rank (0..15), bits 18..30 the chapter's kills (up to 8191)
extern "C" int re4_da_counter_status(void)
{
    if (!pG || !pPL || StaFlagChk(pG, STA_TITLE)) {
        return -1;
    }
    int point = (int) pG->point;
    int rank = (int) pG->Game_level;
    unsigned kills = (unsigned) pG->c_kill_cnt;
    point = point < 0 ? 0 : point > 0x3FFF ? 0x3FFF : point;
    rank = rank < 0 ? 0 : rank > 15 ? 15 : rank;
    kills = kills > 0x1FFF ? 0x1FFF : kills;
    // for an error report: the rank's changes and a chapter's new start (the first lines only)
    static int lastRank = -1;
    static unsigned lastKills, lines;
    if (lines < 80 && (rank != lastRank || kills < lastKills)) {
        lines++;
        re4_log("difficulty counter: rank %d (%d points), %u kills this chapter", rank, point, kills);
    }
    lastRank = rank;
    lastKills = kills;
    return point | rank << 14 | (int) (kills << 18);
}

// ---------------------------------------------------------------------------------------------------------------------
// The rank graph (fork mod, 14.12.2026, wish of the fork's owner): the difficulty's points (GLOBAL_WK::point) through
// the chapter now, for the app's page "Rank graph" (CoreMenu). Sampled once a second of play on the game's thread
// (re4_rank_graph_frame, from runtime/health_bars.cpp's frame call, so only while the game plays); a new chapter (or
// a game loaded or begun) starts it again. At most kGraphMax samples: when full, two neighbours become one (their mean)
// and a sample stands for twice the time, so a long chapter still fits whole. The app reads it with the cheat commands
// 36 (count | seconds a sample << 16, -1 none), 37 (the chapter: chapter << 8 | section) and 0x181000 + k (samples 2k
// and 2k + 1 in bits 0..13 and 14..27; 0x3FFF where there is none).
namespace {

constexpr int kGraphMax = 1200;
std::atomic<int> gGraphCount(0), gGraphSeconds(1), gGraphChapter(-1);
std::atomic<int> gGraph[kGraphMax];
long long gGraphNext;      // monotonic ms of the next sample
long long gGraphSum;       // points summed since the last sample (and how many frames)
int gGraphFrames;
int gGraphKey = -1;        // chapter now and the game's start it belongs to

long long graphNowMs()
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long) t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

}  // namespace

extern "C" void re4_rank_graph_frame(void)
{
    if (!pG || !pPL || StaFlagChk(pG, STA_TITLE)) {
        gGraphKey = -1;  // the title: the next game starts a new graph
        return;
    }
    const long long now = graphNowMs();
    const int key = pG->chapter;
    if (key != gGraphKey) {  // a new chapter (or a game begun or loaded)
        gGraphKey = key;
        gGraphCount.store(0);
        gGraphSeconds.store(1);
        int chap = 0, sect = 0;
        if (key >= 0 && key <= CHAPTER_FINAL) getChapterSection(key, &chap, &sect);
        gGraphChapter.store(key >= 0 && key <= CHAPTER_FINAL ? (chap << 8 | sect) : -1);
        gGraphSum = 0;
        gGraphFrames = 0;
        gGraphNext = now;  // the first sample at once
    }
    int point = (int) pG->point;
    point = point < 0 ? 0 : point > 0x3FFE ? 0x3FFE : point;
    gGraphSum += point;
    gGraphFrames++;
    if (now < gGraphNext) return;
    if (now - gGraphNext > 5000) gGraphNext = now;  // a long stop (a menu, a loading): no catching up
    const int seconds = gGraphSeconds.load();
    gGraphNext += 1000LL * seconds;
    int n = gGraphCount.load();
    if (n == kGraphMax) {  // full: two neighbours become one, a sample stands for twice the time
        for (int i = 0; i < kGraphMax / 2; i++) {
            gGraph[i].store((gGraph[2 * i].load() + gGraph[2 * i + 1].load()) / 2);
        }
        n = kGraphMax / 2;
        gGraphSeconds.store(seconds * 2);
    }
    gGraph[n].store((int) (gGraphSum / (gGraphFrames > 0 ? gGraphFrames : 1)));
    gGraphCount.store(n + 1);
    gGraphSum = 0;
    gGraphFrames = 0;
}

// The app's commands (core_api.cpp re4_core_cheat_action), any thread
extern "C" int re4_rank_graph_command(int what)
{
    if (what == 36) {
        const int n = gGraphCount.load();
        return gGraphKey < 0 && n == 0 ? -1 : (n | gGraphSeconds.load() << 16);
    }
    if (what == 37) return gGraphChapter.load();
    if (what >= 0x181000 && what < 0x181000 + kGraphMax / 2) {
        const int k = what - 0x181000, n = gGraphCount.load();
        const int a = 2 * k < n ? gGraph[2 * k].load() : 0x3FFF, b = 2 * k + 1 < n ? gGraph[2 * k + 1].load() : 0x3FFF;
        return (a & 0x3FFF) | (b & 0x3FFF) << 14;
    }
    return -1;
}
