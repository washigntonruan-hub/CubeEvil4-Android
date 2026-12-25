// (fork mod, 24.12.2026, wish of the fork's owner: "the Santa hat on Leon, it would be funny") The cheat "Santa hat":
// with it on, the player (Leon, or the character the game gives the player) wears a Santa hat, a model of its own
// (port/assets/santa-hat, made for the fork by Curuchico; port/tools/santa_hat_mesh.py turns it into
// santa_hat_mesh.inc). Purely for looks: no records are touched.
//
//  - When: queued once a game frame from the health bars' hook (re4_health_bars_call, while the frame's ordering
//    tables are filled), into the effects' table (OT_TYPE_EFFECT): drawn with the world's depth, so walls and Leon's
//    own head hide what is behind them, before the picture filters and the HUD.
//  - Where: on the head (parts 4, as the first person mod and PlSetDamageSe use it) plus kUp up and kBack back (10 cm up,
//    4.5 cm forward, scale 1.1 since the third test), turned
//    with the player's facing (pPL->mat's column 2), kept upright (no tilt with the head).
//  - Not: without the player drawn (cModel::isTrans: events with their own figures, a door scene), on the title, with
//    the head missing or far from the model, while the camera is within kNearCam (90 cm) of the head (the over-the-shoulder
//    aim: the hat would cover the view), in the app's recording mode.
//  - Drawn by the game's GX (as the bars): the camera's projection and look-at matrix, the model's texture (25.12.2026:
//    the 1024x1024 one Curuchico made, as a 512x512 RGB565 texture in the cheats' place of MEM1, kTexAddr) times the
//    light's grey the converter put on each corner, depth test and write, no fog, no culling.
// Cheat command 60 asks it (1 on), 0x18B000 + on sets it (the app's switch, CoreActivity GAME_PREFS SANTA_HAT).
#include "types.h"
#include "global.h"
#include "main.h"
#include "player.h"
#include "camera.h"
#include "trans.h"
#include "trans_ot.h"
#include "light.h"
#include "gx.h"
#include "vec.h"
#include "re4_gx_fifo.h"
#include "re4_mem1_map.h"

#include <string.h>
#include <stdint.h>

#include <atomic>
#include <math.h>

extern GLOBAL_WK* pG;
extern "C" void re4_log(const char* fmt, ...);
extern "C" int re4_recording_mode(void);  // runtime/photo_mode.cpp

namespace {

struct HatCorner {
    f32 x, y, z;
    f32 s, t;
    u8 grey;
};
#include "santa_hat_mesh.inc"
#include "santa_hat_tex.inc"

// the texture's place: in the cheats' place of MEM1 after Leon's archive for a stand-in (cheats.cpp: up to +0x118000)
// and before Krauser's weapon buffer (+0x200000); 512 KB
const u32 kTexAddr = RE4_MEM1_CHEAT_ADDR + 0x140000u;
static_assert(sizeof(kHatTex) <= 0xC0000u, "the hat's texture runs into Krauser's weapon buffer");
GXTexObj gTex;
u32 gTexRoom = 0xFFFFFFFFu;  // the room the texture was copied in (copied again in each, as cheap insurance)

constexpr int kCorners = (int) (sizeof(kHat) / sizeof(kHat[0]));
// (the owner's first test, 24.12.2026: 11 cm up and 1.5 cm back sat behind the head and a little high: the head
// part is nearer the nape than the crown)
// (the second test: 8 cm up and 6 cm forward sat on the head, but the hair came through the brim at the back: 2 cm
// higher and 15 % larger since)
constexpr f32 kUp = 100.0f;       // the hat's base above the head part, mm
constexpr f32 kBack = -45.0f;     // and back from it (negative: forward; -6 cm let the nape's hair through, the third test)
constexpr f32 kScale = 1.1f;      // the model's 22 cm base on Leon's head
constexpr f32 kNearCam = 900.0f;  // no hat with the camera this close to the head (45 cm left it over the aim, the third test)

std::atomic<bool> gOn{false};
bool gLogged;

struct HatFrame {
    Mtx mv;  // the look-at matrix times the hat's place
};

void draw(HatFrame* f)
{
    GXSetProjection(pG->Camera.ProjMat, 0);  // GX_PERSPECTIVE
    GXLoadPosMtxImm(f->mv, 0);               // GX_PNMTX0
    GXSetCurrentMtx(0);
    GXColor none = {0, 0, 0, 0};
    GXSetFog(0, 0.0f, 0.0f, 0.1f, 1.0f, none);  // GX_FOG_NONE
    GXSetBlendMode(0, 1, 0, 0);                 // GX_BM_NONE
    GXSetAlphaCompare(7, 0, 1, 7, 0);           // GX_ALWAYS
    GXSetZMode(1, 3, 1);                        // depth test GX_LEQUAL, depth write
    GXSetColorUpdate(1);
    GXSetCullMode(0);                           // GX_CULL_NONE
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXLoadTexObj(&gTex, GX_TEXMAP0);
    GXSetNumTexGens(1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetNumIndStages(0);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);      // the texture times the light's grey
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXBegin(GX_TRIANGLES, GX_VTXFMT0, (u16) kCorners);
    for (int i = 0; i < kCorners; i++) {
        const HatCorner& c = kHat[i];
        re4_gx_put_f32(c.x);
        re4_gx_put_f32(c.y);
        re4_gx_put_f32(c.z);
        GXColor4u8(c.grey, c.grey, c.grey, 0xFF);
        re4_gx_put_f32(c.s);
        re4_gx_put_f32(c.t);
    }
    LightMgr.setFog();
}

}  // namespace

