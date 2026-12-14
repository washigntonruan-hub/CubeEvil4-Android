package com.ast.re4decomp;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.view.View;

import java.util.Locale;

/**
 * (fork mod, wish of the fork's owner, 14.12.2026) The rank graph: the difficulty's points (0..10999) through the
 * chapter now, one sample every `seconds` of play (runtime/da_counter.cpp). Bands for the ranks 1..10 (each 1000
 * points) with their numbers at the left, coloured from green (easy) to red (hard) like the difficulty counter's rank,
 * the line in gold, the time under it.
 */
final class RankGraphView extends View {
  private final int[] points;
  private final int seconds;
  private final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG), band = new Paint(), grid = new Paint(),
      label = new Paint(Paint.ANTI_ALIAS_FLAG), dot = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final float density;

  RankGraphView(Context context, int[] points, int seconds) {
    super(context);
    this.points = points;
    this.seconds = Math.max(1, seconds);
    density = context.getResources().getDisplayMetrics().density;
    line.setColor(0xffe0b04a);
    line.setStyle(Paint.Style.STROKE);
    line.setStrokeWidth(2.5f * density);
    line.setStrokeJoin(Paint.Join.ROUND);
    grid.setColor(0x33ffffff);
    grid.setStrokeWidth(1f);
    label.setColor(0xffb8b8b8);
    label.setTextSize(11 * density);
    label.setTypeface(Typeface.MONOSPACE);
    dot.setColor(0xffffffff);
    setFocusable(true);  // the controller scrolls past it
    setContentDescription("rank graph");
  }

  @Override protected void onMeasure(int widthSpec, int heightSpec) {
    final int w = MeasureSpec.getSize(widthSpec);
    setMeasuredDimension(w, Math.round(220 * density));
  }

  /** The rank's colour: 1..3 green, 4..6 white, 7..8 orange, 9..10 red (the counter's). */
  static int rankColour(int rank) {
    return rank <= 3 ? 0xff8ce678 : rank <= 6 ? 0xfff0f0f0 : rank <= 8 ? 0xfffaaa3c : 0xfff5503c;
  }

  @Override protected void onDraw(Canvas c) {
    final float left = 34 * density, right = getWidth() - 10 * density, top = 8 * density,
        bottom = getHeight() - 22 * density;
    final float h = bottom - top, w = right - left;
    // the ten rank bands (the rank is points / 1000: rank 5 holds 5000..5999; 1 from 0, 10 to the top), faint, their
    // numbers at the left
    for (int r = 1; r <= 10; r++) {
      final float lo = r == 1 ? 0 : r * 1000f, hi = r == 10 ? 11000f : (r + 1) * 1000f;
      final float y0 = bottom - h * hi / 11000f, y1 = bottom - h * lo / 11000f;
      band.setColor((rankColour(r) & 0x00ffffff) | 0x14000000);
      c.drawRect(left, y0, right, y1, band);
      if (r > 1) c.drawLine(left, y1, right, y1, grid);
      label.setColor(rankColour(r));
      c.drawText(String.valueOf(r), 6 * density, (y0 + y1) / 2 + 4 * density, label);
    }
    // the time under it: the start, the middle and the end
    label.setColor(0xffb8b8b8);
    final int n = points.length;
    final long total = (long) Math.max(0, n - 1) * seconds;
    c.drawText("0:00", left, getHeight() - 6 * density, label);
    final String end = clock(total);
    c.drawText(end, right - label.measureText(end), getHeight() - 6 * density, label);
    if (n == 0) return;
    // the line
    final Path path = new Path();
    for (int i = 0; i < n; i++) {
      final float x = n == 1 ? left : left + w * i / (n - 1);
      final float y = bottom - h * Math.min(points[i], 10999) / 11000f;
      if (i == 0) path.moveTo(x, y); else path.lineTo(x, y);
    }
    c.drawPath(path, line);
    // the points now
    final float x = n == 1 ? left : right, y = bottom - h * Math.min(points[n - 1], 10999) / 11000f;
    c.drawCircle(x, y, 4 * density, dot);
  }

  static String clock(long seconds) {
    return seconds >= 3600 ? String.format(Locale.ROOT, "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60)
        : String.format(Locale.ROOT, "%d:%02d", seconds / 60, seconds % 60);
  }
}
