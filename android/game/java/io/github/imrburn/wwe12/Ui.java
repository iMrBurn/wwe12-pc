// WWE '12 PC - Android: look of the app, the PC launcher's (port/src/launcher/ui_style.h): black, gold and red, slanted
// bars, big narrow titles with a red brush stroke, the logo over its flames. Shared by the launcher, MY SAVES, the layout
// editor and the game's loading screen. The first Android look (yellow and black, the animated loading, the switches,
// the presets page) was made by Yexclsv (UI_REDESIGN.md); this one is built on it.
// Pictures and font come from android/game/art (assets in the APK).
package io.github.imrburn.wwe12;

import android.animation.ValueAnimator;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.ColorFilter;
import android.graphics.LightingColorFilter;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.graphics.RadialGradient;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.LinearInterpolator;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CompoundButton;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;

final class Ui {
    private Ui() {}

    // ---- Palette -------------------------------------------------------------------------------
    static final int BG = Color.rgb(14, 14, 16);          // screen
    static final int SIDE = Color.rgb(8, 8, 9);           // bottom bar
    static final int SURFACE = Color.rgb(22, 22, 25);     // panels
    static final int SURFACE2 = Color.rgb(34, 34, 39);    // bars, drop-downs
    static final int LINE = Color.rgb(58, 58, 63);        // thin borders
    static final int YELLOW = Color.rgb(240, 190, 60);    // the PC launcher's gold
    static final int YELLOW_DIM = Color.rgb(125, 97, 32);
    static final int BRUSH = Color.rgb(200, 24, 34);      // the PC launcher's red
    static final int INK = Color.rgb(20, 20, 20);         // text on gold
    static final int TEXT = Color.rgb(242, 240, 235);
    static final int SOFT = Color.rgb(196, 194, 188);
    static final int MUTED = Color.rgb(160, 155, 146);
    static final int RED = Color.rgb(255, 115, 90);
    static final int ORANGE = Color.rgb(255, 191, 77);
    static final int GREEN = Color.rgb(140, 217, 115);

    static final Typeface BODY = Typeface.create("sans-serif", Typeface.NORMAL);
    private static Typeface heading;
    private static Bitmap logo, flames;

    // The titles' font: Anton (SIL Open Font License), close to the PC launcher's Impact.
    static Typeface heading(Context c) {
        if (heading == null) {
            try {
                heading = Typeface.createFromAsset(c.getAssets(), "Anton-Regular.ttf");
            } catch (RuntimeException e) {
                heading = Typeface.create("sans-serif-condensed", Typeface.BOLD);
            }
        }
        return heading;
    }

    private static Bitmap asset(Context c, String name) {
        try (java.io.InputStream in = c.getAssets().open(name)) {
            return BitmapFactory.decodeStream(in);
        } catch (java.io.IOException e) {
            return null;
        }
    }

    static Bitmap logo(Context c) { return logo != null ? logo : (logo = asset(c, "logo.png")); }
    static Bitmap flames(Context c) { return flames != null ? flames : (flames = asset(c, "flames.jpg")); }

    static int dp(Context c, float v) {
        return (int) (v * c.getResources().getDisplayMetrics().density + 0.5f);
    }

    /** A phone held sideways, or a tablet. */
    static boolean wide(Context c) { return c.getResources().getConfiguration().screenWidthDp >= 600; }

    static LinearLayout.LayoutParams lp(int w, int h, float weight) { return new LinearLayout.LayoutParams(w, h, weight); }
    static final int FILL = ViewGroup.LayoutParams.MATCH_PARENT, WRAP = ViewGroup.LayoutParams.WRAP_CONTENT;

    // ---- Text ----------------------------------------------------------------------------------
    // Old callers pass Color.WHITE / LTGRAY / GRAY: they are mapped to the palette.
    static TextView text(Context c, String s, int sp, int color, boolean bold) {
        TextView t = new TextView(c);
        t.setText(s);
        t.setTextSize(sp);
        t.setTextColor(color == Color.WHITE ? TEXT : color == Color.LTGRAY ? SOFT : color == Color.GRAY ? MUTED : color);
        t.setTypeface(bold ? heading(c) : BODY);
        if (bold) {
            t.setLetterSpacing(0.02f);
            t.setIncludeFontPadding(false);
        } else {
            t.setLineSpacing(0, 1.12f);
        }
        return t;
    }

