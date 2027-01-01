#include <stdio.h>
// (fork mod, 17.12.2026, proof of concept of a dodge, wish of the fork's owner) Leon's own dodges of the Verdugo fight
// (em2c: the back flip away from the tail, ducking, the jump aside), played in any room. The motions are the player's
// moves that em2c's archive carries (EM2C_MOT_085 the back flip, EM2C_MOT_PL_SIT ducking, EM2C_MOT_PL_ESCAPE with its
// sequence EM2C_SEQ_PL_ESCAPE the jump aside, include/arc/em2c.h); they come from the player's own disc
// (em/em2c.das), read once into a small archive of their own and converted as a read archive is, as the cheats'
// stand-in set does (cheats.cpp loadStandInSet). Nothing of the game is in the repository.
//
// This step only shows whether the motions play on Leon outside that room: the app's menu asks for one (cheat command
// 0x189000 + k: 1 back flip, 2 duck, 3 jump aside; 57 reads the state), and 30 frames after the menu closed, standing
// or walking, Leon plays it as the game's own dodge does (SetPlDamage with a player routine: the motion with the
// root's movement, 60 frames that do not hurt, EndPlDamage at its end). No enemy, no timing window yet.
#include "types.h"
#include "global.h"
#include "main.h"
#include "player.h"
#include "em.h"
#include "pl_sub.h"
#include "motion.h"
#include "dvd.h"
#include "joy.h"
#include "read.h"
#include <dolphin/dvd.h>
#include "re4_mem1_map.h"

#include <atomic>
#include <string.h>

extern "C" void re4_log(const char* fmt, ...);
extern "C" void re4_formats_part_loaded(const char* name, int nest, int index, const void* part, unsigned addr);
extern "C" void re4_add_frame_hook(void (*hook)(unsigned));  // runtime/pad.cpp
extern "C" int re4_dvd_open_any(const char* path, DVDFileInfo* fi);  // runtime/dvd.cpp: either disc
extern GLOBAL_WK* pG;
extern cPlayer* pPL;

