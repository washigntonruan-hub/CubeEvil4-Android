package com.ast.re4decomp;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.text.SpannableString;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.view.View;
import android.widget.TextView;
import java.util.Locale;

/**
 * The Information HUD over the game (0.99.11, wish of the project owner, 12.11.2026; before the "FPS display"): the
 * menu's button moves it through its places as before (CoreActivity.FPS_PLACE: off, bottom left, bottom centre, top
 * left, top centre), check boxes under it choose what it shows, in this order:
 * - the game's frames per second, with "60 FPS" also the pictures on the screen (as the FPS display showed them);
 * - the screen's rate in Hz;
 * - the resolution the renderer draws at ("1920×1008 (3×)", as the FPS display showed it);
 * - the game's play time, hours:minutes:seconds, two digits each: the game's own (core command 25,
 *   runtime/instant_game.cpp re4_instant_play_seconds), which every save keeps, the typewriter's and the instant
 *   slot's, as the game's own screens show it; the app menu and the app in the background do not count.
 * - (1.2.2, wish of the project owner, 30.11.2026) the temperature: the CPU's where Android lets an app read it, else
 *   the battery's, named ("CPU 47°C", "Battery 36°C"; °F where the phone's region says so), yellow and red when
 *   Android says the device gets hot (its thermal status or headroom, ThermalWatch) (HudSensors);
 * - (1.2.2) the battery: its outline with the level in % inside, green with a bolt while plugged in (BatteryIcon).
 * The first four are on until a box is cleared (a FPS display of before shows what it showed, and the time); the
 * temperature and the battery are off until ticked (the line the testers know stays as it was).
 */
final class InfoHud {
  /** The check boxes (the graphics settings), true until cleared. */
  static final String FPS = "hudFps", HZ = "hudHz", RESOLUTION = "hudResolution", TIME = "hudTime";
  /** (1.2.2) off until ticked. */
  static final String TEMPERATURE = "hudTemperature", BATTERY = "hudBattery";
  static final String[] PARTS = {FPS, HZ, RESOLUTION, TIME, TEMPERATURE, BATTERY};
  /** The temperature's colours when Android says the device gets hot (heat). */
  static final int WARM = 0xFFFFD54F, HOT = 0xFFFF6E5A;
  /** The core's command for the play time in seconds (CoreBridge.cheatAction), -1 outside a game. */
  static final int PLAY_TIME_COMMAND = 25;
  /** Between the parts. */
  static final String GAP = " · ";
  /** (fork mod) the core's command for the difficulty counter (runtime/da_counter.cpp): -1 outside a game, else the
   *  points in bits 0..13, the rank in bits 14..17 and the chapter's kills in bits 18..30. */
  static final int DA_COUNTER_COMMAND = 26;

  private InfoHud() {}

  static boolean shows(SharedPreferences graphics, String part) { return graphics.getBoolean(part, !offFirst(part)); }

  /** (1.2.2) the parts off until ticked: the temperature and the battery. */
  static boolean offFirst(String part) { return TEMPERATURE.equals(part) || BATTERY.equals(part); }

  /** (fork mod) The speedrun mode's commands (runtime/speedrun.cpp): IGT and RTA in tenths (-1 outside a run), the
   *  flags (bit 0 RTA runs, 1 the story ended, 2 RTA estimated, 3 IGT runs, bits 8..15 the splits), a split's fields
   *  (SPEEDRUN_SPLIT + split << 2 + 0 its chapter as chapter << 8 | section, 255 << 8 the end, + 1 IGT, + 2 RTA). */
  static final int SPEEDRUN_IGT = 27, SPEEDRUN_RTA = 28, SPEEDRUN_FLAGS = 29, SPEEDRUN_SPLIT = 0x20000;
  /** (fork mod) the room splits (runtime/speedrun.cpp): how many so far; the newest eight, SPEEDRUN_ROOM_SPLIT + i << 2
   *  (0 the newest) + 0 room_id << 8 | visit, + 1 IGT, + 2 RTA, + 3 delta << 3 | flags; the room bests: how many
   *  (PB_ROOM_COUNT + difficulty), PB_ROOM + difficulty << 16 + index << 2 + 0 room_id << 8 | visit, + 1 the best
   *  total, + 2 the best time in the room. */
  /** (fork mod) the panel's top line: the chapter now (chapter << 8 | section, 255 << 8 the end, -1 not known) and the
   *  RTA tenths when it began (-1 not known). */
  static final int SPEEDRUN_CHAPTER = 31, SPEEDRUN_CHAPTER_START = 32;
  /** (fork mod) tenths since the practice point was loaded (-1 not a practice run). */
  static final int SPEEDRUN_PRACTICE = 38;
  /** (fork mod) LRT (the loadings removed): now, when the chapter now began, a chapter split's (SPEEDRUN_SPLIT_LRT +
   *  split << 2 + 0 LRT, + 1 its delta << 3 | flags), a room split's (SPEEDRUN_ROOM_LRT + i << 2, the same); the
   *  personal bests by LRT are at PB_LRT added to PB_BASE and PB_ROOM_COUNT, PB_ROOM_LRT added to PB_ROOM. */
  static final int SPEEDRUN_LRT = 33, SPEEDRUN_CHAPTER_START_LRT = 34, SPEEDRUN_SPLIT_LRT = 0x20400,
      SPEEDRUN_ROOM_LRT = 0x20C00, PB_LRT = 0x800, PB_ROOM_LRT = 1 << 19;
  static final int SPEEDRUN_ROOM_COUNT = 30, SPEEDRUN_ROOM_SPLIT = 0x20800, PB_ROOM_COUNT = 0x30300, PB_ROOM = 0x100000;