    // A page's title: gold, underlined by the red brush stroke.
    static LinearLayout title(Context c, String s, int sp) {
        LinearLayout box = new LinearLayout(c);
        box.setOrientation(LinearLayout.VERTICAL);
        TextView t = text(c, s, sp, YELLOW, true);
        t.setSingleLine(true);
        box.addView(t);
        View brush = new View(c);
        brush.setBackground(new Slant(BRUSH, BRUSH, dp(c, 5)));
        LinearLayout.LayoutParams bp = lp(dp(c, 170), dp(c, 7), 0);
        bp.topMargin = dp(c, 5);
        box.addView(brush, bp);
        return box;
    }

    // ---- Panels --------------------------------------------------------------------------------
    // A card whose children are spaced by themselves (no margins to set at each addView).
    static class Card extends LinearLayout {
        final int gap;

        Card(Context c) {
            super(c);
            setOrientation(VERTICAL);
            gap = dp(c, 10);
            int pad = dp(c, 14);
            setPadding(pad, pad, pad, pad);
            setBackgroundColor(SURFACE);
        }

        @Override
        public void addView(View child, int index, ViewGroup.LayoutParams params) {
            if (getChildCount() > 0 && params instanceof LinearLayout.LayoutParams) {
                LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams) params;
                if (lp.topMargin == 0) lp.topMargin = gap;
            }
            super.addView(child, index, params);
        }
    }

    // A titled card added to parent (name = null: no title). Returns the card to fill.
    static LinearLayout panel(Context c, LinearLayout parent, String name) {
        LinearLayout.LayoutParams cp = lp(FILL, WRAP, 0);
        if (name != null) {
            LinearLayout head = new LinearLayout(c);
            head.setOrientation(LinearLayout.HORIZONTAL);
            head.setGravity(Gravity.CENTER_VERTICAL);
            View mark = new View(c);
            mark.setBackground(new Slant(BRUSH, BRUSH, dp(c, 5)));
            head.addView(mark, lp(dp(c, 13), dp(c, 17), 0));
            TextView t = text(c, name, 19, YELLOW, true);
            t.setPadding(dp(c, 8), 0, 0, 0);
            head.addView(t);
            LinearLayout.LayoutParams hp = lp(FILL, WRAP, 0);
            hp.topMargin = dp(c, 16);
            hp.bottomMargin = dp(c, 8);
            parent.addView(head, hp);
        } else {
            cp.topMargin = dp(c, 14);
        }
        Card card = new Card(c);
        parent.addView(card, cp);
        return card;
    }

    // ---- Buttons -------------------------------------------------------------------------------
    // A slanted bar: gold for the main action, dark otherwise; red with white text under the finger, a white outline
    // when chosen with a controller (as on PC).
    static Button bar(Context c, String label, int sp, int heightDp, boolean gold) {
        Button b = new Button(c) {
            @Override
            public void setEnabled(boolean enabled) {
                super.setEnabled(enabled);
                setAlpha(enabled ? 1f : 0.45f);
            }
        };
        b.setText(label);
        b.setAllCaps(false);
        b.setTypeface(heading(c));
        b.setIncludeFontPadding(false);
        b.setTextSize(sp);
        b.setLetterSpacing(0.02f);
        b.setMinWidth(0);
        b.setMinimumWidth(0);
        b.setMinHeight(dp(c, heightDp));
        b.setMinimumHeight(dp(c, heightDp));
        float skew = dp(c, Math.min(26, heightDp * 0.31f));
        b.setPadding((int) skew + dp(c, 8), 0, (int) skew + dp(c, 8), 0);
        b.setStateListAnimator(null);  // no raised shadow
        paint(b, gold);
        return b;
    }

    /** The bar's colours: gold (chosen, main action) or dark. */
    static void paint(Button b, boolean gold) {
        Context c = b.getContext();
        float skew = Math.min(dp(c, 26), b.getMinimumHeight() * 0.31f);
        Slant s = new Slant(gold ? YELLOW : SURFACE2, BRUSH, skew);
        if (gold && b.getMinimumHeight() >= dp(c, 54)) s.shine();
        b.setBackground(s);
        int[][] states = {{android.R.attr.state_pressed}, {}};
        b.setTextColor(new ColorStateList(states, new int[] {Color.WHITE, gold ? INK : TEXT}));
    }

    static Button button(Context c, String label, final boolean primary) {
        return bar(c, label, primary ? 30 : 16, primary ? 62 : 46, primary);
    }

    // ---- Choices -------------------------------------------------------------------------------
    interface Picked { void picked(int i); }

    /** A row of slanted bars, one of them gold: the tabs of a page and the settings with few values. */
    static LinearLayout segments(final Context c, String[] names, int now, int sp, int heightDp, final boolean stretch,
                                 final Picked picked) {
        final LinearLayout row = new LinearLayout(c);
        row.setOrientation(LinearLayout.HORIZONTAL);
        final Button[] all = new Button[names.length];
        for (int i = 0; i < names.length; i++) {
            final int at = i;
            Button b = all[i] = bar(c, names[i], sp, heightDp, i == now);
            b.setSingleLine(true);
            int side = (int) (dp(c, heightDp) * 0.31f) + (stretch ? 0 : dp(c, 5));
            b.setPadding(side, 0, side, 0);
            b.setOnClickListener(v -> {
                for (int k = 0; k < all.length; k++) paint(all[k], k == at);
                picked.picked(at);
            });
            // The slants fit into each other, with a thin gap.
            LinearLayout.LayoutParams p = stretch ? lp(0, WRAP, Math.max(3, names[i].length())) : lp(WRAP, WRAP, 0);
            if (i > 0) p.leftMargin = -(int) (dp(c, heightDp) * 0.31f) + dp(c, 3);
            row.addView(b, p);
        }
        return row;
    }

    static View tabs(Context c, String[] names, int now, Picked picked) {
        HorizontalScrollView s = new HorizontalScrollView(c);
        s.setHorizontalScrollBarEnabled(false);
        s.addView(segments(c, names, now, 17, 40, false, picked));
        return s;
    }

    /** A setting: its name and its control, side by side on a wide screen, with a thin line under them. */
    static LinearLayout setting(Context c, String label, View control, boolean sameLine) {
        LinearLayout row = new LinearLayout(c);
        row.setOrientation(sameLine ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        row.setGravity(sameLine ? Gravity.CENTER_VERTICAL : Gravity.START);
        row.setMinimumHeight(dp(c, 48));
        row.setPadding(0, 0, 0, dp(c, 10));
        row.setBackground(new Underline(dp(c, 1)));
        TextView t = text(c, label, 14, TEXT, false);
        if (sameLine) {
            t.setPadding(0, 0, dp(c, 12), 0);
            row.addView(t, lp(0, WRAP, 1f));
            row.addView(control);
        } else {
            row.addView(t);
            LinearLayout.LayoutParams p = lp(FILL, WRAP, 0);
            p.topMargin = dp(c, 7);
            row.addView(control, p);
        }
        return row;
    }

    // ---- Switch row (label on the left, switch on the right; the whole row is tappable) --------
    static View switchRow(Context c, String label, boolean checked, CompoundButton.OnCheckedChangeListener l) {
        final Switch sw = new Switch(c);
        sw.setShowText(false);
        sw.setThumbDrawable(new SwitchPart(c, true));
        sw.setTrackDrawable(new SwitchPart(c, false));
        sw.setSwitchMinWidth(dp(c, 48));
        sw.setBackground(null);
        sw.setChecked(checked);
        sw.setOnCheckedChangeListener(l);
        LinearLayout row = setting(c, label, sw, true);
        row.setOnClickListener(v -> sw.toggle());
        return row;
    }

    private static class SwitchPart extends Drawable {
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final boolean thumb;
        final int w, h;
        boolean on;

        SwitchPart(Context c, boolean thumb) {
            this.thumb = thumb;
            w = dp(c, thumb ? 24 : 48);
            h = dp(c, 24);
        }

        @Override
        public void draw(Canvas cv) {
            Rect b = getBounds();
            float in = thumb ? h * 0.14f : 0, k = h * 0.3f;
            p.setColor(thumb ? (on ? YELLOW : Color.rgb(165, 165, 168)) : on ? YELLOW_DIM : LINE);
            cv.drawPath(slanted(b.left + in, b.top + in, b.right - in, b.bottom - in, k), p);
        }

        @Override
        protected boolean onStateChange(int[] state) {
            boolean now = false;
            for (int s : state) now |= s == android.R.attr.state_checked;
            if (now == on) return false;
            on = now;
            invalidateSelf();
            return true;
        }

        @Override public boolean isStateful() { return true; }
        @Override public int getIntrinsicWidth() { return w; }
        @Override public int getIntrinsicHeight() { return h; }
        @Override public void setAlpha(int alpha) {}
        @Override public void setColorFilter(ColorFilter cf) {}
        @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }

    // ---- Drop-down -----------------------------------------------------------------------------
    static Spinner spinner(final Context c, String[] names) {
        Spinner s = new Spinner(c);
        s.setBackground(box(c, SURFACE2));
        s.setPopupBackgroundDrawable(box(c, SURFACE2));
        s.setPadding(dp(c, 12), 0, dp(c, 10), 0);
        ArrayAdapter<String> a = new ArrayAdapter<String>(c, android.R.layout.simple_spinner_item, names) {
            @Override
            public View getView(int pos, View convert, ViewGroup parent) {
                TextView t = (TextView) super.getView(pos, convert, parent);
                t.setTextColor(TEXT);
                t.setTextSize(15);
                t.setTypeface(BODY);
                t.setPadding(0, dp(c, 11), 0, dp(c, 11));
                t.setCompoundDrawablesWithIntrinsicBounds(null, null, new Arrow(dp(c, 11)), null);
                return t;
            }

            @Override
            public View getDropDownView(int pos, View convert, ViewGroup parent) {
                TextView t = (TextView) super.getDropDownView(pos, convert, parent);
                t.setTextColor(TEXT);
                t.setTextSize(15);
                t.setTypeface(BODY);
                t.setBackgroundColor(SURFACE2);
                t.setPadding(dp(c, 14), dp(c, 12), dp(c, 14), dp(c, 12));
                return t;
            }
        };
        a.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        s.setAdapter(a);
        return s;
    }

    static GradientDrawable box(Context c, int fill) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(fill);
        g.setCornerRadius(dp(c, 3));
        g.setStroke(dp(c, 1), LINE);
        return g;
    }

    // Panel with a coloured border (the phone warning).
    static GradientDrawable alert(Context c, int stroke) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(SURFACE);
        g.setCornerRadius(dp(c, 3));
        g.setStroke(dp(c, 2), stroke);
        return g;
    }

    // ---- Page header: flames, back, title, PLAY --------------------------------------------------
    static LinearLayout header(Context c, String name, View.OnClickListener back, Button play) {
        LinearLayout h = new LinearLayout(c);
        h.setOrientation(LinearLayout.HORIZONTAL);
        h.setGravity(Gravity.CENTER_VERTICAL);
        h.setPadding(dp(c, 14), dp(c, 10), dp(c, 14), dp(c, 10));
        h.setBackground(new Fire(c, 0.42f, Fire.STRIP));
        Button b = bar(c, "", 20, 46, false);
        b.setContentDescription("Back");
        b.setForeground(new Chevron(dp(c, 16)));
        h.addView(b, lp(dp(c, 58), WRAP, 0));
        b.setOnClickListener(back);
        LinearLayout.LayoutParams tp = lp(0, WRAP, 1f);
        tp.leftMargin = dp(c, 14);
        h.addView(title(c, name, 29), tp);
        if (play != null) h.addView(play);
        return h;
    }

    // ---- Shapes --------------------------------------------------------------------------------
    static Path slanted(float l, float t, float r, float b, float skew) {
        Path path = new Path();
        path.moveTo(l + skew, t);
        path.lineTo(r, t);
        path.lineTo(r - skew, b);
        path.lineTo(l, b);
        path.close();
        return path;
    }

    // The PC launcher's brush stroke (ui_style.h Stroke).
    static class Slant extends Drawable {
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final float skew;
        int color, pressedColor, edge;
        float edgeWidth;
        boolean pressed, focused, shine;

        Slant(int color, int pressedColor, float skew) {
            this.color = color;
            this.pressedColor = pressedColor;
            this.skew = skew;
        }

        /** A coloured strip along the left side (the home menu). */
        Slant edge(int color, float width) {
            edge = color;
            edgeWidth = width;
            return this;
        }

        Slant shine() {
            shine = true;
            return this;
        }

        @Override
        public void draw(Canvas cv) {
            Rect b = getBounds();
            p.setStyle(Paint.Style.FILL);
            p.setColor(pressed ? pressedColor : color);
            p.setShader(shine && !pressed ? new LinearGradient(0, b.top, 0, b.bottom,
                    new int[] {Color.rgb(255, 215, 106), YELLOW, Color.rgb(217, 156, 28)}, new float[] {0, 0.55f, 1}, Shader.TileMode.CLAMP) : null);
            cv.drawPath(slanted(b.left, b.top, b.right, b.bottom, skew), p);
            p.setShader(null);
            if (edgeWidth > 0) {
                p.setColor(edge);
                cv.drawPath(slanted(b.left, b.top, b.left + skew + edgeWidth, b.bottom, skew), p);
            }
            if (focused && !pressed) {
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(Math.max(3f, b.height() * 0.05f));
                p.setColor(Color.WHITE);
                float in = p.getStrokeWidth() / 2;
                cv.drawPath(slanted(b.left + in, b.top + in, b.right - in, b.bottom - in, skew), p);
            }
        }

        @Override public boolean isStateful() { return true; }

        @Override
        protected boolean onStateChange(int[] state) {
            boolean down = false, focus = false;
            for (int s : state) {
                down |= s == android.R.attr.state_pressed;
                focus |= s == android.R.attr.state_focused;
            }
            if (down == pressed && focus == focused) return false;
            pressed = down;
            focused = focus;
            invalidateSelf();
            return true;
        }

        @Override public void setAlpha(int alpha) {}
        @Override public void setColorFilter(ColorFilter cf) {}
        @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }

    private static class Underline extends Drawable {
        final Paint p = new Paint();
        final int h;

        Underline(int h) {
            this.h = h;
            p.setColor(Color.argb(26, 255, 255, 255));
        }

        @Override public void draw(Canvas cv) {
            Rect b = getBounds();
            cv.drawRect(b.left, b.bottom - h, b.right, b.bottom, p);
        }
        @Override public void setAlpha(int alpha) {}
        @Override public void setColorFilter(ColorFilter cf) {}
        @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }

    private static class Chevron extends Drawable {
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final int size;

        Chevron(int size) {
            this.size = size;
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(size * 0.24f);
            p.setColor(YELLOW);
        }

        @Override public void draw(Canvas cv) {
            float x = getBounds().exactCenterX(), y = getBounds().exactCenterY(), k = size / 2f;
            Path path = new Path();
            path.moveTo(x + k * 0.5f, y - k);
            path.lineTo(x - k * 0.6f, y);
            path.lineTo(x + k * 0.5f, y + k);
            cv.drawPath(path, p);
        }
        @Override public void setAlpha(int alpha) {}
        @Override public void setColorFilter(ColorFilter cf) {}
        @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }

    // The logo's flames, darkened: behind the home page (whole on a wide screen, the top on a phone held upright) and
    // in the header of the pages.
    static class Fire extends Drawable {
        static final int STRIP = 0, WIDE = 1, TALL = 2;
        final Bitmap pic;
        final int mode;
        final Paint p = new Paint(Paint.FILTER_BITMAP_FLAG), veil = new Paint();

        Fire(Context c, float light, int mode) {
            pic = flames(c);
            this.mode = mode;
            int l = (int) (255 * light);
            p.setColorFilter(new LightingColorFilter(Color.rgb(l, l, l), 0));
        }

        @Override
        public void draw(Canvas cv) {
            Rect b = getBounds();
            cv.save();
            cv.clipRect(b);
            cv.drawColor(BG);
            float w = b.width(), h = mode == TALL ? Math.min(b.height(), b.height() * 0.55f) : b.height();
            if (pic != null) {
                float k = Math.max(w / pic.getWidth(), h / pic.getHeight()), pw = pic.getWidth() * k, ph = pic.getHeight() * k;
                RectF to = new RectF(b.left + (w - pw) / 2, b.top + (h - ph) / 2, b.left + (w + pw) / 2, b.top + (h + ph) / 2);
                cv.clipRect(b.left, b.top, b.right, b.top + h);
                cv.drawBitmap(pic, null, to, p);
            }
            int clear = BG & 0x00ffffff;
            if (mode == STRIP) {
                veil.setShader(new LinearGradient(b.left, 0, b.right, 0, clear, BG, Shader.TileMode.CLAMP));
                cv.drawRect(b, veil);
            } else {
                boolean wide = mode == WIDE;
                veil.setShader(new RadialGradient(b.left + w * (wide ? 0.27f : 0.5f), b.top + h * (wide ? 0.36f : 0.45f),
                        w * (wide ? 0.75f : 0.95f), new int[] {clear, clear | 0x88000000, clear | 0xee000000},
                        new float[] {0, 0.6f, 1}, Shader.TileMode.CLAMP));
                cv.drawRect(b, veil);
                veil.setShader(new LinearGradient(0, b.top + h * 0.5f, 0, b.top + h, clear, BG, Shader.TileMode.CLAMP));
                cv.drawRect(b.left, b.top + h * 0.5f, b.right, b.top + h, veil);
            }
            cv.restore();
        }

        @Override public void setAlpha(int alpha) {}
        @Override public void setColorFilter(ColorFilter cf) {}
        @Override public int getOpacity() { return PixelFormat.OPAQUE; }
    }

    // A few embers rising behind the home page. Nothing moves when the phone's animations are off.
    static class Embers extends View {
        static final int COUNT = 22;
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final float[] x = new float[COUNT], phase = new float[COUNT], speed = new float[COUNT], size = new float[COUNT];
        final long began = android.os.SystemClock.uptimeMillis();
        final float reach;                  // how far down the screen they start

        Embers(Context c, float reach) {
            super(c);
            this.reach = reach;
            java.util.Random r = new java.util.Random(12);
            for (int i = 0; i < COUNT; i++) {
                x[i] = r.nextFloat();
                phase[i] = r.nextFloat();
                speed[i] = 0.05f + 0.07f * r.nextFloat();
                size[i] = dp(c, 1) + dp(c, 2) * r.nextFloat() * r.nextFloat();
            }
        }

        @Override
        protected void onDraw(Canvas cv) {
            if (!ValueAnimator.areAnimatorsEnabled()) return;
            float t = (android.os.SystemClock.uptimeMillis() - began) / 1000f;
            for (int i = 0; i < COUNT; i++) {
                float k = (phase[i] + t * speed[i]) % 1f;  // 0 at the bottom, 1 at the top
                float px = (x[i] + 0.03f * (float) Math.sin(t * 0.9f + i)) * getWidth();
                p.setColor(Color.argb((int) (170 * Math.sin(Math.PI * k)), 255, 150 + (i % 4) * 20, 50));
                cv.drawCircle(px, getHeight() * reach * (1 - k), size[i], p);
            }
            postInvalidateDelayed(33);
        }
    }

    // Small down-pointing triangle for the drop-downs.
    static class Arrow extends Drawable {
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final Path path = new Path();
        final int size;

        Arrow(int size) {
            this.size = size;
            p.setColor(YELLOW);
        }

        @Override
        public void draw(Canvas cv) {
            Rect b = getBounds();
            path.reset();
            path.moveTo(b.left, b.top + b.height() * 0.25f);
            path.lineTo(b.right, b.top + b.height() * 0.25f);
            path.lineTo(b.centerX(), b.top + b.height() * 0.8f);
            path.close();
            cv.drawPath(path, p);
        }

        @Override public int getIntrinsicWidth() { return size; }
        @Override public int getIntrinsicHeight() { return size; }
        @Override public void setAlpha(int alpha) {}
        @Override public void setColorFilter(ColorFilter cf) {}
        @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }

    // ---- Loading -------------------------------------------------------------------------------
    // The moving bar: gold brush strokes running in a dark slanted frame. Runs while it is on screen.
    static class LoadingBar extends View {
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        ValueAnimator anim;
        float phase;

        LoadingBar(Context c) { super(c); }

        @Override
        protected void onDraw(Canvas cv) {
            float w = getWidth(), h = getHeight(), skew = h * 0.6f, step = h * 2.2f;
            cv.save();
            cv.clipPath(slanted(0, 0, w, h, skew));
            cv.drawColor(SURFACE2);
            int n = 0;
            for (float x = -step * 2 + phase * step * 2; x < w; x += step, n++) {
                p.setColor(n % 2 == 0 ? YELLOW : BRUSH);
                cv.drawPath(slanted(x, 0, x + step * 0.8f, h, skew), p);
            }
            cv.restore();
        }

        @Override
        protected void onAttachedToWindow() {
            super.onAttachedToWindow();
            anim = ValueAnimator.ofFloat(0f, 1f);
            anim.setDuration(1300);
            anim.setRepeatCount(ValueAnimator.INFINITE);
            anim.setInterpolator(new LinearInterpolator());
            anim.addUpdateListener(a -> {
                phase = (Float) a.getAnimatedValue();
                invalidate();
            });
            anim.start();
        }

        @Override
        protected void onDetachedFromWindow() {
            if (anim != null) anim.cancel();
            super.onDetachedFromWindow();
        }
    }

    // Full-screen loading overlay: title, moving bar, a tip that changes every few seconds.
    // It swallows touches. dismiss() fades it out and removes it.
    static class Loading extends FrameLayout {
        TextView tip;
        String[] tips;
        final Handler handler = new Handler(Looper.getMainLooper());
        int index;
        boolean dismissing;
        final Runnable rotate = new Runnable() {
            public void run() {
                if (dismissing || !isAttachedToWindow() || tips.length < 2) return;
                index = (index + 1) % tips.length;
                tip.animate().alpha(0f).setDuration(200).withEndAction(new Runnable() {
                    public void run() {
                        tip.setText(tips[index]);
                        tip.animate().alpha(1f).setDuration(200).start();
                    }
                }).start();
                handler.postDelayed(this, 4500);
            }
        };

        Loading(Context c, String title, String[] tips) {
            super(c);
            this.tips = tips;
            setBackground(new Fire(c, 0.45f, wide(c) ? Fire.WIDE : Fire.TALL));
            setClickable(true);
            LinearLayout col = new LinearLayout(c);
            col.setOrientation(LinearLayout.VERTICAL);
            col.setGravity(Gravity.CENTER_HORIZONTAL);
            int pad = dp(c, 28);
            col.setPadding(pad, pad, pad, pad);
            ImageView brand = new ImageView(c);
            brand.setImageBitmap(logo(c));
            brand.setAdjustViewBounds(true);
            col.addView(brand, lp(dp(c, 230), WRAP, 0));
            TextView t = text(c, title, 32, YELLOW, true);
            t.setGravity(Gravity.CENTER);
            LinearLayout.LayoutParams tp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            tp.topMargin = dp(c, 14);
            col.addView(t, tp);
            LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(dp(c, 280), dp(c, 14));
            bp.topMargin = dp(c, 16);
            col.addView(new LoadingBar(c), bp);
            tip = text(c, tips.length > 0 ? tips[0] : "", 13, SOFT, false);
            tip.setGravity(Gravity.CENTER);
            tip.setMaxWidth(dp(c, 340));
            LinearLayout.LayoutParams tipp = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            tipp.topMargin = dp(c, 24);
            col.addView(tip, tipp);
            addView(col, new FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT, Gravity.CENTER));
        }

        void startTips() {
            handler.removeCallbacks(rotate);
            handler.postDelayed(rotate, 4500);
        }

        void dismiss() {
            if (dismissing) return;
            dismissing = true;
            handler.removeCallbacks(rotate);
            animate().alpha(0f).setDuration(300).withEndAction(new Runnable() {
                public void run() {
                    ViewGroup p = (ViewGroup) getParent();
                    if (p != null) p.removeView(Loading.this);
                }
            }).start();
        }
    }
}
