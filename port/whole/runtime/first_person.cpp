// (fork mod, experimental) First person camera, off by default; the app menu turns it on (cheat command
// 0x187000 + on, 55 reads it; core_api.cpp). CameraControl::Move calls re4_fpv_camera on the frame's final camera
// (patch 0284, after the smoothing, before the camera matrix), so the game's own camera keeps running unchanged
// underneath: its tables, the aim, the collision and the smoothing see nothing of this.
//  - Only the game's default camera (CameraControl r0 0xA, the shoulder camera "quasi FPS" that RE4 uses for walking
//    and aiming alike) is taken over. Fixed area cameras, motion and event cameras, the scope (r0 0x10), the boss
//    cameras (m_pExtraCamera, applied after Move) and any event (STA_EVENT, the player's event bit) keep the normal view.
//  - Player routines (read directly, see allowed): stand, walk, turn, quick turn, back, run, the weapon routine in
//    every step (raising, ready, fire, reload, the knife), crouch get first person; all others (damage, push, kick and
//    suplex, ladder, fall, death) the normal camera, which also hides the turns of the camera those make. A gap of up
//    to 4 frames keeps first person.
//  - Where: the head (parts 4, as PlSetDamageSe uses it) plus 6 cm up, then 15 cm forward along the view, so the
//    head is behind the camera (ZNEAR is 10 cm); the offset head - model is taken from one and the same parts pass and
//    added to the current position, so a head computed in the frame before does not lag behind a running player.
//    The vertical bob is halved. If the head is missing or implausible: 1.6 m above the feet.
//  - Which way: the game camera's view. Not aiming, its downward tilt is mostly flattened (it looks down at Leon's
//    back); aiming (weapon ready), the view is turned to the point the game camera looks at 5 m ahead, so the laser
//    dot stays near the middle.
//  - The field of view: the app's extra degrees (0x187100 + 0..40, 15 by default) walking and aiming, 10 more walking. A wall between the head and the camera pulls it back.
//  - Horizontally the view follows the player's facing (quick turns, turns), aiming the aim (see re4_fpv_camera).
//  - Aiming with the laser on, the view goes straight at the laser's end: the dot in the middle of the screen.
//  - In and out are blended over 8 frames.
#include "types.h"
#include "global.h"
#include "main.h"
#include "player.h"
#include "em.h"
#include "camera.h"
#include "cam_ctrl.h"
#include "pl_sub.h"
#include "pl_wep.h"
#include "vec.h"

#include <math.h>
#include <atomic>

extern GLOBAL_WK* pG;
extern "C" void re4_log(const char* fmt, ...);

namespace {

std::atomic<bool> gOn{false};
// the app's extra field of view in degrees, walking and aiming alike (0..40, 15 by default; the fork owner's device
// test, 17.12.2026: aiming, the game's narrow aiming view left the pistol and the shotgun out of the picture)
std::atomic<int> gExtraFov{15};
f32 gBlend;       // 0 normal camera .. 1 first person
bool gHaveBob;
f32 gBobY;        // the smoothed head height above the model
bool gHaveAim;
Vec gAimDir;      // the smoothed view toward the laser's end, aiming

int gOutFrames;   // frames in a row the first person camera was not allowed (a short gap does not leave it)

// The player's routine, read directly (pl_sub.cpp PlGetStatus gives the weapon routine's first step, r_no_2 0, and
// its other unnamed steps the "unknown" bit 0x80000000; the fork owner's device test, 16.12.2026: "toda vez que mira,
// aparece brevemente o leon ainda"): r_no_0 0 and r_no_1 0 stand, 1/4/5 walk, turn, quick turn, 2 back, 3 run,
// 6/0xB weapon (every step), 0x11 crouch. Not in an event.
bool allowed(int r0)
{
    if (r0 != 0xA || !pG || !pPL) return false;
    if (StaFlagChk(pG, STA_EVENT)) return false;
    cPlayer* pl = pPL;
    if (pl->stat.check(cPlayer::F_EVENT)) return false;
    if (pl->r_no_0 != 0) return false;
    switch (pl->r_no_1) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 0xB: case 0x11:
        return true;
    default:
        return false;
    }
}

