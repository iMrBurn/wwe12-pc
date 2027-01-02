// WWE '12 PC - Android: CONTROLLER BUTTONS screen (launcher, CONTROLS). For controllers the game does not know or maps
// wrongly (#87: a PS2 pad on a USB adapter has buttons "1" to "12" only, and SDL ignores it), and to move a button
// elsewhere. SET ALL BUTTONS asks for each button in turn; a tap on a line changes that one only. Saved at once
// (PadMap), used at the next PLAY. Outside a question, the controller lights up the line of what is pressed.
package io.github.imrburn.wwe12;

import android.app.Activity;
import android.content.Context;
import android.graphics.Color;
import android.hardware.input.InputManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.libsdl.app.PadInfo;

import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Set;

public class PadActivity extends Activity implements InputManager.InputDeviceListener {
    // SDL's field, its name on screen, what to do for it.
    static final String[][] ROWS = {
            {"a", "A", "Press the button for A\n(PlayStation: Cross)"},
            {"b", "B", "Press the button for B\n(PlayStation: Circle)"},
            {"x", "X", "Press the button for X\n(PlayStation: Square)"},
            {"y", "Y", "Press the button for Y\n(PlayStation: Triangle)"},
            {"leftshoulder", "LB", "Press the button for LB\n(PlayStation: L1)"},
            {"rightshoulder", "RB", "Press the button for RB\n(PlayStation: R1)"},
            {"lefttrigger", "LT", "Press and release LT\n(PlayStation: L2)"},
            {"righttrigger", "RT", "Press and release RT\n(PlayStation: R2)"},
            {"back", "BACK", "Press the button for BACK\n(PlayStation: Select)"},
            {"start", "START", "Press the button for START"},
            {"dpup", "D-pad up", "Press UP on the D-pad"},
            {"dpdown", "D-pad down", "Press DOWN on the D-pad"},
            {"dpleft", "D-pad left", "Press LEFT on the D-pad"},
            {"dpright", "D-pad right", "Press RIGHT on the D-pad"},
            {"leftstick", "Left stick click", "Press the LEFT stick in\n(PlayStation: L3)"},
            {"rightstick", "Right stick click", "Press the RIGHT stick in\n(PlayStation: R3)"},
            {"leftx", "Left stick, left / right", "Push the LEFT stick to the RIGHT"},
            {"lefty", "Left stick, up / down", "Push the LEFT stick DOWN"},
            {"rightx", "Right stick, left / right", "Push the RIGHT stick to the RIGHT"},
            {"righty", "Right stick, up / down", "Push the RIGHT stick DOWN"},
    };
    static final int STICKS = 16;  // ROWS from here on are axes, not buttons

    final Handler handler = new Handler(Looper.getMainLooper());
    LinearLayout page, ask;
    TextView askTitle, askText, askNote;
    Button askSkip;
    TextView[] values = new TextView[ROWS.length];
    PadInfo pad;
    Map<String, String> map = new LinkedHashMap<>();
    boolean own;           // the player's mapping (else the automatic one)

    // The controller now.
    final Set<Integer> down = new HashSet<>();
    float[] axis = new float[0];
    boolean axisSeen;

