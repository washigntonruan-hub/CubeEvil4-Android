package com.ast.re4decomp;

import android.content.Context;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.Layout;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.AlignmentSpan;
import android.text.style.ForegroundColorSpan;
import android.text.style.RelativeSizeSpan;
import android.text.style.StyleSpan;
import android.util.TypedValue;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;

import java.util.List;
import java.util.Locale;

/**
 * (fork mod, wish of the fork's owner, 13.12.2026: "like a LiveSplit panel") The speedrun mode's panel over the picture:
 * a dark, half transparent box with rounded corners; on top the chapter now and its time, running until the chapter
 * closes; in the middle the three newest splits (rooms or chapters, the menu's "Split division") with their coloured
 * differences; at the bottom IGT and RTA to the right, RTA larger. Monospaced, so the columns stand.
 *
 * Its place: the player drags it while RetroTouch's editor is open (setEditing; a gold frame shows it can move) and it
 * stays there (as fractions of the screen, CoreActivity SPEEDRUN_PANEL_X / _Y); outside the editor it takes no touch,
 * so the game's controls under it work as before. Without a place of its own it sits at the top left.
 */
final class SpeedrunPanel extends TextView {
  /** The panel's new place, as fractions of the room around it (0 left / top, 1 right / bottom). */
  interface Moved { void to(float fx, float fy); }

  /** Characters a line: the splits' columns "r104#2  -00:02.1  0:04:18.6". */
  static final int WIDTH = 27;
  private static final int FRAME_EDIT = 0xffd8b35a, DIM = 0xffa8a8a8, LINE = 0x66ffffff;

  private final Moved moved;
  private boolean editing;
  /** (the menu's sliders) the size in percent (50..150), the box's and the text's transparency in percent */
  private int sizePercent = 100, boxClear = 40, textClear = 0;
  private float fx = -1, fy = -1;  // the saved place, -1: the default
  /** (fork mod) lit in gold for a moment after a new best segment (flashGold) */
  private boolean gold;
  private final Runnable goldOff = () -> {
    gold = false;
    frame(editing);
  };
  private int defaultX, defaultY;
  private float downX, downY, startX, startY;

  SpeedrunPanel(Context context, Moved moved) {
    super(context);
    this.moved = moved;
    setTypeface(Typeface.MONOSPACE);
    setIncludeFontPadding(false);
    setLineSpacing(0f, 1.1f);
    look();
    setFocusable(false);
    setClickable(false);
    setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
    addOnLayoutChangeListener((view, l, t, r, b, ol, ot, or, ob) -> {
      if (r - l != or - ol || b - t != ob - ot) place();
    });
  }

  /**
   * The menu's "Panel size", "Background transparency" and "Text transparency": `size` 50..150 percent, `boxClear` and
   * `textClear` 0 (solid) .. 100 (gone) percent.
   */
  void setLook(int size, int boxClear, int textClear) {
    final int s = Math.max(50, Math.min(150, size)), b = Math.max(0, Math.min(100, boxClear)),
        t = Math.max(0, Math.min(100, textClear));
    if (s == sizePercent && b == this.boxClear && t == this.textClear) return;
    sizePercent = s;
    this.boxClear = b;
    this.textClear = t;
    look();  // the coloured parts follow with the next text (CoreActivity renders it again)
  }

  private void look() {
    final float density = getResources().getDisplayMetrics().density, scale = sizePercent / 100f;
    setTextSize(TypedValue.COMPLEX_UNIT_SP, 12 * scale);
    final int text = textAlpha(0xffffffff);
    setTextColor(text);
    setShadowLayer(2f * scale, 0f, scale, textAlpha(0xff000000));
    final int h = Math.round(10 * density * scale), v = Math.round(7 * density * scale);
    setPadding(h, v, h, v);
    frame(editing);
  }

  /** `colour` with the text's transparency. */
  private int textAlpha(int colour) {
    final int a = Math.round(((colour >>> 24) & 0xff) * (100 - textClear) / 100f);
    return (a << 24) | (colour & 0xffffff);
  }

  /** The text, its coloured parts (the differences, the names) with the text's transparency too. */
  @Override public void setText(CharSequence text, BufferType type) {
    if (text instanceof Spanned && textClear > 0) {
      final SpannableStringBuilder b = new SpannableStringBuilder(text);
      for (ForegroundColorSpan span : b.getSpans(0, b.length(), ForegroundColorSpan.class)) {
        final int start = b.getSpanStart(span), end = b.getSpanEnd(span), flags = b.getSpanFlags(span);
        b.removeSpan(span);
        b.setSpan(new ForegroundColorSpan(textAlpha(span.getForegroundColor())), start, end, flags);
      }
      text = b;
    }
    super.setText(text, type);
  }

