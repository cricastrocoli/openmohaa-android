package io.github.cricastrocoli.openmohaa;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.RenderEffect;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.format.Formatter;
import android.util.DisplayMetrics;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import org.libsdl.app.R;

// The launcher: game files (import), settings and controls before playing. Pages: home,
// settings, controls, files. Works with a controller (D-pad to move, A to select, B to go
// back, left/right to change a setting) and by touch.
public class LauncherActivity extends Activity {
    private static final int REQ_IMPORT = 1;
    private static final int REQ_MODS = 2;
    private static final int REQ_IMPORT_FILE = 3;
    private static final int REQ_SAVES = 4;
    private static final int REQ_EXPORT_SAVES = 5;
    private static final int REQ_STORAGE = 6;
    private static final int REQ_EXPORT_LAYOUT = 7;
    private static final int REQ_IMPORT_LAYOUT = 8;

    // Colours.
    private static final int INK = Color.rgb(236, 231, 214);         // text on dark
    private static final int INK_DIM = Color.rgb(170, 165, 148);
    private static final int GOLD = Color.rgb(201, 164, 92);
    private static final int CARD = Color.argb(214, 24, 27, 22);
    private static final int CARD_FOCUS = Color.rgb(242, 238, 226);
    private static final int TEXT_ON_FOCUS = Color.rgb(28, 30, 24);
    private static final int OK = Color.rgb(120, 200, 120);
    private static final int WARN = Color.rgb(230, 170, 80);

    // The project's links, shown in the footer.
    private static final String GITHUB_URL = "https://github.com/cricastrocoli/openmohaa-android";
    private static final String YOUTUBE_URL = "https://www.youtube.com/@cricas";
    private static final String SITE_URL = "https://cricas.net";

    private enum Page { HOME, SETTINGS, CONTROLS, FILES, MODS, BRIGHTNESS }

    private final Handler ui = new Handler(Looper.getMainLooper());
    private Prefs prefs;
    private FrameLayout pageHolder;
    private TextView statusText, statusDot;
    private FrameLayout updateSlot;
    private ImageView background;
    private LinearLayout hints;
    private Page page = Page.HOME;
    private int screenW, screenH;
    private float uiScale = 1f;  // see onCreate
    private View defaultFocus;  // the page's first tile, for the first key press