Vec eye()
{
    cPlayer* pl = pPL;
    Vec e = pl->pos;
    f32 up = 1600.0f;
    cParts* head = pl->getPartsPtr(4);
    if (head) {
        const Vec h = head->world;
        const Vec m = pl->world;
        Vec o = {h.x - m.x, h.y - m.y, h.z - m.z};
        const f32 mx = m.x - pl->pos.x, mz = m.z - pl->pos.z;
        if (mx * mx + mz * mz > 1500.0f * 1500.0f) {  // the model's world not this frame's: use the head itself
            o.x = h.x - pl->pos.x;
            o.y = h.y - pl->pos.y;
            o.z = h.z - pl->pos.z;
        }
        if (o.y > 500.0f && o.y < 2500.0f && o.x * o.x + o.z * o.z < 600.0f * 600.0f) {
            e.x += o.x;
            e.z += o.z;
            up = o.y;
        }
    }
    up += 60.0f;
    if (!gHaveBob) {
        gBobY = up;
        gHaveBob = true;
    }
    gBobY = gBobY * 0.5f + up * 0.5f;
    e.y += gBobY;
    return e;
}

void normalize(Vec* v)
{
    const f32 l = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    if (l > 1e-3f) {
        v->x /= l;
        v->y /= l;
        v->z /= l;
    } else {
        v->x = 0.0f;
        v->y = 0.0f;
        v->z = 1.0f;
    }
}

f32 lerp(f32 a, f32 b, f32 t) { return a + (b - a) * t; }

}  // namespace

