package io.github.cricastrocoli.openmohaa;

import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Display;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.Toast;

import org.libsdl.app.R;
import org.libsdl.app.SDLActivity;

// The game itself: SDL's activity, given the launcher's settings as engine arguments. It runs
// in its own process (":game", see the manifest) so the launcher survives it: when the game
// quits, that process ends and the launcher is back.
public class GameActivity extends SDLActivity {
    public static final String EXTRA_ARGS = "args";
    public static final String EXTRA_WIDTH = "width";
    public static final String EXTRA_HEIGHT = "height";
    public static final String EXTRA_FPS = "fps";  // the frame rate cap; 0 = unlimited
    public static final String EXTRA_TOUCH = "touch";  // TouchControls.AUTO / ALWAYS / NEVER
    private TouchControls touch;
    private GyroAim gyro;
    public static final String EXTRA_GYRO = "gyro";  // GyroAim.SENSITIVITY index, 0 = off

    public static final String EXTRA_ASPECT = "aspect";  // 0 = the screen's own, 1 = 4:3
    public static final String EXTRA_SCANLINES = "scanlines";  // 0 = off, up to strong (ScanlineView)

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        requestRefreshRate();
        // Scanlines over the game's image, under the touch controls.
        int scanlines = getIntent().getIntExtra(EXTRA_SCANLINES, 0);
        if (scanlines > 0) {
            addContentView(new ScanlineView(this, scanlines), new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        }
        // Touch controls and menu taps, over the game (see TouchControls).
        touch = new TouchControls(this, getIntent().getIntExtra(EXTRA_TOUCH, TouchControls.AUTO));
        addContentView(touch,
                new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        gyro = new GyroAim(this, getIntent().getIntExtra(EXTRA_GYRO, 0));
        hideSystemBars();
    }

    // The extra C and Z buttons (on top on the Pocket Nova, at the back on the Pocket 6) aren't
    // in SDL's controller mapping and may not reach its joystick: passed to the game here.
    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        int k = e.getKeyCode();
        if ((k == KeyEvent.KEYCODE_BUTTON_C || k == KeyEvent.KEYCODE_BUTTON_Z) && e.getRepeatCount() == 0) {
            boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
            try {
                nativeExtraButton(k == KeyEvent.KEYCODE_BUTTON_C ? 0 : 1, down);
            } catch (UnsatisfiedLinkError ignored) {
            }
        }
        return super.dispatchKeyEvent(e);
    }

    private static native void nativeExtraButton(int which, boolean down);

    @Override
    protected void onPause() {
        super.onPause();
        if (gyro != null) gyro.stop();
    }

    // With the touch view in the window, Android brought the navigation bar back over the
    // bottom of the game (a black band on the Retroid Pocket 6): hide the bars explicitly, and
    // again whenever the game comes back to the front.
    @Override
    protected void onResume() {
        super.onResume();
        if (gyro != null) gyro.start();
        hideSystemBars();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemBars();
    }

    @SuppressWarnings("deprecation")
    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            android.view.WindowInsetsController c = getWindow().getInsetsController();
            if (c != null) {
                c.hide(android.view.WindowInsets.Type.systemBars());
                c.setSystemBarsBehavior(android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(android.view.View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | android.view.View.SYSTEM_UI_FLAG_FULLSCREEN | android.view.View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | android.view.View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | android.view.View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | android.view.View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        }
        // A lower render resolution: the GPU draws fewer pixels and the display scales them up.
        int w = getIntent().getIntExtra(EXTRA_WIDTH, 0), h = getIntent().getIntExtra(EXTRA_HEIGHT, 0);
        // 4:3, like the original game on a CRT: a 4:3 picture in the middle of a wider screen,
        // black at the sides (the game then renders 4:3 itself, menus and all).
        if (getIntent().getIntExtra(EXTRA_ASPECT, 0) == 1 && mSurface != null) {
            android.util.DisplayMetrics m = new android.util.DisplayMetrics();
            getWindowManager().getDefaultDisplay().getRealMetrics(m);
            int sw = Math.max(m.widthPixels, m.heightPixels), sh = Math.min(m.widthPixels, m.heightPixels);
            if (sw * 3 > sh * 4) {  // wider than 4:3
                // The render size the launcher gave the engine (4:3 already), else the screen's.
                int rh = h > 0 ? h : sh, rw = w > 0 ? w : (rh * 4 / 3) & ~1;
                mSurface.getHolder().setFixedSize(rw, rh);
                android.widget.RelativeLayout.LayoutParams lp =
                        new android.widget.RelativeLayout.LayoutParams(sh * 4 / 3, sh);
                lp.addRule(android.widget.RelativeLayout.CENTER_IN_PARENT);
                mSurface.setLayoutParams(lp);
                if (touch != null) touch.setGameArea((sw - sh * 4 / 3) / 2f, sh * 4 / 3);
                // Black bars, not the window's theme background.
                getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(android.graphics.Color.BLACK));
                if (mSurface.getParent() instanceof View) ((View) mSurface.getParent()).setBackgroundColor(android.graphics.Color.BLACK);
                return;
            }
        }
        if (w > 0 && h > 0 && mSurface != null) {
            mSurface.getHolder().setFixedSize(w, h);
            // The view must still fill the screen (SDL adds it wrapping its content, which with
            // a fixed size would shrink it to w x h in a corner); the buffer is scaled up to it.
            ViewGroup.LayoutParams lp = mSurface.getLayoutParams();
            if (lp != null) {
                lp.width = ViewGroup.LayoutParams.MATCH_PARENT;
                lp.height = ViewGroup.LayoutParams.MATCH_PARENT;
                mSurface.setLayoutParams(lp);
            }
        }
    }

