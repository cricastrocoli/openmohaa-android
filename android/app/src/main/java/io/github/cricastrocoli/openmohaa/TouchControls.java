package io.github.cricastrocoli.openmohaa;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.hardware.input.InputManager;
import android.os.Handler;
import android.os.Looper;
import android.util.SparseArray;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;

import org.libsdl.app.R;

// On-screen controls over the game, for playing without a controller, and taps on the game's
// menus. A view on top of SDL's: it takes every touch, so the game never sees raw touches.
//
// Modes (Settings): AUTO shows the controls only while no controller is connected (checked at
// start and whenever one comes or goes), ALWAYS shows them anyway, NEVER ignores the screen
// (no stray touches). In AUTO and ALWAYS, a tap on a game menu clicks there.
//
// In the game: the left part of the screen is a stick that appears where the thumb lands;
// dragging on the right part turns the view (and so does dragging from the fire button); the
// buttons press the game's actions (android_input.cpp applies all of it on the game's thread).
public class TouchControls extends View implements InputManager.InputDeviceListener {
    public static final int AUTO = 0, ALWAYS = 1, NEVER = 2;

    // Actions, as numbered in android_input.cpp.
    private static final int JUMP = 0, USE = 1, RELOAD = 2, ITEM = 3, NEXTWEAPON = 5, ALTFIRE = 6,
            FIRE = 7, CROUCH = 8, WALK = 9, HOLSTER = 11, LEANLEFT = 12, LEANRIGHT = 13, MENU = 14,
            SCORES = 15;
    // Buttons that run a game command instead of an action (the numbers only name them in the
    // saved layout): drop the weapon (multiplayer).
    private static final int DROP = 16;
    // The weapon slot buttons run a command instead of an action; these numbers only name them
    // in the saved layout.
    private static final int SLOT = 100;
    private static final String[] SLOT_COMMANDS = {"useweaponclass pistol", "useweaponclass rifle",
            "useweaponclass smg", "useweaponclass mg", "useweaponclass grenade", "useweaponclass heavy"};
    // Copies of a button (the editor's Duplicate): saved as COPY * n + the button's id.
    private static final int COPY = 1000;

    private static native void nativeMove(float x, float y);
    // The game's picture across the view (pixels): all of it unless the 4:3 option centres it.
    private float gameLeft, gameWidth;

    void setGameArea(float left, float width) {
        gameLeft = left;
        gameWidth = width;
    }

    private static native void nativeAim(float dxDp, float dyDp);
    private static native void nativeAction(int action, boolean down);
    private static native void nativeMenuTouch(float x, float y, boolean down);
    private static native void nativeMenuMove(float x, float y);
    private static native void nativeReleaseAll();
    private static native boolean nativeInMenu();
    private static native int nativeLatched();
    private static native void nativeToggleKeyboard();
    private static native void nativeToggleConsole();
    private static native void nativeTap(int action);
    private static native void nativeCommand(String command);

    // The keyboard button: at the left edge, halfway down (clear of menus' fields and of the
    // HUD); in menus too (to type a server address, a name, or press keys when binding the
    // game's own controls).
    // (kbX, kbY, kbR: its default place, clear of a front camera; kbHome: where it is.)
    private float kbX, kbY, kbR;
    private boolean kbPressed;
    private int kbFinger = -1;
    // The console button, above the keyboard button: opens the console with the keyboard.
    // Both can be moved, sized and hidden in the editor; their ids in the saved layout are -2, -3.
    private static final int KEYBOARD_ID = -2, CONSOLE_ID = -3;
    private final Button kbHome = new Button(KEYBOARD_ID, 0, 0, 0, 22, false);
    private final Button cbHome = new Button(CONSOLE_ID, 0, 0, 0, 22, false);
    private float cbDefY;
    private boolean cbPressed;
    private int cbFinger = -1;

    private static int fingersExcept(MotionEvent e, int id) {
        int n = 0;
        for (int i = 0; i < e.getPointerCount(); i++) if (e.getPointerId(i) != id) n++;
        return n;
    }

    // With the touch controls (no controller, or touch set to Always), in menus and in play;
    // with a controller, Select + Start opens the keyboard instead (android_input.cpp).
    private boolean keyboardShown() {
        return mode == ALWAYS || (mode == AUTO && !controller);
    }

    // A button: its action, its label, and where it sits, in dp from the screen's right and
    // bottom edges (the menu button: top centre, clear of the compass), with its radius.
    private static final class Button {
        final int action, label;
        final float fromRight, fromBottom, radius;
        float top = Float.NaN;  // a button in the row at the top: its place from the centre (dp)
        int slot = -1;          // a weapon slot button (0-5): runs SLOT_COMMANDS[slot]
        String command;         // a button that runs this game command on a tap
        int id;                 // its id in the saved layout: action, or COPY * n + action
        boolean fromLeft;       // placed from the left edge (fromRight is then from the left)
        boolean hiddenByDefault, hidden;  // hidden: the player's (the editor), or by default
        boolean twoLines;       // its label: a word above and a short sign below
        // Held buttons (fire, aim, jump: they must react at once) act while the finger is on
        // them, and the finger can turn the view at the same time. The others act on a tap (on lifting the finger): a finger
        // that drags from them turns the view instead, so the buttons don't take space from
        // aiming and a swipe doesn't reload by accident.
        final boolean holds;
        boolean pressed;
        long pressedAt;      // when a held button went down (uptime ms)
        float x, y, r;       // on screen, in pixels
        float fx = -1, fy = -1, scale = 1;  // the player's layout: place (fractions), size

