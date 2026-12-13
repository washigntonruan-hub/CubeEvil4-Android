// The difficulty counter (fork mod, 13.12.2026; the app menu's Cheats & Mods, ENEMIES AND WORLD, "Difficulty counter",
// off by default): two lines in the top left corner of the picture while the game is in play:
//
//     RANK 5 (5500)     the adaptive difficulty: the rank the game uses (GLOBAL_WK::Game_level, 1..10) and, in
//                       brackets, its exact points (GLOBAL_WK::point, 0..10999; the rank is point / 1000, Normal starts
//                       at 5500; Professional keeps the rank at 10)
//     KILLS 12          the enemies killed in this chapter (GLOBAL_WK::c_kill_cnt: em_set EmSetDieCnt counts it up,
//                       sce_com SceChapterEnd clears it with the chapter's other counters, the chapter end's result
//                       screen shows it; it is in the saved block, so a loaded save goes on with its count)
//
// Nothing of the game changes: the counter only reads the two values. It is drawn like the enemy health bars
// (runtime/health_bars.cpp): re4_health_bars_call (patch 0238, after the HUD's move) calls re4_da_counter() once a
// game frame, which queues one entry into the HUD's ordering table 0x13 just below the health bars' slot, so the
// game's own HUD (life meter, ammo, messages) stays on top. The letters are a small 5 x 7 dot font of this file (each
// dot one flat quad through re4_hud_quad), so GLES, Vulkan and HD texture packs show the same, and no game texture is
// needed. Hidden where the health bars are hidden (re4_hud_off_now: events, films, sub screens, the title ...) and in
// the app's recording mode.
//
// Switch: the app (CoreBridge.setDaCounter -> re4_core_set_da_counter); on the PC RE4_DA_COUNTER=1 switches it on from
// the start when the app has not sent its setting.
#include "types.h"
#include "global.h"
#include "player.h"
#include "trans.h"
#include "trans_ot.h"
#include "gx.h"

#include <atomic>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern GLOBAL_WK* pG;

extern "C" void re4_log(const char* fmt, ...);
extern "C" int re4_hud_off_now(void);                                       // runtime/health_bars.cpp
extern "C" int re4_recording_mode(void);                                    // runtime/photo_mode.cpp
extern "C" void re4_hud_quads_begin(f32 vw, f32 vh, int quads);             // runtime/health_bars.cpp
extern "C" void re4_hud_quad(f32 x0, f32 y0, f32 x1, f32 y1, u8 r, u8 g, u8 b, u8 a);
extern "C" void re4_hud_quads_end(void);

