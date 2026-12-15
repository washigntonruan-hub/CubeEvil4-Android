package com.ast.re4decomp;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.DashPathEffect;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;

/**
 * (fork mod, wish of the fork's owner, 14.12.2026: an input display for videos and lives) The GameCube controller as
 * the game gets it (CoreInput's pad: the controller's, the keyboard's and the touch controls' buttons together): the
 * main stick and the C stick with their positions, the D-pad, A, B, X, Y, Z, START and the L and R triggers (filled
 * as far as they are pressed); each lights up while held. A dark, half transparent box with rounded corners like the
 * speedrun panel; it moves in the touch editor (a gold frame then) and keeps its place (CoreActivity INPUT_DISPLAY_X /
 * _Y, fractions), outside the editor it takes no touch.
 */
final class InputDisplayView extends View {
  interface Moved { void to(float fx, float fy); }

  // the GameCube's colours: A green, B red, the C stick yellow, the rest grey
  private static final int OFF = 0x66ffffff, ON = 0xffffffff, A_ON = 0xff35c46a, B_ON = 0xffe8433b, C_ON = 0xffffcc33,
      BOX = 0x99000000, FRAME_EDIT = 0xffd8b35a, OUTLINE = 0x88ffffff;

  private final Moved moved;
  private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG), line = new Paint(Paint.ANTI_ALIAS_FLAG),
      box = new Paint(Paint.ANTI_ALIAS_FLAG), frame = new Paint(Paint.ANTI_ALIAS_FLAG),
      text = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final RectF r = new RectF();
  private final float density;
  private int buttons, stickX, stickY, cX, cY, trigL, trigR;
  private int sizePercent = 100;
  private boolean editing;
  private float fx = -1, fy = -1;
  private int defaultX, defaultY;
  private float downX, downY, startX, startY;

  InputDisplayView(Context context, Moved moved) {
    super(context);
    this.moved = moved;
    density = context.getResources().getDisplayMetrics().density;
    line.setStyle(Paint.Style.STROKE);
    line.setColor(OUTLINE);
    box.setColor(BOX);
    frame.setStyle(Paint.Style.STROKE);
    frame.setColor(FRAME_EDIT);
    text.setTextAlign(Paint.Align.CENTER);
    text.setFakeBoldText(true);
    setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
    addOnLayoutChangeListener((v, l, t, rr, b, ol, ot, or, ob) -> {
      if (rr - l != or - ol || b - t != ob - ot) place();
    });
  }

  /** The pad as CoreInput.pad() gives it: buttons, the sticks -90..90 (up positive), the triggers 0..255. */
  void set(int buttons, int stickX, int stickY, int cX, int cY, int trigL, int trigR) {
    if (buttons == this.buttons && stickX == this.stickX && stickY == this.stickY && cX == this.cX && cY == this.cY
        && trigL == this.trigL && trigR == this.trigR) {
      return;
    }
    this.buttons = buttons;
    this.stickX = stickX;
    this.stickY = stickY;
    this.cX = cX;
    this.cY = cY;
    this.trigL = trigL;
    this.trigR = trigR;
    invalidate();
  }

  void setSize(int percent) {
    final int p = Math.max(50, Math.min(150, percent));
    if (p == sizePercent) return;
    sizePercent = p;
    requestLayout();
  }

  void setEditing(boolean on) {
    if (editing == on) return;
    editing = on;
    invalidate();
  }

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

  private float u() { return density * sizePercent / 100f; }

  @Override protected void onMeasure(int w, int h) {
    setMeasuredDimension(Math.round(170 * u()), Math.round(92 * u()));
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

  private boolean held(int bit) { return (buttons & bit) != 0; }

  private void button(Canvas c, float x, float y, float radius, int bit, int onColour, String label) {
    fill.setColor(held(bit) ? onColour : OFF);
    c.drawCircle(x, y, radius, fill);
    if (label != null) {
      text.setTextSize(radius * 1.1f);
      text.setColor(held(bit) ? 0xff000000 : 0xccffffff);
      c.drawText(label, x, y + radius * 0.38f, text);
    }
  }

  private void stick(Canvas c, float x, float y, float radius, int sx, int sy, int onColour) {
    line.setStrokeWidth(1.5f * density);
    c.drawCircle(x, y, radius, line);
    final boolean moved = Math.abs(sx) > 8 || Math.abs(sy) > 8;
    fill.setColor(moved ? onColour : OFF);
    c.drawCircle(x + radius * sx / 90f, y - radius * sy / 90f, radius * 0.38f, fill);  // up is positive
  }

  private void trigger(Canvas c, float left, float top, float w, float h, int value, int bit, String label) {
    r.set(left, top, left + w, top + h);
    line.setStrokeWidth(1.2f * density);
    c.drawRoundRect(r, h / 2, h / 2, line);
    final float part = held(bit) ? 1f : Math.max(0f, Math.min(1f, value / 255f));
    if (part > 0f) {
      fill.setColor(held(bit) ? ON : 0xaaffffff);
      r.set(left, top, left + w * part, top + h);
      c.drawRoundRect(r, h / 2, h / 2, fill);
    }
    text.setTextSize(h * 0.85f);
    text.setColor(held(bit) ? 0xff000000 : 0xccffffff);
    c.drawText(label, left + w / 2, top + h * 0.78f, text);
  }

  @Override protected void onDraw(Canvas c) {
    final float u = u(), w = getWidth(), h = getHeight();
    r.set(0, 0, w, h);
    c.drawRoundRect(r, 10 * u, 10 * u, box);
    if (editing) {
      frame.setStrokeWidth(2 * density);
      frame.setPathEffect(new DashPathEffect(new float[] {6 * density, 4 * density}, 0));
      r.set(density, density, w - density, h - density);
      c.drawRoundRect(r, 10 * u, 10 * u, frame);
    }
    // L and R on top, Z under R
    trigger(c, 8 * u, 6 * u, 46 * u, 11 * u, trigL, CoreInput.GC_L, "L");
    trigger(c, w - 54 * u, 6 * u, 46 * u, 11 * u, trigR, CoreInput.GC_R, "R");
    fill.setColor(held(CoreInput.GC_Z) ? 0xff8a6cff : OFF);
    r.set(w - 50 * u, 20 * u, w - 12 * u, 27 * u);
    c.drawRoundRect(r, 3 * u, 3 * u, fill);
    // the main stick (left), the D-pad under it
    stick(c, 28 * u, 46 * u, 15 * u, stickX, stickY, ON);
    final float dx = 28 * u, dy = 76 * u, arm = 5 * u, len = 7 * u;
    fill.setColor(held(CoreInput.GC_UP) ? ON : OFF);
    c.drawRect(dx - arm / 2, dy - len - arm / 2, dx + arm / 2, dy - arm / 2, fill);
    fill.setColor(held(CoreInput.GC_DOWN) ? ON : OFF);
    c.drawRect(dx - arm / 2, dy + arm / 2, dx + arm / 2, dy + len + arm / 2, fill);
    fill.setColor(held(CoreInput.GC_LEFT) ? ON : OFF);
    c.drawRect(dx - len - arm / 2, dy - arm / 2, dx - arm / 2, dy + arm / 2, fill);
    fill.setColor(held(CoreInput.GC_RIGHT) ? ON : OFF);
    c.drawRect(dx + arm / 2, dy - arm / 2, dx + len + arm / 2, dy + arm / 2, fill);
    // START in the middle
    button(c, w / 2, 56 * u, 5 * u, CoreInput.GC_START, ON, null);
    // the face buttons: A big, B down left, X right, Y up
    final float ax = w - 44 * u, ay = 50 * u;
    button(c, ax, ay, 11 * u, CoreInput.GC_A, A_ON, "A");
    button(c, ax - 17 * u, ay + 12 * u, 6.5f * u, CoreInput.GC_B, B_ON, "B");
    button(c, ax + 18 * u, ay - 2 * u, 6.5f * u, CoreInput.GC_X, ON, "X");
    button(c, ax - 2 * u, ay - 18 * u, 6.5f * u, CoreInput.GC_Y, ON, "Y");
    // the C stick (lower right)
    stick(c, w - 18 * u, 76 * u, 9 * u, cX, cY, C_ON);
  }
}
