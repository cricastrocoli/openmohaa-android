package io.github.cricastrocoli.openmohaa;

import android.content.Context;
import android.content.SharedPreferences;

import java.util.ArrayList;
import java.util.List;

// The launcher's settings, kept in SharedPreferences, and the engine arguments they become.
public final class Prefs {
    // Render sizes: 0 = the screen's own (native). Others are 16:9.
    // Render heights below the screen's own (0 = native); the width follows the screen's shape,
    // so a 4:3 screen gets 960x720, a 16:9 one 1280x720.
    public static final int[] RESOLUTIONS = {0, 900, 720, 540};
    // Frame rate caps: 0 = unlimited.
    public static final int[] FRAME_RATES = {30, 60, 90, 120, 0};
    public static final int[] AIM_SPEEDS = {50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150};
    // Brightness: the engine's r_gamma, in percent (100 = the game's own). On Android the engine
    // has no hardware gamma, so it brightens the textures as they load (see tr_image.c).
    public static final int[] BRIGHTNESS = {80, 90, 100, 110, 120, 130, 140, 150, 160, 170, 180, 190, 200};

    // The game's actions, in the order the Controls page lists them, with their default buttons
    // (the names android_input.cpp understands in rp_map).
    public static final String[] ACTIONS = {"fire", "altfire", "jump", "use", "reload", "item",
            "prevweapon", "nextweapon", "crouch", "walk", "grenade", "holster", "leanleft",
            "leanright", "menu", "objectives", "quicksave", "quickload"};
    public static final String[] DEFAULT_BUTTONS = {"RT", "LT", "A", "B", "X", "Y",
            "LB", "RB", "L3", "R3", "UP", "DOWN", "LEFT", "RIGHT", "START", "BACK", "NONE", "NONE"};

    private final SharedPreferences p;

    @SuppressWarnings("deprecation")
    public Prefs(Context c) {
        // The game runs in a process of its own and saves here too (its settings menu): this
        // mode reads the file again when another process changed it.
        p = c.getSharedPreferences("launcher", Context.MODE_MULTI_PROCESS);
    }

    public int resolution() { return clamp(p.getInt("resolution", 0), RESOLUTIONS.length); }
    public void setResolution(int i) { p.edit().putInt("resolution", i).apply(); }

    public int frameRate() { return clamp(p.getInt("frameRate", 1), FRAME_RATES.length); }  // 60
    public void setFrameRate(int i) { p.edit().putInt("frameRate", i).apply(); }

    public int brightness() { return clamp(p.getInt("brightness", 2), BRIGHTNESS.length); }  // 100%
    public void setBrightness(int i) { p.edit().putInt("brightness", i).apply(); }
    public float gamma() { return BRIGHTNESS[brightness()] / 100f; }
    // The gamma of each run, as "start time:gamma" entries (only when it changed), so a saved
    // game's picture can be matched with the gamma it was taken with. Before the first entry
    // the launcher didn't set it: the game's own 1.
    public void recordRunGamma(float g, long when) {
        String h = p.getString("gammaRuns", "");
        if (gammaAt(h, Long.MAX_VALUE) == g) return;
        String[] e = h.isEmpty() ? new String[0] : h.split(",");
        StringBuilder b = new StringBuilder();
        for (int i = Math.max(0, e.length - 40); i < e.length; i++) b.append(e[i]).append(',');
        b.append(when).append(':').append(g);
        p.edit().putString("gammaRuns", b.toString()).apply();
    }
    public float gammaAt(long time) { return gammaAt(p.getString("gammaRuns", ""), time); }
    private static float gammaAt(String h, long time) {
        float g = 1f;
        if (h.isEmpty()) return g;
        for (String e : h.split(",")) {
            int c = e.indexOf(':');
            try {
                if (Long.parseLong(e.substring(0, c)) <= time) g = Float.parseFloat(e.substring(c + 1));
            } catch (RuntimeException ignored) {
            }
        }
        return g;
    }

    public int aimSpeed() { return clamp(p.getInt("aimSpeed", 5), AIM_SPEEDS.length); }     // 100%
    public void setAimSpeed(int i) { p.edit().putInt("aimSpeed", i).apply(); }

    // The M1 Garand can be reloaded before its clip is empty (single player).
    public boolean aimAssist() { return p.getBoolean("aimAssist", false); }
    public void setAimAssist(boolean b) { p.edit().putBoolean("aimAssist", b).apply(); }
    public boolean garandReload() { return p.getBoolean("garandReload", false); }
    public void setGarandReload(boolean b) { p.edit().putBoolean("garandReload", b).apply(); }