namespace {

// In the cheats' place of MEM1 (re4_mem1_map.h), between Leon's archive copy (kLeonArcAddr, at most 0x118000) and
// Krauser's weapon buffer (kWepPlaceAddr, + 0x200000), which nothing else uses.
const u32 kAddr = RE4_MEM1_CHEAT_ADDR + 0x120000u;
const u32 kMax = 0xD0000u;
static_assert(0x120000u + 0xD0000u <= 0x200000u, "the dodge's motions reach Krauser's weapon buffer");

// (30.12.2026, the fork owner's report: the discs hold "em2c.drs", no ".das") the file is looked for under both names
const char kFileDas[] = "em/em2c.das", kFileDrs[] = "em/em2c.drs";
const char* kFile = kFileDas;
// (31.12.2026) the EU's em2c.drs keeps its entries under other numbers than the debug disc's em2c.das (146 against
// 150), and its 67-joint motions are the Verdugo's own (they twisted Leon): the test now loads the file's Leon-like
// motions (58..61 joints, each with the sequence after it when its frames fit) and the key plays them one after
// another (the stick back: the one before), each logged, to find his dodges by sight
enum { kEntries = 48, kCands = 24 };
u16 kIdx[kEntries];             // the entries loaded: the candidates' motions and sequences
unsigned gN;
u16 gCandMot[kCands], gCandSeq[kCands];
unsigned gCandN;
int gCand = -1;
// (31.12.2026, the fork owner's choice) Leon's own archive (pG->pPlayer, pl_dmg.cpp): his knock-back and blast
// motions, which the game plays on him every day without twisting; the key steps through them instead of em2c's
// (31.12.2026) all of them now: every entry of his archive that reads as a motion (frames 2..1500, 10..48 joints),
// each with the sequence after it when one fits, listed in the log once
enum { kOwnMax = 160 };
u16 kOwnMot[kOwnMax], kOwnSeq[kOwnMax];
int kOwnN = -1;

// (31.12.2026, the fork owner's picks from the walk through all 51) the key now plays these alone, in turn:
// Leon's own entries (from = 0) and the Verdugo file's 0x41, the jump back (from = 1)
struct Pick { u8 from; u16 no; const char* what; u16 cut; };
// (31.12.2026, the fight's log) the Verdugo's own dodges for Leon, by the file's numbers (the game's less 4)
// (31.12.2026, the Krauser fight's log) each one ended where the game ends it there (cut: frames, 0 = its whole length):
// the back flip 54 of its 73, the jump aside 51 of its 109 (the Verdugo's tail keeps him down the rest), the dive
// forward 37 of its 48 (from = 2: Krauser's file, em39, loaded as em2c's is)
const Pick kPicks[] = {
    {1, 0x81, "the back flip (the game's 0x85, the fight's QTE)", 54},
    {1, 0x70, "the jump aside (the game's 0x74 with its sequence)", 51},
    {1, 0x6F, "the duck (the game's 0x73)", 0},
    {2, 0, "the dive forward (Krauser's file)", 37},
};
enum { kPickN = sizeof(kPicks) / sizeof(kPicks[0]) };
int gPick = -1;
std::atomic<int> gShown{0};  // the pick on show for the app (0x189010): number | entry<<8 | Verdugo<<16 | count<<24

bool motionLike(const u8* p, unsigned* frames, unsigned* joints)
{
    if (!p) return false;
    const unsigned f = *(const u16*) p, j = p[2];
    *frames = f;
    *joints = j;
    return f >= 2 && f <= 1500 && j >= 10 && j <= 48;
}

void listOwn()
{
    kOwnN = 0;
    PlArc* const arc = pG->pPlayer;
    // (31.12.2026, crash on the key) only the entries his archive really has: with a count at the head
    // (re4_arc_entry: ofs[0] small, ofs[2] and ofs[3] zero) the entries 4 .. count+3 whose flag word is set;
    // an index past that reads a word of other data, and its pointer led nowhere
    const bool counted = arc->ofs[0] < 0x1000 && arc->ofs[2] == 0 && arc->ofs[3] == 0;
    const unsigned first = counted ? 4 : 0;
    const unsigned end = counted ? (arc->ofs[0] + 4 < 0x100 ? arc->ofs[0] + 4 : 0x100) : 0x100;
    re4_log("dodge: Leon's archive: head %08x %08x %08x %08x, entries %u to %u",
            arc->ofs[0], arc->ofs[1], arc->ofs[2], arc->ofs[3], first, end ? end - 1 : 0);
    auto real = [&](unsigned i) -> bool {
        if (i < first || i >= end || !arc->ofs[i] || arc->ofs[i] >= 0x01000000u) return false;
        if (counted && (arc->ofs[0] + i >= 0x100 || arc->ofs[arc->ofs[0] + i] == 0 || i - 0x70u <= 0xCu)) return false;
        return true;
    };
    for (unsigned i = first; i < end && kOwnN < kOwnMax; i++) {
        if (!real(i)) continue;
        unsigned f, j;
        if (!motionLike((const u8*) arc + arc->ofs[i], &f, &j)) continue;
        u16 seq = 0xFFFF;
        if (real(i + 1)) {
            const u8* q = (const u8*) arc + arc->ofs[i + 1];
            if (q && q[2] == 0 && *(const u16*) q == f + 1) seq = (u16) (i + 1);
        }
        kOwnMot[kOwnN] = (u16) i;
        kOwnSeq[kOwnN] = seq;
        kOwnN++;
        re4_log("dodge: Leon's motion %d: entry 0x%02x, %u frames, %u joints%s", kOwnN, i, f, j,
                seq != 0xFFFF ? ", with its sequence" : "");
    }
    re4_log("dodge: %d motions in Leon's archive", kOwnN);
}
int gStep = 1;
int gWant;  // the dodge the stick picked: 0 the back flip, 1 the jump aside, 2 the duck

int gLoaded;                    // 0 not tried, 1 read, -1 not readable
u32 gEntry[kEntries];
// (31.12.2026) the archive the motions are played through: em2c plays Leon's dodges with pl->subArc set to the
// Verdugo's own archive (plemDm*, plemBackjump), restored to subArc2 after each call; the test played them through
// Leon's own and he came out twisted. A PlArc at the end of the place, its words the motions' offsets from it.
const u32 kArcAddr = kAddr + kMax - 0x400u;           // each entry's address in the set (0 = missing)
// (31.12.2026) the dive forward's place (loadDive), between em2c's pieces and their archive
const u32 kDiveAddr = kAddr + 0xA0000u, kDiveArc = kDiveAddr - 0x400u, kDiveMax = kArcAddr - kDiveAddr;
std::atomic<int> gPending{0};   // the dodge the menu asked for (1..3), 0 none
int gWait;                      // frames left before it plays
int gWhich;                     // the one playing
std::atomic<bool> gHooked{false};

u32 be32At(const u8* p) { return (u32) p[0] << 24 | (u32) p[1] << 16 | (u32) p[2] << 8 | p[3]; }

void putBe32At(u8* p, u32 v)
{
    p[0] = (u8) (v >> 24);
    p[1] = (u8) (v >> 16);
    p[2] = (u8) (v >> 8);
    p[3] = (u8) v;
}

// The archive's first part (the file header names it), its table, then each wanted entry's data (up to the next
// entry's offset or the REL), sorted by offset, to kAddr as an archive of its own with the tag of the entry that owns
// the data, then converted (re4_formats_part_loaded).
u16 gFrames[0x100];
u8 gJoints[0x100];
u16 eFramesOf(unsigned i) { return i < 0x100 ? gFrames[i] : 0; }
u8 eJointsOf(unsigned i) { return i < 0x100 ? gJoints[i] : 0; }

void load()
{
    if (gLoaded) return;
    gLoaded = -1;
    memset(gEntry, 0, sizeof(gEntry));
    DVDFileInfo fi;
    if (re4_dvd_open_any(kFileDas, &fi)) {
        kFile = kFileDas;
    } else if (re4_dvd_open_any(kFileDrs, &fi)) {  // the name the discs use
        kFile = kFileDrs;
    } else {
        re4_log("dodge: neither %s nor %s readable", kFileDas, kFileDrs);
        gLoaded = -2;
        return;
    }
    static u8 head[0x400];
    static u8 table[0x4000];
    u32 partOfs = 0, partSize = 0, count = 0, rel = 0;
    if (DVDReadPrio(&fi, head, 0x400, 0, 2) == 0x400) {
        re4_log("dodge: %s opened, %u bytes, head %08x %08x %08x %08x | %08x %08x %08x %08x", kFile,
                (unsigned) fi.length, be32At(head), be32At(head + 4), be32At(head + 8), be32At(head + 12),
                be32At(head + 0x20), be32At(head + 0x24), be32At(head + 0x28), be32At(head + 0x2C));
        for (u32 at = 0x20; at + 0x20 <= 0x400; at += 0x20) {
            const u32 kind = be32At(head + at);
            if (kind == 0xFFFFFFFFu) break;
            re4_log("dodge: part at 0x%x: kind %u, size 0x%x, 0x%x, offset 0x%x", (unsigned) at, (unsigned) kind,
                    (unsigned) be32At(head + at + 4), (unsigned) be32At(head + at + 8), (unsigned) be32At(head + at + 0xC));
            if (kind == TRANS_MRAM && !partSize) {
                partSize = be32At(head + at + 4);
                partOfs = be32At(head + at + 0xC);
            }
        }
    }
    if (partSize >= 0x10 && DVDReadPrio(&fi, head, 0x20, (s32) partOfs, 2) == 0x20) {
        count = be32At(head);
        rel = be32At(head + 4);
    }
    // an enemy without a module (".das", as em2c) has no REL after its data: the part's end bounds the last entry
    if (rel == 0 || rel > partSize) rel = partSize;
    const u32 tableSize = (0x10 + count * 8 + 0x1F) & ~0x1Fu;
    bool ok = count > 0x85 && tableSize <= sizeof(table) && rel &&
              DVDReadPrio(&fi, table, (s32) tableSize, (s32) partOfs, 2) == (s32) tableSize;
    re4_log("dodge: MRAM part 0x%x bytes at 0x%x: %u entries, REL at 0x%x", (unsigned) partSize, (unsigned) partOfs,
            (unsigned) count, (unsigned) rel);
    // (31.12.2026) the debug disc's em2c has 150 entries, the EU's em2c.drs 146: the numbers moved. Each motion's
    // frames and joints (MotionData: u16 maxFrame, u8 joints) with its tag, and Leon's own joint count, to find his
    // dodges by their joints (the Verdugo's own motions twist him)
    static u8 eTag[0x100], eJoints[0x100];
    static u16 eFrames[0x100];
    memset(eTag, 0, sizeof(eTag));
    if (ok) {
        re4_log("dodge: Leon's motion has %u joints", pPL ? (unsigned) pPL->Motion.Joint_num : 0u);
        static u8 eh[0x20];
        for (u32 i = 0; i < count && i < 0x100; i++) {
            const u32 o = be32At(table + 0x10 + i * 4);
            char tag[5] = {0, 0, 0, 0, 0};
            memcpy(tag, table + 0x10 + count * 4 + i * 4, 4);
            if (!o || o >= rel || DVDReadPrio(&fi, eh, 0x20, (s32) (partOfs + (o & ~0x1Fu)), 2) != 0x20) continue;
            const u8* e = eh + (o & 0x1F);
            eTag[i] = !memcmp(tag, "FCV", 3) ? 1 : !memcmp(tag, "SEQ", 3) ? 2 : 0;
            eFrames[i] = (u16) (e[0] << 8 | e[1]);
            eJoints[i] = e[2];
            gFrames[i] = eFrames[i];
            gJoints[i] = e[2];
            re4_log("dodge: entry 0x%02x %s at 0x%06x: %u frames, %u joints, %02x%02x%02x%02x", (unsigned) i, tag,
                    (unsigned) o, (unsigned) (e[0] << 8 | e[1]), (unsigned) e[2], e[0], e[1], e[2], e[3]);
        }
    }
    // (31.12.2026) the entries around the dodges', to find them where the EU's em2c.drs keeps them
    for (u32 b = 0x60; ok && b < 0xA0 && b + 8 <= count; b += 8) {
        u32 v[8];
        for (int i = 0; i < 8; i++) v[i] = be32At(table + 0x10 + (b + i) * 4);
        re4_log("dodge: entries 0x%02x: %06x %06x %06x %06x %06x %06x %06x %06x", (unsigned) b, v[0], v[1], v[2], v[3],
                v[4], v[5], v[6], v[7]);
    }
    gN = 0;
    gCandN = 0;
    for (u32 i = 0; ok && i < count && i < 0x100 && gCandN < kCands && gN + 2 <= kEntries; i++) {
        // (31.12.2026, the fight's log: the game plays its 0x85 as the file's 0x81) the game counts the entries
        // from the archive's head, 4 words before the file's table: its 0x73 duck, 0x74 jump aside and 0x85 back
        // flip (include/arc/em2c.h) are the file's 0x6F, 0x70 and 0x81, taken whatever their joints
        const bool dodgeOne = i == 0x6F || i == 0x70 || i == 0x81;
        // (31.12.2026, the test: the list filled with 24 Verdugo motions before 0x6F) the picks' entries alone
        if (eTag[i] != 1 || !(dodgeOne || i == 0x41)) continue;
        const bool seq = i + 1 < count && i + 1 < 0x100 && eTag[i + 1] == 2 && eFrames[i + 1] == eFrames[i] + 1;
        gCandMot[gCandN] = (u16) i;
        gCandSeq[gCandN] = seq ? (u16) (i + 1) : 0xFFFF;
        kIdx[gN++] = (u16) i;
        if (seq) kIdx[gN++] = (u16) (i + 1);
        gCandN++;
    }
    re4_log("dodge: %u motions loaded (the three dodges and 0x41)", gCandN);
    u32 pOfs[kEntries], pEnd[kEntries], pOwner[kEntries], pAt[kEntries];
    unsigned n = 0;
    for (unsigned k = 0; ok && k < gN; k++) {
        const unsigned no = kIdx[k];
        const u32 o = be32At(table + 0x10 + no * 4);
        if (o >= rel) continue;
        bool have = false;
        for (unsigned j = 0; j < n; j++) have = have || pOfs[j] == o;
        if (have) continue;
        u32 end = rel;
        unsigned owner = no;
        for (u32 i = 0; i < count; i++) {
            const u32 oi = be32At(table + 0x10 + i * 4);
            if (oi > o && oi < end) end = oi;
            if (oi == o && i > owner) owner = i;
        }
        if ((o & 0x1F) || end <= o) {
            ok = false;
            break;
        }
        unsigned at = n;
        while (at > 0 && pOfs[at - 1] > o) {
            pOfs[at] = pOfs[at - 1];
            pEnd[at] = pEnd[at - 1];
            pOwner[at] = pOwner[at - 1];
            at--;
        }
        pOfs[at] = o;
        pEnd[at] = end;
        pOwner[at] = owner;
        n++;
    }
    const u32 setHead = (0x10 + n * 8 + 0x1F) & ~0x1Fu;
    u32 total = setHead;
    for (unsigned j = 0; ok && j < n; j++) {
        pAt[j] = total;
        total += (pEnd[j] - pOfs[j] + 0x1F) & ~0x1Fu;
        ok = total <= kDiveAddr - 0x400u - kAddr;
    }
    u8* const base = (u8*) (unsigned long) kAddr;
    if (ok && n) {
        for (unsigned j = 0; ok && j < n; j++) {
            const u32 len = (pEnd[j] - pOfs[j] + 0x1F) & ~0x1Fu;
            ok = DVDReadPrio(&fi, base + pAt[j], (s32) len, (s32) (partOfs + pOfs[j]), 2) == (s32) len;
        }
        memset(base, 0, setHead);
        putBe32At(base, n);
        for (unsigned j = 0; j < n; j++) {
            putBe32At(base + 0x10 + j * 4, pAt[j]);
            memcpy(base + 0x10 + n * 4 + j * 4, table + 0x10 + count * 4 + pOwner[j] * 4, 4);
        }
    }
    DVDClose(&fi);
    if (!ok || !n) {
        re4_log("dodge: %s has not the dodges (%u entries, REL at 0x%x, %u bytes)", kFile, (unsigned) count,
                (unsigned) rel, (unsigned) total);
        return;
    }
    for (unsigned k = 0; k < gN; k++) {
        const u32 o = be32At(table + 0x10 + kIdx[k] * 4);
        for (unsigned j = 0; j < n; j++) {
            if (pOfs[j] == o) gEntry[k] = kAddr + pAt[j];
        }
    }
    for (unsigned j = 0; j < n; j++)
        re4_log("dodge: piece %u (entry 0x%x): 0x%x..0x%x, head %08x %08x %08x %08x", j, (unsigned) pOwner[j],
                (unsigned) pOfs[j], (unsigned) pEnd[j], be32At(base + pAt[j]), be32At(base + pAt[j] + 4),
                be32At(base + pAt[j] + 8), be32At(base + pAt[j] + 12));
    DvdHeader h;
    memset(&h, 0, sizeof(h));
    h.type = TRANS_MRAM;
    h.size = total;
    h.dest = kAddr;
    re4_formats_part_loaded(kFile, 0, 0, &h, kAddr);
    {
        u32* arc = (u32*) (unsigned long) kArcAddr;
        memset(arc, 0, 0x400);
        arc[0] = 0x100u;  // a count past the dodges' numbers (re4_arc_entry's table test)
        for (unsigned k = 0; k < gN; k++)
            if (gEntry[k]) arc[kIdx[k]] = gEntry[k] - kArcAddr;
    }
    gLoaded = 1;
    re4_log("dodge: %u pieces of %s (%u bytes) read to 0x%08x for %u entries", n, kFile, (unsigned) total,
            (unsigned) kAddr, gN);
}

// (31.12.2026, the Krauser fight's log: the dive at 0x309460 past the start of the archive of enemy 39) the dive
// forward from Krauser's own file, as load() does em2c's: the entry whose offset is the dive's, and the sequence
// after it when its frames fit, read to kDiveAddr as an archive of their own and converted; a PlArc before them
// holds them at 4 and 5 (re4_arc_entry: a count, then entries from 4)
const u32 kDiveOfs = 0x309460u;
int gDive;       // 0 not tried, 1 read, < 0 not
bool gDiveSeq;

void loadDive()
{
    if (gDive) return;
    gDive = -1;
    static const char* const names[] = {"em/em39.drs", "em/em39.das"};
    DVDFileInfo fi;
    const char* file = 0;
    for (const char* n : names)
        if (!file && re4_dvd_open_any(n, &fi)) file = n;
    if (!file) {
        re4_log("dodge: Krauser's file (em/em39.drs, .das) not readable");
        gDive = -2;
        return;
    }
    static u8 head[0x400];
    u32 partOfs = 0, partSize = 0;
    if (DVDReadPrio(&fi, head, 0x400, 0, 2) == 0x400) {
        for (u32 at = 0x20; at + 0x20 <= 0x400; at += 0x20) {
            const u32 kind = be32At(head + at);
            if (kind == 0xFFFFFFFFu) break;
            if (kind == TRANS_MRAM && !partSize) {
                partSize = be32At(head + at + 4);
                partOfs = be32At(head + at + 0xC);
            }
        }
    }
    u32 count = 0, rel = 0;
    if (partSize >= 0x10 && DVDReadPrio(&fi, head, 0x20, (s32) partOfs, 2) == 0x20) {
        count = be32At(head);
        rel = be32At(head + 4);
    }
    if (rel == 0 || rel > partSize) rel = partSize;
    // the offsets and the tags, in pieces of 0x400 bytes
    auto word = [&](u32 at, u32* v) -> bool {
        static u8 buf[0x400];
        static u32 bufAt = 0xFFFFFFFFu;
        const u32 page = at & ~0x3FFu;
        if (page != bufAt) {
            if (DVDReadPrio(&fi, buf, 0x400, (s32) (partOfs + page), 2) != 0x400) return false;
            bufAt = page;
        }
        *v = be32At(buf + (at & 0x3FFu));
        return true;
    };
    int idx = -1;
    u32 v = 0;
    for (u32 i = 0; i < count && i < 0x2000 && word(0x10 + i * 4, &v); i++)
        if (v == kDiveOfs) idx = (int) i;
    bool ok = idx >= 0;
    u32 seqOfs = 0, end = rel;
    u8 eh[0x20];
    u16 frames = 0;
    if (ok) {
        ok = DVDReadPrio(&fi, eh, 0x20, (s32) (partOfs + kDiveOfs), 2) == 0x20;
        frames = (u16) (eh[0] << 8 | eh[1]);
        // the entry after: its sequence when its frames are the motion's + 1
        u32 next = 0;
        if (ok && (u32) idx + 1 < count && word(0x10 + (idx + 1) * 4, &next) && next > kDiveOfs && next < rel) {
            u8 sh[0x20];
            if (DVDReadPrio(&fi, sh, 0x20, (s32) (partOfs + next), 2) == 0x20 && sh[2] == 0 &&
                (u16) (sh[0] << 8 | sh[1]) == frames + 1)
                seqOfs = next;
        }
        // each piece up to the next greater offset of the table
        for (u32 i = 0; i < count && i < 0x2000 && word(0x10 + i * 4, &v); i++)
            if (v > (seqOfs ? seqOfs : kDiveOfs) && v < end) end = v;
        if (seqOfs) {
            u32 mid = seqOfs;
            for (u32 i = 0; i < count && i < 0x2000 && word(0x10 + i * 4, &v); i++)
                if (v > kDiveOfs && v < mid) mid = v;
            seqOfs = mid == seqOfs ? seqOfs : 0;  // something between them: no sequence of its own
        }
    }
    u32 tagMot = 0, tagSeq = 0;
    if (ok) {
        ok = word(0x10 + count * 4 + idx * 4, &tagMot);
        if (ok && seqOfs) ok = word(0x10 + count * 4 + (idx + 1) * 4, &tagSeq);
    }
    const unsigned n = seqOfs ? 2 : 1;
    const u32 setHead = (0x10 + n * 8 + 0x1F) & ~0x1Fu;
    const u32 motLen = ((seqOfs ? seqOfs : end) - kDiveOfs + 0x1F) & ~0x1Fu;
    const u32 seqLen = seqOfs ? ((end - seqOfs + 0x1F) & ~0x1Fu) : 0;
    const u32 total = setHead + motLen + seqLen;
    ok = ok && total <= kDiveMax;
    u8* const base = (u8*) (unsigned long) kDiveAddr;
    if (ok) {
        ok = DVDReadPrio(&fi, base + setHead, (s32) motLen, (s32) (partOfs + kDiveOfs), 2) == (s32) motLen;
        if (ok && seqOfs)
            ok = DVDReadPrio(&fi, base + setHead + motLen, (s32) seqLen, (s32) (partOfs + seqOfs), 2) == (s32) seqLen;
    }
    DVDClose(&fi);
    if (!ok) {
        re4_log("dodge: %s: the dive not found (%u entries, entry %d, %u bytes)", file, (unsigned) count, idx,
                (unsigned) total);
        return;
    }
    memset(base, 0, setHead);
    putBe32At(base, n);
    putBe32At(base + 0x10, setHead);
    putBe32At(base + 0x10 + n * 4, tagMot);
    if (seqOfs) {
        putBe32At(base + 0x14, setHead + motLen);
        putBe32At(base + 0x10 + n * 4 + 4, tagSeq);
    }
    DvdHeader h;
    memset(&h, 0, sizeof(h));
    h.type = TRANS_MRAM;
    h.size = total;
    h.dest = kDiveAddr;
    re4_formats_part_loaded(file, 0, 0, &h, kDiveAddr);
    u32* arc = (u32*) (unsigned long) kDiveArc;
    memset(arc, 0, 0x400);
    arc[0] = 0x100u;  // a count past 4 and 5 (re4_arc_entry's table test)
    arc[4] = kDiveAddr + setHead - kDiveArc;
    if (seqOfs) arc[5] = kDiveAddr + setHead + motLen - kDiveArc;
    gDiveSeq = seqOfs != 0;
    gDive = 1;
    const MotionData* md = (const MotionData*) (unsigned long) (kDiveAddr + setHead);
    re4_log("dodge: %s entry 0x%x (the game's 0x%x): the dive, %u frames, %u joints%s, %u bytes", file, (unsigned) idx,
            (unsigned) idx + 4, (unsigned) md->maxFrame, (unsigned) md->nParts, seqOfs ? ", with its sequence" : "",
            (unsigned) total);
}

// The player routine, as em2c's plemBackjump: the motion once, 60 frames without damage, back to normal at its end.
// (31.12.2026, the fork owner's finish: as the knife parry, runtime/parry.cpp) the dodge shields Leon only in its
// first frames: 10 on Amateur and Easy, 8 on Normal, 6 on Professional (the parry's window), so a blow misses only
// when the dodge began just before it came; after them a blow hits him as ever
int window() { return !pG ? 8 : pG->game_mode >= 6 ? 6 : pG->game_mode >= 5 ? 8 : 10; }
// (31.12.2026) after a dodge none for its length and 75 frames (2.5 s) more, the key does nothing then
const int kCool = 75;
int gCool;                 // frames left (hook)
std::atomic<bool> gUsed{false};  // a dodge this run (speedrun.cpp: no records)

// (31.12.2026, the dive played 0 frames) the sets of our own straight from their table: re4_arc_entry reads a
// counted archive's second table (ofs[count + no]) past our 0x400 bytes, which for the dive's set was 0
void* pickPtr(int from, PlArc* arc, unsigned no)
{
    if (!from) return PL_ARC_PTR(arc, no);
    // (31.12.2026, the crash on the flip) em2c's set lies before its table: its offsets wrap round, so the sum is
    // taken in 32 bits as re4_arc_entry takes it (all of it lies below 4 GB)
    return arc->ofs[no] ? (void*) (unsigned long) (u32) ((u32) (unsigned long) arc + arc->ofs[no]) : 0;
}

void dodgeRoutine(cPlayer* pl)
{
    PlArc* const own = pl->subArc;
    const Pick& pk = kPicks[gPick];
    PlArc* const arc = pk.from == 2 ? (PlArc*) (unsigned long) kDiveArc
                       : pk.from ? (PlArc*) (unsigned long) kArcAddr : pG->pPlayer;
    if (pk.from) pl->subArc = arc;
    static unsigned played;
    switch (pl->r_no_2) {
    case 0: {
        played = 0;
        // through the archive, as em2c's EM_ARC(pl, no)
        u16 sq = 0xFFFF;
        if (pk.from == 2) {
            sq = gDiveSeq ? 5 : 0xFFFF;
        } else if (pk.from) {
            for (unsigned c = 0; c < gCandN; c++)
                if (gCandMot[c] == pk.no) sq = gCandSeq[c];
        } else {
            for (int c = 0; c < kOwnN; c++)
                if (kOwnMot[c] == pk.no) sq = kOwnSeq[c];
        }
        void* mot = pickPtr(pk.from, arc, pk.from == 2 ? 4u : pk.no);
        void* seq = sq != 0xFFFF ? pickPtr(pk.from, arc, sq) : 0;
        MotionSetCore(pl, &pl->Motion, mot, seq, 5, 1, 0);
        pl->r_no_2++;
    }
        // fall through
    case 1:
        if (MotionMove(pl, 0) || (pk.cut && ++played >= pk.cut)) {
            re4_log("dodge: %d done after %u frames", gWhich, played);
            EndPlDamage();
        }
        break;
    }
    pl->subArc = own;  // as em2c: Leon's own archive back after the call
    // the shield of the first frames, then none (a blow of the game's own may have set a longer one: only ours ends)
    static bool shielded;
    if (pl->r_no_2 <= 1 && (int) played < window()) {
        if (pl->dmg.m_Timer < 2) pl->dmg.m_Timer = 2;
        shielded = true;
    } else if (shielded) {
        if (pl->dmg.m_Timer <= 2) pl->dmg.m_Timer = 0;
        shielded = false;
    }
}

// (31.12.2026, the fork owner plays the Verdugo fight from his save) each motion the game itself sets on Leon, by
// its entry in his own archive or in the archive of what caught him (em2c's dodges), logged once per change
int entryOf(const PlArc* arc, const void* mot)
{
    if (!arc || !mot) return -1;
    const bool counted = arc->ofs[0] < 0x1000 && arc->ofs[2] == 0 && arc->ofs[3] == 0;
    const unsigned first = counted ? 4 : 0;
    // (31.12.2026) a counted archive may hold more than 0x100 (Krauser's): its whole table
    const unsigned end = counted ? arc->ofs[0] + 4 : 0x100;
    const unsigned long d = (unsigned long) mot - (unsigned long) arc;
    const u32* const t = arc->ofs;
    for (unsigned i = first; i < end; i++)
        if (t[i] && t[i] == d) return (int) i;
    return -1;
}

void watch(unsigned)
{
    cPlayer* pl = pPL;
    if (!pG || !pl) return;
    static const void* last;
    static unsigned held, lastRno;
    const void* mot = pl->Motion.pMot;
    held++;
    if (mot == last) return;
    // (31.12.2026, the Krauser fight: the game ends its dodges before their last frame) how long the one before ran
    if (last && lastRno == 4) re4_log("dodge watch: that dodge ran %u frames", held);
    last = mot;
    held = 0;
    lastRno = (unsigned) pl->r_no_0;
    if (!mot) return;
    const MotionData* md = (const MotionData*) mot;
    const int own = entryOf(pG->pPlayer, mot);
    cEm* by = pl->pEmCatch;
    int theirs = own < 0 && by ? entryOf(by->subArc, mot) : -1;
    // (31.12.2026, the Krauser fight: his dodges came from an archive the catcher's was not) every enemy's archive
    for (u32 i = 0; own < 0 && theirs < 0 && i < EmMgr.getArrayNum(); i++) {
        cEm* e = EmMgr.fastAt(i);
        if (!e || (cEm*) e == (cEm*) pl || !e->isAlive() || (unsigned long) e->subArc >> 32) continue;
        const int k = entryOf(e->subArc, mot);
        if (k >= 0) {
            by = e;
            theirs = k;
        }
    }
    if (own < 0 && theirs < 0 && kArcAddr && gLoaded == 1) {
        const int k = entryOf((const PlArc*) (unsigned long) kArcAddr, mot);
        if (k >= 0) {
            re4_log("dodge watch: room %03x, Leon plays the dodge test's Verdugo entry 0x%02x (%u frames)",
                    (unsigned) pG->room_id, k, (unsigned) md->maxFrame);
            return;
        }
    }
    if (own >= 0)
        re4_log("dodge watch: room %03x, Leon plays his own 0x%02x (%u frames), routine %d/%d/%d", (unsigned) pG->room_id,
                own, (unsigned) md->maxFrame, (int) pl->r_no_0, (int) pl->r_no_1, (int) pl->r_no_2);
    else if (theirs >= 0)
        re4_log("dodge watch: room %03x, Leon plays enemy %02x's 0x%02x (%u frames, %u joints), routine %d/%d/%d",
                (unsigned) pG->room_id, by ? (unsigned) by->id : 0u, theirs, (unsigned) md->maxFrame,
                (unsigned) md->nParts, (int) pl->r_no_0, (int) pl->r_no_1, (int) pl->r_no_2);
    else if (pl->r_no_0 == 4 || pl->r_no_0 == 5) {
        // (31.12.2026, the Krauser fight: the forward dive in none of the archives searched) the nearest archive
        // below it among those the game points at, with each enemy's own and its second
        const unsigned long at = (unsigned long) mot;
        unsigned long best = 0;
        char what[48] = "none";
        auto near = [&](const void* base, const char* name, int id) {
            const unsigned long b = (unsigned long) base;
            if (!b || b > at || (best && b <= best)) return;
            best = b;
            if (id >= 0) snprintf(what, sizeof(what), "%s of enemy %02x", name, id);
            else snprintf(what, sizeof(what), "%s", name);
        };
        near(pG->pPlayer, "Leon's archive", -1);
        near(pG->pWep, "the weapon archive", -1);
        near(pG->pRoom, "the room archive", -1);
        for (u32 i = 0; i < EmMgr.getArrayNum(); i++) {
            cEm* e = EmMgr.fastAt(i);
            if (!e || (cEm*) e == (cEm*) pl || !e->isAlive()) continue;
            near(e->subArc, "the archive", (int) e->id);
            near(e->subArc2, "the second archive", (int) e->id);
        }
        int k = -1;
        for (u32 i = 0; best && k < 0 && i < EmMgr.getArrayNum(); i++) {
            cEm* e = EmMgr.fastAt(i);
            if (e && (unsigned long) e->subArc2 == best) k = entryOf(e->subArc2, mot);
        }
        re4_log("dodge watch: room %03x, Leon plays a motion at 0x%08lx (%u frames, %u joints), routine %d/%d/%d: "
                "0x%lx past %s%s, entry %d", (unsigned) pG->room_id, at, (unsigned) md->maxFrame, (unsigned) md->nParts,
                (int) pl->r_no_0, (int) pl->r_no_1, (int) pl->r_no_2, best ? at - best : 0ul, what,
                best ? "" : " (none below)", k);
    } else
        re4_log("dodge watch: room %03x, Leon plays a motion of another archive (%u frames, %u joints), routine %d/%d/%d",
                (unsigned) pG->room_id, (unsigned) md->maxFrame, (unsigned) md->nParts, (int) pl->r_no_0,
                (int) pl->r_no_1, (int) pl->r_no_2);
}
std::atomic<bool> gWatching{false};
std::atomic<bool> gOn{false};  // the app menu's switch
}  // namespace

