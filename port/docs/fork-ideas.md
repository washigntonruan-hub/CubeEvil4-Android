# Ideas of the fork (washigntonruan-hub/CubeEvil4-Android)

Ideas the fork owner liked, collected so none gets lost. Nothing here is built yet; each one is decided with the
fork owner before it is made (and then moves to `whole-program-status.md`). Newest topics at the top.

## Panel and HUD (29.12.2026), ideas of the fork owner, built 29.12.2026 (runtime/hud_extra.cpp, commands 61 drops, 62 hit ratio, 63 reserve; re4_core_room_enemies for the minimap; none of them marks a run; device test pending)

1. **Drop indicator** (optional, off at first): the game's own ammo points (em_sub.cpp `GetBulletPoint`: handgun 1
   a round in the village and half from the castle on, shotgun 2 a shell, TMP and Chicago 1 in 5, +5) read every
   half second, e.g. "DROP 132 / 150", green below 150 (ammo can drop), red above (none drops); "HG" in yellow while
   the handgun has 59 rounds or fewer (the drop forces handgun ammo). Only reads, changes nothing.
2. **Live hit ratio** (optional): the game's own shots and hits, e.g. "ACC 78% · CH 81%", the same count as the end of
   chapter screen (shots only, a shotgun shot one).
3. **Reserve ammo on the HUD** as in the remake: "22 / 837" by the ammo gauge, the rounds of the weapon held in the
   case (handgun and Red9 share them); "∞" for an endless weapon, nothing for one without reserve (rocket launcher),
   hidden for Ashley, while aiming and in cutscenes.
4. **Enemies on the minimap** (from the Wii recomp's minimap): red dots for the room's living enemies, a bigger gold
   one for a group leader, orange for a Plaga; optional, off at first. Open: does it mark the run (records)?

## Random enemies (the cheats "Random enemies" and "More enemies", `runtime/enemy_random.cpp`) — 29.12.2026

What it does today: in a story room the ordinary Ganados swap places and spread along the room's route (safe floor,
no wall between, away from doors, ladders, items, typewriters, 10 m from Leon at the start), a room of 10 or more
gets -1..+1 of them (20 or more -2..+2); "More enemies" adds about 40 % copies (Berserker: 40/60/100/150/200 %). Never
bosses, r100, Ashley's part, the extra games, waves and reinforcements, special enemies (chainsaw, Garrador, trader,
gatling) or the entries a room script drives; rooms that count their enemies keep the number. Same seed, same room:
the same places.

Ideas of the fork owner (29.12.2026); items 1, 2, 3, 4 and 6 built on 29.12.2026 (see whole-program-status.md),
item 5 (asleep or distracted Ganados) still open, with the stealth mode:

1. **Random weapon of each Ganado** (pitchfork, sickle, axe, knife, torch, dynamite), only among those the room
   already uses (the models). Liked.
2. **A "group leader" Ganado:** about 1 in 20 to 30 with 2x life and a health bar of its own colour (gold), so the
   player sees which one; a better drop when it dies. Liked.
3. **More Plagas** (the head bursting): a little higher with random enemies or with the Berserker level. "A bit
   annoying, but it can be" — only a small rise.
4. **More dynamite Ganados.** Approved (29.12.2026); a shot at the dynamite blows up the group, so it cuts both ways.
5. **Ganados awake at different times:** some start asleep or distracted until they hear a shot or see Leon (goes
   with the stealth mode idea). Liked.
6. **The run marked ("RANDOM ENEMIES") with records of its own**, as for random items. Liked.

Left out: other kinds of enemy from other areas (a castle Zealot in the village): the room lacks the model.

## Random items (the cheat "Random items", `runtime/cheats.cpp`, patch 0218) — 28.12.2026

What it does today: the items lying free in a room (not in barrels or boxes, not carried by an enemy, not hanging or
falling) are dealt anew from a pool when the room loads; a fixed seed, so a room deals the same items after a
reload or a death. Never keys, files, maps, weapons, parts, the enemies' drops, Ashley's part, Assignment Ada or
The Mercenaries. Groups: ammo 36, recovery 26, pesetas 14, grenades 12, treasures 12 (of 100), only items whose
model the room already loaded.

Built on 28.12.2026 (items 1 to 4 and the panel's mark of item 5, see whole-program-status.md; the records of
their own still open). Approved by the fork owner on 28.12.2026; the shares of item 1 to be decided
together, e.g. Easy ammo 32 / recovery 20 / pesetas 20 / grenades 10 / treasures 18, Normal as today, Professional
and Berserker ammo 40 / recovery 30 / pesetas 10 / grenades 12 / treasures 8; the Handcannon's and the Chicago's ammo
must be in the pool):

1. **Shares by difficulty:** more recovery and ammo in the hard modes (Professional, Berserker), more treasures and
   pesetas in Easy; ammo is never cut.
2. **The new ammo in the pool:** the Handcannon's and the Chicago Typewriter's (patch 0290), for the weapon carried.
3. **A rare golden item:** a small chance (about 1 in 200) of something special in place of a dealt item (a First
   Aid Spray, a valuable treasure), a small "jackpot".
4. **Barrels and boxes dealt too** ("mixed world"); riskier, the game fills some of them itself.
5. **The run marked** ("RANDOM ITEMS" in the panel) **with records of its own**, instead of counting as a cheat.