        Button(int action, int label, float fromRight, float fromBottom, float radius, boolean holds) {
            this.action = action;
            this.label = label;
            this.fromRight = fromRight;
            this.fromBottom = fromBottom;
            this.radius = radius;
            this.holds = holds;
            this.id = action;
        }

        // A copy of this button, the player's n-th (the editor's Duplicate).
        Button copy(int n) {
            Button b = new Button(action, label, fromRight, fromBottom, radius, holds);
            b.id = COPY * n + action;
            b.slot = slot;
            b.command = command;
            b.fromLeft = fromLeft;
            b.twoLines = twoLines;
            b.scale = scale;
            return b;
        }
    }

    // The default layout (a player's, adopted 2026-11-29): every button up the right side, so
    // the lower right, where the thumb turns the view, has nothing to press by accident; fire
    // larger, at the thumb's height. Item and weapon at the top, kept apart and inside screens
    // down to 430 dp tall (shorter ones scale everything down, see unit).
    private final java.util.List<Button> buttons = new java.util.ArrayList<>(java.util.Arrays.asList(
            new Button(FIRE, R.string.touch_fire, 82, 210, 53, true),
            new Button(ALTFIRE, R.string.touch_altfire, 197, 272, 29, true),
            // Jump acts at once, so only its own circle counts (no margin around it). No
            // grenade button: it only picks the grenade, as the weapon button does.
            new Button(RELOAD, R.string.touch_reload, 182, 180, 27, false),
            new Button(JUMP, R.string.touch_jump, 128, 319, 29, true),
            new Button(CROUCH, R.string.touch_crouch, 50, 326, 24, false),
            new Button(USE, R.string.touch_use, 210, 370, 30, false),
            new Button(NEXTWEAPON, R.string.touch_weapon, 73, 395, 27, false),
            new Button(ITEM, R.string.touch_item, 145, 392, 26, false),
            new Button(MENU, R.string.touch_menu, -1, -1, 26, false),  // top centre
            new Button(SCORES, R.string.touch_scores, -1, -1, 24, true),  // the top row, held
            slot(0), slot(1), slot(2), slot(3), slot(4), slot(5),  // optional, the top row
            // Lean left / right: hidden until the player shows them in the editor; side by side
            // right of the stick (clear of the editor's panel), held.
            lean(LEANLEFT, R.string.touch_lean_left, 232), lean(LEANRIGHT, R.string.touch_lean_right, 290),
            // Walk (a toggle, as on the controller), holster and drop the weapon: hidden until the
            // player shows them, in the lean buttons' row (clear of the editor's panel).
            extra(WALK, R.string.touch_walk, 348), extra(HOLSTER, R.string.touch_holster, 406),
            command(extra(DROP, R.string.touch_drop, 464), "weapdrop")
    ));
    // The buttons as designed (copies left out), for the editor's Default.
    private final int designed = buttons.size();

    private static Button extra(int action, int label, float fromLeft) {
        Button b = new Button(action, label, fromLeft, 50, 24, false);
        b.fromLeft = true;
        b.hiddenByDefault = b.hidden = true;
        return b;
    }

    private static Button command(Button b, String command) {
        b.command = command;
        return b;
    }

    private static Button lean(int action, int label, float fromLeft) {
        Button b = new Button(action, label, fromLeft, 50, 24, true);
        b.fromLeft = true;
        b.hiddenByDefault = b.hidden = true;
        b.twoLines = true;
        return b;
    }

    private static Button slot(int i) {
        Button b = new Button(SLOT + i, R.string.touch_weapon_slot, -1, -1, 25, false);
        b.slot = i;
        b.twoLines = true;
        return b;
    }

    // The row at the top: the menu button in the middle and the scores button beside it; with
    // the weapon buttons, those in the middle and the menu and scores buttons at each end.
    private void topRow() {
        for (Button b : buttons) {
            if (b.id != b.action) continue;  // a copy sits where the player put it
            if (b.action == MENU) b.top = weaponButtons ? -200 : 0;
            else if (b.action == SCORES) b.top = weaponButtons ? 200 : 62;
            else if (b.slot >= 0) b.top = (b.slot - 2.5f) * 56;
        }
    }

    // In play: the buttons the player has (the weapon buttons with their option on), not hidden.
    private boolean shown(Button b) {
        return inEditor(b) && !b.hidden;
    }

    // In the editor, hidden ones too (faded), to show them again.
    private boolean inEditor(Button b) {
        return b.slot < 0 || weaponButtons;
    }

    // With the weapon buttons, the three highest buttons (use, item, next weapon) are smaller
    // and a little lower by default, away from the row at the top.
    private boolean nearTopRow(Button b) {
        return weaponButtons && (b.action == USE || b.action == ITEM || b.action == NEXTWEAPON);
    }

    // Where a button sits by default (dp from the right and bottom edges).
    private float[] home(Button b) {
        return new float[]{b.fromRight, b.fromBottom - (nearTopRow(b) ? 15 : 0)};
    }