extern "C" void re4_fpv_camera(CAMERA_POINT* p, int r0)
{
    bool want = gOn.load(std::memory_order_relaxed) && allowed(r0);
    // a gap of up to 4 frames (a routine's change of step) keeps first person
    if (want) {
        gOutFrames = 0;
    } else if (gOn.load(std::memory_order_relaxed) && r0 == 0xA && gBlend > 0.0f && ++gOutFrames <= 4) {
        want = true;
    }
    if (want) {
        gBlend = gBlend + 0.125f > 1.0f ? 1.0f : gBlend + 0.125f;
    } else {
        gBlend = gBlend - 0.125f < 0.0f ? 0.0f : gBlend - 0.125f;
    }
    if (gBlend <= 0.0f || !pPL || r0 != 0xA) {
        if (gBlend <= 0.0f) gHaveBob = false;
        if (r0 != 0xA) gBlend = 0.0f;  // another camera took over: no blend toward a stale eye
        return;
    }
    const bool aiming = (PlGetStatus() & 0x20) != 0;
    const Vec e = eye();
    Vec d = {p->Target.x - p->Campos.x, p->Target.y - p->Campos.y, p->Target.z - p->Campos.z};
    normalize(&d);
    if (aiming) {
        const Vec far = {p->Campos.x + d.x * 5000.0f, p->Campos.y + d.y * 5000.0f, p->Campos.z + d.z * 5000.0f};
        d.x = far.x - e.x;
        d.y = far.y - e.y;
        d.z = far.z - e.z;
    } else {
        d.y *= 0.25f;
    }
    normalize(&d);
    // Which way horizontally: the player's own facing (the model matrix's z axis). Not aiming always: the shoulder
    // camera swings round behind the player in a quick turn (pl_R1_Turn180's search frames, 30) and in turns, and its
    // view then is not the player's (the fork owner's device test, 16.12.2026: "muda a câmera levemente pra
    // original"). Aiming, the camera's view (the aim) unless it is still more than 20 degrees off the facing, as just
    // after a quick turn.
    {
        Vec f = {pPL->mat[0][2], 0.0f, pPL->mat[2][2]};
        const f32 fl = sqrtf(f.x * f.x + f.z * f.z);
        const f32 h = sqrtf(d.x * d.x + d.z * d.z);
        if (fl > 1e-3f && h > 1e-3f) {
            f.x /= fl;
            f.z /= fl;
            const f32 cosOff = (d.x * f.x + d.z * f.z) / h;
            if (!aiming || cosOff < 0.9397f) {  // cos 20 degrees
                d.x = f.x * h;
                d.z = f.z * h;
            }
        }
    }
    // Aiming with the laser on: the view straight at the laser's end (cObjWep::m_ShotPos, its hit point or the end of
    // its reach), so the dot sits in the middle of the screen as in the first person games (the fork owner, 16.12.2026:
    // "a mira não seria melhor no meio?"). Smoothed by half each frame (the sway, the dot jumping between near and far
    // things); a point nearer than 50 cm or further than 200 m is not taken.
    bool onLaser = false;
    if (aiming && pPL->Wep && pPL->Wep->m_pWep) {
        cObjWep* w = pPL->Wep->m_pWep;
        if (w->r_no_0 == cObjWep::S_READY || w->r_no_0 == cObjWep::S_FIRE) {
            Vec a = {w->m_ShotPos.x - e.x, w->m_ShotPos.y - e.y, w->m_ShotPos.z - e.z};
            const f32 l2 = a.x * a.x + a.y * a.y + a.z * a.z;
            if (l2 > 500.0f * 500.0f && l2 < 200000.0f * 200000.0f) {
                normalize(&a);
                if (!gHaveAim || a.x * gAimDir.x + a.y * gAimDir.y + a.z * gAimDir.z < 0.5f) {
                    gAimDir = a;
                } else {
                    gAimDir.x = gAimDir.x * 0.5f + a.x * 0.5f;
                    gAimDir.y = gAimDir.y * 0.5f + a.y * 0.5f;
                    gAimDir.z = gAimDir.z * 0.5f + a.z * 0.5f;
                    normalize(&gAimDir);
                }
                gHaveAim = true;
                onLaser = true;
                d = gAimDir;
            }
        }
    }
    if (!onLaser) gHaveAim = false;
    Vec c = {e.x + d.x * 150.0f, e.y + d.y * 150.0f, e.z + d.z * 150.0f};
    Vec hit, nrm, from = e, to = c;
    if (cameraHitCheck(&hit, &nrm, &from, &to)) {
        c.x = lerp(e.x, hit.x, 0.6f);
        c.y = lerp(e.y, hit.y, 0.6f);
        c.z = lerp(e.z, hit.z, 0.6f);
    }
    const Vec t = {c.x + d.x * 1000.0f, c.y + d.y * 1000.0f, c.z + d.z * 1000.0f};
    const f32 extra = (f32) gExtraFov.load(std::memory_order_relaxed);
    const f32 fov = aiming ? p->Fovy + extra : p->Fovy + 10.0f + extra;
    const f32 b = gBlend;
    p->Campos.x = lerp(p->Campos.x, c.x, b);
    p->Campos.y = lerp(p->Campos.y, c.y, b);
    p->Campos.z = lerp(p->Campos.z, c.z, b);
    p->Target.x = lerp(p->Target.x, t.x, b);
    p->Target.y = lerp(p->Target.y, t.y, b);
    p->Target.z = lerp(p->Target.z, t.z, b);
    p->Fovy = lerp(p->Fovy, fov, b);
}

extern "C" int re4_fpv_active(void) { return gOn.load(std::memory_order_relaxed) ? 1 : 0; }

// 0x187000 + on sets it, 0x187100 + degrees the extra field of view, 55 reads it (core_api.cpp), any thread
extern "C" int re4_fpv_command(int what)
{
    if (what == 0x187000 || what == 0x187001) {
        const bool on = what & 1;
        if (gOn.exchange(on) != on) re4_log("first person: %s", on ? "on" : "off");
        return 1;
    }
    if (what >= 0x187100 && what <= 0x187100 + 40) {
        gExtraFov.store(what - 0x187100);
        return 1;
    }
    return what == 55 ? (gOn.load() ? 1 : 0) : -1;
}
