// WWE '12 PC - Android: the player's own controller buttons (#87). One SDL mapping per kind of controller (SDL's GUID),
// kept in the launcher's preferences ("pad_maps") and added at the end of gamecontrollerdb.txt when the game starts
// (WWE12Activity.prepareFolder): the last line for a GUID wins. Nothing saved = SDL's own mapping, as before.
package io.github.imrburn.wwe12;

import android.content.Context;
import android.content.SharedPreferences;
import android.view.InputDevice;

import org.json.JSONObject;
import org.libsdl.app.PadInfo;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;

final class PadMap {
    static final String PREF = "pad_maps";

    private static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences("launcher", Context.MODE_PRIVATE);
    }

    private static JSONObject all(Context c) {
        try {
            return new JSONObject(prefs(c).getString(PREF, "{}"));
        } catch (Exception e) {
            return new JSONObject();
        }
    }

    /** The player's mapping ("a" -> "b20"...), or null: none for this controller. */
    static Map<String, String> saved(Context c, PadInfo pad) {
        JSONObject o = all(c).optJSONObject(pad.guid);
        return o == null ? null : parse(o.optString("map"));
    }

    /** A controller whose buttons the player has set. */
    static boolean set(Context c, InputDevice d) {
        return PadInfo.isPad(d) && saved(c, new PadInfo(d)) != null;
    }

    /** A controller Android sees but the game ignores until its buttons are set, or null. */
    static String unknown(Context c) {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice d = InputDevice.getDevice(id);
            if (!PadInfo.isPad(d)) continue;
            PadInfo pad = new PadInfo(d);
            if (saved(c, pad) == null && automatic(c, pad).isEmpty()) return pad.name;
        }
        return null;
    }

    /** Keeps the mapping; null: back to the automatic one. commit(): the game reads it in its own process. */
    static void save(Context c, PadInfo pad, Map<String, String> map) {
        JSONObject maps = all(c);
        try {
            if (map == null) {
                maps.remove(pad.guid);
            } else {
                StringBuilder s = new StringBuilder();
                for (Map.Entry<String, String> e : map.entrySet())
                    s.append(e.getKey()).append(':').append(e.getValue()).append(',');
                maps.put(pad.guid, new JSONObject().put("name", pad.name).put("vid", pad.device.getVendorId())
                        .put("pid", pad.device.getProductId()).put("map", s.toString()));
            }
        } catch (Exception e) {
            return;
        }
        prefs(c).edit().putString(PREF, maps.toString()).commit();
    }

    /** What the game uses without the player's own: the controller database's line, else what SDL makes up. */
    static Map<String, String> automatic(Context c, PadInfo pad) {
        Map<String, String> found = null;
        try (BufferedReader r = new BufferedReader(new InputStreamReader(
                c.getAssets().open("gamecontrollerdb.txt"), StandardCharsets.UTF_8))) {
            for (String line; (line = r.readLine()) != null; ) {
                if (!line.startsWith(pad.guid)) continue;
                String[] parts = line.split(",", 3);
                if (parts.length == 3) found = parse(parts[2]);
            }
        } catch (Exception ignored) {
        }
        if (found != null) return found;
        // SDL_CreateMappingForAndroidGamepad: nothing at all when the controller names none of A, B, X and Y.
        Map<String, String> m = new LinkedHashMap<>();
        int b = pad.buttonMask & 0xFFFF;
        if ((b & 0xF) == 0) return m;
        String[] names = {"a", "b", "x", "y", "back", "guide", "start", "leftstick", "rightstick", "leftshoulder",
                "rightshoulder", "dpup", "dpdown", "dpleft", "dpright"};
        for (int i = 0; i < names.length; i++)
            if ((b >> i & 1) != 0) m.put(names[i], "b" + i);
        if (!m.containsKey("b") && m.containsKey("back")) m.put("b", m.remove("back"));
        String[] axes = {"leftx", "lefty", "rightx", "righty", "lefttrigger", "righttrigger"};
        for (int i = 0; i < axes.length; i++)
            if ((pad.axisMask >> i & 1) != 0) m.put(axes[i], "a" + i);
        return m;
    }

    static Map<String, String> parse(String fields) {
        Map<String, String> m = new LinkedHashMap<>();
        for (String f : fields.split(",")) {
            int at = f.indexOf(':');
            if (at <= 0) continue;
            String key = f.substring(0, at).trim();
            if (!key.equals("platform") && !key.equals("hint") && !key.equals("crc")) m.put(key, f.substring(at + 1).trim());
        }
        return m;
    }

    /** The saved mappings as lines of gamecontrollerdb.txt. */
    static String lines(Context c) {
        StringBuilder s = new StringBuilder();
        JSONObject maps = all(c);
        for (Iterator<String> it = maps.keys(); it.hasNext(); ) {
            String guid = it.next();
            JSONObject o = maps.optJSONObject(guid);
            if (o == null) continue;
            String name = o.optString("name").replaceAll("[,\\r\\n]", " ").trim();
            s.append('\n').append(guid).append(',').append(name.isEmpty() ? "Controller" : name).append(',')
                    .append(o.optString("map")).append("platform:Android,\n");
        }
        return s.toString();
    }

    /** Those controllers stay out of SDL's own USB reader (HIDAPI): it has other numbers than Android's. */
    static String usbIgnored(Context c) {
        StringBuilder s = new StringBuilder();
        JSONObject maps = all(c);
        for (Iterator<String> it = maps.keys(); it.hasNext(); ) {
            JSONObject o = maps.optJSONObject(it.next());
            if (o == null || o.optInt("vid") == 0) continue;
            if (s.length() > 0) s.append(',');
            s.append(String.format(Locale.ROOT, "0x%04x/0x%04x", o.optInt("vid"), o.optInt("pid")));
        }
        return s.toString();
    }
}