  /** (fork mod) "r101" (stage, room as the game's files name them), "r101#2" for the second visit of the run. */
  static String roomName(int code) {
    if (code < 0) return "?";
    final int stage = (code >> 16) & 0xFF, room = (code >> 8) & 0xFF, visit = code & 0xFF;
    return String.format(Locale.ROOT, "r%x%02x", stage, room) + (visit > 1 ? "#" + visit : "");
  }

  /** (fork mod) "1:02:03.4" from tenths of a second (hours, minutes and seconds two digits, then the tenth). */
  static String clock(long tenths) {
    if (tenths < 0) tenths = 0;
    final long s = tenths / 10;
    return String.format(Locale.ROOT, "%d:%02d:%02d.%d", s / 3600, s / 60 % 60, s % 60, tenths % 10);
  }

  /** (fork mod) the personal bests' commands (runtime/speedrun.cpp): PB_BASE + difficulty << 6 + split << 1 + 0 the
   *  best total, + 1 the best segment (tenths, -1 none); PB_CLEAR + difficulty clears it (PB_DIFFICULTIES: all). A
   *  split's field 3: its delta << 3 | flags (bit 0 a best to compare with, 1 a new best segment, 2 a new best total). */
  static final int PB_BASE = 0x30000, PB_CLEAR = 0x30200, PB_DIFFICULTIES = 10, PB_SPLITS = 20;  // (fork mod) 4..7: Berserker II, III, IV, V; 8, 9: V with 1.5x and 1x ammo

  /** (fork mod, 24.12.2026) a personal best's command: difficulties 0..7 at PB_BASE + d << 6, 8 and 9 (Berserker V
   *  with 1.5x and 1x ammunition) at 0x30400 / the LRT's 0x30500 + (d - 8) << 6; + split << 1 + 0 total, 1 segment. */
  static int pbCommand(boolean lrt, int d, int split, int segment) {
    final int base = d < 8 ? PB_BASE + (lrt ? PB_LRT : 0) + (d << 6) : (lrt ? 0x30500 : 0x30400) + ((d - 8) << 6);
    return base + (split << 1) + segment;
  }

  /** (fork mod, 24.12.2026) a room best's command: difficulties 0..7 at PB_ROOM + d << 16, 8 and 9 at 0x1C0000 + the
   *  LRT << 17 + (d - 8) << 16; + index << 2 + field. */
  static int roomCommand(boolean lrt, int d, int index) {
    final int base = d < 8 ? PB_ROOM + (lrt ? PB_ROOM_LRT : 0) + (d << 16) : 0x1C0000 + (lrt ? 1 << 17 : 0) + ((d - 8) << 16);
    return base + (index << 2);
  }
  /** (fork mod) the deltas' colours: ahead green, behind red, a new best segment gold (LiveSplit's). */
  static final int AHEAD = 0xff5ad75a, BEHIND = 0xffff5a5a, GOLD_SEGMENT = 0xffffc94a;

  /** (fork mod) "-00:08.5" / "+00:04.2" (minutes, seconds, the tenth; hours in front when there are any). */
  static String delta(long tenths) {
    final char sign = tenths < 0 ? '-' : '+';
    final long t = Math.abs(tenths), s = t / 10;
    return s >= 3600 ? String.format(Locale.ROOT, "%c%d:%02d:%02d.%d", sign, s / 3600, s / 60 % 60, s % 60, t % 10)
        : String.format(Locale.ROOT, "%c%02d:%02d.%d", sign, s / 60, s % 60, t % 10);
  }

  /** (fork mod) the personal bests' split names in their order: 1-1 .. 5-4, Final, then END. */
  static String pbSplitName(int split) {
    if (split == PB_SPLITS - 1) return "END";
    if (split == PB_SPLITS - 2) return "FINAL";
    final int[] sections = {3, 3, 4, 4, 4};
    int chapter = 1, k = split;
    while (chapter <= sections.length && k >= sections[chapter - 1]) k -= sections[chapter++ - 1];
    return chapter + "-" + (k + 1);
  }