    // Touch controls: TouchControls.AUTO (only without a controller), ALWAYS or NEVER.
    public int scanlines() { return clamp(p.getInt("scanlines", 0), ScanlineView.LEVELS.length); }
    public void setScanlines(int v) { p.edit().putInt("scanlines", v).apply(); }
    public int touchMode() { return clamp(p.getInt("touchMode", TouchControls.AUTO), 3); }
    public void setTouchMode(int m) { p.edit().putInt("touchMode", m).apply(); }

    // The touch controls' layout from the editor: "action:x,y,scale;..." (x and y as fractions
    // of the screen; a button not listed keeps its place), and how visible they are (1 = as
    // designed).
    public String touchLayout() { return p.getString("touchLayout", ""); }
    public void setTouchLayout(String s) { p.edit().putString("touchLayout", s).apply(); }
    public float touchOpacity() { return p.getFloat("touchOpacity", 1f); }
    public void setTouchOpacity(float f) { p.edit().putFloat("touchOpacity", f).apply(); }

    // The layout as a file's text: places are fractions of the screen, so it fits any device.
    public String exportTouchLayout() {
        try {
            return new org.json.JSONObject().put("openmohaa", "touch-layout").put("version", 1)
                    .put("layout", touchLayout()).put("opacity", (double) touchOpacity()).toString(2) + "\n";
        } catch (org.json.JSONException e) {
            throw new IllegalStateException(e);
        }
    }

    // False (and nothing changed) when the text isn't a layout saved by exportTouchLayout.
    public boolean importTouchLayout(String text) {
        try {
            org.json.JSONObject o = new org.json.JSONObject(text);
            String s = o.getString("layout");
            float f = (float) o.optDouble("opacity", 1);
            if (!"touch-layout".equals(o.getString("openmohaa"))) return false;
            if (!s.matches("(\\d{1,6}:\\d[.]\\d+,\\d[.]\\d+,\\d[.]\\d+(,[01])?(;|$))*")) return false;
            setTouchLayout(s);
            setTouchOpacity(Math.max(0.5f, Math.min(3f, f)));
            return true;
        } catch (org.json.JSONException e) {
            return false;
        }
    }

    // The touch stick: fixed in its place (on, the default), or wherever the left thumb lands (off).
    public boolean fixedStick() { return p.getBoolean("fixedStick", true); }
    public void setFixedStick(boolean b) { p.edit().putBoolean("fixedStick", b).apply(); }
    // Off: a finger that drags from a button doesn't turn the view (claw grips).
    public boolean buttonsAim() { return p.getBoolean("buttonsAim", true); }
    public void setButtonsAim(boolean b) { p.edit().putBoolean("buttonsAim", b).apply(); }
    // Lean: held, as on a PC (default), or on a press and off on the next.
    public boolean leanToggle() { return p.getBoolean("leanToggle", false); }
    public void setLeanToggle(boolean b) { p.edit().putBoolean("leanToggle", b).apply(); }
    // Allied Assault's campaign has no leaning (as on a PC); this turns it on, as in multiplayer.
    // Rumble: 0 off, 1 light (default), 2 strong.
    public int rumble() { return p.getInt("rumble", 1); }
    public void setRumble(int r) { p.edit().putInt("rumble", r).apply(); }
    public boolean campaignLean() { return p.getBoolean("campaignLean", false); }
    public void setCampaignLean(boolean b) { p.edit().putBoolean("campaignLean", b).apply(); }
    // The optional WEAPON 1-5 touch buttons, at the top.
    public boolean weaponButtons() { return p.getBoolean("weaponButtons", false); }
    public void setWeaponButtons(boolean b) { p.edit().putBoolean("weaponButtons", b).apply(); }

    // Touch aiming: fast swipes turn further (on), or every swipe turns by its length only.
    public boolean touchAccel() { return p.getBoolean("touchAccel", true); }
    public void setTouchAccel(boolean b) { p.edit().putBoolean("touchAccel", b).apply(); }

    public boolean invertAim() { return p.getBoolean("invertAim", false); }
    public void setInvertAim(boolean b) { p.edit().putBoolean("invertAim", b).apply(); }

    // 0 Allied Assault, 1 Spearhead, 2 Breakthrough.
    public int game() { return clamp(p.getInt("game", 0), 3); }
    public void setGame(int g) { p.edit().putInt("game", g).apply(); }

    public String button(int action) {
        return p.getString("btn_" + ACTIONS[action], DEFAULT_BUTTONS[action]);
    }

    // Puts a button on an action; the action that had it takes this one's old button (a swap),
    // so every action keeps a button.
    public void setButton(int action, String button) {
        String old = button(action);
        SharedPreferences.Editor e = p.edit();
        for (int i = 0; i < ACTIONS.length; i++) {
            if (i != action && !"NONE".equals(button) && button(i).equals(button)) e.putString("btn_" + ACTIONS[i], old);
        }
        e.putString("btn_" + ACTIONS[action], button).apply();
    }