  private void frame(boolean edit) {
    final float density = getResources().getDisplayMetrics().density;
    GradientDrawable box = new GradientDrawable();
    // the box's transparency: 0 solid black, 100 none
    final int alpha = Math.round(255 * (100 - boxClear) / 100f);
    box.setColor(gold ? Math.max(alpha, 0xb0) << 24 | 0x4a3810 : alpha << 24);
    box.setCornerRadius(10 * density * sizePercent / 100f);
    if (edit) box.setStroke(Math.round(2 * density), FRAME_EDIT, 6 * density, 4 * density);
    else if (gold) box.setStroke(Math.round(2 * density), FRAME_EDIT);
    setBackground(box);
  }

  /** (fork mod) A new best segment: the box lit in gold for a second and a half. */
  void flashGold() {
    gold = true;
    frame(editing);
    removeCallbacks(goldOff);
    postDelayed(goldOff, 1500);
  }

  /** RetroTouch's editor opened (it can be dragged) or closed (it takes no touch). */
  void setEditing(boolean on) {
    if (editing == on) return;
    editing = on;
    frame(on);
  }

  boolean editing() { return editing; }

  /** Its saved place (fractions, -1 the default) and the default (the top left, clear of the screen's edge). */
  void setPlace(float fx, float fy, int defaultX, int defaultY) {
    this.fx = fx;
    this.fy = fy;
    this.defaultX = defaultX;
    this.defaultY = defaultY;
    place();
  }

  private void place() {
    final View parent = (View) getParent();
    if (parent == null || parent.getWidth() == 0) return;
    final int roomX = Math.max(0, parent.getWidth() - getWidth()), roomY = Math.max(0, parent.getHeight() - getHeight());
    setX(fx < 0 ? Math.min(defaultX, roomX) : Math.round(fx * roomX));
    setY(fy < 0 ? Math.min(defaultY, roomY) : Math.round(fy * roomY));
  }

  @Override public boolean dispatchTouchEvent(MotionEvent e) {
    if (!editing) return false;  // outside the editor: the touch goes on to what is under it
    final View parent = (View) getParent();
    if (parent == null) return false;
    switch (e.getActionMasked()) {
      case MotionEvent.ACTION_DOWN:
        downX = e.getRawX();
        downY = e.getRawY();
        startX = getX();
        startY = getY();
        if (parent instanceof ViewGroup) ((ViewGroup) parent).requestDisallowInterceptTouchEvent(true);
        return true;
      case MotionEvent.ACTION_MOVE: {
        final float roomX = Math.max(0, parent.getWidth() - getWidth()), roomY = Math.max(0, parent.getHeight() - getHeight());
        setX(Math.max(0, Math.min(roomX, startX + e.getRawX() - downX)));
        setY(Math.max(0, Math.min(roomY, startY + e.getRawY() - downY)));
        return true;
      }
      case MotionEvent.ACTION_UP:
      case MotionEvent.ACTION_CANCEL: {
        final float roomX = Math.max(1, parent.getWidth() - getWidth()), roomY = Math.max(1, parent.getHeight() - getHeight());
        fx = Math.max(0f, Math.min(1f, getX() / roomX));
        fy = Math.max(0f, Math.min(1f, getY() / roomY));
        if (moved != null) moved.to(fx, fy);
        return true;
      }
      default:
        return true;
    }
  }

  /**
   * The panel's text: `chapter` its name ("1-2", "END", "" not known) and `chapterTime` its time (tenths, -1 not
   * known); `splits` the newest lines (oldest first, from line()); IGT and RTA (tenths); `estimated` marks RTA with ~.
   */
  /** (fork mod) The lines above the big clock the panel's style shows (CoreActivity.panelLines). */
  static final int LINE_SOB = 1, LINE_BPT = 2, LINE_IGT = 4, LINE_OTHER = 8, LINE_LOADS = 16, LINE_PTAS = 32,
      LINE_ALL = 63;

