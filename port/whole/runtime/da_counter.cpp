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