    public void resetButtons() {
        SharedPreferences.Editor e = p.edit();
        for (String a : ACTIONS) e.remove("btn_" + a);
        e.apply();
    }

    // The size for a resolution choice on this screen: the screen's own for "native".
    public static int[] size(int choice, int screenW, int screenH) {
        int h = RESOLUTIONS[choice];
        if (h == 0 || h >= screenH) return new int[]{screenW, screenH};
        return new int[]{Math.round(h * (float) screenW / screenH / 2) * 2, h};
    }

    // Graphics presets: 0 custom (the game's own settings, as set in its menus), then low,
    // medium, high (the game's defaults) and very high. Each sets the same cvars, so moving
    // between presets leaves nothing behind. The resolution is a setting of its own.
    // Every value the game's own menus show (Advanced options) is one of theirs, set as they set
    // it, so they name it: model detail (r_lodscale, r_lodcap, r_lodviewmodelcap together),
    // effects (cg_effectdetail with vss_maxcount: lower is more, smaller smoke puffs), curves
    // (r_subdivisions) and shadows (2, Complex: the feet's shadows from the nearby lights; no
    // stencil shadows on Android). Issue #18.
    public static final String[] GRAPHICS_CVARS = {
            "r_picmip", "r_textureMode", "r_ext_texture_filter_anisotropic", "r_ext_max_anisotropy",
            "r_ext_multisample", "r_lodscale", "r_lodcap", "r_lodviewmodelcap", "r_subdivisions",
            "cg_shadows", "r_flares", "r_drawSun", "cg_effectdetail", "cg_marks_max", "vss_maxcount"};
    public static final String[][] GRAPHICS = {
            null,
            // Model detail High, curves Low, no shadows, effects Low.
            {"1", "GL_LINEAR_MIPMAP_NEAREST", "0", "2", "0", "0.55", "0.5", "0.55", "10", "0", "0", "0", "0.5", "64", "22"},
            // Model detail Higher, curves Medium, simple shadows, effects Medium.
            {"0", "GL_LINEAR_MIPMAP_LINEAR", "0", "2", "0", "0.9", "0.9", "0.9", "4", "1", "0", "0", "0.7", "128", "20"},
            // The game's own: model detail Highest, curves High, simple shadows, effects Max.
            {"0", "GL_LINEAR_MIPMAP_LINEAR", "0", "2", "0", "1.1", "1.0", "1.0", "3", "1", "0", "0", "1.0", "256", "10"},
            // Everything at its best: curves Higher, complex shadows, flares and the sun.
            // (No multisample antialiasing: requested through gl4es on Android it showed no
            // difference on a Retroid Pocket Nova, only a cost.)
            {"0", "GL_LINEAR_MIPMAP_LINEAR", "1", "8", "0", "1.1", "1.0", "1.0", "2", "2", "1", "1", "1.0", "512", "10"},
    };

    // How much further away models switch to their simpler versions (rp_loddistance): the
    // game's own distance, twice and four times as far (issue #21).
    public static final int[] DETAIL_DISTANCES = {1, 2, 4};
    public int detailDistance() { return clamp(p.getInt("detailDistance", 0), DETAIL_DISTANCES.length); }
    public void setDetailDistance(int v) { p.edit().putInt("detailDistance", v).apply(); }

    public static final int[] HUD_SIZES = {100, 125, 150};
    public int hudSize() { return clamp(p.getInt("hudSize", 1), HUD_SIZES.length); }  // 125%
    public void setHudSize(int v) { p.edit().putInt("hudSize", v).apply(); }

    // 0 widescreen, 1 menus and videos in 4:3 (play in widescreen), 2 everything in 4:3.
    public int aspect() { return clamp(p.getInt("aspect", 0), 3); }
    public boolean hasAspect() { return p.contains("aspect"); }
    public void setAspect(int v) { p.edit().putInt("aspect", v).apply(); }

    // GyroAim.SENSITIVITY index: automatic by default.
    public int gyro() { return clamp(p.getInt("gyroMode", GyroAim.AUTO), GyroAim.SENSITIVITY.length); }
    public void setGyro(int v) { p.edit().putInt("gyroMode", v).apply(); }

    // When the gyro aims: always (NONE) or only while this controller button is held (rp_gyrohold).
    public static final String[] GYRO_HOLD = {"NONE", "LT", "RT", "LB", "RB", "L3", "R3", "C", "Z"};
    public int gyroHold() { return clamp(p.getInt("gyroHold", 0), GYRO_HOLD.length); }
    public void setGyroHold(int v) { p.edit().putInt("gyroHold", v).apply(); }