    // Above 60 FPS, ask Android for the screen's fastest refresh rate at its current resolution:
    // many phones keep games at 60 Hz unless the app asks, and the extra frames would never
    // show. Up to 60 FPS, the system's own choice stands (it saves battery).
    private void requestRefreshRate() {
        int fps = getIntent().getIntExtra(EXTRA_FPS, 60);
        if (fps > 0 && fps <= 60) {
            WindowManager.LayoutParams none = getWindow().getAttributes();
            if (none.preferredDisplayModeId != 0) {  // it was higher until now (saveSetting)
                none.preferredDisplayModeId = 0;
                getWindow().setAttributes(none);
            }
            return;
        }
        Display display = getWindowManager().getDefaultDisplay();
        Display.Mode current = display.getMode(), best = current;
        for (Display.Mode m : display.getSupportedModes()) {
            Log.v("MOHAA", "display supports " + m.getModeId() + ": " + m.getPhysicalWidth() + "x"
                    + m.getPhysicalHeight() + " @ " + m.getRefreshRate() + " Hz"
                    + (Build.VERSION.SDK_INT >= 31 ? " alt " + java.util.Arrays.toString(m.getAlternativeRefreshRates()) : ""));
            if (m.getPhysicalWidth() == current.getPhysicalWidth()
                    && m.getPhysicalHeight() == current.getPhysicalHeight()
                    && m.getRefreshRate() > best.getRefreshRate()) {
                best = m;
            }
        }
        WindowManager.LayoutParams lp = getWindow().getAttributes();
        lp.preferredDisplayModeId = best.getModeId();
        getWindow().setAttributes(lp);
        Log.v("MOHAA", "display mode: " + best.getPhysicalWidth() + "x" + best.getPhysicalHeight()
                + " @ " + best.getRefreshRate() + " Hz (frame rate cap " + fps + ")");

        // The request loses to a limit the user set (a 60 Hz mode in the system settings or quick
        // settings, power saving): then say so, or the higher frame rate seems not to work.
        // Such a limit either hides the faster modes, leaving them only among the 60 Hz mode's
        // alternative rates (Samsung), or keeps them listed but unused (Retroid): both count.
        boolean faster = best.getRefreshRate() > 61f;
        if (!faster && Build.VERSION.SDK_INT >= 31) {
            for (float r : best.getAlternativeRefreshRates()) if (r > 61f) faster = true;
        }
        if (faster) {
            new Handler(Looper.getMainLooper()).postDelayed(() -> {
                if (isFinishing()) return;
                // The display mode in use, not the momentary rate: adaptive screens drop below
                // 60 Hz while nothing moves (a loading screen) even when 120 Hz is allowed.
                float now = getWindowManager().getDefaultDisplay().getMode().getRefreshRate();
                Log.v("MOHAA", "display mode now " + now + " Hz");
                if (now < 61f) Toast.makeText(this, R.string.refresh_capped, Toast.LENGTH_LONG).show();
            }, 4000);
        }
    }

    // A change in the game's settings menu (native/settings_menu.h), called on the game's
    // thread: kept in the launcher's settings, and applied where the engine can't by itself.
    public void saveSetting(String key, int index) {
        runOnUiThread(() -> {
            if (isFinishing()) return;
            new Prefs(this).saveFromGame(key, index);
            if ("frameRate".equals(key)) {
                getIntent().putExtra(EXTRA_FPS, Prefs.FRAME_RATES[index]);
                requestRefreshRate();
            } else if ("gyroMode".equals(key)) {
                if (gyro != null) gyro.stop();
                gyro = new GyroAim(this, index);
                gyro.start();
            }
        });
    }

    @Override
    protected String[] getArguments() {
        String[] a = getIntent().getStringArrayExtra(EXTRA_ARGS);
        if (a == null) a = new String[0];
        Log.v("MOHAA", "arguments: " + String.join(" ", a));
        return a;
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        // SDL can't start the game a second time in the same process: end it.
        System.exit(0);
    }
}