namespace {

// -1: the app has not sent its setting yet (RE4_DA_COUNTER decides), else 0 / 1
std::atomic<int> gOn(-1);

bool wanted()
{
    int on = gOn.load(std::memory_order_acquire);
    if (on < 0) {
        const char* v = getenv("RE4_DA_COUNTER");
        on = v && *v == '1' ? 1 : 0;
        int none = -1;
        if (gOn.compare_exchange_strong(none, on) && on) {
            re4_log("difficulty counter: on (RE4_DA_COUNTER)");
        }
        on = gOn.load(std::memory_order_acquire);
    }
    return on > 0;
}

// The dot font: 7 rows of 5 dots, the highest of the 5 bits the left dot
struct Glyph {
    char c;
    u8 row[7];
};

const Glyph kFont[] = {
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
    {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
};

const u8* glyphOf(char c)
{
    for (unsigned i = 0; i < sizeof(kFont) / sizeof(kFont[0]); i++) {
        if (kFont[i].c == c) {
            return kFont[i].row;
        }
    }
    return 0;  // a space (or a letter the font lacks): nothing drawn, its place kept
}

int dotsOf(const char* s)
{
    int n = 0;
    for (; *s; s++) {
        const u8* g = glyphOf(*s);
        for (int y = 0; g && y < 7; y++) {
            for (u8 bits = g[y]; bits; bits &= (u8) (bits - 1)) {
                n++;
            }
        }
    }
    return n;
}

constexpr int kLines = 2;

struct Line {
    char text[24];
    u8 r, g, b;
};

struct Frame {
    f32 vw, vh;  // the viewport (the ortho projection's size)
    f32 x, y;    // the text's top left corner
    f32 dot;     // a dot's size
    int quads;   // the backing and every dot
    Line line[kLines];
};

// The rank's colour: easy ranks green, the middle white, the hard ones orange, the hardest red
void rankColour(int rank, Line& l)
{
    if (rank <= 3) {
        l.r = 140, l.g = 230, l.b = 120;
    } else if (rank <= 6) {
        l.r = 240, l.g = 240, l.b = 240;
    } else if (rank <= 8) {
        l.r = 250, l.g = 170, l.b = 60;
    } else {
        l.r = 245, l.g = 80, l.b = 60;
    }
}

// The table 0x13 entry
void draw(void* data)
{
    const Frame* f = (const Frame*) data;
    if (!f || f->quads <= 0) {
        return;
    }
    const f32 d = f->dot, advance = 6.0f * d, lineH = 10.0f * d;
    int widest = 0;
    for (int i = 0; i < kLines; i++) {
        const int len = (int) strlen(f->line[i].text);
        widest = len > widest ? len : widest;
    }
    re4_hud_quads_begin(f->vw, f->vh, f->quads);
    // a dark, half transparent backing, so the dots read on snow and on dark walls alike
    const f32 pad = 2.0f * d;
    re4_hud_quad(f->x - pad, f->y - pad, f->x + widest * advance - d + pad, f->y + (kLines - 1) * lineH + 7.0f * d + pad,
                 0, 0, 0, 140);
    for (int i = 0; i < kLines; i++) {
        const Line& l = f->line[i];
        const f32 y0 = f->y + i * lineH;
        for (int k = 0; l.text[k]; k++) {
            const u8* g = glyphOf(l.text[k]);
            const f32 x0 = f->x + k * advance;
            for (int y = 0; g && y < 7; y++) {
                for (int x = 0; x < 5; x++) {
                    if (g[y] & (0x10 >> x)) {
                        re4_hud_quad(x0 + x * d, y0 + y * d, x0 + (x + 1) * d, y0 + (y + 1) * d, l.r, l.g, l.b, 235);
                    }
                }
            }
        }
    }
    re4_hud_quads_end();
}

// For an error report: the rank's and the chapter's changes (the first lines)
void logChanges(int rank, int point, unsigned kills)
{
    static int lastRank = -1;
    static unsigned lastKills, lines;
    if (lines >= 80) {
        return;
    }
    if (rank != lastRank) {
        lines++;
        re4_log("difficulty counter: rank %d (%d points), %u kills this chapter, r%03x", rank, point, kills,
                (unsigned) pG->room_id);
    } else if (kills < lastKills) {
        lines++;
        re4_log("difficulty counter: the chapter's kills start again (%u -> %u), chapter %u, r%03x", lastKills, kills,
                (unsigned) pG->chapter, (unsigned) pG->room_id);
    }
    lastRank = rank;
    lastKills = kills;
}

}  // namespace

extern "C" {

// The app (CoreBridge.setDaCounter): the menu's switch; any thread, the game frames read it
void re4_core_set_da_counter(int on)
{
    const int now = on ? 1 : 0;
    if (gOn.exchange(now, std::memory_order_acq_rel) != now) {
        re4_log("difficulty counter: %s (the app's switch)", now ? "on" : "off");
    }
}

// re4_health_bars_call (runtime/health_bars.cpp, patch 0238): once a game frame, after the HUD's move
void re4_da_counter(void)
{
    if (!pG || !pPL || !wanted() || re4_hud_off_now() || re4_recording_mode()) {
        return;
    }
    const int rank = (int) pG->Game_level;
    const int point = (int) pG->point;
    const unsigned kills = (unsigned) pG->c_kill_cnt;
    logChanges(rank, point, kills);
    Frame* f = (Frame*) GetPrimBuff(sizeof(Frame));
    if (!f) {
        return;
    }
    f32 vp[6];
    GXGetViewportv(vp);
    f->vw = vp[2] > 1.0f ? vp[2] : 512.0f;
    f->vh = vp[3] > 1.0f ? vp[3] : 448.0f;
    f->dot = f->vh * (1.6f / 448.0f);    // the text 11 of the game's 448 lines high
    f->x = f->vw * 0.045f;               // inside the TV's safe area, clear of the game's own HUD (bottom right)
    f->y = f->vh * 0.06f;
    snprintf(f->line[0].text, sizeof(f->line[0].text), "RANK %d (%d)", rank, point);
    rankColour(rank, f->line[0]);
    snprintf(f->line[1].text, sizeof(f->line[1].text), "KILLS %u", kills);
    f->line[1].r = 240, f->line[1].g = 240, f->line[1].b = 240;
    f->quads = 1;
    for (int i = 0; i < kLines; i++) {
        f->quads += dotsOf(f->line[i].text);
    }
    // one slot below the health bars' 0xFFFF: the table runs its highest slot first, the HUD's units after
    AddOtDirect(0x13, f, (void (*)()) draw, 0xFFFE, 0x1000, 0, 0.0f);
}

}  // extern "C"