  static CharSequence text(String mark, String chapter, long chapterTime, List<CharSequence> splits, String sob, long igt,
      long rta, long lrt, boolean byLrt, boolean estimated, int lines, long bpt, long loads, int ptas) {
    final SpannableStringBuilder b = new SpannableStringBuilder();
    // practice, a changed speed: in red on top, never hidden (no records then)
    if (!mark.isEmpty()) {
      b.append(mark);
      b.setSpan(new ForegroundColorSpan(InfoHud.BEHIND), 0, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
      b.setSpan(new StyleSpan(Typeface.BOLD), 0, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
      b.append('\n');
    }
    // the chapter now, its time to the right of the same line (the columns are monospaced)
    final String name = "CAP " + (chapter.isEmpty() ? "?" : chapter);
    final String time = chapterTime < 0 ? "–" : InfoHud.clock(chapterTime);
    int from = b.length();
    b.append(name).append(pad(WIDTH - name.length() - time.length())).append(time);
    b.setSpan(new StyleSpan(Typeface.BOLD), from, from + name.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    rule(b);
    for (CharSequence line : splits) b.append('\n').append(line);
    if (splits.isEmpty()) {
      from = b.length() + 1;
      b.append('\n').append("—");
      b.setSpan(new ForegroundColorSpan(DIM), from, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }
    rule(b);
    // (the sum of best, dim, to the right above the clocks)
    if ((lines & LINE_SOB) != 0 && !sob.isEmpty()) {
      b.append('\n');
      final int at = b.length();
      b.append(sob);
      b.setSpan(new ForegroundColorSpan(DIM), at, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
      b.setSpan(new AlignmentSpan.Standard(Layout.Alignment.ALIGN_OPPOSITE), at, b.length(),
          Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }
    // (fork mod) the best possible time: dim label, the time bright (not known yet: a dash)
    if ((lines & LINE_BPT) != 0) labelled(b, "BPT", bpt < 0 ? "–" : InfoHud.clock(bpt));
    // IGT and RTA to the right, RTA larger
    if ((lines & LINE_IGT) != 0) labelled(b, "IGT", InfoHud.clock(igt));
    // the timing the records go by last and larger, the other one small above it
    if ((lines & LINE_OTHER) != 0) {
      b.append('\n');
      from = b.length();
      b.append(byLrt ? "RTA " : "LRT ").append(InfoHud.clock(byLrt ? rta : lrt)).append(byLrt && estimated ? "~" : "");
      b.setSpan(new ForegroundColorSpan(DIM), from, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
      b.setSpan(new AlignmentSpan.Standard(Layout.Alignment.ALIGN_OPPOSITE), from, b.length(),
          Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }
    // (fork mod) the time lost to loads: RTA - LRT
    if ((lines & LINE_LOADS) != 0) labelled(b, "LOADS", InfoHud.clock(loads));
    b.append('\n');
    from = b.length();
    b.append(byLrt ? "LRT " : "RTA ").append(InfoHud.clock(byLrt ? lrt : rta)).append(!byLrt && estimated ? "~" : "");
    b.setSpan(new ForegroundColorSpan(DIM), from, from + 3, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    b.setSpan(new StyleSpan(Typeface.BOLD), from + 4, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    b.setSpan(new RelativeSizeSpan(1.3f), from, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    b.setSpan(new AlignmentSpan.Standard(Layout.Alignment.ALIGN_OPPOSITE), from, b.length(),
        Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    // (fork mod) the pesetas under a rule, in gold
    if ((lines & LINE_PTAS) != 0 && ptas >= 0) {
      rule(b);
      b.append('\n');
      from = b.length();
      b.append(String.valueOf(ptas)).append(" PTAS");
      b.setSpan(new ForegroundColorSpan(InfoHud.GOLD_SEGMENT), from, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
      b.setSpan(new AlignmentSpan.Standard(Layout.Alignment.ALIGN_OPPOSITE), from, b.length(),
          Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }
    return b;
  }

  /** (fork mod) A line to the right: "LABEL value", the label dim. */
  private static void labelled(SpannableStringBuilder b, String label, String value) {
    b.append('\n');
    final int from = b.length();
    b.append(label).append(' ').append(value);
    b.setSpan(new ForegroundColorSpan(DIM), from, from + label.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    b.setSpan(new AlignmentSpan.Standard(Layout.Alignment.ALIGN_OPPOSITE), from, b.length(),
        Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
  }

  /** A split's line: "r104#2  -00:02.1  0:04:18.6", the difference green (ahead), red (behind), gold (a best segment). */
  static CharSequence line(String name, long rta, int pbFlags, long delta) {
    final SpannableStringBuilder b = new SpannableStringBuilder();
    final String n = name.length() > 7 ? name.substring(0, 7) : name;
    b.append(n).append(pad(8 - n.length()));
    final String d = (pbFlags & 1) != 0 ? InfoHud.delta(delta) : "";
    final int from = b.length();
    b.append(d).append(pad(Math.max(1, WIDTH - 8 - d.length() - InfoHud.clock(rta).length())));
    if (!d.isEmpty()) {
      final int colour = (pbFlags & 2) != 0 ? InfoHud.GOLD_SEGMENT : delta < 0 ? InfoHud.AHEAD : InfoHud.BEHIND;
      b.setSpan(new ForegroundColorSpan(colour), from, from + d.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }
    b.append(InfoHud.clock(rta));
    return b;
  }

  private static void rule(SpannableStringBuilder b) {
    final int from = b.length() + 1;
    b.append('\n').append(repeat('─', WIDTH));
    b.setSpan(new ForegroundColorSpan(LINE), from, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    b.setSpan(new RelativeSizeSpan(0.6f), from, b.length(), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
  }

  static String pad(int n) { return repeat(' ', Math.max(0, n)); }

  private static String repeat(char c, int n) {
    final StringBuilder s = new StringBuilder(n);
    for (int i = 0; i < n; i++) s.append(c);
    return s.toString();
  }

  @Override public String toString() { return String.format(Locale.ROOT, "SpeedrunPanel(%.2f, %.2f)", fx, fy); }
}