    // The files on the internal storage (OpenMoHAA) rather than in the app's folder: see
    // GameData.root.
    // Where the game's files are: GameData.LOC_APP, LOC_SHARED or LOC_CARD. (Before the memory
    // card option, a boolean said whether they were in the shared folder.)
    public int location() {
        if (p.contains("location")) return clamp(p.getInt("location", 0), 3);
        return p.getBoolean("sharedStorage", false) ? GameData.LOC_SHARED : GameData.LOC_APP;
    }
    public void setLocation(int loc) { p.edit().putInt("location", loc).commit(); }

    public int graphics() { return clamp(p.getInt("graphics", 0), GRAPHICS.length); }
    public boolean hasGraphics() { return p.contains("graphics"); }
    public void setGraphics(int g) { p.edit().putInt("graphics", g).apply(); }

    // Engine arguments ("+set name value" ...).
    // The game's render size: the resolution setting (the screen's own for "native"), made
    // 4:3 by the aspect option on a wider screen ({0, 0} = the screen's own, nothing to set).
    public int[] renderSize(int screenW, int screenH) {
        int[] r = size(resolution(), screenW, screenH);
        int w = r[0], h = r[1];
        boolean four3 = aspect() == 2 && w * 3 > h * 4;
        if (four3) w = (h * 4 / 3) & ~1;
        return w == screenW && h == screenH ? new int[]{0, 0} : new int[]{w, h};
    }

    // The size the game renders at, for showing (the screen's own when native).
    public int[] shownSize(int screenW, int screenH) {
        int[] r = renderSize(screenW, screenH);
        return r[0] == 0 ? new int[]{screenW, screenH} : r;
    }

    // A setting changed in the game's settings menu (native/settings_menu.h): its name here and
    // its choice's index. Written at once, as the game's process may be killed.
    public void saveFromGame(String key, int index) {
        SharedPreferences.Editor e = p.edit();
        switch (key) {
            case "invertAim": case "aimAssist": case "leanToggle": case "campaignLean": case "garandReload":
                e.putBoolean(key, index != 0);
                break;
            case "frameRate": case "detailDistance": case "aimSpeed": case "gyroMode": case "rumble":
                e.putInt(key, index);
                break;
            default:
                return;
        }
        e.commit();
    }

    public String[] gameArguments(int screenW, int screenH) {
        List<String> a = new ArrayList<>();
        int[] r = renderSize(screenW, screenH);
        if (r[0] != 0) {
            // The engine must be told the size too, or it renders the whole screen's width
            // into the (narrower) 4:3 picture, cut off at the right.
            set(a, "r_mode", "-1");
            set(a, "r_customwidth", Integer.toString(r[0]));
            set(a, "r_customheight", Integer.toString(r[1]));
        }
        String[] g = GRAPHICS[graphics()];
        if (g != null) {
            for (int i = 0; i < g.length; i++) set(a, GRAPHICS_CVARS[i], g[i]);
        }
        set(a, "rp_loddistance", Integer.toString(DETAIL_DISTANCES[detailDistance()]));
        set(a, "rp_menu43", aspect() == 1 ? "1" : "0");
        set(a, "rp_hudscale", Float.toString(HUD_SIZES[hudSize()] / 100f));
        set(a, "com_maxfps", Integer.toString(FRAME_RATES[frameRate()]));
        set(a, "com_target_game", Integer.toString(game()));
        set(a, "r_gamma", Float.toString(gamma()));
        set(a, "rp_aim_scale", Float.toString(AIM_SPEEDS[aimSpeed()] / 100f));
        set(a, "rp_aim_invert", invertAim() ? "1" : "0");
        set(a, "g_garandreload", garandReload() ? "1" : "0");
        set(a, "rp_aimassist", aimAssist() ? "1" : "0");
        set(a, "rp_lean_toggle", leanToggle() ? "1" : "0");
        set(a, "g_splean", campaignLean() ? "1" : "0");
        set(a, "rp_rumble", Integer.toString(rumble()));
        set(a, "rp_lang", "pt".equals(java.util.Locale.getDefault().getLanguage()) ? "pt" : "en");
        set(a, "rp_gyrohold", GYRO_HOLD[gyroHold()]);
        StringBuilder map = new StringBuilder();
        for (int i = 0; i < ACTIONS.length; i++) {
            if (i > 0) map.append(',');
            map.append(ACTIONS[i]).append('=').append(button(i));
        }
        set(a, "rp_map", map.toString());
        return a.toArray(new String[0]);
    }

    private static void set(List<String> a, String name, String value) {
        a.add("+set");
        a.add(name);
        a.add(value);
    }

    private static int clamp(int v, int n) {
        return v < 0 || v >= n ? 0 : v;
    }
}
