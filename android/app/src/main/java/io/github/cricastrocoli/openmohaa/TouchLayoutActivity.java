package io.github.cricastrocoli.openmohaa;

import android.app.Activity;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.libsdl.app.R;

import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.util.List;

// The touch controls' layout editor: the controls as in a match, over a scene from the
// player's saves, to drag where they suit the player's hands, size one by one (pinch, or the
// − / + buttons) and make more or less visible. Save keeps it for the next match; Cancel or
// Back leaves the layout as it was.
public class TouchLayoutActivity extends Activity {
    private static final int GOLD = Color.rgb(201, 164, 92), INK = Color.rgb(236, 231, 214),
            INK_DIM = Color.rgb(170, 165, 148), PANEL = Color.argb(214, 24, 27, 22);  // the launcher's
    private static final float[] OPACITIES = {0.5f, 0.75f, 1f, 1.5f, 2f, 3f};

    private final Handler ui = new Handler(Looper.getMainLooper());
    private TouchControls controls;
    private TextView sizeLabel, opacityLabel, hint, hideButton, copyButton;
    private float density;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        density = getResources().getDisplayMetrics().density;
        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.BLACK);

        // A scene from the player's own game behind the controls (the newest save's picture,
        // else a briefing picture), so they can see what the buttons cover.
        ImageView back = new ImageView(this);
        back.setScaleType(ImageView.ScaleType.FIT_XY);
        back.setAlpha(0.8f);
        root.addView(back, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        new Thread(() -> {
            Bitmap b = null;
            List<File> shots = GameData.savePictures(this, new Prefs(this).game(), 1);
            if (!shots.isEmpty()) {
                try (InputStream in = new FileInputStream(shots.get(0))) {
                    b = Tga.decode(in);
                } catch (Exception ignored) {
                }
            }
            if (b == null) b = GameData.briefingPicture(this);
            Bitmap pic = b;
            if (pic != null) ui.post(() -> back.setImageBitmap(pic));
        }, "scene").start();

        controls = new TouchControls(this, TouchControls.ALWAYS, true);
        controls.setEditListener(this::update);
        root.addView(controls, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));

        // The panel: top left, clear of the buttons (right), the stick (bottom left), the row
        // at the top and the keyboard and console buttons (left edge).
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        int p = dp(12);
        panel.setPadding(p, dp(8), p, dp(8));
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(14));
        bg.setColor(PANEL);
        panel.setBackground(bg);

        // The title is the panel's handle: drag it to see what's under the panel.
        TextView title = text("✥  " + getString(R.string.layout_title), 17, INK, true);
        panel.addView(title);
        hint = text(getString(R.string.layout_hint), 12, INK_DIM, false);
        hint.setPadding(0, dp(2), 0, dp(8));
        hint.setMaxWidth(dp(250));
        panel.addView(hint);

        sizeLabel = text("", 14, INK, false);
        panel.addView(stepper(R.string.layout_size, sizeLabel, v -> {
            controls.scaleSelected(1 / 1.1f);
            update();
        }, v -> {
            controls.scaleSelected(1.1f);
            update();
        }));
        opacityLabel = text("", 14, INK, false);
        panel.addView(stepper(R.string.layout_opacity, opacityLabel, v -> stepOpacity(-1), v -> stepOpacity(1)));

        LinearLayout actions = new LinearLayout(this);
        actions.setOrientation(LinearLayout.HORIZONTAL);
        actions.setPadding(0, dp(8), 0, 0);
        // Hide or show the picked button (any but the stick).
        hideButton = button(getString(R.string.layout_hide), false, v -> {
            controls.toggleSelectedHidden();
            update();
        });
        // A second one of the picked button (fire on both sides, say).
        copyButton = button(getString(R.string.layout_duplicate), false, v -> {
            controls.duplicateSelected();
            update();
        });
        // The picked button's own row, above the panel's.
        LinearLayout picked = new LinearLayout(this);
        picked.setOrientation(LinearLayout.HORIZONTAL);
        picked.setPadding(0, dp(6), 0, 0);
        picked.addView(hideButton);
        picked.addView(copyButton);
        panel.addView(picked);
        actions.addView(button(getString(R.string.layout_reset), false, v -> {
            controls.resetLayout();
            controls.setOpacity(1f);
            update();
        }));
        actions.addView(button(getString(android.R.string.cancel), false, v -> finish()));
        actions.addView(button(getString(R.string.layout_save), true, v -> {
            Prefs prefs = new Prefs(this);
            prefs.setTouchLayout(controls.layout());
            prefs.setTouchOpacity(controls.opacity());
            finish();
        }));
        panel.addView(actions);

        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.START);
        // Right of the keyboard and console buttons, under the row at the top.
        lp.leftMargin = dp(66);
        lp.topMargin = dp(74);
        root.addView(panel, lp);
        title.setOnTouchListener(new View.OnTouchListener() {
            float startX, startY;
            int left, top;

            @Override
            public boolean onTouch(View v, android.view.MotionEvent e) {
                switch (e.getActionMasked()) {
                    case android.view.MotionEvent.ACTION_DOWN:
                        startX = e.getRawX();
                        startY = e.getRawY();
                        left = lp.leftMargin;
                        top = lp.topMargin;
                        return true;
                    case android.view.MotionEvent.ACTION_MOVE:
                        lp.leftMargin = Math.max(0, Math.min(root.getWidth() - panel.getWidth(),
                                left + Math.round(e.getRawX() - startX)));
                        lp.topMargin = Math.max(0, Math.min(root.getHeight() - panel.getHeight(),
                                top + Math.round(e.getRawY() - startY)));
                        panel.setLayoutParams(lp);
                        return true;
                }
                return true;
            }
        });

        setContentView(root);
        hideSystemBars();
        update();
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideSystemBars();
    }

    private void stepOpacity(int step) {
        int i = 0;
        float o = controls.opacity();
        for (int k = 0; k < OPACITIES.length; k++) if (Math.abs(OPACITIES[k] - o) < Math.abs(OPACITIES[i] - o)) i = k;
        i = Math.max(0, Math.min(OPACITIES.length - 1, i + step));
        controls.setOpacity(OPACITIES[i]);
        update();
    }

    private void update() {
        sizeLabel.setText(controls.hasSelection() ? getString(R.string.layout_size_value, Math.round(controls.selectedScale() * 100))
                : getString(R.string.layout_pick));
        opacityLabel.setText(Math.round(controls.opacity() * 100) + "%");
        hideButton.setText(controls.selectedIsCopy() ? R.string.layout_remove
                : controls.selectedHidden() ? R.string.layout_show : R.string.layout_hide);
        copyButton.setEnabled(controls.selectedCopyable());
        copyButton.setAlpha(controls.selectedCopyable() ? 1f : 0.4f);
        hideButton.setEnabled(controls.selectedHideable());
        hideButton.setAlpha(controls.selectedHideable() ? 1f : 0.4f);
    }

    private LinearLayout stepper(int label, TextView value, View.OnClickListener minus, View.OnClickListener plus) {
        LinearLayout r = new LinearLayout(this);
        r.setOrientation(LinearLayout.HORIZONTAL);
        r.setGravity(Gravity.CENTER_VERTICAL);
        r.setPadding(0, dp(3), 0, dp(3));
        TextView l = text(getString(label), 14, INK_DIM, false);
        r.addView(l, new LinearLayout.LayoutParams(dp(92), ViewGroup.LayoutParams.WRAP_CONTENT));
        r.addView(button("−", false, minus));
        value.setGravity(Gravity.CENTER);
        r.addView(value, new LinearLayout.LayoutParams(dp(110), ViewGroup.LayoutParams.WRAP_CONTENT));
        r.addView(button("+", false, plus));
        return r;
    }

    private TextView button(String s, boolean primary, View.OnClickListener click) {
        TextView b = text(s, 15, primary ? Color.rgb(30, 26, 18) : GOLD, true);
        b.setGravity(Gravity.CENTER);
        b.setPadding(dp(14), dp(7), dp(14), dp(7));
        b.setMinWidth(dp(40));
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(10));
        bg.setColor(primary ? GOLD : Color.argb(60, 214, 170, 82));
        b.setBackground(bg);
        b.setOnClickListener(click);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.rightMargin = dp(6);
        b.setLayoutParams(lp);
        return b;
    }

    private TextView text(String s, int sp, int colour, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        t.setTextColor(colour);
        if (bold) t.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        return t;
    }

    private int dp(float v) {
        return Math.round(v * density);
    }

    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController c = getWindow().getInsetsController();
            if (c != null) {
                c.hide(WindowInsets.Type.systemBars());
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }
}