Discarded: fewer ammo and more grenades in Berserker IV / V (the fork owner, 28.12.2026: ammo matters more than
grenades; a full room with grenades only and no rounds would be lost by bad luck, not by play — difficulty stays
fair).

## Other ideas talked about (December 2026)

- **Speedrun panel:** keep the attempt with the save, so a new app installed over the old one and a load do not
  start a new attempt (the 2-2 of the EU Inferno run, 26.12.2026).
- **"JACKPOT!" message** when the random draw gives an endless Handcannon or Chicago ("DOUBLE JACKPOT!" for both),
  in our own words, in the 11 languages.
- **Reserve ammo in the HUD** (as in the remake: "22 / 837").
- **Stealth mode.**
- **Kick combos** (roundhouse, spin, suplex) for "Kick anytime".
- **The Santa hat** tilting with the head; hidden in cutscenes (offered, not wanted for now).
- **Ashley:** accessories, a whole outfit of our own.
- **Achievements** (more of them).
- **More than 30 copies per room** (Berserker).
- **Free camera** (also in first person: the right stick).
- **Krauser attacking without the QTE prompt** (as seen in the US run).
- **Chainsaw enemies and "Kick anytime".**
- **Practice records** for runs with cheats.
- **First person and Berserker in one app** (the Inferno in FPV).

## Ideas from the remake (30.12.2026, the fork owner; for later)

- **Merchant requests in the classic:** small optional missions besides the blue medallions, built on what the fork
  already has: kill the group leader of an area (the leader notice and its gold ring), kill X Ganados in a room
  without being hit (the counters), and so on; the reward money, a free tune-up or an item.
- **Drops that stay:** the Ganados' drops do not blink and vanish after a while, as in the remake (an option; the
  barrels' and crates' items already stay).
- **The weapon on the back:** heavy weapons only (shotguns, rifles) on Leon's back as the rocket launcher already is
  (`cObjLauncher::gripBack`: the model's parent set to Leon's part 2 and a pose), a pose of its own for each; a handgun
  on the thigh at most. The second weapon's model loaded beside the one in hand is the hard part. Another CubeEvil4
  mod shows a shotgun on the back.
- **The dodge:** first the test (`mod/dodge-test`, the Verdugo-fight motions on a key); then a dodge with a timing
  window only while an enemy's attack comes, a short lockout when pressed outside it (no mashing), the stick's way
  picking the back flip, the jump aside, the dive; NO RECORDS.
- **A storage at the merchant:** weapons (and sprays) not in use kept at the merchant instead of sold, as the
  remake's storage; a new weapon found with a full case can go there.
- **Stealth (open):** distracted Ganados, Leon's own footstep noise (the Garrador's hearing) and sight, a knife from
  behind; the hardest of the list.

## Merchant requests and chapter offers (01.01.2027, the fork owner's plan, nothing built yet)

An idea from the remake, made only of what the classic has. Two parts:

- **Requests**: small missions with a reward. The classic has one already, the blue medallions of stage 1
  (`game/stage.cpp`: a request note item switches it on, each target's broken flag is saved, `Sscrn/ss_map.cpp`
  marks the targets on the map, the reward at the end). New requests would use the same base: the map marks, the
  saved progress, the reward. Targets spread in rooms fit it best; counts (headshots) need a counter of their own.
- **Chapter offers**: the attachment free with its weapon when the weapon is bought in that chapter only (the
  remake's free scope with the rifle in one chapter): rifle / scope, semi-auto rifle / its scope, Red9, TMP and
  Matilda / stock, mine thrower / homing sight. Inside the merchant's screen, likely the easier part.

Rewards (the owner's choice): money (the shooting range's prizes as a measure), a treasure, a discount at the
merchant, a free upgrade the player picks (weapon and stat). No ammo.

Draft, chapter by chapter (values to tune; the chapter each weapon comes to the merchant to check in the code):

- Chapter 1: the blue medallions (the game's own, a money bonus added); kill a group leader (random enemies),
  a treasure; offer: the rifle's scope.
- Chapter 2: 10 headshots, money; a fenced house without damage, a discount; offer: the Red9's stock.
- Chapter 3: kill a Garrador, a free upgrade; 5 kills with the knife only, money; offer: the TMP's stock.
- Chapter 4: kill a special enemy (purple on the minimap), a treasure; reach a point within X minutes, a
  discount; offer: the semi-auto rifle's scope.
- Chapter 5: kill a Regenerador, a free upgrade; 20 headshots, much money; offer: the mine thrower's homing sight.

Still to decide: the reward at once or from the merchant; requests fixed or drawn each run; the money values.

Decided since (01.01.2027): the reward from the merchant (the app tells "See the merchant"); the pilot, the crows of
chapter 1-3 (room 109, 15 crows, all with one grenade), 5,000 pesetas; the state in the save's unused bytes
(runtime/requests.cpp). Offers, after the remake's Broken Butterfly (30% off and the magnum ammo recipe free):
- an offer may be the free attachment (Red9 / stock), a discount on the weapon (one without an attachment, as the
  Broken Butterfly), or both at once for a rarer, special offer;
- the classic has no offer label in its shop: the app tells it when the shop opens, as "Chapter offer: Broken
  Butterfly 30% off!".