// (31.12.2026) a dodge since the last ask (runtime/speedrun.cpp: the run sets no records)
extern "C" int re4_dodge_used(void) { return gUsed.exchange(false) ? 1 : 0; }

// (31.12.2026, the fork owner forgot the key after the app came back) the watch from the game's start (aim_options.cpp)
extern "C" void re4_dodge_watch_start()
{
    if (!gWatching.exchange(true)) {
        re4_add_frame_hook(watch);
        re4_log("dodge watch: on from the start");
    }
}

namespace {

bool canStart()
{
    cPlayer* pl = pPL;
    if (!pG || !pl || pG->Rno0 != 3) return false;
    if (StaFlagChk(pG, STA_EVENT)) return false;
    if (pl->r_no_0 != 0) return false;
    return pl->r_no_1 <= 3;  // standing, walking, backing, running
}

void hook(unsigned)
{
    if (gCool > 0) gCool--;
    const int want = gPending.load();
    if (!want) return;
    if (gWait > 0) {
        gWait--;
        return;
    }
    if (!canStart()) {
        static unsigned told;
        if (++told % 30 == 1)
            re4_log("dodge: %d waits: Leon not free (game %d, event %d, routine %d/%d)", want, pG ? (int) pG->Rno0 : -1,
                    pG ? (StaFlagChk(pG, STA_EVENT) ? 1 : 0) : -1, pPL ? (int) pPL->r_no_0 : -1, pPL ? (int) pPL->r_no_1 : -1);
        return;
    }
    gPending.store(0);
    if (!pG->pPlayer) {
        re4_log("dodge: asked, Leon's archive not there");
        return;
    }
    if (kOwnN < 0) listOwn();
    if (kOwnN <= 0) {
        re4_log("dodge: no motion in Leon's archive");
        return;
    }
    // (31.12.2026, the fork owner's step 1: the three by the stick, played whole as the game plays them)
    gPick = gWant;
    const Pick& pk = kPicks[gPick];
    if (pk.from == 2) {
        loadDive();
        if (gDive != 1) {
            re4_log("dodge: the dive forward not loaded (%d), skipped", gDive);
            return;
        }
    } else if (pk.from) {
        load();
        bool there = gLoaded == 1;
        bool cand = false;
        for (unsigned c = 0; there && c < gCandN; c++) cand = cand || gCandMot[c] == pk.no;
        if (!there || !cand) {
            re4_log("dodge: pick %d of %d: the Verdugo file's 0x%02x not loaded (file %d), skipped", gPick + 1, kPickN,
                    (unsigned) pk.no, gLoaded);
            return;
        }
    }
    gWhich = gPick + 1;
    PlArc* const arc = pk.from == 2 ? (PlArc*) (unsigned long) kDiveArc
                       : pk.from ? (PlArc*) (unsigned long) kArcAddr : pG->pPlayer;
    const MotionData* md = (const MotionData*) pickPtr(pk.from, arc, pk.from == 2 ? 4u : pk.no);
    re4_log("dodge: pick %d of %d: %s entry 0x%02x (%u frames, %u joints): %s", gPick + 1, kPickN,
            pk.from ? "the Verdugo file's" : "Leon's own", (unsigned) pk.no, md ? (unsigned) md->maxFrame : 0u,
            md ? (unsigned) md->nParts : 0u, pk.what);
    gShown = (gPick + 1) | (pk.no & 0xFF) << 8 | (pk.from ? 1 : 0) << 16 | kPickN << 24;
    gCool = (pk.cut ? pk.cut : (md ? (int) md->maxFrame : 60)) + kCool;
    gUsed.store(true);
    SetPlDamage(0, dodgeRoutine);
}

}  // namespace

