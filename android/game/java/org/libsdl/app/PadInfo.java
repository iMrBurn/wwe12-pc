// WWE '12 PC - Android: how SDL numbers a controller's buttons and axes, for the launcher's CONTROLLER BUTTONS screen
// (#87). In SDL's package on purpose: it asks SDL's own SDLJoystickHandler for the axis order and the masks, so a
// mapping made in the launcher is the one the game's SDL understands. No native call: the launcher does not load SDL.
package org.libsdl.app;

import android.os.Build;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class PadInfo {
    /** SDL's numbers for the directional pad (a hat is turned into these buttons). */
    public static final int DPAD_UP = 11, DPAD_DOWN = 12, DPAD_LEFT = 13, DPAD_RIGHT = 14;

    public final InputDevice device;
    public final String name, guid;
    public final int buttonMask, axisMask;
    public final List<InputDevice.MotionRange> axes = new ArrayList<>();
    public final boolean hat;

    /**
     * A real controller: Android gives it a player number, or it is a joystick plugged into the phone. A PS2 pad on a
     * USB adapter has no A, B, X or Y for Android and gets no number (#87); some phones' own parts pass for joysticks
     * and have none either, but they are not external.
     */
    public static boolean isPad(InputDevice d) {
        if (d == null || d.isVirtual() || !SDLControllerManager.isDeviceSDLJoystick(d.getId())) return false;
        if (d.getControllerNumber() > 0) return true;
        int s = d.getSources();
        if ((s & InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD
                && (s & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) return false;
        return Build.VERSION.SDK_INT >= 29 ? d.isExternal() : d.getVendorId() != 0;
    }

    public PadInfo(InputDevice d) {
        device = d;
        name = d.getName();
        SDLJoystickHandler sdl = new SDLJoystickHandler();
        List<InputDevice.MotionRange> ranges = new ArrayList<>(d.getMotionRanges());
        Collections.sort(ranges, new SDLJoystickHandler.RangeComparator());  // as SDLJoystickHandler.pollInputDevices
        int hats = 0;
        for (InputDevice.MotionRange r : ranges) {
            if ((r.getSource() & InputDevice.SOURCE_CLASS_JOYSTICK) == 0) continue;
            if (r.getAxis() == MotionEvent.AXIS_HAT_X || r.getAxis() == MotionEvent.AXIS_HAT_Y) hats++;
            else axes.add(r);
        }
        hat = hats >= 2;
        int mask = sdl.getButtonMask(d);
        if (hat) mask |= 1 << DPAD_UP | 1 << DPAD_DOWN | 1 << DPAD_LEFT | 1 << DPAD_RIGHT;
        buttonMask = mask;
        axisMask = sdl.getAxisMask(axes);
        guid = guid(d.getVendorId(), d.getProductId(), sdl.getJoystickDescriptor(d), buttonMask, axisMask);
    }

    // Android_AddJoystick + SDL_CreateJoystickGUID, without the name's CRC (mappings never hold it in the GUID).
    private static String guid(int vendor, int product, String desc, int buttons, int axisBits) {
        byte[] g = new byte[16];
        g[0] = 5;  // SDL_HARDWARE_BUS_BLUETOOTH, for every Android controller
        if (vendor != 0) {
            put16(g, 4, vendor);
            put16(g, 8, product);
        } else {
            byte[] b = desc.getBytes(StandardCharsets.UTF_8);
            System.arraycopy(b, 0, g, 4, Math.min(8, b.length));
        }
        put16(g, 12, buttons);
        put16(g, 14, axisBits);
        StringBuilder s = new StringBuilder();
        for (byte b : g) s.append(String.format("%02x", b & 0xFF));
        return s.toString();
    }

    private static void put16(byte[] g, int at, int v) {
        g[at] = (byte) v;
        g[at + 1] = (byte) (v >> 8);
    }

    /** An axis' value from -1 to 1, as SDL gets it (a trigger that goes from 0 to 1 rests at -1). */
    public float axis(MotionEvent e, int i) {
        InputDevice.MotionRange r = axes.get(i);
        if (r.getRange() == 0) return 0;
        return (e.getAxisValue(r.getAxis()) - r.getMin()) / r.getRange() * 2f - 1f;
    }

    /** SDL's number for a key (keycode_to_SDL in SDL_sysjoystick.c), or -1: SDL does not see that key. */
    public static int button(int keycode) {
        switch (keycode) {
            case KeyEvent.KEYCODE_BUTTON_A:
            case KeyEvent.KEYCODE_DPAD_CENTER: return 0;
            case KeyEvent.KEYCODE_BUTTON_B: return 1;
            case KeyEvent.KEYCODE_BUTTON_X: return 2;
            case KeyEvent.KEYCODE_BUTTON_Y: return 3;
            case KeyEvent.KEYCODE_BACK:
            case KeyEvent.KEYCODE_BUTTON_SELECT: return 4;
            case KeyEvent.KEYCODE_BUTTON_MODE: return 5;
            case KeyEvent.KEYCODE_MENU:
            case KeyEvent.KEYCODE_BUTTON_START: return 6;
            case KeyEvent.KEYCODE_BUTTON_THUMBL: return 7;
            case KeyEvent.KEYCODE_BUTTON_THUMBR: return 8;
            case KeyEvent.KEYCODE_BUTTON_L1: return 9;
            case KeyEvent.KEYCODE_BUTTON_R1: return 10;
            case KeyEvent.KEYCODE_DPAD_UP: return DPAD_UP;
            case KeyEvent.KEYCODE_DPAD_DOWN: return DPAD_DOWN;
            case KeyEvent.KEYCODE_DPAD_LEFT: return DPAD_LEFT;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return DPAD_RIGHT;
            case KeyEvent.KEYCODE_BUTTON_L2:
            case KeyEvent.KEYCODE_MEDIA_RECORD: return 15;
            case KeyEvent.KEYCODE_BUTTON_R2: return 16;
            case KeyEvent.KEYCODE_BUTTON_C: return 17;
            case KeyEvent.KEYCODE_BUTTON_Z: return 18;
            default:
                if (keycode >= KeyEvent.KEYCODE_BUTTON_1 && keycode <= KeyEvent.KEYCODE_BUTTON_16)
                    return 20 + keycode - KeyEvent.KEYCODE_BUTTON_1;
                return -1;
        }
    }
}