extern "C" int re4_santa_hat_command(int what)
{
    if (what == 0x18B000 || what == 0x18B001) {
        const bool on = what & 1;
        if (gOn.exchange(on) != on) re4_log("santa hat: %s", on ? "on" : "off");
        return 1;
    }
    return what == 60 ? (gOn.load(std::memory_order_relaxed) ? 1 : 0) : -1;
}

// once a game frame (runtime/health_bars.cpp re4_health_bars_call)
extern "C" void re4_santa_hat_frame(void)
{
    if (!gOn.load(std::memory_order_relaxed) || !pG || !pPL || StaFlagChk(pG, STA_TITLE) || re4_recording_mode() ||
        !pPL->isTrans()) {
        return;
    }
    cParts* head = pPL->getPartsPtr(4);
    if (!head) return;
    const Vec h = head->world;
    const f32 mx = h.x - pPL->pos.x, my = h.y - pPL->pos.y, mz = h.z - pPL->pos.z;
    if (mx * mx + mz * mz > 1000.0f * 1000.0f || my < 300.0f || my > 2500.0f) return;  // not this frame's head
    const Vec cam = pG->Camera.param.Campos;
    const f32 cx = cam.x - h.x, cy = cam.y - h.y, cz = cam.z - h.z;
    if (cx * cx + cy * cy + cz * cz < kNearCam * kNearCam) return;
    // the player's facing, flat: the hat's front (+z) along it, its right (+x) = up x front
    f32 fx = pPL->mat[0][2], fz = pPL->mat[2][2];
    const f32 len = sqrtf(fx * fx + fz * fz);
    if (len < 0.01f) return;
    fx /= len;
    fz /= len;
    Mtx place;
    place[0][0] = fz * kScale;  place[0][1] = 0.0f;    place[0][2] = fx * kScale;  place[0][3] = h.x - fx * kBack;
    place[1][0] = 0.0f;         place[1][1] = kScale;  place[1][2] = 0.0f;         place[1][3] = h.y + kUp;
    place[2][0] = -fx * kScale; place[2][1] = 0.0f;    place[2][2] = fz * kScale;  place[2][3] = h.z - fz * kBack;
    if (gTexRoom != pG->room_id) {  // the texture into MEM1 (again in each room: nothing else uses the place)
        gTexRoom = pG->room_id;
        memcpy((void*) (uintptr_t) kTexAddr, kHatTex, sizeof(kHatTex));
        GXInitTexObj(&gTex, (void*) (uintptr_t) kTexAddr, (u16) kHatTexW, (u16) kHatTexH, GX_TF_RGB565, GX_CLAMP,
                     GX_CLAMP, GX_FALSE);
        GXInitTexObjLOD(&gTex, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    }
    HatFrame* f = (HatFrame*) GetPrimBuff(sizeof(HatFrame));
    if (!f) return;
    PSMTXConcat(pG->Camera.v_mat, place, f->mv);
    AddOtDirect(OT_TYPE_EFFECT, f, (void (*)()) draw, 0x10, 0x1001, 0, 0.0f);
    if (!gLogged) {
        gLogged = true;
        re4_log("santa hat: first frame: head (%.0f %.0f %.0f), player (%.0f %.0f %.0f), %d triangles", h.x, h.y, h.z,
                pPL->pos.x, pPL->pos.y, pPL->pos.z, kCorners / 3);
    }
}