// 0x189000 + k asks for dodge k (1 back flip, 2 duck, 3 jump aside), 57 reads: 1 read, -1 not readable, 0 not
// tried (core_api.cpp), any thread
extern "C" int re4_dodge_command(int what)
{
    // (30.12.2026, the fork owner: the test on a key, L1 by his choice) 0x189000: the key's dodge, the left stick's way
    // picks it (back: the back flip, to a side: the jump aside, else: the duck), at once
    // (31.12.2026) the app menu's switch (CoreActivity.DODGE_ON, off by default): off, the key does nothing
    if (what == 0x189020 || what == 0x189021) {
        const bool on = what == 0x189021;
        if (gOn.exchange(on) != on) re4_log("dodge: %s (the app's menu)", on ? "on" : "off");
        return 1;
    }
    if (what == 0x189000 && !gOn.load()) return 0;
    if (what == 0x189000) {
        if (!gHooked.exchange(true)) re4_add_frame_hook(hook);
        if (!gWatching.exchange(true)) re4_add_frame_hook(watch);
        const int sx = Joy[0].stickX, sy = Joy[0].stickY;
        if (gCool > 0) {
            gShown = 0xFE << 8 | 1;  // the app: "wait"
            re4_log("dodge: the key, %d frames still to wait", gCool);
            return 1;
        }
        // back: the back flip, to a side: the jump aside, still or forward: the duck
        gWant = sy < -40 ? 0 : (sx < -40 || sx > 40) ? 1 : sy > 40 ? 3 : 2;
        re4_log("dodge: the key, stick %d,%d: %s", sx, sy,
                gWant == 0 ? "the back flip" : gWant == 1 ? "the jump aside" : gWant == 3 ? "the dive forward" : "the duck");
        gWait = 0;
        gPending.store(1);
        return 1;
    }
    if (what == 0x189010) return gShown.load();
    if (what >= 0x189001 && what <= 0x189003) {
        if (!gHooked.exchange(true)) re4_add_frame_hook(hook);  // as the parry does (runtime/parry.cpp)
        gWait = 30;
        gPending.store(what - 0x189000);
        return 1;
    }
    return what == 57 ? gLoaded : -1;
}