  /** (fork mod) a split's name: "1-3" (chapter, section), "END" at the story's end. */
  static String splitName(int code) {
    if (code < 0) return "?";
    if ((code >> 8) == 255) return "END";
    return (code >> 8) + "-" + (code & 0xFF);
  }

  /** (fork mod) the deaths (the game's continues: of the game | of the chapter << 16), the difficulty now, the sum of
   *  best (SOB + timing << 4 + difficulty: tenths; SOB_COUNT + ...: the segments known). */
  static final int DEATHS_COMMAND = 44, DIFFICULTY_COMMAND = 43, SOB = 0x30E00, SOB_COUNT = 0x30F00;

  /** (fork mod) "DEATHS 7 (CH 2)": the game's and the chapter's; "" outside a game or from a core without it. */
  /** (fork mod) the hits taken (runtime/speedrun.cpp, command HITS_COMMAND): "HITS 3 (CH 1)", "" outside a run. */
  static final int HITS_COMMAND = 48;
  static String hits(int status) {
    if (status < 0) return "";
    return String.format(Locale.ROOT, "HITS %d (CH %d)", status & 0x7FFF, (status >> 16) & 0x7FFF);
  }

  /** (fork mod, runtime/hud_extra.cpp) the drop indicator: "DROP 64/150" (+ " HG" while handgun ammo comes first). */
  static final int DROP_INDICATOR_COMMAND = 61, HIT_RATIO_COMMAND = 62, RESERVE_AMMO_COMMAND = 63;
  static final int RELOAD_TIMER_COMMAND = 64, LEADERS_COMMAND = 65;

  /** The group leaders of the room still alive: "LEADER x2"; nothing while there are none. */
  static String leaders(int status) {
    return status > 0 ? "LEADER x" + status : "";
  }

  /** The reload timer: the last reload in seconds (game frames / 30), "RELOAD 1.83s", "RELOAD ..." while timing one. */
  static String reloadTimer(int status) {
    if (status < 0) return "";
    if ((status & (1 << 30)) != 0) return "RELOAD ...";
    return String.format(Locale.ROOT, "RELOAD %.2fs", (status & 0xFFFF) / 30.0f);
  }
  static String dropIndicator(int status) {
    if (status < 0) return "";
    final int points = status & 0x7FFF;
    return "DROP " + (points < 150 ? points + "/150" : "NONE") + ((status & 0x10000) != 0 && points < 150 ? " HG" : "");
  }

  /** The live hit ratio as the result screen rounds it: "ACC 78% (CH 81%)", "--" before the first shot. */
  static String hitRatio(int status) {
    if (status < 0) return "";
    final String game = (status & 0x10000) != 0 ? (status & 0xFF) + "%" : "--";
    final String chapter = (status & 0x20000) != 0 ? ((status >> 8) & 0xFF) + "%" : "--";
    return "ACC " + game + " (CH " + chapter + ")";
  }

  /** The held weapon's magazine and the rest of its ammo in the case: "AMMO 22 / 837", "AMMO \u221e" when endless. */
  static String reserveAmmo(int status) {
    if (status < 0) return "";
    if ((status & (1 << 30)) != 0) return "AMMO \u221e";
    return "AMMO " + (status & 0xFFF) + " / " + ((status >> 12) & 0x3FFFF);
  }

  static String deaths(int status) {
    if (status < 0) return "";
    return String.format(Locale.ROOT, "DEATHS %d (CH %d)", status & 0x7FFF, (status >> 16) & 0x7FFF);
  }

  /** (fork mod) "SOB 1:42:10.3", " (12/19)" while segments are missing; "" without any. */
  static String sob(int tenths, int known) {
    if (tenths < 0 || known <= 0) return "";
    return "SOB " + clock(tenths) + (known < 19 ? String.format(Locale.ROOT, " (%d/19)", Math.min(known, 19)) : "");
  }

  /** (fork mod) the enemy counter's command (runtime/health_bars.cpp): alive | total << 16, -1 outside a game. */
  static final int ENEMY_COUNTER_COMMAND = 35;

  /** (fork mod) "ENEMIES 4/7": alive in the room now / the room's so far; "" outside a game or from a core without it. */
  static String enemyCounter(int status) {
    if (status < 0) return "";
    return String.format(Locale.ROOT, "ENEMIES %d/%d", status & 0xFFFF, (status >> 16) & 0x7FFF);
  }

  /** (fork mod) "RANK 5 (5500) · KILLS 12" from the command 26's answer; "" outside a game or from a core without it
   *  (below 0). */
  static String daCounter(int status) {
    if (status < 0) return "";
    final int point = status & 0x3FFF, rank = (status >> 14) & 0xF, kills = (status >> 18) & 0x1FFF;
    return String.format(Locale.ROOT, "RANK %d (%d)%sKILLS %d", rank, point, GAP, kills);
  }