    // Controls page: the action waiting for a button (-1: none) and its row's value view.
    private int capturing = -1;
    private TextView captureView;
    // Files page, while importing.
    private boolean importing;
    // Sent to Android's settings for the storage permission, to move the files on return.
    private boolean askedShared;
    private boolean lostShared;  // the notice that the permission is gone was shown
    private boolean lostCard;    // the notice that the memory card is missing was shown
    private boolean wasCardGone;
    private long sharedMoveSize = -1;  // the files' size, measured before the permission screen
    private TextView importText;
    private ProgressBar importBar;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        android.content.IntentFilter installFilter = new android.content.IntentFilter(ACTION_INSTALL_STATUS);
        if (Build.VERSION.SDK_INT >= 33) registerReceiver(installStatus, installFilter, RECEIVER_NOT_EXPORTED);
        else registerReceiver(installStatus, installFilter);
        prefs = new Prefs(this);
        DisplayMetrics m = new DisplayMetrics();
        getWindowManager().getDefaultDisplay().getRealMetrics(m);
        screenW = Math.max(m.widthPixels, m.heightPixels);
        screenH = Math.min(m.widthPixels, m.heightPixels);
        // The launcher is laid out for a handheld's screen, about 450 dp tall and 820 dp wide
        // (the Retroid Pocket 6). Shorter ones, such as a phone held sideways (a Galaxy S23 is
        // 360 dp), and narrower ones, such as a 4:3 Retroid Pocket Nova (640 dp), get the whole
        // interface scaled down to fit, rather than cut off at the bottom or the right.
        // The aspect option starts at what the screen is: "All in 4:3" on a 4:3 screen (like
        // the Retroid Pocket Nova), widescreen on wider ones. The player's choice then stays.
        if (!prefs.hasAspect() && screenW * 3 <= screenH * 4 + screenH / 10) prefs.setAspect(2);
        // Graphics start at High on a fresh install; someone who already played (the game's
        // own config exists) stays on Custom, so the settings made in the game's menus stay.
        if (!prefs.hasGraphics()) {
            boolean played = new java.io.File(GameData.modsDir(this, 0), "configs/omconfig.cfg").exists();
            prefs.setGraphics(played ? 0 : 3);
        }
        uiScale = Math.max(0.7f, Math.min(1f, Math.min(screenH / m.density / 450f, screenW / m.density / 820f)));

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.rgb(14, 16, 12));
        background = new ImageView(this);
        background.setScaleType(ImageView.ScaleType.CENTER_CROP);
        background.setAlpha(0f);
        root.addView(background, match());
        View shade = new View(this);
        shade.setBackground(new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,
                new int[]{Color.argb(235, 10, 12, 9), Color.argb(150, 10, 12, 9), Color.argb(200, 10, 12, 9)}));
        root.addView(shade, match());

        LinearLayout column = new LinearLayout(this);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setPadding(dp(32), dp(22), dp(32), dp(16));
        root.addView(column, match());

        // Header: the medal and the name; the game files' status on the right.
        LinearLayout header = row();
        ImageView medal = new ImageView(this);
        medal.setImageResource(R.drawable.medal);
        header.addView(medal, new LinearLayout.LayoutParams(dp(40), dp(40)));
        TextView name = text("OpenMoHAA", 24, INK, true);
        name.setPadding(dp(12), 0, 0, 0);
        header.addView(name);
        TextView nameSub = text("ANDROID", 13, GOLD, true);
        nameSub.setPadding(dp(10), dp(6), 0, 0);
        nameSub.setLetterSpacing(0.2f);
        header.addView(nameSub);
        header.addView(new View(this), new LinearLayout.LayoutParams(0, 1, 1));
        // A newer version on GitHub (see UpdateCheck): a link to its page, before the status.
        updateSlot = new FrameLayout(this);
        updateSlot.setPadding(0, 0, dp(14), 0);
        header.addView(updateSlot);
        showUpdate();
        statusDot = text("●", 12, OK, false);
        header.addView(statusDot);
        statusText = text("", 14, INK_DIM, false);
        statusText.setPadding(dp(8), 0, 0, 0);
        header.addView(statusText);
        column.addView(header);

        pageHolder = new FrameLayout(this);
        // Pages stay inside their area (lists scroll under nothing); the padding gives a focused
        // tile's slight enlargement room to show.
        pageHolder.setPadding(dp(8), dp(6), dp(8), dp(6));
        column.setClipChildren(false);
        column.setClipToPadding(false);
        column.addView(pageHolder, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));

        // Footer: controller hints and version.
        LinearLayout footer = row();
        hints = row();
        footer.addView(hints);
        // The credit takes the room left between the hints and the links, right-aligned, and
        // is the one shortened when a narrow screen has too little (so the version shows).
        TextView madeBy = text("", 13, INK_DIM, false);
        madeBy.setText(getText(R.string.made_by));
        madeBy.setPadding(0, 0, dp(10), 0);
        madeBy.setGravity(Gravity.END | Gravity.CENTER_VERTICAL);
        madeBy.setSingleLine(true);
        madeBy.setEllipsize(android.text.TextUtils.TruncateAt.END);
        footer.addView(madeBy, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        // Where the whole credit doesn't fit (a 4:3 screen), it says just "by cricastrocoli",
        // then only the name, then nothing: never a cut word.
        madeBy.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
            CharSequence small = getText(R.string.made_by_short);
            CharSequence nameOnly = small.subSequence(small.toString().lastIndexOf(' ') + 1, small.length());
            int room = madeBy.getWidth() - madeBy.getPaddingLeft() - madeBy.getPaddingRight();
            CharSequence want = "";
            for (CharSequence s : new CharSequence[]{getText(R.string.made_by), small, nameOnly}) {
                if (android.text.Layout.getDesiredWidth(s, madeBy.getPaint()) <= room) { want = s; break; }
            }
            CharSequence fits = want;
            if (!madeBy.getText().toString().equals(fits.toString())) madeBy.post(() -> madeBy.setText(fits));
        });
        footer.addView(link(R.drawable.ic_github, true, getString(R.string.link_github), GITHUB_URL));
        footer.addView(link(R.drawable.ic_youtube, false, getString(R.string.link_youtube), YOUTUBE_URL));
        footer.addView(link(R.drawable.ic_site, true, getString(R.string.link_site), SITE_URL));
        TextView ver = text("v" + version(), 12, INK_DIM, false);
        ver.setPadding(dp(6), 0, 0, 0);
        footer.addView(ver);
        column.addView(footer);

        setContentView(root);
        hideSystemBars();
        showPage(Page.HOME);
        loadBackground();
    }

    @Override
    protected void onStart() {
        super.onStart();
        ((android.hardware.input.InputManager) getSystemService(INPUT_SERVICE)).registerInputDeviceListener(devices, ui);
        android.content.IntentFilter f = new android.content.IntentFilter();
        f.addAction(Intent.ACTION_MEDIA_MOUNTED);
        f.addAction(Intent.ACTION_MEDIA_UNMOUNTED);
        f.addAction(Intent.ACTION_MEDIA_REMOVED);
        f.addAction(Intent.ACTION_MEDIA_EJECT);
        f.addDataScheme("file");
        registerReceiver(cards, f);
    }

    // A memory card going in or out while the launcher is open: the pages follow (the card
    // with the files back: the notice goes and Play comes back, without a tap).
    private final android.content.BroadcastReceiver cards = new android.content.BroadcastReceiver() {
        @Override
        public void onReceive(android.content.Context c, Intent i) {
            ui.postDelayed(() -> {
                if (isFinishing() || importing) return;
                boolean gone = cardGone();
                if (gone == wasCardGone) return;
                wasCardGone = gone;
                if (!gone) {
                    lostCard = false;
                    if (cardDialog != null && cardDialog.isShowing()) cardDialog.dismiss();
                }
                refreshStatus();
                if (page == Page.HOME || page == Page.FILES) showPage(page);
            }, 500);  // the card's folder can lag the broadcast a little
        }
    };

    @Override
    protected void onStop() {
        ((android.hardware.input.InputManager) getSystemService(INPUT_SERVICE)).unregisterInputDeviceListener(devices);
        unregisterReceiver(cards);
        super.onStop();
    }

    @Override
    protected void onDestroy() {
        unregisterReceiver(installStatus);
        super.onDestroy();
    }

    @Override
    protected void onResume() {
        super.onResume();
        prefs = new Prefs(this);  // what the game's settings menu changed
        hideSystemBars();
        if (!importing) refreshStatus();
        if (askedShared) {
            askedShared = false;
            if (GameData.sharedAllowed(this)) moveFiles(GameData.LOC_SHARED, sharedMoveSize);
            else if (page == Page.FILES && importText != null) importText.setText(R.string.location_denied);
        } else if (prefs.location() == GameData.LOC_SHARED && !GameData.sharedAllowed(this) && !lostShared && !importing) {
            lostShared = true;
            sharedPermissionLost();
        } else if (cardGone() && !lostCard && !importing) {
            lostCard = true;
            cardMissing();
        }
        // The card came back (or went) while the app was away: the home page follows.
        boolean gone = cardGone();
        if (gone != wasCardGone && page == Page.HOME && !importing) showPage(Page.HOME);
        wasCardGone = gone;
        // Back from Android's confirmation without the update (cancelled; it doesn't always
        // say so): the notice offers it again.
        if (updating && confirmShown) {
            updating = false;
            confirmShown = false;
            showUpdate();
        }
        // At most once a day; when a newer version turns up, the home page shows it.
        UpdateCheck.checkIfDue(this, () -> ui.post(() -> { if (!isFinishing()) showUpdate(); }));
    }

    // ---- Pages -----------------------------------------------------------------------------

    private void showPage(Page p) {
        page = p;
        capturing = -1;
        defaultFocus = null;
        pageHolder.removeAllViews();
        backArrow = null;
        View v;
        switch (p) {
            case SETTINGS: v = settingsPage(); break;
            case CONTROLS: v = controlsPage(); break;
            case FILES: v = filesPage(); break;
            case MODS: v = modsPage(); break;
            case BRIGHTNESS: v = brightnessPage(); break;
            default: v = homePage(); break;
        }
        pageHolder.addView(v, match());
        // Focus the page's first tile once it is laid out (asking earlier can be ignored).
        View first = defaultFocus;
        if (first != null) pageHolder.post(() -> {
            View f = getCurrentFocus();
            if (f == null || !isDescendant(pageHolder, f)) first.requestFocus();
        });
        refreshStatus();
        setHints(p);
    }

    private void refreshStatus() {
        boolean ready = GameData.installed(this)[0];
        statusDot.setTextColor(ready ? OK : WARN);
        statusText.setText(ready ? R.string.status_ready : cardGone() ? R.string.status_card_missing : R.string.status_missing);
    }

    // The files are on a memory card that isn't in: the game isn't gone, and importing it again
    // (into the app's folder) would only leave a second copy behind when the card comes back.
    private boolean cardGone() {
        return prefs.location() == GameData.LOC_CARD && GameData.cardRoot(this) == null;
    }

    private View homePage() {
        boolean[] have = GameData.installed(this);
        boolean ready = have[0];
        if (ready && !have[prefs.game()]) prefs.setGame(0);

        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        // A 4:3 screen (the Retroid Pocket Nova) has height to spare once the interface is
        // scaled to its width: the page starts near the header and the cards grow taller,
        // rather than the whole page floating in the middle with gaps above and below.
        boolean tall = screenW < screenH * 1.6f;
        float grow = tall ? 1.45f : 1f;
        page.setGravity(tall ? Gravity.TOP : Gravity.CENTER_VERTICAL);
        if (tall) page.setPadding(0, dp(14), 0, 0);

        boolean noCard = !ready && cardGone();
        page.addView(text(getString(ready ? R.string.home_ready : noCard ? R.string.home_card_missing
                : R.string.home_missing), 34, INK, true));
        TextView sub = text(ready ? summary() : getString(noCard ? R.string.home_card_missing_sub
                : R.string.home_missing_sub), 15, INK_DIM, false);
        sub.setPadding(0, dp(4), 0, ready ? dp(10) : dp(22));
        page.addView(sub);
        if (ready) {
            View campaigns = campaignRow(have);
            LinearLayout.LayoutParams cp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT);
            cp.bottomMargin = dp(18);
            page.addView(campaigns, cp);
        }

        LinearLayout grid = row();
        grid.setGravity(Gravity.TOP);
        grid.setClipChildren(false);
        page.setClipChildren(false);
        // The big card: play, or import when the files are missing.
        View main = noCard
                ? card(getString(R.string.card_missing_card), getString(R.string.card_missing_card_sub), "▣", true, v -> {
                    if (GameData.installed(this)[0]) showPage(Page.HOME); else cardMissing();
                })
                : card(getString(ready ? R.string.play : R.string.import_files),
                ready ? getString(R.string.play_sub, gameName(prefs.game())) : getString(R.string.import_sub),
                ready ? "▶" : "⤓", true, v -> {
                    if (GameData.installed(this)[0]) play(); else showPage(Page.FILES);
                });
        grid.addView(main, weighted(dp(Math.round(210 * grow)), 1.05f, 0, dp(14)));

        LinearLayout right = new LinearLayout(this);
        right.setOrientation(LinearLayout.VERTICAL);
        right.setClipChildren(false);
        LinearLayout top = row(), bottom = row();
        top.setClipChildren(false);
        bottom.setClipChildren(false);
        top.addView(card(getString(R.string.settings), getString(R.string.settings_sub), "⚙", false,
                v -> showPage(Page.SETTINGS)), weighted(dp(Math.round(98 * grow)), 1, 0, dp(14)));
        top.addView(card(getString(R.string.controls), getString(R.string.controls_sub), "✥", false,
                v -> showPage(Page.CONTROLS)), weighted(dp(Math.round(98 * grow)), 1, 0, 0));
        bottom.addView(card(getString(R.string.files), getString(R.string.files_sub), "▤", false,
                v -> showPage(Page.FILES)), weighted(dp(Math.round(98 * grow)), 1, 0, dp(14)));
        bottom.addView(card(getString(R.string.mods), getString(R.string.mods_sub), "✚", false,
                v -> showPage(Page.MODS)), weighted(dp(Math.round(98 * grow)), 1, 0, 0));
        right.addView(top);
        LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        bp.topMargin = dp(14);
        right.addView(bottom, bp);
        grid.addView(right, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 2));
        page.addView(grid);
        defaultFocus = main;
        main.requestFocus();
        return page;
    }

    private String summary() {
        int[] r = prefs.shownSize(screenW, screenH);
        String res = Prefs.RESOLUTIONS[prefs.resolution()] == 0 ? getString(R.string.res_native, r[0], r[1])
                : getString(R.string.res_size, r[0], r[1]);
        int f = Prefs.FRAME_RATES[prefs.frameRate()];
        String fps = f == 0 ? getString(R.string.fps_unlimited) : getString(R.string.fps_value, f);
        return getString(R.string.summary_short, res, fps);
    }

    // The campaign Play starts, chosen on the home page: a chip for each game, the chosen one
    // lit; a game that isn't installed is dimmed and can't be chosen. LB / RB change it too.
    private View campaignRow(boolean[] have) {
        LinearLayout r = row();
        r.setClipChildren(false);
        TextView label = text(getString(R.string.campaign), 14, INK_DIM, false);
        label.setPadding(0, 0, dp(12), 0);
        r.addView(label);
        for (int g = 0; g < 3; g++) {
            boolean on = g == prefs.game();
            String name = gameName(g);
            TextView chip = text(have[g] ? name : getString(R.string.campaign_missing, name), 14,
                    !have[g] ? Color.rgb(108, 106, 96) : on ? TEXT_ON_FOCUS : INK, on);
            chip.setPadding(dp(14), dp(5), dp(14), dp(5));
            chip.setContentDescription("campaign" + g);
            GradientDrawable bg = new GradientDrawable();
            bg.setCornerRadius(dp(40));
            bg.setColor(on ? CARD_FOCUS : CARD);
            if (on) bg.setStroke(dp(2), GOLD);
            chip.setBackground(bg);
            if (have[g]) {
                int game = g;
                chip.setFocusable(true);
                chip.setClickable(true);
                if (Build.VERSION.SDK_INT >= 26) chip.setDefaultFocusHighlightEnabled(false);
                chip.setOnClickListener(v -> selectGame(game, "campaign" + game));
                chip.setOnFocusChangeListener((v, has) -> {
                    bg.setStroke(has ? dp(3) : on ? dp(2) : 0, has && on ? Color.rgb(140, 100, 30) : GOLD);
                    v.animate().scaleX(has ? 1.06f : 1f).scaleY(has ? 1.06f : 1f).setDuration(120);
                });
            }
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT);
            lp.rightMargin = dp(8);
            r.addView(chip, lp);
        }
        return r;
    }

    // Picks the campaign and redraws the home page, keeping the focus where it was.
    private void selectGame(int g, String focusDesc) {
        prefs.setGame(g);
        showPage(Page.HOME);
        if (focusDesc != null) {
            View v = findCard(pageHolder, focusDesc);
            if (v != null) v.requestFocus();
        }
    }

    // LB / RB on the home page: the previous / next installed campaign.
    private void stepGame(int step) {
        boolean[] h = GameData.installed(this);
        if (!h[0]) return;
        int g = prefs.game();
        for (int i = 1; i <= 3; i++) {
            int n = ((g + step * i) % 3 + 3) % 3;
            if (h[n]) { g = n; break; }
        }
        if (g == prefs.game()) return;
        View f = getCurrentFocus();
        CharSequence d = f != null ? f.getContentDescription() : null;
        if (d != null && d.toString().startsWith("campaign")) d = "campaign" + g;
        selectGame(g, d != null ? d.toString() : null);
    }

    private String gameName(int g) {
        return getString(g == 1 ? R.string.game_sh : g == 2 ? R.string.game_bt : R.string.game_aa);
    }

    // ---- Settings --------------------------------------------------------------------------

    private interface Choice {
        String label();
        void change(int step);
    }

    private View settingsPage() {
        LinearLayout list = pageColumn(R.string.settings);
        // Which game Play starts: Allied Assault, or an installed expansion.
        View first = option(list, R.string.game, R.string.setting_game_desc, new Choice() {
            public String label() { return gameName(prefs.game()); }
            public void change(int step) {
                boolean[] h = GameData.installed(LauncherActivity.this);
                int g = prefs.game();
                for (int i = 1; i <= 3; i++) {
                    int n = ((g + step * i) % 3 + 3) % 3;
                    if (h[n]) { g = n; break; }
                }
                prefs.setGame(g);
            }
        });
        section(list, R.string.section_video);
        option(list, R.string.setting_resolution, R.string.setting_resolution_desc, new Choice() {
            public String label() {
                // The size the game will render at (the aspect option may narrow it to 4:3).
                int[] r = prefs.shownSize(screenW, screenH);
                return Prefs.RESOLUTIONS[prefs.resolution()] == 0 ? getString(R.string.res_native, r[0], r[1])
                        : getString(R.string.res_size, r[0], r[1]);
            }
            public void change(int s) { prefs.setResolution(wrap(prefs.resolution() + s, Prefs.RESOLUTIONS.length)); }
        });
        option(list, R.string.setting_aspect, R.string.setting_aspect_desc, new Choice() {
            final int[] names = {R.string.aspect_wide, R.string.aspect_menus43, R.string.aspect_43};
            public String label() { return getString(names[prefs.aspect()]); }
            public void change(int s) { prefs.setAspect(wrap(prefs.aspect() + s, names.length)); }
        });
        option(list, R.string.setting_graphics, R.string.setting_graphics_desc, new Choice() {
            final int[] names = {R.string.graphics_custom, R.string.graphics_low, R.string.graphics_medium,
                    R.string.graphics_high, R.string.graphics_ultra};
            public String label() { return getString(names[prefs.graphics()]); }
            public void change(int s) { prefs.setGraphics(wrap(prefs.graphics() + s, names.length)); }
        });
        option(list, R.string.setting_detail_distance, R.string.setting_detail_distance_desc, new Choice() {
            final int[] names = {R.string.detail_original, R.string.detail_far, R.string.detail_farthest};
            public String label() { return getString(names[prefs.detailDistance()]); }
            public void change(int s) { prefs.setDetailDistance(wrap(prefs.detailDistance() + s, names.length)); }
        });
        // Brightness: ◀ ▶ change it here; selecting it opens its page, with a preview.
        View bright = option(list, R.string.setting_brightness, R.string.setting_brightness_desc, new Choice() {
            public String label() { return Prefs.BRIGHTNESS[prefs.brightness()] + "%"; }
            public void change(int s) {
                prefs.setBrightness(Math.max(0, Math.min(Prefs.BRIGHTNESS.length - 1, prefs.brightness() + s)));
            }
        });
        bright.setContentDescription(getString(R.string.setting_brightness));
        bright.setOnClickListener(v -> showPage(Page.BRIGHTNESS));
        option(list, R.string.setting_fps, R.string.setting_fps_desc, new Choice() {
            public String label() {
                int f = Prefs.FRAME_RATES[prefs.frameRate()];
                return f == 0 ? getString(R.string.fps_unlimited) : getString(R.string.fps_value, f);
            }
            public void change(int s) { prefs.setFrameRate(wrap(prefs.frameRate() + s, Prefs.FRAME_RATES.length)); }
        });
        option(list, R.string.setting_hud, R.string.setting_hud_desc, new Choice() {
            public String label() { return Prefs.HUD_SIZES[prefs.hudSize()] + "%"; }
            public void change(int s) { prefs.setHudSize(wrap(prefs.hudSize() + s, Prefs.HUD_SIZES.length)); }
        });
        option(list, R.string.setting_scanlines, R.string.setting_scanlines_desc, new Choice() {
            final int[] names = {R.string.off, R.string.scanlines_light, R.string.scanlines_medium, R.string.scanlines_strong};
            public String label() { return getString(names[prefs.scanlines()]); }
            public void change(int s) { prefs.setScanlines(wrap(prefs.scanlines() + s, names.length)); }
        });
        section(list, R.string.section_gameplay);
        option(list, R.string.setting_aimassist, R.string.setting_aimassist_desc, new Choice() {
            public String label() { return getString(prefs.aimAssist() ? R.string.on : R.string.off); }
            public void change(int s) { prefs.setAimAssist(!prefs.aimAssist()); }
        });
        option(list, R.string.setting_aim, R.string.setting_aim_desc, new Choice() {
            public String label() { return Prefs.AIM_SPEEDS[prefs.aimSpeed()] + "%"; }
            public void change(int s) { prefs.setAimSpeed(Math.max(0, Math.min(Prefs.AIM_SPEEDS.length - 1, prefs.aimSpeed() + s))); }
        });
        if (GyroAim.available(this)) {
            option(list, R.string.setting_gyro, R.string.setting_gyro_desc, new Choice() {
                final int[] names = {R.string.gyro_auto, R.string.off, R.string.gyro_low, R.string.gyro_medium,
                        R.string.gyro_high};
                public String label() { return getString(names[prefs.gyro()]); }
                public void change(int s) { prefs.setGyro(wrap(prefs.gyro() + s, names.length)); }
            });
            option(list, R.string.setting_gyro_hold, R.string.setting_gyro_hold_desc, new Choice() {
                public String label() {
                    int h = prefs.gyroHold();
                    return h == 0 ? getString(R.string.gyro_always) : getString(R.string.gyro_holding, buttonLabel(Prefs.GYRO_HOLD[h]));
                }
                public void change(int s) { prefs.setGyroHold(wrap(prefs.gyroHold() + s, Prefs.GYRO_HOLD.length)); }
            });
        }
        option(list, R.string.setting_invert, 0, new Choice() {
            public String label() { return getString(prefs.invertAim() ? R.string.on : R.string.off); }
            public void change(int s) { prefs.setInvertAim(!prefs.invertAim()); }
        });
        option(list, R.string.setting_garand, R.string.setting_garand_desc, new Choice() {
            public String label() { return getString(prefs.garandReload() ? R.string.on : R.string.off); }
            public void change(int s) { prefs.setGarandReload(!prefs.garandReload()); }
        });
        defaultFocus = first;
        first.requestFocus();
        return scroll(list);
    }

    // A titled group of options on a settings page.
    private void section(LinearLayout list, int title) {
        TextView t = text(getString(title).toUpperCase(java.util.Locale.ROOT), 14, GOLD, true);
        t.setLetterSpacing(0.15f);
        t.setPadding(dp(6), dp(18), 0, dp(4));
        list.addView(t);
    }

    private View option(LinearLayout list, int label, int desc, Choice c) {
        LinearLayout r = row();
        r.setPadding(dp(18), dp(12), dp(18), dp(12));
        LinearLayout texts = new LinearLayout(this);
        texts.setOrientation(LinearLayout.VERTICAL);
        TextView l = text(getString(label), 17, INK, true);
        texts.addView(l);
        TextView d = desc != 0 ? text(getString(desc), 13, INK_DIM, false) : null;
        if (d != null) texts.addView(d);
        r.addView(texts, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        TextView value = text("◀  " + c.label() + "  ▶", 17, GOLD, true);
        r.addView(value);
        // A tap: on the value's left half (◀) goes back, anywhere else forward. (Touch had no
        // way back: the aim speed, which doesn't wrap around, stuck at its top value.)
        float[] tapX = {-1};
        r.setOnTouchListener((v, e) -> {
            if (e.getActionMasked() == MotionEvent.ACTION_UP) tapX[0] = e.getX();
            return false;
        });
        focusable(r, new TextView[]{l, d, value}, v -> {
            boolean back = tapX[0] >= 0 && tapX[0] < value.getLeft() + value.getWidth() / 2f;
            tapX[0] = -1;
            c.change(back ? -1 : 1);
            value.setText("◀  " + c.label() + "  ▶");
        });
        r.setOnKeyListener((v, code, e) -> {
            if (e.getAction() != KeyEvent.ACTION_DOWN) return false;
            int step = code == KeyEvent.KEYCODE_DPAD_LEFT ? -1 : code == KeyEvent.KEYCODE_DPAD_RIGHT ? 1 : 0;
            if (step == 0) return false;
            c.change(step);
            value.setText("◀  " + c.label() + "  ▶");
            return true;
        });
        list.addView(r, listItem());
        return r;
    }

    // ---- Brightness ------------------------------------------------------------------------

    // A preview of the game's brightness: a scene from the player's own saved games (the game
    // keeps a picture with each save), darkest first, brightened the way the engine does it.
    private static final class Shot {
        final Bitmap picture;   // already in the screen's shape
        final boolean save;     // a save's picture or a briefing (a file: no gamma in it)
        final float gamma;      // the gamma the picture was taken with
        Shot(Bitmap picture, boolean save, float gamma) { this.picture = picture; this.save = save; this.gamma = gamma; }
    }

    private final java.util.List<Shot> shots = new java.util.ArrayList<>();
    private int shot;
    private ImageView shotView;
    private TextView shotCaption;
    private Bitmap shotOut;

    private View brightnessPage() {
        LinearLayout list = pageColumn(R.string.setting_brightness);
        shots.clear();
        shot = 0;
        shotOut = null;

        // The picture: a tap shows the next one.
        shotView = new ImageView(this);
        shotView.setScaleType(ImageView.ScaleType.FIT_CENTER);
        shotView.setOnClickListener(v -> stepShot(1));
        LinearLayout.LayoutParams plp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1);
        plp.leftMargin = dp(20);
        plp.rightMargin = dp(24);
        list.addView(shotView, plp);
        shotCaption = text("", 13, INK_DIM, false);
        shotCaption.setGravity(Gravity.CENTER);
        shotCaption.setPadding(0, dp(6), 0, dp(8));
        list.addView(shotCaption);

        // The slider: dragged by touch, or ◀ ▶ while its row has the focus.
        LinearLayout r = row();
        r.setPadding(dp(18), dp(10), dp(18), dp(10));
        LinearLayout texts = new LinearLayout(this);
        texts.setOrientation(LinearLayout.VERTICAL);
        TextView l = text(getString(R.string.setting_brightness), 17, INK, true);
        texts.addView(l);
        TextView d = text(getString(R.string.brightness_desc), 13, INK_DIM, false);
        texts.addView(d);
        r.addView(texts, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        android.widget.SeekBar bar = new android.widget.SeekBar(this);
        bar.setMax(Prefs.BRIGHTNESS.length - 1);
        bar.setProgress(prefs.brightness());
        bar.setFocusable(false);  // the row takes the focus and the D-pad
        android.content.res.ColorStateList gold = android.content.res.ColorStateList.valueOf(GOLD);
        bar.setProgressTintList(gold);
        bar.setThumbTintList(gold);
        r.addView(bar, new LinearLayout.LayoutParams(0, dp(48), 1));
        TextView value = text(Prefs.BRIGHTNESS[prefs.brightness()] + "%", 17, GOLD, true);
        value.setMinWidth(dp(64));
        value.setGravity(Gravity.END | Gravity.CENTER_VERTICAL);
        r.addView(value);
        bar.setOnSeekBarChangeListener(new android.widget.SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(android.widget.SeekBar b, int p, boolean user) {
                prefs.setBrightness(p);
                value.setText(Prefs.BRIGHTNESS[p] + "%");
                renderShot();
            }
            public void onStartTrackingTouch(android.widget.SeekBar b) {}
            public void onStopTrackingTouch(android.widget.SeekBar b) {}
        });
        focusable(r, new TextView[]{l, d, value}, v -> {});
        r.setOnKeyListener((v, code, e) -> {
            if (e.getAction() != KeyEvent.ACTION_DOWN) return false;
            int step = code == KeyEvent.KEYCODE_DPAD_LEFT ? -1 : code == KeyEvent.KEYCODE_DPAD_RIGHT ? 1 : 0;
            if (step == 0) return false;
            bar.setProgress(Math.max(0, Math.min(bar.getMax(), bar.getProgress() + step)));
            return true;
        });
        list.addView(r, listItem());
        defaultFocus = r;

        loadShots();
        return list;
    }

    private void loadShots() {
        int w = 640, h = Math.max(1, Math.round(640f * screenH / Math.max(1, screenW)));
        int game = prefs.game();
        new Thread(() -> {
            // The darkest scenes first: they show the difference best. Near-black ones (a fade)
            // go last.
            java.util.List<Object[]> found = new java.util.ArrayList<>();
            for (java.io.File f : GameData.savePictures(this, game, 60)) {
                try (java.io.InputStream in = new java.io.FileInputStream(f)) {
                    Bitmap b = Tga.decode(in);
                    float lum = meanLuminance(b);
                    // The picture squeezes the whole screen into a square: back to its shape.
                    found.add(new Object[]{Bitmap.createScaledBitmap(b, w, h, true), lum < 8 ? 999f : lum,
                            prefs.gammaAt(f.lastModified())});
                } catch (java.io.IOException | RuntimeException ignored) {
                }
            }
            java.util.Collections.sort(found, (a, b) -> Float.compare((Float) a[1], (Float) b[1]));
            java.util.List<Shot> list = new java.util.ArrayList<>();
            for (Object[] o : found) list.add(new Shot((Bitmap) o[0], true, (Float) o[2]));
            if (list.isEmpty()) {
                Bitmap b = GameData.briefingPicture(this);
                if (b != null) list.add(new Shot(b, false, 1f));
            }
            ui.post(() -> {
                if (page != Page.BRIGHTNESS || isFinishing()) return;
                shots.clear();
                shots.addAll(list);
                shot = 0;
                showShot();
            });
        }, "shots").start();
    }

    private static float meanLuminance(Bitmap b) {
        int w = b.getWidth(), h = b.getHeight();
        int[] px = new int[w * h];
        b.getPixels(px, 0, w, 0, 0, w, h);
        long sum = 0;
        for (int c : px) sum += (((c >> 16) & 255) * 299 + ((c >> 8) & 255) * 587 + (c & 255) * 114) / 1000;
        return sum / (float) px.length;
    }

    private void stepShot(int step) {
        if (shots.size() < 2) return;
        shot = ((shot + step) % shots.size() + shots.size()) % shots.size();
        showShot();
    }

    private void showShot() {
        if (shotView == null) return;
        if (shots.isEmpty()) {
            shotCaption.setText(R.string.brightness_none);
            return;
        }
        Shot s = shots.get(shot);
        shotOut = Bitmap.createBitmap(s.picture.getWidth(), s.picture.getHeight(), Bitmap.Config.ARGB_8888);
        shotView.setImageBitmap(shotOut);
        shotCaption.setText(s.save ? getString(R.string.brightness_picture, shot + 1, shots.size())
                : getString(R.string.brightness_no_saves));
        renderShot();
    }

    // The engine (without hardware gamma) maps each colour value i to 255 * (i/255)^(1/gamma)
    // as textures load. A save's picture already went through the gamma of its run, so undoing
    // that and applying the new one is one power: (c/255)^(old/new). (Approximate in the
    // darkest parts: brightening the picture can't bring back what 8 bits lost.)
    private void renderShot() {
        if (shots.isEmpty() || shotOut == null) return;
        Shot s = shots.get(shot);
        float e = s.gamma / prefs.gamma();
        int[] lut = new int[256];
        for (int i = 0; i < 256; i++) lut[i] = Math.min(255, Math.round(255 * (float) Math.pow(i / 255f, e)));
        int w = s.picture.getWidth(), h = s.picture.getHeight();
        int[] px = new int[w * h];
        s.picture.getPixels(px, 0, w, 0, 0, w, h);
        for (int i = 0; i < px.length; i++) {
            int c = px[i];
            px[i] = 0xff000000 | (lut[(c >> 16) & 255] << 16) | (lut[(c >> 8) & 255] << 8) | lut[c & 255];
        }
        shotOut.setPixels(px, 0, w, 0, 0, w, h);
        shotView.invalidate();
    }

    // ---- Controls --------------------------------------------------------------------------

    private static final int[] ACTION_LABELS = {R.string.act_fire, R.string.act_altfire, R.string.act_jump,
            R.string.act_use, R.string.act_reload, R.string.act_item, R.string.act_prevweapon,
            R.string.act_nextweapon, R.string.act_crouch, R.string.act_walk, R.string.act_grenade,
            R.string.act_holster, R.string.act_leanleft, R.string.act_leanright, R.string.act_menu,
            R.string.act_objectives, R.string.act_quicksave, R.string.act_quickload};

    private View controlsPage() {
        LinearLayout list = pageColumn(R.string.controls);
        TextView desc = text(getString(R.string.controls_desc), 14, INK_DIM, false);
        desc.setPadding(dp(4), 0, 0, dp(10));
        list.addView(desc);
        // Touch controls, touch aim acceleration, fixed stick, buttons aim, weapon buttons, lean and the layout editor first; the buttons' rows follow
        // (finishCapture counts on that order).
        option(list, R.string.setting_touch, R.string.setting_touch_desc, new Choice() {
            final int[] names = {R.string.touch_auto, R.string.touch_always, R.string.touch_never};
            public String label() { return getString(names[prefs.touchMode()]); }
            public void change(int s) { prefs.setTouchMode(wrap(prefs.touchMode() + s, 3)); }
        });
        option(list, R.string.setting_touch_accel, R.string.setting_touch_accel_desc, new Choice() {
            public String label() { return getString(prefs.touchAccel() ? R.string.on : R.string.off); }
            public void change(int s) { prefs.setTouchAccel(!prefs.touchAccel()); }
        });
        option(list, R.string.setting_fixed_stick, R.string.setting_fixed_stick_desc, new Choice() {
            public String label() { return getString(prefs.fixedStick() ? R.string.on : R.string.off); }
            public void change(int s) { prefs.setFixedStick(!prefs.fixedStick()); }
        });
        option(list, R.string.setting_buttons_aim, R.string.setting_buttons_aim_desc, new Choice() {
            public String label() { return getString(prefs.buttonsAim() ? R.string.on : R.string.off); }
            public void change(int s) { prefs.setButtonsAim(!prefs.buttonsAim()); }
        });
        option(list, R.string.setting_weapon_buttons, R.string.setting_weapon_buttons_desc, new Choice() {
            public String label() { return getString(prefs.weaponButtons() ? R.string.on : R.string.off); }
            public void change(int s) { prefs.setWeaponButtons(!prefs.weaponButtons()); }
        });
        option(list, R.string.setting_lean, R.string.setting_lean_desc, new Choice() {
            public String label() { return getString(prefs.leanToggle() ? R.string.lean_tap : R.string.lean_hold); }
            public void change(int s) { prefs.setLeanToggle(!prefs.leanToggle()); }
        });
        option(list, R.string.setting_campaign_lean, R.string.setting_campaign_lean_desc, new Choice() {
            public String label() { return getString(prefs.campaignLean() ? R.string.on : R.string.off); }
            public void change(int s) { prefs.setCampaignLean(!prefs.campaignLean()); }
        });
        option(list, R.string.setting_rumble, R.string.setting_rumble_desc, new Choice() {
            public String label() {
                int r = prefs.rumble();
                return getString(r == 0 ? R.string.off : r == 1 ? R.string.rumble_light : R.string.rumble_strong);
            }
            public void change(int s) { prefs.setRumble(((prefs.rumble() + s) % 3 + 3) % 3); }
        });
        // The layout editor: where the touch buttons sit, their sizes and how visible they are.
        LinearLayout layoutRow = row();
        layoutRow.setPadding(dp(18), dp(12), dp(18), dp(12));
        LinearLayout layoutTexts = new LinearLayout(this);
        layoutTexts.setOrientation(LinearLayout.VERTICAL);
        TextView ll = text("✥  " + getString(R.string.layout_open), 17, GOLD, true);
        layoutTexts.addView(ll);
        TextView ld = text(getString(R.string.layout_open_desc), 13, INK_DIM, false);
        layoutTexts.addView(ld);
        layoutRow.addView(layoutTexts);
        focusable(layoutRow, new TextView[]{ll, ld}, v -> startActivity(new Intent(this, TouchLayoutActivity.class)));
        list.addView(layoutRow, listItem());
        // The layout in a file, to keep it when the app is reinstalled or take it to another device.
        LinearLayout saveRow = row();
        saveRow.setPadding(dp(18), dp(12), dp(18), dp(12));
        TextView lsl = text("⤒  " + getString(R.string.layout_export), 17, GOLD, true);
        saveRow.addView(lsl);
        focusable(saveRow, new TextView[]{lsl}, v -> pickLayoutExport());
        list.addView(saveRow, listItem());
        LinearLayout loadRow = row();
        loadRow.setPadding(dp(18), dp(12), dp(18), dp(12));
        TextView lil = text("⤓  " + getString(R.string.layout_import), 17, GOLD, true);
        loadRow.addView(lil);
        focusable(loadRow, new TextView[]{lil}, v -> pickLayoutImport());
        list.addView(loadRow, listItem());
        View first = null;
        for (int i = 0; i < Prefs.ACTIONS.length; i++) {
            final int action = i;
            LinearLayout r = row();
            r.setPadding(dp(18), dp(9), dp(18), dp(9));
            TextView l = text(getString(ACTION_LABELS[i]), 16, INK, false);
            r.addView(l, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
            TextView value = text(buttonLabel(prefs.button(i)), 16, GOLD, true);
            r.addView(value);
            focusable(r, new TextView[]{l, value}, v -> {
                capturing = action;
                captureView = value;
                value.setText(getString(R.string.controls_press, getString(ACTION_LABELS[action])));
            });
            list.addView(r, listItem());
            if (first == null) first = r;
        }
        LinearLayout reset = row();
        reset.setPadding(dp(18), dp(12), dp(18), dp(12));
        TextView rl = text(getString(R.string.controls_reset), 16, GOLD, true);
        reset.addView(rl);
        focusable(reset, new TextView[]{rl}, v -> { prefs.resetButtons(); showPage(Page.CONTROLS); });
        list.addView(reset, listItem());
        TextView combo = text(getString(R.string.controls_combo), 13, INK_DIM, false);
        combo.setPadding(dp(4), dp(10), 0, 0);
        list.addView(combo);
        defaultFocus = first;
        if (first != null) first.requestFocus();
        return scroll(list);
    }

    private static String buttonLabel(String b) {
        switch (b) {
            case "UP": return "D-pad ↑";
            case "DOWN": return "D-pad ↓";
            case "LEFT": return "D-pad ←";
            case "RIGHT": return "D-pad →";
            case "BACK": return "Select";
            case "START": return "Start";
            case "C": return "C (extra)";
            case "Z": return "Z (extra)";
            case "NONE": return "—";
            default: return b;
        }
    }

    // The button an Android key event is, by the names android_input.cpp uses (null: none).
    private static String buttonFor(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_BUTTON_A: return "A";
            case KeyEvent.KEYCODE_BUTTON_B: return "B";
            case KeyEvent.KEYCODE_BUTTON_X: return "X";
            case KeyEvent.KEYCODE_BUTTON_Y: return "Y";
            case KeyEvent.KEYCODE_BUTTON_L1: return "LB";
            case KeyEvent.KEYCODE_BUTTON_R1: return "RB";
            case KeyEvent.KEYCODE_BUTTON_L2: return "LT";
            case KeyEvent.KEYCODE_BUTTON_R2: return "RT";
            case KeyEvent.KEYCODE_BUTTON_THUMBL: return "L3";
            case KeyEvent.KEYCODE_BUTTON_THUMBR: return "R3";
            case KeyEvent.KEYCODE_DPAD_UP: return "UP";
            case KeyEvent.KEYCODE_DPAD_DOWN: return "DOWN";
            case KeyEvent.KEYCODE_DPAD_LEFT: return "LEFT";
            case KeyEvent.KEYCODE_DPAD_RIGHT: return "RIGHT";
            case KeyEvent.KEYCODE_BUTTON_START: return "START";
            case KeyEvent.KEYCODE_BUTTON_SELECT: return "BACK";
            case KeyEvent.KEYCODE_BUTTON_C: return "C";  // Retroid's extra buttons
            case KeyEvent.KEYCODE_BUTTON_Z: return "Z";
            default: return null;
        }
    }

    private void finishCapture(String button) {
        int action = capturing;
        capturing = -1;
        if (button != null) prefs.setButton(action, button);
        // Rebuild so a swapped action shows its new button too; keep the focus on the row.
        showPage(Page.CONTROLS);
        ViewGroup list = (ViewGroup) ((ScrollView) pageHolder.getChildAt(0)).getChildAt(0);
        View row = list.getChildAt(11 + action);  // title, description, touch controls, touch aim acceleration, fixed stick, buttons aim, weapon buttons, lean, campaign lean, rumble, layout editor, then the actions
        if (row != null) row.requestFocus();
    }

    // ---- Files -----------------------------------------------------------------------------

    private View filesPage() {
        LinearLayout list = pageColumn(R.string.files);
        TextView desc = text(getString(R.string.files_desc), 14, INK_DIM, false);
        desc.setPadding(dp(4), 0, 0, dp(12));
        list.addView(desc);
        boolean[] have = GameData.installed(this);
        int[] names = {R.string.game_aa, R.string.game_sh, R.string.game_bt};
        for (int i = 0; i < 3; i++) {
            LinearLayout r = row();
            r.setPadding(dp(18), dp(8), dp(18), dp(8));
            r.addView(text(getString(names[i]), 16, INK, true), new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
            r.addView(text((have[i] ? "✓  " : "✗  ") + getString(have[i] ? R.string.files_installed : R.string.files_not_installed),
                    15, have[i] ? OK : INK_DIM, false));
            list.addView(r);
        }
        // Measured off the UI thread: thousands of files take a while on a memory card.
        TextView storage = text(getString(R.string.files_storage, "…"), 14, INK_DIM, false);
        storage.setPadding(dp(18), dp(4), 0, dp(12));
        list.addView(storage);
        java.io.File gameDir = GameData.gameDir(this);
        new Thread(() -> {
            long used = GameData.sizeOnDisk(gameDir);
            ui.post(() -> storage.setText(getString(R.string.files_storage, Formatter.formatFileSize(this, used))));
        }, "used").start();

        // From files first: the GOG installer, the simplest way.
        LinearLayout fileRow = row();
        fileRow.setPadding(dp(18), dp(14), dp(18), dp(14));
        TextView fl = text("⤓  " + getString(R.string.files_import_zip), 17, GOLD, true);
        fileRow.addView(fl);
        focusable(fileRow, new TextView[]{fl}, v -> { if (!importing) pickImportFile(); });
        list.addView(fileRow, listItem());

        LinearLayout importRow = row();
        importRow.setPadding(dp(18), dp(14), dp(18), dp(14));
        TextView il = text("⤓  " + getString(R.string.files_import), 17, GOLD, true);
        importRow.addView(il);
        focusable(importRow, new TextView[]{il}, v -> { if (!importing) pickImportFolder(); });
        list.addView(importRow, listItem());

        // Saved games from a PC or another device (see GameData.importSaves).
        LinearLayout savesRow = row();
        savesRow.setPadding(dp(18), dp(14), dp(18), dp(14));
        TextView sl = text("⤓  " + getString(R.string.files_import_saves, gameName(prefs.game())), 17, GOLD, true);
        savesRow.addView(sl);
        focusable(savesRow, new TextView[]{sl}, v -> { if (!importing) pickSaves(); });
        list.addView(savesRow, listItem());

        // And the other way: every game's saves in a zip, for another device or a PC.
        LinearLayout exportRow = row();
        exportRow.setPadding(dp(18), dp(14), dp(18), dp(14));
        TextView el = text("⤒  " + getString(R.string.files_export_saves), 17, GOLD, true);
        exportRow.addView(el);
        focusable(exportRow, new TextView[]{el}, v -> { if (!importing) pickExportFile(); });
        list.addView(exportRow, listItem());

        // Where the files are: the app's folder (Android/data, hidden from file managers since
        // Android 11), OpenMoHAA on the internal storage, or the app's folder on a memory card.
        int loc = currentLocation();
        LinearLayout whereRow = row();
        whereRow.setPadding(dp(18), dp(14), dp(18), dp(14));
        // Said as the action (move), with where they are now under it.
        LinearLayout whereTexts = new LinearLayout(this);
        whereTexts.setOrientation(LinearLayout.VERTICAL);
        TextView wl = text("⇄  " + getString(R.string.files_move), 17, GOLD, true);
        whereTexts.addView(wl);
        TextView wn = text(getString(R.string.files_location, getString(LOC_NAMES[loc])), 14, INK_DIM, false);
        wn.setPadding(dp(30), dp(2), 0, 0);
        whereTexts.addView(wn);
        whereRow.addView(whereTexts);
        focusable(whereRow, new TextView[]{wl, wn}, v -> { if (!importing) chooseLocation(); });
        list.addView(whereRow, listItem());

        // The same files through Android's Files app (FilesProvider), wherever they are.
        LinearLayout openRow = row();
        openRow.setPadding(dp(18), dp(14), dp(18), dp(14));
        TextView ol = text("▤  " + getString(R.string.files_open), 17, GOLD, true);
        openRow.addView(ol);
        focusable(openRow, new TextView[]{ol}, v -> openInFiles());
        list.addView(openRow, listItem());
        TextView where = text(getString(R.string.files_location_desc, locationPlace(loc)), 14, INK_DIM, false);
        where.setPadding(dp(18), dp(4), 0, dp(8));
        list.addView(where);

        importBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        importBar.setMax(1000);
        importBar.setVisibility(importing ? View.VISIBLE : View.GONE);
        list.addView(importBar);
        importText = text("", 14, INK_DIM, false);
        importText.setPadding(dp(4), dp(6), 0, 0);
        list.addView(importText);
        defaultFocus = fileRow;
        fileRow.requestFocus();
        return scroll(list);
    }

    // ---- Where the files are ----------------------------------------------------------------

    private static final int[] LOC_NAMES = {R.string.files_location_app, R.string.files_location_shared,
            R.string.files_location_card};
    private static final int[] LOC_OPTIONS = {R.string.location_opt_app, R.string.location_opt_shared,
            R.string.location_opt_card};

    // Where the files are being used from now (a location that can't be used falls back to
    // the app's folder, see GameData.root).
    private int currentLocation() {
        int loc = prefs.location();
        return GameData.rootFor(this, loc) != null ? loc : GameData.LOC_APP;
    }

    private String locationPlace(int loc) {
        if (loc == GameData.LOC_SHARED) return GameData.SHARED_FOLDER;
        if (loc == GameData.LOC_CARD) return getString(R.string.location_place_card);
        return "Android/data/" + getPackageName();
    }

    // The other places the files can go (the memory card only when one is in), then what the
    // move means, with the room it needs.
    private void chooseLocation() {
        int cur = currentLocation();
        java.util.List<Integer> to = new java.util.ArrayList<>();
        for (int l = 0; l < 3; l++) {
            if (l == cur || (l == GameData.LOC_CARD && GameData.cardRoot(this) == null)) continue;
            to.add(l);
        }
        String[] items = new String[to.size()];
        for (int i = 0; i < items.length; i++) items[i] = getString(LOC_OPTIONS[to.get(i)]);
        new android.app.AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle(getString(R.string.location_pick, getString(LOC_NAMES[cur])))
                .setItems(items, (d, w) -> confirmLocation(to.get(w)))
                .setNegativeButton(android.R.string.cancel, null)
                .show();
    }

    // Measuring thousands of files takes a while on a memory card: off the UI thread.
    private void confirmLocation(int loc) {
        java.io.File from = GameData.root(this);
        if (importText != null) importText.setText(R.string.location_measuring);
        new Thread(() -> {
            long size = GameData.filesSize(from);
            ui.post(() -> {
                if (isFinishing() || importing) return;
                if (importText != null) importText.setText("");
                confirmLocation(loc, size);
            });
        }, "measure").start();
    }

    private void confirmLocation(int loc, long size) {
        String sizeText = Formatter.formatShortFileSize(this, size);
        int msg = loc == GameData.LOC_SHARED ? R.string.location_to_shared
                : loc == GameData.LOC_CARD ? R.string.location_to_card : R.string.location_to_app;
        new android.app.AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle(R.string.location_title)
                .setMessage(getString(msg) + "\n\n" + getString(R.string.location_size, sizeText))
                .setPositiveButton(R.string.location_move, (d, w) -> {
                    if (loc == GameData.LOC_SHARED && !GameData.sharedAllowed(this)) {
                        sharedMoveSize = size;
                        askSharedPermission();
                    }
                    else moveFiles(loc, size);
                })
                .setNegativeButton(android.R.string.cancel, null)
                .show();
    }

    // The memory card with the files isn't there: put it back, or use the app's folder.
    private android.app.AlertDialog cardDialog;

    private void cardMissing() {
        if (cardDialog != null && cardDialog.isShowing()) return;
        cardDialog = new android.app.AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle(R.string.location_card_missing_title)
                .setMessage(R.string.location_card_missing)
                .setPositiveButton(android.R.string.ok, (d, w) -> lostCard = false)
                .setNegativeButton(R.string.location_use_app, (d, w) -> {
                    prefs.setLocation(GameData.LOC_APP);
                    showPage(page);
                })
                .setCancelable(false)
                .show();
    }

    private void askSharedPermission() {
        if (android.os.Build.VERSION.SDK_INT >= 30) {
            askedShared = true;
            try {
                startActivity(new Intent(android.provider.Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                        Uri.parse("package:" + getPackageName())));
            } catch (Exception e) {
                try {
                    startActivity(new Intent(android.provider.Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                } catch (Exception e2) {
                    askedShared = false;
                    if (importText != null) importText.setText(R.string.location_denied);
                }
            }
        } else {
            requestPermissions(new String[]{android.Manifest.permission.WRITE_EXTERNAL_STORAGE}, REQ_STORAGE);
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(requestCode, permissions, results);
        if (requestCode != REQ_STORAGE) return;
        if (GameData.sharedAllowed(this)) moveFiles(GameData.LOC_SHARED, sharedMoveSize);
        else if (importText != null) importText.setText(R.string.location_denied);
    }

    // The files are on the internal storage, but the permission was taken away: give it back,
    // or go back to the app's folder (what is in OpenMoHAA stays there).
    private void sharedPermissionLost() {
        new android.app.AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle(R.string.location_lost_title)
                .setMessage(R.string.location_lost)
                .setPositiveButton(R.string.location_grant, (d, w) -> askSharedPermission())
                .setNegativeButton(R.string.location_use_app, (d, w) -> {
                    prefs.setLocation(GameData.LOC_APP);
                    showPage(page);
                })
                .setCancelable(false)
                .show();
    }

    // size: what the files take, measured for the confirmation (-1: unknown, no room check).
    private void moveFiles(int loc, long size) {
        java.io.File from = GameData.root(this);
        java.io.File to = GameData.rootFor(this, loc);
        if (to == null) return;
        to.mkdirs();
        // To another storage it's a copy: there must be room for all of it (and a little more).
        if (size >= 0 && !GameData.sameVolume(this, from, to)) {
            long need = size, free = to.getUsableSpace();
            if (free < need + (64L << 20)) {
                showPage(Page.FILES);
                importText.setText(getString(R.string.location_no_space,
                        Formatter.formatShortFileSize(this, need), Formatter.formatShortFileSize(this, free)));
                return;
            }
        }
        importing = true;
        getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        showPage(Page.FILES);
        importBar.setVisibility(View.VISIBLE);
        new Thread(() -> {
            String err = GameData.moveRoot(from, to, (done, total, file) -> ui.post(() -> {
                int pct = total > 0 ? (int) (done * 100 / total) : 0;
                if (importBar != null) importBar.setProgress(total > 0 ? (int) (done * 1000 / total) : 0);
                if (importText != null) importText.setText(getString(R.string.location_moving, pct) + "\n" + file);
            }));
            if (err == null) prefs.setLocation(loc);
            ui.post(() -> {
                importing = false;
                getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                showPage(Page.FILES);
                importText.setText(err == null ? getString(R.string.location_done, locationPlace(loc))
                        : getString(R.string.location_error, err));
                loadBackground();
            });
        }, "move").start();
    }

    private void openInFiles() {
        Uri root = android.provider.DocumentsContract.buildRootUri(FilesProvider.AUTHORITY, FilesProvider.ROOT_ID);
        Intent i = new Intent(Intent.ACTION_VIEW);
        i.setDataAndType(root, android.provider.DocumentsContract.Root.MIME_TYPE_ITEM);
        i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
        try {
            startActivity(i);
        } catch (Exception e) {
            Uri doc = android.provider.DocumentsContract.buildDocumentUri(FilesProvider.AUTHORITY, FilesProvider.ROOT_ID);
            Intent j = new Intent(Intent.ACTION_VIEW);
            j.setDataAndType(doc, android.provider.DocumentsContract.Document.MIME_TYPE_DIR);
            j.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
            try {
                startActivity(j);
            } catch (Exception e2) {
                if (importText != null) importText.setText(R.string.files_open_none);
            }
        }
    }

    private void pickSaves() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        startActivityForResult(i, REQ_SAVES);
    }

    private void pickExportFile() {
        if (!GameData.hasSaves(this)) {
            showResult(getString(R.string.saves_export_none));
            return;
        }
        Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("application/zip");
        i.putExtra(Intent.EXTRA_TITLE, "OpenMoHAA-saves-"
                + new java.text.SimpleDateFormat("yyyy-MM-dd-HHmm", java.util.Locale.US).format(new java.util.Date()) + ".zip");
        startActivityForResult(i, REQ_EXPORT_SAVES);
    }

    // ---- The touch layout in a file ----------------------------------------------------------

    private void pickLayoutExport() {
        Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("application/json");
        i.putExtra(Intent.EXTRA_TITLE, "OpenMoHAA-touch-layout-"
                + new java.text.SimpleDateFormat("yyyy-MM-dd-HHmm", java.util.Locale.US).format(new java.util.Date()) + ".json");
        startActivityForResult(i, REQ_EXPORT_LAYOUT);
    }

    private void pickLayoutImport() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        startActivityForResult(i, REQ_IMPORT_LAYOUT);
    }

    private void layoutResult(Uri uri, boolean save) {
        String text = save ? prefs.exportTouchLayout() : null;
        new Thread(() -> {
            String msg;
            try {
                if (save) {
                    try (java.io.OutputStream out = getContentResolver().openOutputStream(uri, "wt")) {
                        out.write(text.getBytes(java.nio.charset.StandardCharsets.UTF_8));
                    }
                    msg = getString(R.string.layout_exported);
                } else {
                    byte[] b = new byte[1 << 16];  // (a layout is a few KB)
                    int n = 0;
                    try (java.io.InputStream in = getContentResolver().openInputStream(uri)) {
                        for (int r; n < b.length && (r = in.read(b, n, b.length - n)) > 0; ) n += r;
                    }
                    boolean ok = prefs.importTouchLayout(new String(b, 0, n, java.nio.charset.StandardCharsets.UTF_8));
                    msg = getString(ok ? R.string.layout_imported : R.string.layout_import_bad);
                }
            } catch (Exception e) {
                msg = getString(R.string.layout_file_error, e.getMessage() != null ? e.getMessage() : e.toString());
            }
            String m = msg;
            ui.post(() -> android.widget.Toast.makeText(this, m, android.widget.Toast.LENGTH_LONG).show());
        }, "layout-file").start();
    }

    private void exportSavesResult(Uri uri) {
        new Thread(() -> {
            String msg;
            try (java.io.OutputStream out = getContentResolver().openOutputStream(uri, "wt")) {
                int n = GameData.exportSaves(this, out);
                msg = getString(R.string.saves_exported, n);
            } catch (Exception e) {
                msg = getString(R.string.saves_export_error, e.getMessage() != null ? e.getMessage() : e.toString());
            }
            String m = msg;
            ui.post(() -> showResult(m));
        }, "export-saves").start();
    }

    // A result of importing or exporting saved games: under the Game files page's rows, and
    // as a notice, as that line is often below the bottom of the screen.
    private void showResult(String m) {
        if (page == Page.FILES && importText != null) importText.setText(m);
        android.widget.Toast.makeText(this, m, android.widget.Toast.LENGTH_LONG).show();
    }

    // Which campaigns imported saves went to ("Allied Assault 72, Spearhead 2"): a zip's own
    // folders decide, whatever campaign is chosen.
    private String where(int[] n) {
        StringBuilder b = new StringBuilder();
        for (int g = 0; g + 2 < n.length; g++) {
            if (n[g + 2] == 0) continue;
            if (b.length() > 0) b.append(", ");
            b.append(gameName(g)).append(' ').append(n[g + 2]);
        }
        return b.toString();
    }

    private void importSavesResult(Intent data) {
        java.util.List<Uri> uris = new java.util.ArrayList<>();
        if (data.getClipData() != null) {
            for (int i = 0; i < data.getClipData().getItemCount(); i++) uris.add(data.getClipData().getItemAt(i).getUri());
        } else if (data.getData() != null) {
            uris.add(data.getData());
        }
        int game = prefs.game();
        new Thread(() -> {
            String msg;
            try {
                int[] n = GameData.importSaves(this, uris, game);
                msg = n == null ? getString(R.string.saves_none)
                        : n[0] == 0 ? getString(R.string.saves_already)
                        : n[1] == 0 ? getString(R.string.saves_imported, n[0], where(n))
                        : getString(R.string.saves_imported_some, n[0], where(n), n[1]);
            } catch (Exception e) {
                msg = getString(R.string.saves_error, e.getMessage() != null ? e.getMessage() : e.toString());
            }
            String m = msg;
            ui.post(() -> showResult(m));
        }, "saves").start();
    }

    private void pickImportFolder() {
        if (cardGone()) { cardMissing(); return; }  // see cardGone
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        startActivityForResult(i, REQ_IMPORT);
    }

    private void pickImportFile() {
        if (cardGone()) { cardMissing(); return; }  // see cardGone
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);  // an installer's .exe and .bin parts
        startActivityForResult(i, REQ_IMPORT_FILE);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_MODS && resultCode == RESULT_OK && data != null) {
            importModsResult(data);
            return;
        }
        if (requestCode == REQ_SAVES && resultCode == RESULT_OK && data != null) {
            importSavesResult(data);
            return;
        }
        if (requestCode == REQ_EXPORT_SAVES && resultCode == RESULT_OK && data != null && data.getData() != null) {
            exportSavesResult(data.getData());
            return;
        }
        if (requestCode == REQ_EXPORT_LAYOUT || requestCode == REQ_IMPORT_LAYOUT) {
            if (resultCode == RESULT_OK && data != null && data.getData() != null) {
                layoutResult(data.getData(), requestCode == REQ_EXPORT_LAYOUT);
            }
            return;
        }
        if ((requestCode != REQ_IMPORT && requestCode != REQ_IMPORT_FILE) || resultCode != RESULT_OK
                || data == null) return;
        java.util.List<Uri> picked = new java.util.ArrayList<>();
        if (data.getClipData() != null) {
            for (int i = 0; i < data.getClipData().getItemCount(); i++) picked.add(data.getClipData().getItemAt(i).getUri());
        } else if (data.getData() != null) {
            picked.add(data.getData());
        }
        if (picked.isEmpty()) return;
        boolean fromFile = requestCode == REQ_IMPORT_FILE;
        importing = true;
        // An import can take a few minutes: the screen stays on meanwhile.
        getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        showPage(Page.FILES);
        importBar.setVisibility(View.VISIBLE);
        new Thread(() -> {
            GameData.Progress progress = (done, total, file) -> ui.post(() -> {
                int pct = total > 0 ? (int) (done * 100 / total) : 0;
                if (importBar != null) importBar.setProgress(total > 0 ? (int) (done * 1000 / total) : 0);
                if (importText != null) importText.setText(getString(R.string.files_importing, pct) + "\n" + file);
            });
            GameData.ImportResult r = fromFile ? GameData.importFiles(this, picked, progress)
                    : GameData.importFrom(this, picked.get(0), progress);
            ui.post(() -> {
                importing = false;
                getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                showPage(Page.FILES);
                importText.setText(r.error == null ? getString(R.string.files_done)
                        : r.error.equals("nofiles") ? getString(fromFile ? R.string.files_none_file : R.string.files_none)
                        : r.error.equals("unsupported") ? getString(R.string.files_unsupported)
                        : r.error.equals("noexe") ? getString(R.string.files_gog_noexe)
                        : r.error.startsWith("missing:") ? getString(R.string.files_gog_missing)
                        : r.error.startsWith("nospace:") ? getString(R.string.files_nospace,
                                Formatter.formatFileSize(this, Long.parseLong(r.error.substring(8))))
                        : getString(R.string.files_error, r.error));
                loadBackground();
            });
        }, "import").start();
    }

    // ---- Mods ------------------------------------------------------------------------------

    private int modsGame = -1;  // the game whose mods are shown (and imported to)

    private View modsPage() {
        boolean[] have = GameData.installed(this);
        if (modsGame < 0 || !have[modsGame]) modsGame = have[prefs.game()] ? prefs.game() : 0;
        LinearLayout list = pageColumn(R.string.mods);
        TextView desc = text(getString(R.string.mods_desc), 14, INK_DIM, false);
        desc.setPadding(dp(4), 0, 0, dp(12));
        list.addView(desc);

        // Which game's mods: left/right to change.
        LinearLayout gameRow = row();
        gameRow.setPadding(dp(18), dp(12), dp(18), dp(12));
        TextView gl = text(getString(R.string.game), 17, INK, true);
        gameRow.addView(gl, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        TextView gv = text("◀  " + gameName(modsGame) + "  ▶", 17, GOLD, true);
        gameRow.addView(gv);
        Runnable nextGame = () -> {
            for (int i = 1; i <= 3; i++) if (have[(modsGame + i) % 3]) { modsGame = (modsGame + i) % 3; break; }
            showPage(Page.MODS);
        };
        focusable(gameRow, new TextView[]{gl, gv}, v -> nextGame.run());
        gameRow.setOnKeyListener((v, code, e) -> {
            if (e.getAction() != KeyEvent.ACTION_DOWN) return false;
            if (code != KeyEvent.KEYCODE_DPAD_LEFT && code != KeyEvent.KEYCODE_DPAD_RIGHT) return false;
            nextGame.run();
            return true;
        });
        list.addView(gameRow, listItem());

        LinearLayout importRow = row();
        importRow.setPadding(dp(18), dp(12), dp(18), dp(12));
        TextView il = text("✚  " + getString(R.string.mods_import), 17, GOLD, true);
        importRow.addView(il);
        focusable(importRow, new TextView[]{il}, v -> pickMods());
        list.addView(importRow, listItem());

        java.util.List<java.io.File> mods = GameData.mods(this, modsGame);
        if (mods.isEmpty()) {
            TextView none = text(getString(R.string.mods_none), 15, INK_DIM, false);
            none.setPadding(dp(22), dp(6), 0, dp(6));
            list.addView(none);
        }
        for (java.io.File f : mods) {
            LinearLayout r = row();
            r.setPadding(dp(18), dp(10), dp(18), dp(10));
            r.setTag(f);
            int parts = GameData.groupSize(f);
            TextView n = text(parts > 0 ? getString(R.string.mods_group, GameData.modName(f), parts)
                    : GameData.modName(f), 16, INK, false);
            r.addView(n, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
            boolean on = GameData.modOn(f);
            TextView state = text(getString(on ? R.string.on : R.string.off), 16, on ? OK : INK_DIM, true);
            r.addView(state);
            focusable(r, new TextView[]{n, state}, v -> {
                GameData.setModOn(f, !GameData.modOn(f));
                focusModAfterRebuild(GameData.modName(f));
            });
            r.setOnLongClickListener(v -> { confirmRemoveMod(f); return true; });
            list.addView(r, listItem());
        }
        TextView note = text(getString(R.string.mods_note), 13, INK_DIM, false);
        note.setPadding(dp(4), dp(10), 0, 0);
        list.addView(note);
        if (modsStatus != null) {
            TextView st = text(modsStatus, 14, GOLD, false);
            st.setPadding(dp(4), dp(8), 0, 0);
            list.addView(st);
            modsStatus = null;
        }
        defaultFocus = gameRow;
        return scroll(list);
    }

    private String modsStatus;  // shown once on the next Mods page

    private void focusModAfterRebuild(String name) {
        showPage(Page.MODS);
        View row = findModRow((ViewGroup) pageHolder.getChildAt(0), name);
        if (row != null) row.requestFocus();
    }

    private View findModRow(ViewGroup g, String name) {
        for (int i = 0; i < g.getChildCount(); i++) {
            View c = g.getChildAt(i);
            if (c.getTag() instanceof java.io.File && GameData.modName((java.io.File) c.getTag()).equals(name)) return c;
            if (c instanceof ViewGroup) {
                View r = findModRow((ViewGroup) c, name);
                if (r != null) return r;
            }
        }
        return null;
    }

    private void confirmRemoveMod(java.io.File f) {
        new android.app.AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle(R.string.mods_remove_title)
                .setMessage(getString(R.string.mods_remove_message, GameData.modName(f)))
                .setPositiveButton(R.string.mods_remove, (d, w) -> {
                    if (!GameData.removeMod(f)) modsStatus = getString(R.string.mods_error, f.getName());
                    showPage(Page.MODS);
                })
                .setNegativeButton(android.R.string.cancel, null)
                .show();
    }

    private void pickMods() {
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("*/*");
        i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        startActivityForResult(i, REQ_MODS);
    }

    private void importModsResult(Intent data) {
        java.util.List<Uri> uris = new java.util.ArrayList<>();
        if (data.getClipData() != null) {
            for (int i = 0; i < data.getClipData().getItemCount(); i++) uris.add(data.getClipData().getItemAt(i).getUri());
        } else if (data.getData() != null) {
            uris.add(data.getData());
        }
        int game = modsGame;
        new Thread(() -> {
            String msg;
            try {
                int n = GameData.importMods(this, uris, game);
                msg = n < 0 ? getString(R.string.mods_none_imported) : getString(R.string.mods_imported, n);
            } catch (java.util.zip.ZipException e) {
                msg = getString(R.string.mods_zip_unreadable, e.getMessage() != null ? e.getMessage() : "zip");
            } catch (Exception e) {
                msg = getString(R.string.mods_error, e.getMessage() != null ? e.getMessage() : e.toString());
            }
            String m = msg;
            ui.post(() -> { modsStatus = m; showPage(Page.MODS); });
        }, "mods").start();
    }

    // ---- Play ------------------------------------------------------------------------------

    private void play() {
        Intent i = new Intent(this, CreditsActivity.class);
        // The game's arguments, then where its files are (see android_glue.c).
        java.util.List<String> args = new java.util.ArrayList<>(java.util.Arrays.asList(prefs.gameArguments(screenW, screenH)));
        args.add("+set");
        args.add("rp_root");
        args.add(GameData.root(this).getAbsolutePath());
        args.add("+set");
        args.add("rp_gyro_level");
        args.add(Integer.toString(GyroAim.available(this) ? prefs.gyro() : -1));
        prefs.recordRunGamma(prefs.gamma(), System.currentTimeMillis());  // for save pictures
        i.putExtra(GameActivity.EXTRA_ARGS, args.toArray(new String[0]));
        int[] r = prefs.renderSize(screenW, screenH);
        i.putExtra(GameActivity.EXTRA_WIDTH, r[0]);
        i.putExtra(GameActivity.EXTRA_HEIGHT, r[1]);
        i.putExtra(GameActivity.EXTRA_FPS, Prefs.FRAME_RATES[prefs.frameRate()]);
        i.putExtra(GameActivity.EXTRA_TOUCH, prefs.touchMode());
        i.putExtra(GameActivity.EXTRA_SCANLINES, prefs.scanlines());
        i.putExtra(GameActivity.EXTRA_GYRO, prefs.gyro());
        i.putExtra(GameActivity.EXTRA_ASPECT, prefs.aspect() == 2 ? 1 : 0);
        startActivity(i);
        overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
    }

    // ---- Input -----------------------------------------------------------------------------

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        int code = e.getKeyCode();
        if (capturing >= 0) {
            // Waiting for a button for an action: Android's Back cancels, anything else is it.
            if (e.getAction() == KeyEvent.ACTION_UP) {
                if (code == KeyEvent.KEYCODE_BACK) finishCapture(null);
                else { String b = buttonFor(code); if (b != null) finishCapture(b); }
            }
            return true;
        }
        // Opened by touch, nothing is focused yet: the first D-pad or A press lights up the
        // page's first tile instead of doing anything else.
        if (getCurrentFocus() == null && defaultFocus != null && e.getAction() == KeyEvent.ACTION_DOWN
                && (code == KeyEvent.KEYCODE_BUTTON_A || (code >= KeyEvent.KEYCODE_DPAD_UP && code <= KeyEvent.KEYCODE_DPAD_RIGHT))) {
            defaultFocus.setFocusableInTouchMode(true);
            defaultFocus.requestFocus();
            defaultFocus.setFocusableInTouchMode(false);
            return true;
        }
        if (code == KeyEvent.KEYCODE_BUTTON_A) {
            if (e.getAction() == KeyEvent.ACTION_UP) {
                View f = getCurrentFocus();
                if (f != null) f.performClick();
            }
            return true;
        }
        if ((code == KeyEvent.KEYCODE_BUTTON_L1 || code == KeyEvent.KEYCODE_BUTTON_R1) && page == Page.BRIGHTNESS) {
            if (e.getAction() == KeyEvent.ACTION_DOWN && e.getRepeatCount() == 0)
                stepShot(code == KeyEvent.KEYCODE_BUTTON_L1 ? -1 : 1);
            return true;
        }
        if ((code == KeyEvent.KEYCODE_BUTTON_L1 || code == KeyEvent.KEYCODE_BUTTON_R1) && page == Page.HOME) {
            if (e.getAction() == KeyEvent.ACTION_DOWN && e.getRepeatCount() == 0)
                stepGame(code == KeyEvent.KEYCODE_BUTTON_L1 ? -1 : 1);
            return true;
        }
        if (code == KeyEvent.KEYCODE_BUTTON_Y && page == Page.MODS) {
            if (e.getAction() == KeyEvent.ACTION_UP) {
                View f = getCurrentFocus();
                if (f != null && f.getTag() instanceof java.io.File) confirmRemoveMod((java.io.File) f.getTag());
            }
            return true;
        }
        if (code == KeyEvent.KEYCODE_BUTTON_B || code == KeyEvent.KEYCODE_BACK) {
            if (e.getAction() == KeyEvent.ACTION_UP) goBack();
            return true;
        }
        return super.dispatchKeyEvent(e);
    }

    // Triggers are axes on most controllers: while waiting for a button they count as LT / RT.
    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (capturing >= 0 && (e.getSource() & InputDevice.SOURCE_JOYSTICK) != 0) {
            float lt = Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE));
            float rt = Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS));
            if (lt > 0.6f) { finishCapture("LT"); return true; }
            if (rt > 0.6f) { finishCapture("RT"); return true; }
        }
        return super.dispatchGenericMotionEvent(e);
    }

    private void goBack() {
        if (importing) return;
        if (page == Page.BRIGHTNESS) {
            // Back to Settings, on the brightness row.
            showPage(Page.SETTINGS);
            View row = findCard((ViewGroup) pageHolder.getChildAt(0), getString(R.string.setting_brightness));
            if (row != null) pageHolder.post(row::requestFocus);
            return;
        }
        if (page != Page.HOME) {
            Page from = page;
            showPage(Page.HOME);
            // Back on the card that led there.
            ViewGroup home = (ViewGroup) pageHolder.getChildAt(0);
            View card = findCard(home, from == Page.SETTINGS ? getString(R.string.settings)
                    : from == Page.CONTROLS ? getString(R.string.controls)
                    : from == Page.MODS ? getString(R.string.mods) : getString(R.string.files));
            if (card != null) card.requestFocus();
        } else {
            finish();
        }
    }

    private static boolean isDescendant(ViewGroup g, View v) {
        for (View p = v; p != null; p = p.getParent() instanceof View ? (View) p.getParent() : null) {
            if (p == g) return true;
        }
        return false;
    }

    private View findCard(ViewGroup g, String title) {
        for (int i = 0; i < g.getChildCount(); i++) {
            View c = g.getChildAt(i);
            if (title.equals(c.getContentDescription())) return c;
            if (c instanceof ViewGroup) {
                View r = findCard((ViewGroup) c, title);
                if (r != null) return r;
            }
        }
        return null;
    }

    private void setHints(Page p) {
        hints.removeAllViews();
        hint("✥", R.string.hint_move);
        hint("A", p == Page.MODS ? R.string.hint_toggle : R.string.hint_select);
        if (p == Page.SETTINGS || p == Page.BRIGHTNESS) hint("◀▶", R.string.hint_change);
        if (p == Page.BRIGHTNESS) hint("LB RB", R.string.hint_picture);
        if (p == Page.MODS) hint("Y", R.string.hint_remove);
        if (p == Page.HOME && GameData.installed(this)[0]) hint("LB RB", R.string.hint_campaign);
        hint("B", R.string.hint_back);
    }

    private void hint(String glyph, int label) {
        TextView g = text(glyph, 13, GOLD, true);
        g.setPadding(0, 0, dp(6), 0);
        hints.addView(g);
        TextView l = text(getString(label), 13, INK_DIM, false);
        l.setPadding(0, 0, dp(18), 0);
        hints.addView(l);
    }

    // ---- Background ------------------------------------------------------------------------

    private void loadBackground() {
        new Thread(() -> {
            Bitmap b = GameData.briefingPicture(this);
            if (b == null) return;
            ui.post(() -> {
                background.setImageBitmap(b);
                if (Build.VERSION.SDK_INT >= 31)
                    background.setRenderEffect(RenderEffect.createBlurEffect(dp(3), dp(3), Shader.TileMode.CLAMP));
                background.animate().alpha(0.85f).setDuration(700);
            });
        }, "background").start();
    }

    // ---- Building blocks -------------------------------------------------------------------

    // A card on the home page: the big one has its icon above, small ones beside the text.
    private View card(String title, String sub, String icon, boolean big, View.OnClickListener click) {
        LinearLayout c = new LinearLayout(this);
        c.setOrientation(big ? LinearLayout.VERTICAL : LinearLayout.HORIZONTAL);
        // The small cards centre their icon and texts, so the space on each side matches.
        c.setGravity(big ? Gravity.BOTTOM : Gravity.CENTER);
        c.setPadding(big ? dp(22) : dp(18), dp(14), dp(18), dp(16));
        c.setContentDescription(title);
        TextView i = text(icon, big ? 34 : 24, GOLD, false);
        TextView t = text(title, big ? (title.length() > 12 ? 26 : 32) : 19, INK, true);
        TextView s = text(sub, big ? 15 : 13, INK_DIM, false);
        if (big) t.setMaxLines(2); else t.setSingleLine(true);
        s.setMaxLines(2);
        if (big) {
            c.addView(i);
            c.addView(new View(this), new LinearLayout.LayoutParams(1, 0, 1));
            c.addView(t);
            c.addView(s);
        } else {
            i.setGravity(Gravity.CENTER);
            c.addView(i);
            LinearLayout texts = new LinearLayout(this);
            texts.setOrientation(LinearLayout.VERTICAL);
            texts.setPadding(dp(14), 0, 0, 0);
            texts.addView(t);
            texts.addView(s);
            c.addView(texts, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT));
        }
        focusable(c, new TextView[]{t, s, i}, click);
        return c;
    }

    // A small footer button with an icon that opens a web page. A white icon (tint) takes the
    // text colour, so it stays visible when the button lights up.
    private View link(int icon, boolean tint, String label, String url) {
        LinearLayout b = row();
        b.setPadding(dp(10), dp(5), dp(12), dp(5));
        b.setContentDescription(label);
        ImageView i = new ImageView(this);
        i.setImageResource(icon);
        if (tint) i.setColorFilter(INK);
        b.addView(i, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(16)));
        i.setAdjustViewBounds(true);
        TextView t = text(label, 13, INK, true);
        t.setPadding(dp(7), 0, 0, 0);
        b.addView(t);
        focusable(b, new TextView[]{t}, v -> openLink(url));
        View.OnFocusChangeListener inner = b.getOnFocusChangeListener();
        b.setOnFocusChangeListener((v, has) -> {
            inner.onFocusChange(v, has);
            if (tint) i.setColorFilter(has ? TEXT_ON_FOCUS : INK);
        });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.leftMargin = dp(6);
        b.setLayoutParams(lp);
        return b;
    }

    private void showUpdate() {
        if (updating) return;
        updateSlot.removeAllViews();
        String[] update = UpdateCheck.available(this, version());
        if (update == null) return;
        View u = link(R.drawable.ic_github, true, getString(R.string.update_available, update[0]), update[1]);
        u.setLayoutParams(new FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        TextView label = (TextView) ((ViewGroup) u).getChildAt(1);
        u.setOnClickListener(v -> whatsNew(update, label));
        updateSlot.addView(u);
    }

    // ---- Updating --------------------------------------------------------------------------
    //
    // The update notice downloads the new release's APK into Android's installer (UpdateCheck),
    // showing the progress in the notice; Android then asks the player to confirm (the first
    // time, also to let this app install apps). Without an APK in the release, or if anything
    // fails, it opens the release's page instead.

    private static final String ACTION_INSTALL_STATUS = "io.github.cricastrocoli.openmohaa.INSTALL_STATUS";
    private boolean updating;
    private boolean confirmShown;  // Android's install confirmation is (or was) up
    private String[] updateInfo;

    private final android.content.BroadcastReceiver installStatus = new android.content.BroadcastReceiver() {
        @Override
        public void onReceive(android.content.Context c, Intent intent) {
            int status = intent.getIntExtra(android.content.pm.PackageInstaller.EXTRA_STATUS, -999);
            if (status == android.content.pm.PackageInstaller.STATUS_PENDING_USER_ACTION) {
                Intent confirm = intent.getParcelableExtra(Intent.EXTRA_INTENT);
                if (confirm != null) {
                    confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                    startActivity(confirm);
                    confirmShown = true;
                }
            } else if (status != android.content.pm.PackageInstaller.STATUS_SUCCESS) {
                // Cancelled by the player, or refused: back to the notice.
                updating = false;
                showUpdate();
                if (status != android.content.pm.PackageInstaller.STATUS_FAILURE_ABORTED) {
                    android.util.Log.w("MOHAA", "update install: " + status + " "
                            + intent.getStringExtra(android.content.pm.PackageInstaller.EXTRA_STATUS_MESSAGE));
                    updateFailed();
                }
            }
        }
    };

    // Before updating: what's new in that version (its release notes), with Update and Not now.
    private void whatsNew(String[] update, TextView label) {
        if (updating) return;
        String notes = UpdateCheck.notes(this);
        if (notes == null) { startUpdate(update, label); return; }
        new android.app.AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle(getString(R.string.update_whats_new, update[0]))
                .setMessage(android.text.Html.fromHtml(notes, android.text.Html.FROM_HTML_MODE_LEGACY))
                .setPositiveButton(R.string.update_now, (d, w) -> startUpdate(update, label))
                .setNegativeButton(R.string.update_later, null)
                .show();
    }

    private void startUpdate(String[] update, TextView label) {
        if (updating) return;
        updateInfo = update;
        if (update[2] == null) { openLink(update[1]); return; }
        updating = true;
        label.setText(getString(R.string.update_downloading, update[0], 0));
        Intent status = new Intent(ACTION_INSTALL_STATUS).setPackage(getPackageName());
        int flags = android.app.PendingIntent.FLAG_UPDATE_CURRENT
                | (Build.VERSION.SDK_INT >= 31 ? android.app.PendingIntent.FLAG_MUTABLE : 0);
        android.content.IntentSender sender = android.app.PendingIntent.getBroadcast(this, 0, status, flags).getIntentSender();
        new Thread(() -> {
            try {
                UpdateCheck.install(this, update[2], sender, percent -> ui.post(() ->
                        label.setText(getString(R.string.update_downloading, update[0], Math.max(0, percent)))));
                ui.post(() -> label.setText(getString(R.string.update_ready, update[0])));
            } catch (Exception e) {
                android.util.Log.w("MOHAA", "update download: " + e);
                ui.post(() -> { updating = false; showUpdate(); updateFailed(); });
            }
        }, "update").start();
    }

    private void updateFailed() {
        android.widget.Toast.makeText(this, R.string.update_failed, android.widget.Toast.LENGTH_LONG).show();
        if (updateInfo != null) openLink(updateInfo[1]);
    }

    private void openLink(String url) {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (android.content.ActivityNotFoundException e) {
            android.widget.Toast.makeText(this, getString(R.string.link_failed, url), android.widget.Toast.LENGTH_LONG).show();
        }
    }

    // Makes a view a focusable, clickable tile that lights up when focused.
    private void focusable(View v, TextView[] texts, View.OnClickListener click) {
        v.setFocusable(true);
        v.setClickable(true);
        if (Build.VERSION.SDK_INT >= 26) v.setDefaultFocusHighlightEnabled(false);  // ours instead
        v.setOnClickListener(click);
        int[] colours = new int[texts.length];
        for (int i = 0; i < texts.length; i++) if (texts[i] != null) colours[i] = texts[i].getCurrentTextColor();
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(16));
        bg.setColor(CARD);
        v.setBackground(bg);
        v.setOnFocusChangeListener((view, has) -> {
            bg.setColor(has ? CARD_FOCUS : CARD);
            bg.setStroke(has ? dp(3) : 0, GOLD);
            for (int i = 0; i < texts.length; i++) {
                if (texts[i] == null) continue;
                texts[i].setTextColor(has ? (colours[i] == GOLD ? Color.rgb(140, 100, 30) : TEXT_ON_FOCUS) : colours[i]);
            }
            view.animate().scaleX(has ? 1.02f : 1f).scaleY(has ? 1.02f : 1f).setDuration(120);
        });
    }

    private LinearLayout pageColumn(int title) {
        LinearLayout list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        list.setPadding(0, dp(14), dp(6), dp(10));
        LinearLayout head = row();
        head.setClipChildren(false);
        head.setClipToPadding(false);
        // A back arrow for touch (no controller: B and the D-pad aren't there, and Android's
        // back gesture isn't obvious to everyone); it goes when a controller comes.
        TextView back = text("◀", 17, GOLD, true);
        back.setGravity(Gravity.CENTER);
        back.setIncludeFontPadding(false);
        back.setPadding(0, 0, dp(2), 0);
        GradientDrawable ring = new GradientDrawable();
        ring.setShape(GradientDrawable.OVAL);
        ring.setColor(CARD);
        ring.setStroke(dp(2), GOLD);
        back.setBackground(ring);
        LinearLayout.LayoutParams blp = new LinearLayout.LayoutParams(dp(44), dp(44));
        blp.rightMargin = dp(10);
        blp.topMargin = dp(4);
        blp.bottomMargin = dp(10);
        back.setLayoutParams(blp);
        back.setContentDescription(getString(R.string.hint_back));
        back.setOnClickListener(v -> goBack());
        back.setVisibility(controllerConnected() ? View.GONE : View.VISIBLE);
        backArrow = back;
        // At the right end of the title's line, under the right forefinger.
        TextView t = text(getString(title), 28, INK, true);
        t.setPadding(dp(4), 0, 0, dp(8));
        head.addView(t, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        head.addView(back);
        list.addView(head);
        return list;
    }

    private View backArrow;  // the current page's, if any

    private boolean controllerConnected() {
        android.hardware.input.InputManager im = (android.hardware.input.InputManager) getSystemService(INPUT_SERVICE);
        for (int id : im.getInputDeviceIds()) {
            android.view.InputDevice d = im.getInputDevice(id);
            if (d == null || d.isVirtual()) continue;
            int src = d.getSources();
            if ((src & android.view.InputDevice.SOURCE_GAMEPAD) == android.view.InputDevice.SOURCE_GAMEPAD
                    || (src & android.view.InputDevice.SOURCE_JOYSTICK) == android.view.InputDevice.SOURCE_JOYSTICK) {
                return true;
            }
        }
        return false;
    }

    // Controllers coming and going: the back arrow follows.
    private final android.hardware.input.InputManager.InputDeviceListener devices =
            new android.hardware.input.InputManager.InputDeviceListener() {
                private void update() {
                    if (backArrow != null) backArrow.setVisibility(controllerConnected() ? View.GONE : View.VISIBLE);
                }
                public void onInputDeviceAdded(int id) { update(); }
                public void onInputDeviceRemoved(int id) { update(); }
                public void onInputDeviceChanged(int id) { update(); }
            };

    private ScrollView scroll(View content) {
        ScrollView s = new ScrollView(this);
        s.setVerticalScrollBarEnabled(false);
        // Lists scroll inside their page (not over the footer); a little room keeps a focused
        // row's highlight clear of the edges.
        s.setClipChildren(true);
        s.addView(content);
        return s;
    }

    private LinearLayout.LayoutParams listItem() {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin = dp(8);
        lp.leftMargin = dp(20);
        lp.rightMargin = dp(24);
        return lp;
    }

    private LinearLayout row() {
        LinearLayout r = new LinearLayout(this);
        r.setOrientation(LinearLayout.HORIZONTAL);
        r.setGravity(Gravity.CENTER_VERTICAL);
        return r;
    }

    private TextView text(String s, int sp, int colour, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp * uiScale);
        t.setTextColor(colour);
        if (bold) t.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        return t;
    }

    private LinearLayout.LayoutParams weighted(int height, float weight, int top, int right) {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, height, weight);
        lp.topMargin = top;
        lp.rightMargin = right;
        return lp;
    }

    private static FrameLayout.LayoutParams match() {
        return new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
    }

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density * uiScale);
    }

    private static int wrap(int v, int n) {
        return ((v % n) + n) % n;
    }

    private String version() {
        try {
            return getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
        } catch (Exception e) {
            return "?";
        }
    }

    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController c = getWindow().getInsetsController();
            if (c != null) {
                c.hide(WindowInsets.Type.systemBars());
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        }
    }
}
