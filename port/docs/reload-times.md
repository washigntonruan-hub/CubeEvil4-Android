# Reload times: the merchant's number against the game's own timer

Measured by the fork owner on the Retroid (EU disc, Inferno), 29.12.2026, with the app's "Reload timer"
(`runtime/hud_extra.cpp`, command 64): from the frame the reload starts to the first frame the laser is back (or the
aim, for a scope). The merchant shows `PlReloadSpeedTbl` frames / 30 (the reload move alone).

| Weapon | Reload level | Merchant | Measured | Difference |
|---|---|---|---|---|
| Handgun | max | 0.87 s | 0.93 s | +0.06 s (2 frames) |
| Striker | 1 (assumed) | 3.00 s | 3.27 s | +0.27 s (8 frames) |
| Broken Butterfly | 1 | 3.67 s | 4.73 s | +1.06 s |
| Broken Butterfly | 2 | 3.00 s | 4.17 s | +1.17 s |
| Broken Butterfly | 3 (max) | 2.33 s | 3.10 s | +0.77 s |
| Handcannon | 1 | 3.67 s | 3.70 s | +0.03 s (1 frame; a first try of 4.20 s was a slow re-aim) |
| Handcannon | 2 | 2.87 s | 3.10 s | +0.23 s |
| Handcannon | 3 (max) | 1.83 s | 2.10 s | +0.27 s |
| Killer7 | 1 | 1.83 s | 1.97 s | +0.14 s |
| Killer7 | 2 | 1.53 s | 1.80 s | +0.27 s |
| Killer7 | 3 (max) | 0.93 s | 0.97 s | +0.04 s (1 frame; a first try of 1.47 s was a slow re-aim) |

Notes:
- The Handgun's 2 frames: the way back to the aim and the laser drawn (the timer sees it one frame later).
- The Broken Butterfly keeps 0.8 to 1.2 s beyond the merchant's number at every level: a part of the revolver's
  reload (the cylinder, the heavy gun raised again) the table does not hold. Real gain level 1 -> 2: 0.56 s
  (merchant 0.67), level 2 -> 3: 1.07 s (merchant 0.67), level 1 -> 3: 1.63 s (merchant 1.34).
- Measured again with the aim held: the Killer7 and the Handcannon at the merchant's number plus 1 frame. The other
  rows (the Broken Butterfly's, the Handcannon's level 2 and 3) may hold a slow re-aim too: to repeat.
- (first tries) The Handcannon keeps only 0.2 to 0.5 s beyond the merchant's number: at the same merchant time as the Broken
  Butterfly's level 1 (3.67 s) it is half a second faster for real; at its max (2.10 s) a second faster than the
  Broken Butterfly's max (3.10 s).
- The Killer7 at level 1 (1.97 s) reloads faster for real than the Handcannon at its max (2.10 s), with the same
  merchant number (1.83 s); its max (0.97 s) is the merchant's number plus 1 frame, a real gain of 1.00 s over its level 1
  (merchant 0.90 s).
- Still to measure: the Striker's level.
- One measurement each; the report's log lines ("reload timer: ...") give the reload move's frames too.