  /** "07:18:43": hours, minutes and seconds, two digits each (more hours from 100 on); "--:--:--" outside a game. */
  static String time(long seconds) {
    if (seconds < 0) return "--:--:--";
    return String.format(Locale.ROOT, "%02d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
  }

  /** The HUD's line: the parts shown, in their order, the empty ones left out; "" when none is shown. */
  static String line(boolean fps, String fpsText, boolean hz, String hzText, boolean resolution, String resolutionText,
                     boolean time, String timeText, boolean temperature, String temperatureText, boolean battery,
                     String batteryText) {
    StringBuilder b = new StringBuilder();
    add(b, fps, fpsText);
    add(b, hz, hzText);
    add(b, resolution, resolutionText);
    add(b, time, timeText);
    add(b, temperature, temperatureText);
    add(b, battery, batteryText);
    return b.toString();
  }

  /**
   * (1.2.2) "CPU 47°C" (the CPU's, when it can be read), else "Battery 36°C" (`batteryWord` in the menu's language),
   * in °F where `fahrenheit`; "" when neither is known.
   */
  static String temperature(float cpu, float battery, String batteryWord, boolean fahrenheit) {
    final boolean isCpu = !Float.isNaN(cpu);
    final float c = isCpu ? cpu : battery;
    if (Float.isNaN(c)) return "";
    final long shown = Math.round(fahrenheit ? c * 9f / 5f + 32f : c);
    return (isCpu ? "CPU" : batteryWord) + " " + shown + (fahrenheit ? "°F" : "°C");
  }

  /**
   * (1.2.2) whether `locale` shows °F: Android 14's regional preference ("mu": "fahrenhe" or "celsius") where set,
   * else the regions that use it (CLDR: the USA, the Bahamas, Belize, the Cayman Islands, Puerto Rico, Palau).
   */
  static boolean fahrenheit(Locale locale) {
    final String mu = locale.getUnicodeLocaleType("mu");
    if (mu != null && !mu.isEmpty()) return mu.equals("fahrenhe");
    switch (locale.getCountry()) {
      case "US": case "BS": case "BZ": case "KY": case "PR": case "PW":
        return true;
      default:
        return false;
    }
  }

  /**
   * (1.2.2) the temperature's colour from Android's view of the heat (ThermalWatch): 0 (the HUD's white) while it is
   * fine, WARM from "moderate" or a headroom of 0.85, HOT from "severe" or a headroom of 1.0 (Android throttles hard).
   */
  static int heat(int status, float headroom) {
    if (status >= 3 || headroom >= 1.0f) return HOT;  // PowerManager.THERMAL_STATUS_SEVERE
    if (status >= 2 || headroom >= 0.85f) return WARM;  // THERMAL_STATUS_MODERATE
    return 0;
  }

  /** (1.2.2) the battery part's text, drawn over by BatteryIcon: "78%"; "" without a battery. */
  static String batteryText(HudSensors.Battery b) { return b != null && b.present ? b.percent + "%" : ""; }

  /**
   * (1.2.2) the line as the HUD shows it: the temperature in the heat's colour (`heatColour` 0: as the rest), the
   * battery (the last part, when shown) as its icon.
   */
  static CharSequence styled(String line, String temperatureText, int heatColour, String batteryText,
      HudSensors.Battery battery) {
    if (line.isEmpty()) return line;
    final SpannableString s = new SpannableString(line);
    if (heatColour != 0 && !temperatureText.isEmpty()) {
      final int at = line.lastIndexOf(temperatureText);
      if (at >= 0)
        s.setSpan(new ForegroundColorSpan(heatColour), at, at + temperatureText.length(),
            Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }
    if (battery != null && battery.present && !batteryText.isEmpty() && line.endsWith(batteryText)) {
      s.setSpan(new BatteryIcon(battery.percent, battery.plugged), line.length() - batteryText.length(), line.length(),
          Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }
    return s;
  }

  /** The HUD's view (CoreActivity; the pictures): small white letters on a dark see-through band, left to right. */
  static TextView view(Context context) {
    TextView v = new TextView(context);
    v.setTypeface(Typeface.MONOSPACE);
    v.setTextSize(11);
    v.setTextColor(Color.WHITE);
    v.setBackgroundColor(0x60000000);
    v.setPadding(8, 2, 8, 2);
    // bottom left and left to right in every language, Arabic too (the menu's switch says so)
    v.setTextDirection(View.TEXT_DIRECTION_LTR);
    return v;
  }

  private static void add(StringBuilder b, boolean on, String text) {
    if (!on || text == null || text.isEmpty()) return;
    if (b.length() > 0) b.append(GAP);
    b.append(text);
  }
}