    // The question being asked: -1 = none.
    int step = -1;
    boolean wizard;
    boolean waiting;       // the last answer must be let go of first
    float[] low, high;     // each axis since the question
    float[] still;         // the axes at the last movement
    long moved;

    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        FrameLayout root = new FrameLayout(this);
        LinearLayout all = new LinearLayout(this);
        all.setOrientation(LinearLayout.VERTICAL);
        all.setFitsSystemWindows(true);
        getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(Ui.BG));
        all.addView(Ui.header(this, "CONTROLLER BUTTONS", v -> finish(), null));
        ScrollView scroll = new ScrollView(this);
        scroll.setVerticalScrollBarEnabled(false);
        page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        int p = Ui.dp(this, 16);
        page.setPadding(p, 0, p, p);
        scroll.addView(page);
        all.addView(scroll, Ui.lp(Ui.FILL, 0, 1f));
        root.addView(all);

        ask = new LinearLayout(this);
        ask.setOrientation(LinearLayout.VERTICAL);
        ask.setGravity(Gravity.CENTER);
        ask.setBackgroundColor(Color.argb(240, 10, 10, 12));
        ask.setPadding(p, p, p, p);
        ask.setClickable(true);  // nothing behind it gets the touches
        ask.addView(askTitle = centered(15, Ui.MUTED, false));
        ask.addView(askText = centered(28, Ui.YELLOW, true));
        ask.addView(askNote = centered(15, Ui.SOFT, false));
        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        askSkip = Ui.button(this, "SKIP", false);
        askSkip.setOnClickListener(v -> skip());
        Button stop = Ui.button(this, "CANCEL", false);
        stop.setOnClickListener(v -> close(false));
        row.addView(askSkip);
        row.addView(stop);
        LinearLayout.LayoutParams rp = Ui.lp(Ui.FILL, Ui.WRAP, 0);
        rp.topMargin = Ui.dp(this, 24);
        ask.addView(row, rp);
        ask.setVisibility(View.GONE);
        root.addView(ask, new FrameLayout.LayoutParams(Ui.FILL, Ui.FILL));
        setContentView(root);
    }

    TextView centered(int sp, int color, boolean bold) {
        TextView t = Ui.text(this, "", sp, color, bold);
        t.setGravity(Gravity.CENTER);
        t.setPadding(0, Ui.dp(this, 6), 0, Ui.dp(this, 6));
        t.setLayoutParams(Ui.lp(Ui.FILL, Ui.WRAP, 0));
        return t;
    }

    @Override
    protected void onResume() {
        super.onResume();
        ((InputManager) getSystemService(Context.INPUT_SERVICE)).registerInputDeviceListener(this, handler);
        findPad();
        handler.post(tick);
    }

    @Override
    protected void onPause() {
        ((InputManager) getSystemService(Context.INPUT_SERVICE)).unregisterInputDeviceListener(this);
        handler.removeCallbacks(tick);
        close(false);
        super.onPause();
    }

    public void onInputDeviceAdded(int id) { if (pad == null) findPad(); }
    public void onInputDeviceChanged(int id) { if (pad != null && pad.device.getId() == id) use(InputDevice.getDevice(id)); }
    public void onInputDeviceRemoved(int id) { if (pad != null && pad.device.getId() == id) findPad(); }

    void findPad() {
        InputDevice first = null;
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice d = InputDevice.getDevice(id);
            if (!PadInfo.isPad(d)) continue;
            if (pad != null && pad.device.getId() == id) return;  // still there
            if (first == null) first = d;
        }
        use(first);
    }

    void use(InputDevice d) {
        if (step >= 0) close(false);
        pad = PadInfo.isPad(d) ? new PadInfo(d) : null;
        down.clear();
        axis = new float[pad != null ? pad.axes.size() : 0];
        axisSeen = false;
        load();
    }

    void load() {
        map = new LinkedHashMap<>();
        own = false;
        if (pad != null) {
            Map<String, String> mine = PadMap.saved(this, pad);
            own = mine != null;
            map = own ? mine : PadMap.automatic(this, pad);
        }
        build();
    }

    // ---- The page --------------------------------------------------------------------------------
    void build() {
        page.removeAllViews();
        LinearLayout card = Ui.panel(this, page, "YOUR CONTROLLER");
        if (pad == null) {
            card.addView(Ui.text(this, "No controller found. Plug it in, or pair it in Android's Bluetooth settings.",
                    15, Ui.TEXT, false));
            return;
        }
        card.addView(Ui.text(this, pad.name, 17, Ui.TEXT, true));
        card.addView(Ui.text(this, own ? "Your own buttons. The game uses them at the next PLAY."
                : map.isEmpty() ? "The game does not know this controller's buttons: press SET ALL BUTTONS."
                : "Automatic buttons. Change them only if something is wrong in the game.",
                14, map.isEmpty() ? Ui.ORANGE : Ui.SOFT, false));
        Button set = Ui.button(this, "SET ALL BUTTONS", false);
        set.setOnClickListener(v -> { wizard = true; map = new LinkedHashMap<>(); question(0); });
        card.addView(set);
        if (own) {
            Button reset = Ui.button(this, "BACK TO AUTOMATIC", false);
            reset.setOnClickListener(v -> { PadMap.save(this, pad, null); load(); });
            LinearLayout.LayoutParams rp = Ui.lp(Ui.FILL, Ui.WRAP, 0);
            rp.topMargin = Ui.dp(this, 8);
            card.addView(reset, rp);
        }
        LinearLayout list = Ui.panel(this, page, "BUTTONS");
        list.addView(Ui.text(this, "Left: what the game gets. Right: what you press. Tap a line to change it. "
                + "Press a button on the controller to see its line light up.", 13, Ui.MUTED, false));
        for (int i = 0; i < ROWS.length; i++) {
            final int at = i;
            values[i] = Ui.text(this, label(map.get(ROWS[i][0])), 15, Ui.YELLOW, true);
            values[i].setGravity(Gravity.END);
            LinearLayout row = Ui.setting(this, ROWS[i][1], values[i], true);
            row.setMinimumHeight(Ui.dp(this, 44));
            row.setOnClickListener(v -> { wizard = false; question(at); });
            list.addView(row);
        }
    }

    /** What the player presses, in words, from SDL's "b20", "a4", "+a4", "-a4", "a1~". */
    static String label(String v) {
        if (v == null || v.isEmpty()) return "Not set";
        String n = v.replaceAll("[^0-9]", "");
        if (n.isEmpty()) return v;
        int i = Integer.parseInt(n);
        if (v.contains("a")) return "Axis " + (i + 1) + (v.startsWith("+") ? " +" : v.startsWith("-") ? " -" : v.endsWith("~") ? " (reversed)" : "");
        if (v.startsWith("h")) return "D-pad";
        String[] names = {"A", "B", "X", "Y", "Select / Back", "Home", "Start", "L3", "R3", "L1", "R1", "D-pad up",
                "D-pad down", "D-pad left", "D-pad right", "L2", "R2", "C", "Z"};
        return i < names.length ? "Button " + names[i] : "Button " + (i - 19);
    }

    boolean pressed(String v) {
        if (v == null || v.isEmpty()) return false;
        String n = v.replaceAll("[^0-9]", "");
        if (n.isEmpty()) return false;
        int i = Integer.parseInt(n);
        if (!v.contains("a")) return down.contains(i);
        if (i >= axis.length || !axisSeen) return false;
        return v.startsWith("-") ? axis[i] < -0.5f : axis[i] > 0.5f;
    }

    void light() {
        if (pad == null || step >= 0) return;
        for (int i = 0; i < ROWS.length; i++) {
            String v = map.get(ROWS[i][0]);
            boolean on = pressed(v) || (i >= STICKS && v != null && v.startsWith("a") && pressed("-" + v));
            values[i].setTextColor(on ? Ui.GREEN : Ui.YELLOW);
        }
    }

    // ---- The questions ---------------------------------------------------------------------------
    void question(int i) {
        step = i;
        waiting = true;
        askTitle.setText(wizard ? "Button " + (i + 1) + " of " + ROWS.length : pad.name);
        askText.setText(ROWS[i][2]);
        askNote.setText("");
        askSkip.setText(wizard ? "SKIP" : "NO BUTTON");
        ask.setVisibility(View.VISIBLE);
        moved = SystemClock.uptimeMillis();
        still = axis.clone();
    }

    void skip() {
        if (wizard) {
            next();
        } else {
            map.remove(ROWS[step][0]);
            close(true);
        }
    }

    void next() {
        if (step + 1 < ROWS.length) question(step + 1);
        else close(!map.isEmpty());
    }

    void close(boolean keep) {
        if (step < 0) return;
        step = -1;
        ask.setVisibility(View.GONE);
        if (keep) PadMap.save(this, pad, map);
        load();
    }

    void answer(String v) {
        String key = ROWS[step][0], other = null;
        for (Map.Entry<String, String> e : map.entrySet())
            if (e.getValue().equals(v) && !e.getKey().equals(key)) other = e.getKey();
        if (other != null && wizard) {  // pressed again by mistake
            String name = other;
            for (String[] r : ROWS) if (r[0].equals(other)) name = r[1];
            askNote.setText(label(v) + " is already " + name + ". Press another one, or SKIP.");
            waiting = true;
            return;
        }
        String before = map.get(key);
        map.put(key, v);
        if (other != null) {  // the two change places
            if (before != null) map.put(other, before);
            else map.remove(other);
        }
        if (wizard) next();
        else close(true);
    }

    final Runnable tick = new Runnable() {
        public void run() {
            handler.postDelayed(this, 50);
            if (step < 0 || pad == null) return;
            long quiet = SystemClock.uptimeMillis() - moved;
            if (waiting) {
                // Let go of everything first (a trigger often sends a button, then an axis).
                if (!down.isEmpty() || quiet < 300) return;
                if (step >= STICKS)
                    for (float v : axis) if (Math.abs(v) > 0.5f && v > -0.9f) return;
                waiting = false;
                low = high = null;
                if (axisSeen) {
                    low = axis.clone();
                    high = axis.clone();
                }
                return;
            }
            if (low == null || step >= STICKS || quiet < 200) return;
            // A trigger or a D-pad seen as an axis: known once let go, from where it rests (the middle or one end).
            int best = -1;
            for (int i = 0; i < axis.length; i++)
                if (high[i] - low[i] > 0.6f && (best < 0 || high[i] - low[i] > high[best] - low[best])) best = i;
            if (best < 0) return;
            float rest = axis[best];
            if (rest < -0.8f && high[best] > 0.3f) answer("a" + best);
            else if (Math.abs(rest) < 0.3f && high[best] > 0.5f && high[best] >= -low[best]) answer("+a" + best);
            else if (Math.abs(rest) < 0.3f && low[best] < -0.5f) answer("-a" + best);
        }
    };

    void buttonDown(int b) {
        if (!down.add(b)) return;
        if (step >= 0 && !waiting) {
            if (step >= STICKS) askNote.setText("This is a button: move the stick, or SKIP.");
            else answer("b" + b);
        }
        light();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        InputDevice d = e.getDevice();
        if (!PadInfo.isPad(d)) return super.dispatchKeyEvent(e);  // the phone's own keys: Back leaves the page
        if (pad == null || (pad.device.getId() != d.getId() && step < 0)) use(d);
        if (pad == null || pad.device.getId() != d.getId()) return true;
        int b = PadInfo.button(e.getKeyCode());
        if (b < 0) {
            if (step >= 0) askNote.setText("Android gives this button no number: it cannot be used.");
            return super.dispatchKeyEvent(e);  // volume keys on a controller...
        }
        if (e.getAction() == KeyEvent.ACTION_DOWN) {
            if (e.getRepeatCount() == 0) buttonDown(b);
        } else {
            down.remove(b);
            light();
        }
        return true;
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        InputDevice d = e.getDevice();
        if (!e.isFromSource(InputDevice.SOURCE_JOYSTICK) || !PadInfo.isPad(d)) return super.dispatchGenericMotionEvent(e);
        if (pad == null || (pad.device.getId() != d.getId() && step < 0)) use(d);
        if (pad == null || pad.device.getId() != d.getId()) return true;
        for (int i = 0; i < axis.length; i++) axis[i] = pad.axis(e, i);
        boolean first = !axisSeen;
        axisSeen = true;
        if (first || still == null || still.length != axis.length) {
            still = axis.clone();
            moved = SystemClock.uptimeMillis();
        }
        for (int i = 0; i < axis.length; i++) {
            if (Math.abs(axis[i] - still[i]) < 0.1f) continue;  // a stick's trembling
            still = axis.clone();
            moved = SystemClock.uptimeMillis();
            break;
        }
        if (pad.hat) {
            int x = Math.round(e.getAxisValue(MotionEvent.AXIS_HAT_X)), y = Math.round(e.getAxisValue(MotionEvent.AXIS_HAT_Y));
            hat(PadInfo.DPAD_LEFT, x < 0);
            hat(PadInfo.DPAD_RIGHT, x > 0);
            hat(PadInfo.DPAD_UP, y < 0);
            hat(PadInfo.DPAD_DOWN, y > 0);
        }
        if (step >= 0 && !waiting) {
            if (low == null) {
                low = axis.clone();
                high = axis.clone();
            }
            for (int i = 0; i < axis.length; i++) {
                low[i] = Math.min(low[i], axis[i]);
                high[i] = Math.max(high[i], axis[i]);
            }
            if (step >= STICKS) {
                int best = -1;
                for (int i = 0; i < axis.length; i++)
                    if (Math.abs(axis[i]) > 0.7f && !isTrigger(i) && (best < 0 || Math.abs(axis[i]) > Math.abs(axis[best]))) best = i;
                if (best >= 0) answer(axis[best] > 0 ? "a" + best : "a" + best + "~");
            }
        }
        light();
        return true;
    }

    /** Already LT or RT in this mapping, or an axis that rests at one end: not a stick. */
    boolean isTrigger(int i) {
        return pad.axes.get(i).getMin() >= 0 || ("a" + i).equals(map.get("lefttrigger")) || ("a" + i).equals(map.get("righttrigger"));
    }

    void hat(int b, boolean on) {
        if (on) buttonDown(b);
        else down.remove(b);
    }

    @Override
    public void onBackPressed() {
        if (step >= 0) close(false);
        else super.onBackPressed();
    }
}