    private final int mode;
    private final boolean edit;   // the layout editor: buttons are dragged and sized, not pressed
    private float opacity = 1f;   // the player's: multiplies the controls' alpha
    private Button selected;      // in the editor
    private float dragDX, dragDY, pinchDist, pinchScale;
    private final float dp;
    private float unit;  // dp, scaled down on screens shorter than 430 dp (phones held sideways)
    private final InputManager inputManager;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG), ring = new Paint(Paint.ANTI_ALIAS_FLAG),
            label = new Paint(Paint.ANTI_ALIAS_FLAG);

    private boolean controller;      // a controller is connected
    static volatile boolean controllerPresent;  // the same, for GyroAim's automatic mode
    private boolean inMenu = true;
    // What each finger is doing: a Button, STICK or AIM.
    private final SparseArray<Object> fingers = new SparseArray<>();
    private final SparseArray<float[]> lastPos = new SparseArray<>();
    private final SparseArray<float[]> startPos = new SparseArray<>();
    private final SparseArray<long[]> lastTime = new SparseArray<>();
    private static final float TAP_SLOP_DP = 12;
    private static final long TAP_HOLD_MS = 120;  // how long a tap holds its button down  // further than this, a tap on a button becomes aiming
    private static final Object STICK = new Object(), AIM = new Object();
    private float stickX, stickY, knobX, knobY;  // the stick's centre and the thumb, pixels
    private boolean stickHeld;
    // The stick's place at rest (a hint, or its fixed place), moved and sized in the editor
    // like a button. Its "action" in the saved layout is -1.
    private static final int STICK_ID = -1;
    private final Button stickHome = new Button(STICK_ID, 0, 0, 0, 60, false);
    private boolean fixedStick;  // the launcher's option: the stick stays at stickHome
    private final boolean buttonsAim, weaponButtons;  // the launcher's options

    // The buttons, the stick and the keyboard and console buttons: what the editor moves and
    // the layout keeps.
    private Button[] editable() {
        Button[] all = buttons.toArray(new Button[buttons.size() + 3]);
        all[buttons.size()] = stickHome;
        all[buttons.size() + 1] = kbHome;
        all[buttons.size() + 2] = cbHome;
        return all;
    }

    public TouchControls(Context c, int mode) {
        this(c, mode, false);
    }

    public TouchControls(Context c, int mode, boolean edit) {
        super(c);
        this.mode = edit ? ALWAYS : mode;
        this.edit = edit;
        if (edit) inMenu = false;
        Prefs prefs = new Prefs(c);
        accel = prefs.touchAccel();
        opacity = prefs.touchOpacity();
        fixedStick = prefs.fixedStick();
        buttonsAim = prefs.buttonsAim();
        weaponButtons = prefs.weaponButtons();
        topRow();
        applyLayout(prefs.touchLayout());
        dp = c.getResources().getDisplayMetrics().density;
        inputManager = (InputManager) c.getSystemService(Context.INPUT_SERVICE);
        controller = controllerConnected();
        controllerPresent = controller;
        ring.setStyle(Paint.Style.STROKE);
        ring.setStrokeWidth(2 * dp);
        label.setTextAlign(Paint.Align.CENTER);
        label.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        label.setColor(Color.argb(210, 240, 234, 214));
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        if (edit) return;
        inputManager.registerInputDeviceListener(this, handler);
        handler.post(poll);
    }

    // ---- Layout (the editor) ---------------------------------------------------------------

    private void applyLayout(String s) {
        while (buttons.size() > designed) buttons.remove(buttons.size() - 1);
        for (Button b : editable()) { b.fx = b.fy = -1; b.scale = 1; b.hidden = b.hiddenByDefault; }
        if (s == null || s.isEmpty()) return;
        for (String e : s.split(";")) {
            try {
                int c = e.indexOf(':');
                int action = Integer.parseInt(e.substring(0, c));
                String[] v = e.substring(c + 1).split(",");
                if (action >= COPY) {  // a copy: made from its button
                    Button from = null;
                    for (int i = 0; i < designed; i++) if (buttons.get(i).id == action % COPY) from = buttons.get(i);
                    if (from == null || find(action) != null) continue;
                    Button b = from.copy(action / COPY);
                    b.hidden = b.hiddenByDefault = false;
                    buttons.add(b);
                }
                for (Button b : editable()) {
                    if (b.id != action) continue;
                    b.fx = clamp01(Float.parseFloat(v[0]));
                    b.fy = clamp01(Float.parseFloat(v[1]));
                    b.scale = Math.max(MIN_SCALE, Math.min(MAX_SCALE, Float.parseFloat(v[2])));
                    if (v.length > 3 && b != stickHome) b.hidden = v[3].trim().equals("0");
                }
            } catch (RuntimeException ignored) {
            }
        }
    }

    private static final float MIN_SCALE = 0.6f, MAX_SCALE = 2f;

    private static float clamp01(float f) {
        return Math.max(0f, Math.min(1f, f));
    }

    // The editor's result, for Prefs.setTouchLayout (only buttons moved or sized are listed).
    String layout() {
        StringBuilder sb = new StringBuilder();
        for (Button b : editable()) {
            if (b.fx < 0 && b.scale == 1 && b.hidden == b.hiddenByDefault && b.id < COPY) continue;
            if (b.fx < 0) { b.fx = b.x / getWidth(); b.fy = b.y / getHeight(); }
            if (sb.length() > 0) sb.append(';');
            // place, size, and shown (1) or hidden (0)
            sb.append(b.id).append(':')
                    .append(String.format(java.util.Locale.ROOT, "%.4f,%.4f,%.3f,%d", b.fx, b.fy, b.scale, b.hidden ? 0 : 1));
        }
        return sb.toString();
    }

    float opacity() { return opacity; }

    void setOpacity(float f) {
        opacity = f;
        invalidate();
    }

    void resetLayout() {
        applyLayout("");
        selected = null;
        place(getWidth(), getHeight());
        invalidate();
    }

    boolean hasSelection() { return selected != null; }

    // Hiding: any button but the stick.
    boolean selectedHideable() { return selected != null && selected != stickHome; }

    boolean selectedHidden() { return selected != null && selected.hidden; }

    private Button find(int id) {
        for (Button b : buttons) if (b.id == id) return b;
        return null;
    }

    // A copy, made with Duplicate: it is removed instead of hidden.
    boolean selectedIsCopy() { return selected != null && selected.id >= COPY; }

    // Duplicate: any button (not the stick, the keyboard or the console), up to 4 copies each.
    boolean selectedCopyable() {
        return selected != null && buttons.contains(selected) && freeCopy(selected.action) > 0;
    }

    private int freeCopy(int action) {
        for (int n = 1; n <= 4; n++) if (find(COPY * n + action) == null) return n;
        return 0;
    }

    void duplicateSelected() {
        if (!selectedCopyable()) return;
        Button from = selected;
        Button b = from.copy(freeCopy(from.action));
        b.r = from.r;
        // Beside the original, towards the middle of the screen, where there is room.
        float off = from.r * 2.4f * (from.x > getWidth() / 2f ? -1 : 1);
        b.x = Math.max(b.r, Math.min(getWidth() - b.r, from.x + off));
        b.y = from.y;
        b.fx = b.x / getWidth();
        b.fy = b.y / getHeight();
        buttons.add(b);
        selected = b;
        invalidate();
    }

    void toggleSelectedHidden() {
        if (!selectedHideable()) return;
        if (selectedIsCopy()) {
            buttons.remove(selected);
            selected = null;
            invalidate();
            return;
        }
        selected.hidden = !selected.hidden;
        // The two lean buttons come and go together: one side alone is no use.
        if (selected.action == LEANLEFT || selected.action == LEANRIGHT) {
            for (Button b : editable()) {
                if (b.action == LEANLEFT || b.action == LEANRIGHT) b.hidden = selected.hidden;
            }
        }
        invalidate();
    }

    float selectedScale() { return selected != null ? selected.scale : 1f; }

    void scaleSelected(float factor) {
        if (selected == null) return;
        selected.scale = Math.max(MIN_SCALE, Math.min(MAX_SCALE, selected.scale * factor));
        selected.r = selected.radius * unit * selected.scale * (nearTopRow(selected) ? 0.8f : 1f);
        if (selected.fx < 0) { selected.fx = selected.x / getWidth(); selected.fy = selected.y / getHeight(); }
        invalidate();
    }

    // In the editor: a finger on a button picks it and drags it; a second finger pinches it
    // larger or smaller.
    private boolean editTouch(MotionEvent e) {
        int action = e.getActionMasked();
        switch (action) {
            case MotionEvent.ACTION_DOWN: {
                float x = e.getX(), y = e.getY();
                selected = null;
                Button[] all = editable();
                for (int i = all.length - 1; i >= 0; i--) {
                    Button b = all[i];
                    if (!inEditor(b)) continue;
                    float dx = x - b.x, dy = y - b.y, reach = Math.max(b.r * 1.15f, 24 * unit);
                    if (dx * dx + dy * dy <= reach * reach) { selected = b; dragDX = dx; dragDY = dy; break; }
                }
                break;
            }
            case MotionEvent.ACTION_POINTER_DOWN:
                if (selected != null && e.getPointerCount() == 2) {
                    pinchDist = spread(e);
                    pinchScale = selected.scale;
                }
                break;
            case MotionEvent.ACTION_MOVE:
                if (selected == null) break;
                if (e.getPointerCount() >= 2 && pinchDist > 0) {
                    selected.scale = Math.max(MIN_SCALE, Math.min(MAX_SCALE, pinchScale * spread(e) / pinchDist));
                    selected.r = selected.radius * unit * selected.scale * (nearTopRow(selected) ? 0.8f : 1f);
                } else if (e.getPointerCount() == 1) {
                    selected.x = Math.max(selected.r, Math.min(getWidth() - selected.r, e.getX() - dragDX));
                    selected.y = Math.max(selected.r, Math.min(getHeight() - selected.r, e.getY() - dragDY));
                }
                selected.fx = selected.x / getWidth();
                selected.fy = selected.y / getHeight();
                break;
            case MotionEvent.ACTION_POINTER_UP:
                pinchDist = 0;
                // The finger left on the screen carries on dragging from where it is.
                if (selected != null) {
                    int keep = e.getActionIndex() == 0 ? 1 : 0;
                    dragDX = e.getX(keep) - selected.x;
                    dragDY = e.getY(keep) - selected.y;
                }
                break;
        }
        if (selected != null && listener != null) listener.run();
        invalidate();
        return true;
    }

    private static float spread(MotionEvent e) {
        float dx = e.getX(0) - e.getX(1), dy = e.getY(0) - e.getY(1);
        return (float) Math.sqrt(dx * dx + dy * dy);
    }

    private Runnable listener;  // the editor's: a button was picked or changed

    void setEditListener(Runnable r) { listener = r; }

    @Override
    protected void onDetachedFromWindow() {
        inputManager.unregisterInputDeviceListener(this);
        handler.removeCallbacks(poll);
        super.onDetachedFromWindow();
    }

    // The actions that stay on (crouch, walk, a lean in Tap mode), as bits by action: their
    // buttons stay lit (issue #19: walk is a toggle, but nothing showed it).
    private int latched;

    // Follows the game in and out of its menus (no controls drawn over a menu), and the
    // actions that stay on.
    private final Runnable poll = new Runnable() {
        @Override public void run() {
            boolean m;
            int on;
            try {
                m = nativeInMenu();
                on = nativeLatched();
            } catch (UnsatisfiedLinkError e) {
                m = true;  // the game's library isn't loaded yet
                on = 0;
            }
            if (m != inMenu) {
                inMenu = m;
                if (m) releaseAll();
                invalidate();
            }
            if (on != latched) {
                latched = on;
                invalidate();
            }
            handler.postDelayed(this, 100);
        }
    };

    private boolean controlsShown() {
        return !inMenu && (mode == ALWAYS || (mode == AUTO && !controller));
    }

    // ---- Controllers -----------------------------------------------------------------------

    private boolean controllerConnected() {
        for (int id : inputManager.getInputDeviceIds()) {
            InputDevice d = inputManager.getInputDevice(id);
            if (d == null || d.isVirtual()) continue;
            int s = d.getSources();
            if ((s & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                    || (s & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK) {
                return true;
            }
        }
        return false;
    }

    private void devicesChanged() {
        boolean c = controllerConnected();
        if (c == controller) return;
        controller = c;
        controllerPresent = c;
        if (!controlsShown()) releaseAll();
        invalidate();
    }

    @Override public void onInputDeviceAdded(int id) { devicesChanged(); }
    @Override public void onInputDeviceRemoved(int id) { devicesChanged(); }
    @Override public void onInputDeviceChanged(int id) { devicesChanged(); }

    // ---- Touch -----------------------------------------------------------------------------

    // Held actions, counted: a copy of a button and the button itself both held keep the action
    // down until the last lets go.
    private final int[] heldCount = new int[32];

    private void hold(int action, boolean down) {
        if (action < 0 || action >= heldCount.length) return;
        if (down) {
            if (heldCount[action]++ == 0) nativeAction(action, true);
        } else if (heldCount[action] > 0 && --heldCount[action] == 0) {
            nativeAction(action, false);
        }
    }

    private void releaseAll() {
        java.util.Arrays.fill(heldCount, 0);
        fingers.clear();
        lastPos.clear();
        startPos.clear();
        lastTime.clear();
        for (Button b : buttons) b.pressed = false;
        stickHeld = false;
        try {
            nativeReleaseAll();
        } catch (UnsatisfiedLinkError ignored) {
        }
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        if (edit) return editTouch(e);
        if (mode == NEVER) return true;
        int action = e.getActionMasked();
        int index = e.getActionIndex();
        int id = e.getPointerId(index);
        float x = e.getX(index), y = e.getY(index);

        // The keyboard button (any finger): opens or closes Android's keyboard on release.
        if (keyboardShown()) {
            float kx = x - kbHome.x, ky = y - kbHome.y;
            boolean on = !kbHome.hidden && kx * kx + ky * ky <= kbHome.r * kbHome.r * 1.3f;
            if ((action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) && on) {
                kbPressed = true;
                kbFinger = id;
                invalidate();
                return true;
            }
            if (kbPressed && id == kbFinger
                    && (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP)) {
                kbPressed = false;
                invalidate();
                if (on) nativeToggleKeyboard();
                return true;
            }
            if (kbPressed && action == MotionEvent.ACTION_MOVE && fingersExcept(e, kbFinger) == 0) return true;
            // The console button, the same way.
            float cx = x - cbHome.x, cy = y - cbHome.y;
            boolean onC = !cbHome.hidden && cx * cx + cy * cy <= cbHome.r * cbHome.r * 1.3f;
            if ((action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) && onC) {
                cbPressed = true;
                cbFinger = id;
                invalidate();
                return true;
            }
            if (cbPressed && id == cbFinger
                    && (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP)) {
                cbPressed = false;
                invalidate();
                if (onC) nativeToggleConsole();
                return true;
            }
            if (cbPressed && action == MotionEvent.ACTION_MOVE && fingersExcept(e, cbFinger) == 0) return true;
        }

        if (inMenu) {
            // A menu: the first finger is the mouse, pressed where it lands, dragging with the
            // button held (sliders), released where it lifts (so a tap clicks there).
            // Where on the game's picture (which may be a 4:3 area in the middle, see
            // setGameArea), as fractions of it.
            float gl = gameLeft, gw = gameWidth > 0 ? gameWidth : getWidth();
            float fx = Math.max(0, Math.min(1, (x - gl) / gw)), fy = y / getHeight();
            if (action == MotionEvent.ACTION_DOWN) {
                nativeMenuTouch(fx, fy, true);
            } else if (action == MotionEvent.ACTION_MOVE) {
                nativeMenuMove(fx, fy);
            } else if (action == MotionEvent.ACTION_UP) {
                nativeMenuTouch(fx, fy, false);
            }
            return true;
        }
        if (!controlsShown()) return true;

        switch (action) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                fingerDown(id, x, y);
                break;
            case MotionEvent.ACTION_MOVE:
                for (int i = 0; i < e.getPointerCount(); i++) fingerMove(e.getPointerId(i), e.getX(i), e.getY(i), e.getEventTime());
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                fingerUp(id);
                break;
            case MotionEvent.ACTION_CANCEL:
                releaseAll();
                break;
        }
        invalidate();
        return true;
    }

    private void fingerDown(int id, float x, float y) {
        lastPos.put(id, new float[]{x, y, 0});  // x, y, smoothed speed (dp/s)
        lastTime.put(id, new long[]{android.os.SystemClock.uptimeMillis()});
        startPos.put(id, new float[]{x, y});
        Button hit = null;
        for (Button b : buttons) {
            if (!shown(b)) continue;
            float dx = x - b.x, dy = y - b.y;
            // Buttons that act on touch (fire, aim, jump) count only inside their circle, so a
            // swipe to aim that starts near them doesn't set them off; tap buttons get a margin.
            float reach = b.r * (b.holds ? 1f : 1.15f);
            if (dx * dx + dy * dy <= reach * reach) { hit = b; break; }
        }
        if (hit != null) {
            fingers.put(id, hit);
            hit.pressed = true;
            if (hit.holds) {
                hit.pressedAt = android.os.SystemClock.uptimeMillis();
                hold(hit.action, true);
            }
        } else if (!stickHeld && (fixedStick ? onFixedStick(x, y) : x < getWidth() * 0.42f)) {
            fingers.put(id, STICK);
            stickHeld = true;
            stickX = fixedStick ? stickHome.x : x;
            stickY = fixedStick ? stickHome.y : y;
            knobX = x;
            knobY = y;
            if (fixedStick) fingerMove(id, x, y, android.os.SystemClock.uptimeMillis());
        } else {
            fingers.put(id, AIM);
        }
    }

    private void fingerMove(int id, float x, float y, long time) {
        Object what = fingers.get(id);
        float[] last = lastPos.get(id);
        if (what == null || last == null) return;
        if (what == STICK) {
            float r = stickHome.r, dx = x - stickX, dy = y - stickY;
            float len = (float) Math.sqrt(dx * dx + dy * dy);
            if (fixedStick) {  // the base stays; the knob stops at its edge
                float k = len > r ? r / len : 1;
                knobX = stickX + dx * k;
                knobY = stickY + dy * k;
                float n = Math.min(1f, len / r), dead = 0.12f;
                float m = n <= dead ? 0 : (n - dead) / (1 - dead);
                float d = len > 0 ? len : 1;
                nativeMove(dx / d * m, dy / d * m);
                return;
            }
            if (len > r) {  // the base follows a thumb that goes past the edge
                stickX = x - dx / len * r;
                stickY = y - dy / len * r;
                dx = x - stickX;
                dy = y - stickY;
            }
            knobX = x;
            knobY = y;
            float n = Math.min(1f, len / r);
            float dead = 0.12f;
            float m = n <= dead ? 0 : (n - dead) / (1 - dead);
            float d = len > 0 ? len : 1;
            nativeMove(dx / d * m, dy / d * m);
        } else if (what == AIM || (buttonsAim && what instanceof Button && ((Button) what).holds)) {
            aim(id, x, y, last, time);
        } else if (what instanceof Button && !buttonsAim) {
            // Buttons that are only buttons: a tap button let go off it does nothing.
            Button b = (Button) what;
            if (!b.holds) {
                float dx = x - b.x, dy = y - b.y, reach = b.r * 1.5f;
                b.pressed = dx * dx + dy * dy <= reach * reach;
            }
        } else if (what instanceof Button) {
            // A tap button: once the finger drags away, it aims instead (except the menu's).
            Button b = (Button) what;
            float[] start = startPos.get(id);
            float sx = (x - start[0]) / dp, sy = (y - start[1]) / dp;
            if (b.action != MENU && sx * sx + sy * sy > TAP_SLOP_DP * TAP_SLOP_DP) {
                fingers.put(id, AIM);
                if (fingers.indexOfValue(b) < 0) b.pressed = false;
                aim(id, x, y, last, time);
            }
        }
        last[0] = x;
        last[1] = y;
    }

    // Aiming with acceleration, like a mouse's: slow drags keep their precision (the base rate,
    // rp_touch_aim degrees per dp), fast swipes turn more per dp, up to ACCEL_MAX times, so a
    // quick flick turns the view around in one go.
    private static final float ACCEL_FROM = 250;   // dp/s: below this, no acceleration
    private static final float ACCEL_SPAN = 500;   // dp/s more for each extra 1x
    private static final float ACCEL_MAX = 3.5f;
    private final boolean accel;  // the launcher's option; off: the same swipe, the same turn

    private void aim(int id, float x, float y, float[] last, long time) {
        float dx = (x - last[0]) / dp, dy = (y - last[1]) / dp;
        long[] t = lastTime.get(id);
        long dt = t != null ? time - t[0] : 0;
        if (t != null) t[0] = time;
        if (dt > 0) {
            float speed = (float) Math.sqrt(dx * dx + dy * dy) * 1000f / dt;
            last[2] = last[2] * 0.6f + speed * 0.4f;  // smoothed: touch samples are uneven
        }
        float gain = !accel ? 1f : 1f + Math.max(0f, Math.min(ACCEL_MAX - 1f, (last[2] - ACCEL_FROM) / ACCEL_SPAN));
        nativeAim(dx * gain, dy * gain);
    }

    private void fingerUp(int id) {
        Object what = fingers.get(id);
        fingers.remove(id);
        lastPos.remove(id);
        startPos.remove(id);
        lastTime.remove(id);
        if (what == STICK) {
            stickHeld = false;
            nativeMove(0, 0);
        } else if (what instanceof Button) {
            Button b = (Button) what;
            if (fingers.indexOfValue(b) < 0) {  // no other finger still on it
                boolean wasPressed = b.pressed;
                b.pressed = false;
                if (b.holds) {
                    // Held at least TAP_HOLD_MS: the game reads buttons at its own pace, and a
                    // quick tap could come and go between two reads (a missed shot or jump).
                    long left = b.pressedAt + TAP_HOLD_MS - android.os.SystemClock.uptimeMillis();
                    if (left > 0) {
                        handler.postDelayed(() -> {
                            hold(b.action, false);
                        }, left);
                    } else {
                        hold(b.action, false);
                    }
                } else if (!wasPressed) {
                    // Let go off the button (buttons that don't aim): nothing.
                } else if (b.slot >= 0) {
                    nativeCommand(SLOT_COMMANDS[b.slot]);
                } else if (b.command != null) {
                    nativeCommand(b.command);
                } else if (b.action == USE || b.action == CROUCH) {
                    // Use and crouch are read by the game as a button going down (crouch: each
                    // press crouches or stands up): pressed for a moment, long enough for the
                    // game to see it (a single frame isn't always: a door could be missed).
                    nativeAction(b.action, true);
                    handler.postDelayed(() -> {
                        if (fingers.indexOfValue(b) < 0) nativeAction(b.action, false);
                    }, TAP_HOLD_MS);
                } else {
                    // The others act once per tap; quick taps in a row each count.
                    nativeTap(b.action);
                }
            }
        }
    }

    // ---- Drawing ---------------------------------------------------------------------------

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);
        unit = dp * Math.min(1f, h / dp / 430f);
        kbR = 22 * unit;
        kbX = (22 + 12) * unit;
        kbY = h / 2f;
        avoidCutout();
        cbDefY = kbY - kbR * 2.6f;
        place(w, h);
    }

    // A fixed stick takes a thumb that lands on it, or a little around it (thumbs land
    // roughly).
    private boolean onFixedStick(float x, float y) {
        float dx = x - stickHome.x, dy = y - stickHome.y, reach = stickHome.r * 1.5f;
        return dx * dx + dy * dy <= reach * reach;
    }

    // Each button where it was designed to be (in dp from the right and bottom edges, scaled),
    // or where the player put it with the editor.
    private void place(int w, int h) {
        stickHome.r = stickHome.radius * unit * stickHome.scale;
        stickHome.x = stickHome.fx >= 0 ? stickHome.fx * w : 120 * unit;
        stickHome.y = stickHome.fy >= 0 ? stickHome.fy * h : h - 110 * unit;
        float sm = stickHome.r + 4 * unit;
        if (w > 2 * sm) stickHome.x = Math.max(sm, Math.min(w - sm, stickHome.x));
        if (h > 2 * sm) stickHome.y = Math.max(sm, Math.min(h - sm, stickHome.y));
        // The keyboard and console buttons: at the left edge (see avoidCutout), or the player's.
        Button[] edge = {kbHome, cbHome};
        for (Button b : edge) {
            b.r = b.radius * unit * b.scale;
            b.x = b.fx >= 0 ? b.fx * w : kbX;
            b.y = b.fy >= 0 ? b.fy * h : (b == kbHome ? kbY : cbDefY);
            float m = b.r + 4 * unit;
            if (w > 2 * m) b.x = Math.max(m, Math.min(w - m, b.x));
            if (h > 2 * m) b.y = Math.max(m, Math.min(h - m, b.y));
        }
        for (Button b : buttons) {
            b.r = b.radius * unit * b.scale * (nearTopRow(b) ? 0.8f : 1f);
            if (b.fx >= 0) {
                b.x = b.fx * w;
                b.y = b.fy * h;
            } else if (!Float.isNaN(b.top)) {  // the row at the top
                b.x = w / 2f + b.top * unit;
                b.y = (26 + 12) * unit;
            } else {
                float[] at = home(b);
                b.x = b.fromLeft ? at[0] * unit : w - at[0] * unit;
                b.y = h - at[1] * unit;
            }
            // Always whole on the screen: a layout made on a taller or wider screen, or a
            // short screen, doesn't push a button past an edge.
            float m = b.r + 4 * unit;
            if (w > 2 * m) b.x = Math.max(m, Math.min(w - m, b.x));
            if (h > 2 * m) b.y = Math.max(m, Math.min(h - m, b.y));
        }
    }

    // A label's text size: the size wanted, smaller if the text would be wider than the button.
    private float fit(String text, float size, float width) {
        label.setTextSize(size);
        float w = label.measureText(text);
        return w > width ? size * width / w : size;
    }

    // The controls' alpha, times the player's visibility setting (a third of it for a hidden
    // button in the editor).
    private boolean ghost;

    private int a(int alpha) {
        return Math.max(0, Math.min(255, Math.round(alpha * opacity * (ghost ? 0.35f : 1f))));
    }

    // The editor's pick: a gold halo.
    private void halo(Canvas c, Button b) {
        if (!edit || b != selected) return;
        ring.setColor(Color.argb(230, 230, 190, 90));
        ring.setStrokeWidth(4 * dp);
        c.drawCircle(b.x, b.y, b.r + 6 * dp, ring);
        ring.setStrokeWidth(2 * dp);
    }

    // A phone's front camera sits in the screen, often at the left edge halfway down in
    // landscape (a Galaxy S23): the keyboard button moves above it rather than under it.
    private void avoidCutout() {
        if (android.os.Build.VERSION.SDK_INT < 28) return;
        android.view.WindowInsets wi = getRootWindowInsets();
        android.view.DisplayCutout dc = wi != null ? wi.getDisplayCutout() : null;
        if (dc == null) return;
        int[] at = new int[2];
        getLocationOnScreen(at);
        float margin = 10 * unit;
        for (android.graphics.Rect r : dc.getBoundingRects()) {
            float left = r.left - at[0], right = r.right - at[0], top = r.top - at[1], bottom = r.bottom - at[1];
            if (kbX + kbR + margin > left && kbX - kbR - margin < right
                    && kbY + kbR + margin > top && kbY - kbR - margin < bottom) {
                kbY = top - kbR - margin * 2;
            }
        }
    }

    @Override
    protected void onDraw(Canvas c) {
        if (keyboardShown() && (edit || !kbHome.hidden)) {
            // The keyboard button: a small key-cap with three rows of dots.
            float kbX = kbHome.x, kbY = kbHome.y, kbR = kbHome.r;
            ghost = edit && kbHome.hidden;
            halo(c, kbHome);
            fill.setColor(kbPressed ? Color.argb(a(120), 200, 160, 70) : Color.argb(a(55), 20, 22, 16));
            c.drawCircle(kbX, kbY, kbR, fill);
            ring.setColor(kbPressed ? Color.argb(a(220), 230, 190, 90) : Color.argb(a(110), 235, 228, 205));
            c.drawCircle(kbX, kbY, kbR, ring);
            fill.setColor(Color.argb(a(170), 235, 228, 205));
            float d = kbR * 0.26f, s = kbR * 0.09f;
            for (int row = -1; row <= 1; row++) {
                int n = row == 1 ? 1 : 3;
                for (int k = 0; k < n; k++) {
                    float px = kbX + (n == 1 ? 0 : (k - 1) * d), py = kbY + row * d * 0.85f;
                    if (row == 1) c.drawRect(kbX - d, py - s, kbX + d, py + s, fill);
                    else c.drawCircle(px, py, s * 1.1f, fill);
                }
            }
        }
        if (keyboardShown() && (edit || !cbHome.hidden)) {
            // The console button: ">_".
            ghost = edit && cbHome.hidden;
            halo(c, cbHome);
            fill.setColor(cbPressed ? Color.argb(a(120), 200, 160, 70) : Color.argb(a(55), 20, 22, 16));
            c.drawCircle(cbHome.x, cbHome.y, cbHome.r, fill);
            ring.setColor(cbPressed ? Color.argb(a(220), 230, 190, 90) : Color.argb(a(110), 235, 228, 205));
            c.drawCircle(cbHome.x, cbHome.y, cbHome.r, ring);
            label.setTextSize(cbHome.r * 0.8f);
            label.setAlpha(a(200));
            c.drawText(">_", cbHome.x, cbHome.y + label.getTextSize() * 0.35f, label);
        }
        ghost = false;
        if (!controlsShown()) return;
        for (Button b : buttons) {
            if (edit ? !inEditor(b) : !shown(b)) continue;
            ghost = edit && b.hidden;  // hidden: faded in the editor
            halo(c, b);
            // On (crouched, walking, leaning in Tap mode): lit, a little less than a press.
            boolean on = !edit && b.action >= 0 && b.action < 32 && (latched & (1 << b.action)) != 0;
            fill.setColor(b.pressed ? Color.argb(a(120), 200, 160, 70)
                    : on ? Color.argb(a(90), 200, 160, 70) : Color.argb(a(55), 20, 22, 16));
            c.drawCircle(b.x, b.y, b.r, fill);
            ring.setColor(b.pressed || on ? Color.argb(a(220), 230, 190, 90) : Color.argb(a(110), 235, 228, 205));
            c.drawCircle(b.x, b.y, b.r, ring);
            label.setAlpha(a(210));
            if (b.twoLines) {
                // "WEAPON 1", "LEAN ◀": the word small above, the number or sign large below.
                String text = b.slot >= 0 ? getContext().getString(b.label, b.slot + 1) : getContext().getString(b.label);
                int sp = text.lastIndexOf(' ');
                String word = sp > 0 ? text.substring(0, sp) : text, num = sp > 0 ? text.substring(sp + 1) : "";
                label.setTextSize(fit(word, b.r * 0.34f, b.r * 1.6f));
                c.drawText(word, b.x, b.y - b.r * 0.12f, label);
                label.setTextSize(b.r * 0.62f);
                c.drawText(num, b.x, b.y + b.r * 0.55f, label);
            } else {
                String text = getContext().getString(b.label);
                label.setTextSize(fit(text, Math.min(b.r * 0.42f, 13 * unit * Math.max(1f, b.scale)), b.r * 1.8f));
                c.drawText(text, b.x, b.y + label.getTextSize() * 0.35f, label);
            }
        }
        ghost = false;
        // The stick: where the thumb holds it, or a hint of it at rest (a fixed one, plainer).
        float r = stickHome.r;
        float cx = stickHeld ? stickX : stickHome.x, cy = stickHeld ? stickY : stickHome.y;
        if (edit && selected == stickHome) {
            ring.setColor(Color.argb(230, 230, 190, 90));
            ring.setStrokeWidth(4 * dp);
            c.drawCircle(cx, cy, r + 6 * dp, ring);
            ring.setStrokeWidth(2 * dp);
        }
        fill.setColor(Color.argb(a(stickHeld ? 50 : fixedStick ? 45 : 30), 20, 22, 16));
        c.drawCircle(cx, cy, r, fill);
        ring.setColor(Color.argb(a(stickHeld ? 120 : fixedStick ? 100 : 60), 235, 228, 205));
        c.drawCircle(cx, cy, r, ring);
        fill.setColor(Color.argb(a(stickHeld ? 150 : 60), 235, 228, 205));
        c.drawCircle(stickHeld ? knobX : cx, stickHeld ? knobY : cy, 24 * unit * stickHome.scale, fill);
    }
}
