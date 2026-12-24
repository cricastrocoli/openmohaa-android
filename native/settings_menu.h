// The settings menu inside the game (part of android_input.cpp, which includes it): the
// launcher's settings that can change while playing, over the game's own pause menu. Y on a
// controller, or its button at the top right (touch, mouse), opens it. A change applies at once
// and is kept in the launcher's settings: by GameActivity.saveSetting on Android, through the
// file named by RP_SETTINGS_FILE on the Steam Deck (the launcher reads it when the game ends).
//
// Drawn with the game's own fonts (Latin-1), so the texts here are UTF-8 turned into Latin-1.
// Layout in units of 1/480 of the screen's height, whatever its shape.

typedef struct { const char *value, *en, *pt; } SmChoice;
typedef struct {
    const char* key;     // the launcher's name for it
    const char* cvar;
    const char *en, *pt, *descEn, *descPt;
    const SmChoice* choices;
    int count;
} SmOption;

#define SM_N(a) ((int) (sizeof(a) / sizeof((a)[0])))
static const SmChoice smOnOff[] = {{"0", "Off", "Desligado"}, {"1", "On", "Ligado"}};
static const SmChoice smOnOffF[] = {{"0", "Off", "Desligada"}, {"1", "On", "Ligada"}};  // (feminine)
static const SmChoice smFps[] = {{"30", "30 FPS", "30 FPS"}, {"60", "60 FPS", "60 FPS"}, {"90", "90 FPS", "90 FPS"},
                                 {"120", "120 FPS", "120 FPS"}, {"0", "Unlimited", "Sem limite"}};
static const SmChoice smDetail[] = {{"1", "Original", "Original"}, {"2", "Far (2x)", "Longe (2x)"},
                                    {"4", "Farthest (4x)", "Mais longe (4x)"}};
static const SmChoice smAim[] = {{"0.5", "50%", "50%"}, {"0.6", "60%", "60%"}, {"0.7", "70%", "70%"},
                                 {"0.8", "80%", "80%"}, {"0.9", "90%", "90%"}, {"1", "100%", "100%"},
                                 {"1.1", "110%", "110%"}, {"1.2", "120%", "120%"}, {"1.3", "130%", "130%"},
                                 {"1.4", "140%", "140%"}, {"1.5", "150%", "150%"}};
static const SmChoice smRumble[] = {{"0", "Off", "Desligada"}, {"1", "Light", "Fraca"}, {"2", "Strong", "Forte"}};
static const SmChoice smLean[] = {{"0", "Hold", "Segurar"}, {"1", "Tap", "Tocar"}};
#ifdef __ANDROID__
// rp_gyro_level: the launcher's choice (GyroAim.SENSITIVITY); -1 on a device without a gyro.
static const SmChoice smGyro[] = {{"0", "Automatic", "Automático"}, {"1", "Off", "Desligada"}, {"2", "Low", "Baixa"},
                                  {"3", "Medium", "Média"}, {"4", "High", "Alta"}};
#else
static const SmChoice smGyro[] = {{"0", "Off", "Desligada"}, {"0.75", "Low", "Baixa"}, {"1.5", "Medium", "Média"},
                                  {"2.5", "High", "Alta"}};
static const SmChoice smTrackpad[] = {{"15", "25%", "25%"}, {"30", "50%", "50%"}, {"45", "75%", "75%"},
                                      {"60", "100%", "100%"}, {"75", "125%", "125%"}, {"90", "150%", "150%"},
                                      {"120", "200%", "200%"}, {"150", "250%", "250%"}};
#endif

#ifdef __ANDROID__
#define SM_KEY(android, deck) android
#else
#define SM_KEY(android, deck) deck
#endif
static const SmOption smOptions[] = {
    {SM_KEY("frameRate", "fps"), "com_maxfps", "Frame rate", "Taxa de quadros",
     "Lower saves battery and heat.", "Menor poupa bateria e esquenta menos.", smFps, SM_N(smFps)},
    {SM_KEY("detailDistance", "detail"), "rp_loddistance", "Object detail distance", "Distância dos detalhes",
     "How far away models switch to their simpler versions. Farther draws more.",
     "A que distância os modelos trocam para versões mais simples. Mais longe desenha mais.", smDetail, SM_N(smDetail)},
    {SM_KEY("aimSpeed", "aim"), "rp_aim_scale", "Aim speed", "Velocidade da mira",
     SM_KEY("How fast the stick and the touch screen turn the view.", "How fast the right stick turns the view."),
     SM_KEY("A velocidade com que o analógico e o toque giram a visão.", "A velocidade com que o analógico direito gira a visão."), smAim, SM_N(smAim)},
    {SM_KEY("invertAim", "invert"), "rp_aim_invert", "Invert vertical aim", "Inverter mira vertical",
     "Pushing up looks down.", "Empurrar para cima olha para baixo.", smOnOff, 2},
    {SM_KEY("aimAssist", "aimassist"), "rp_aimassist", "Aim assist", "Mira assistida",
     "In the campaign: aiming slows down and follows an enemy under the crosshair.",
     "Na campanha: a mira desacelera e acompanha o inimigo que está sob ela.", smOnOffF, 2},
    {SM_KEY("gyroMode", "gyro"), SM_KEY("rp_gyro_level", "rp_gyro"), "Gyro aiming", "Mira por giroscópio",
     "Turn or tilt the device to aim.", "Gire ou incline o aparelho para mirar.", smGyro, SM_N(smGyro)},
#ifndef __ANDROID__
    {"trackpad_speed", "rp_trackpad", "Right trackpad aim speed", "Mira no trackpad direito",
     "How far a swipe on the right trackpad turns the view.",
     "O quanto deslizar no trackpad direito gira a visão.", smTrackpad, SM_N(smTrackpad)},
#endif
    {"rumble", "rp_rumble", "Rumble", "Vibração",
     "When you fire, get hit or something explodes nearby.",
     "Quando você atira, leva um tiro ou algo explode perto.", smRumble, SM_N(smRumble)},
    {SM_KEY("leanToggle", "lean_toggle"), "rp_lean_toggle", "Lean", "Inclinar",
     "Hold the button, or tap once to lean and again to stand straight.",
     "Segure o botão, ou toque uma vez para inclinar e outra para voltar.", smLean, 2},
    {SM_KEY("campaignLean", "campaign_lean"), "g_splean", "Lean in the campaign", "Inclinar na campanha",
     "Allied Assault's campaign has no leaning of its own.",
     "A campanha do Allied Assault não tem inclinação própria.", smOnOff, 2},
    {SM_KEY("garandReload", "garand"), "g_garandreload", "Reload the rifle at any time",
     "Recarregar o rifle a qualquer hora", "The M1 Garand, with a partial clip, in the campaign.",
     "O M1 Garand, com o pente pela metade, na campanha.", smOnOff, 2},
};

static bool smOpen, smAllowed;   // open; the game's pause menu is up, so it can be opened
static int smFocus;              // which of the options shown
static bool smSwallow[MAX_KEYS]; // a press taken here: its release is too
static float smSX = 1, smSY = 1, smW = 640;  // pixels per unit, the width in units

static bool smPt(void) {
    static cvar_t* lang = Cvar_Get("rp_lang", "en", 0);
    return !Q_stricmp(lang->string, "pt");
}

static bool smShown(const SmOption* o) {
    if (!strcmp(o->cvar, "g_splean")) return Cvar_VariableIntegerValue("com_target_game") == 0;
    if (!strcmp(o->cvar, "rp_gyro_level")) return Cvar_VariableIntegerValue("rp_gyro_level") >= 0;
    return true;
}

static int smList(const SmOption** out) {
    int n = 0;
    for (int i = 0; i < SM_N(smOptions); i++) if (smShown(&smOptions[i])) out[n++] = &smOptions[i];
    return n;
}

// The choice in use: the nearest, as the player may have typed another value in the console.
static int smCurrent(const SmOption* o) {
    float v = Cvar_VariableValue(o->cvar), best = 1e9f;
    int at = 0;
    for (int i = 0; i < o->count; i++) {
        float d = fabsf((float) atof(o->choices[i].value) - v);
        if (d < best) { best = d; at = i; }
    }
    return at;
}

static void smSave(const char* key, int index) {
#ifdef __ANDROID__
    JNIEnv* env = (JNIEnv*) SDL_AndroidGetJNIEnv();
    jobject activity = (jobject) SDL_AndroidGetActivity();
    if (!env || !activity) return;
    jclass c = env->GetObjectClass(activity);
    jmethodID m = env->GetMethodID(c, "saveSetting", "(Ljava/lang/String;I)V");
    if (m) {
        jstring k = env->NewStringUTF(key);
        env->CallVoidMethod(activity, m, k, (jint) index);
        env->DeleteLocalRef(k);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(c);
    env->DeleteLocalRef(activity);
#else
    const char* path = getenv("RP_SETTINGS_FILE");
    FILE* f = path ? fopen(path, "a") : NULL;  // the last line for a setting is the one that counts
    if (!f) return;
    fprintf(f, "%s %d\n", key, index);
    fclose(f);
#endif
}

static void smChange(const SmOption* o, int dir) {
    int i = (smCurrent(o) + dir + o->count) % o->count;
    Cvar_Set(o->cvar, o->choices[i].value);
    smSave(o->key, i);
}

static void smClose(void) { smOpen = false; }

static void smMove(int d) {
    const SmOption* list[SM_N(smOptions)];
    int n = smList(list);
    smFocus = (smFocus + d + n) % n;
}

static void smAdjust(int d) {
    const SmOption* list[SM_N(smOptions)];
    int n = smList(list);
    if (smFocus < n) smChange(list[smFocus], d);
}

// ---- Layout: used to draw and to find what a touch or click is on --------------------------

#define SM_TOP 62.0f
#define SM_ROW 28.0f
#define SM_VALUE 190.0f  // the width of the value with its arrows
static float smPanelW(void) { return smW - 40 < 580 ? smW - 40 : 580; }
static float smLeft(void) { return (smW - smPanelW()) / 2; }
static void smButtonRect(float* x, float* y, float* w, float* h) {
    *w = 118; *h = 30; *x = smW - *w - 12; *y = 12;  // "Settings" on the pause menu, "Back" when open
}
static bool smIn(float px, float py, float x, float y, float w, float h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

static void smClick(float x, float y) {
    float bx, by, bw, bh;
    smButtonRect(&bx, &by, &bw, &bh);
    if (smIn(x, y, bx, by, bw, bh)) { smClose(); return; }
    const SmOption* list[SM_N(smOptions)];
    int n = smList(list);
    int row = (int) floorf((y - SM_TOP) / SM_ROW);
    float right = smLeft() + smPanelW();
    if (row < 0 || row >= n || x < smLeft() || x >= right) return;
    smFocus = row;
    // On the value: its left half steps back, its right half forward. The name only picks it.
    if (x >= right - SM_VALUE) smAdjust(x < right - SM_VALUE / 2 ? -1 : 1);
}

// ---- Input -----------------------------------------------------------------------------------

// Any key on its way to the game's menus (cl_keys.cpp). True: it was for this menu.
extern "C" int RP_SettingsKey(int key, int isDown) {
    if (key < 0 || key >= MAX_KEYS) return 0;
    if (!isDown) {
        bool taken = smSwallow[key];
        smSwallow[key] = false;
        return taken;
    }
    if (!smAllowed) return 0;
    float x = cl.mousex / smSX, y = cl.mousey / smSY;
    if (!smOpen) {
        float bx, by, bw, bh;
        smButtonRect(&bx, &by, &bw, &bh);
        if (key != K_MOUSE1 || !smIn(x, y, bx, by, bw, bh)) return 0;
        smOpen = true;
        smSwallow[key] = true;
        return 1;
    }
    switch (key) {
        case K_MOUSE1: smClick(x, y); break;
        case K_ESCAPE: smClose(); break;
        case K_UPARROW: case K_MWHEELUP: smMove(-1); break;
        case K_DOWNARROW: case K_MWHEELDOWN: smMove(1); break;
        case K_LEFTARROW: smAdjust(-1); break;
        case K_RIGHTARROW: case K_ENTER: smAdjust(1); break;
        case K_CONSOLE: return 0;
        default: break;
    }
    smSwallow[key] = true;  // nothing else reaches the menu behind
    return 1;
}

// A controller button in the menus. True: it was for this menu.
static bool settingsPad(int b, bool isDown, bool menuButton) {
    if (!smAllowed) return false;
    if (!smOpen) {
        if (b != B_Y || !isDown) return false;
        smOpen = true;
        return true;
    }
    if (!isDown) return b != B_A && b != B_RT;  // (a click begun before it opened still ends)
    if (menuButton) { smClose(); return true; }
    switch (b) {
        case B_UP: smMove(-1); break;
        case B_DOWN: smMove(1); break;
        case B_LEFT: smAdjust(-1); break;
        case B_A: case B_RIGHT: smAdjust(1); break;
        case B_B: case B_Y: case B_START: smClose(); break;
#ifndef __ANDROID__
        case B_RT: return false;  // the click of the trackpad's pointer
#endif
        default: break;
    }
    return true;
}

// The left stick and a D-pad held down step through the options, repeating.
static void settingsStick(void) {
    static int last;
    static Uint32 next;
    float x = axis(SDL_CONTROLLER_AXIS_LEFTX), y = axis(SDL_CONTROLLER_AXIS_LEFTY);
    int dir = 0;  // 1 up, 2 down, 3 left, 4 right; + 4 from the D-pad, whose first step is its press
    if (fabsf(y) > 0.6f && fabsf(y) >= fabsf(x)) dir = y < 0 ? 1 : 2;
    else if (fabsf(x) > 0.6f) dir = x < 0 ? 3 : 4;
    else if (down[B_UP]) dir = 5;
    else if (down[B_DOWN]) dir = 6;
    else if (down[B_LEFT]) dir = 7;
    else if (down[B_RIGHT]) dir = 8;
    Uint32 now = SDL_GetTicks();
    bool first = dir != last;
    last = dir;
    if (!dir) return;
    if (first) next = now + 400;
    else if ((Sint32) (now - next) < 0) return;
    else next = now + 110;
    if (first && dir > 4) return;
    switch ((dir - 1) % 4) {
        case 0: smMove(-1); break;
        case 1: smMove(1); break;
        case 2: smAdjust(-1); break;
        default: smAdjust(1); break;
    }
}

static bool settingsOpen(void) { return smOpen; }

// ---- Drawing ---------------------------------------------------------------------------------

static const char* smLatin1(const char* s) {
    static char out[256];
    int n = 0;
    for (; *s && n < (int) sizeof(out) - 1; s++) {
        unsigned char c = *s;
        if (c >= 0xC2 && c <= 0xC3 && s[1]) c = ((c & 3) << 6) | (*++s & 0x3F);
        out[n++] = c;
    }
    out[n] = 0;
    return out;
}

static float smTextW(fontheader_t* f, const char* s, float size) {
    if (!f || !f->sgl[0]) return 0;
    const fontheader_sgl_t* g = f->sgl[0];
    float w = 0;
    for (s = smLatin1(s); *s; s++) {
        int i = g->indirection[(unsigned char) *s];
        if (i >= 0 && i < 256) w += g->locations[i].size[0] * 256;
    }
    return w * size / g->height;
}

static void smText(fontheader_t* f, const char* s, float x, float y, float size, const float* color) {
    if (!f || !f->sgl[0]) return;
    float k = size / f->sgl[0]->height;
    const float scale[2] = {smSX * k, smSY * k};
    re.SetColor(color);
    re.DrawString(f, smLatin1(s), x / k, y / k, -1, scale);
}

static void smBox(float x, float y, float w, float h, const float* color) {
    re.SetColor(color);
    re.DrawBox(x * smSX, y * smSY, w * smSX, h * smSY);
}

static const float smGold[4] = {0.86f, 0.71f, 0.38f, 1}, smInk[4] = {0.93f, 0.91f, 0.84f, 1},
                   smDim[4] = {0.66f, 0.64f, 0.58f, 1}, smDark[4] = {0.05f, 0.06f, 0.05f, 0.93f},
                   smLine[4] = {0.86f, 0.71f, 0.38f, 0.22f}, smKey[4] = {0.10f, 0.11f, 0.09f, 0.88f};

static void smButton(fontheader_t* f, const char* padKey, const char* text) {
    float x, y, w, h;
    smButtonRect(&x, &y, &w, &h);
    smBox(x, y, w, h, smKey);
    smBox(x, y + h - 1.5f, w, 1.5f, smGold);
    float kw = pad ? smTextW(f, padKey, 15) + 7 : 0, tw = smTextW(f, text, 15);
    float tx = x + (w - kw - tw) / 2;
    if (pad) smText(f, padKey, tx, y + 7, 15, smGold);
    smText(f, text, tx + kw, y + 7, 15, smInk);
}

// Called last by UI_Update (cl_ui.cpp), over the game's menus. pauseMenu: the menu shown is
// the one opened in play.
extern "C" void RP_SettingsDraw(int pauseMenu) {
    smAllowed = pauseMenu && clc.state == CA_ACTIVE && !(Key_GetCatcher() & KEYCATCH_CONSOLE) && !UI_ConsoleIsVisible();
    if (!smAllowed) { smOpen = false; return; }

    const float W = cls.glconfig.vidWidth, H = cls.glconfig.vidHeight;
    // Menus in 4:3: the renderer squeezes the 2D picture into a centred 4:3 area.
    static cvar_t* pillarbox = Cvar_Get("r_pillarbox2d", "0", CVAR_TEMP);
    smW = pillarbox->integer && W * 3 > H * 4 ? 640 : 480 * W / H;
    smSX = W / smW;
    smSY = H / 480;

    fontheader_t *big = re.LoadFont("handle-23"), *mid = re.LoadFont("handle-18"), *small = re.LoadFont("verdana-14");
    const bool pt = smPt();
    re.Set2DWindow(0, 0, (int) W, (int) H, 0, W, H, 0, -1, 1);
    re.Scissor(0, 0, (int) W, (int) H);

    if (!smOpen) {
        smButton(mid, "Y", pt ? "Ajustes" : "Settings");
    } else {
        const SmOption* list[SM_N(smOptions)];
        int n = smList(list);
        if (smFocus >= n) smFocus = n - 1;
        const float L = smLeft(), PW = smPanelW(), right = L + PW;
        smBox(0, 0, smW, 480, smDark);
        smText(big, pt ? "Ajustes" : "Settings", L, 20, 25, smGold);
        smBox(L, 52, PW, 1, smLine);
        smButton(mid, "B", pt ? "Voltar" : "Back");
        for (int i = 0; i < n; i++) {
            const SmOption* o = list[i];
            const float y = SM_TOP + i * SM_ROW;
            const bool focus = i == smFocus;
            if (focus) {
                smBox(L - 8, y, PW + 16, SM_ROW - 2, smLine);
                smBox(L - 8, y, 2.5f, SM_ROW - 2, smGold);
            }
            smText(mid, pt ? o->pt : o->en, L, y + 5, 17, focus ? smInk : smDim);
            const SmChoice* c = &o->choices[smCurrent(o)];
            const char* v = pt ? c->pt : c->en;
            const float mx = right - SM_VALUE / 2;
            smText(mid, v, mx - smTextW(mid, v, 17) / 2, y + 5, 17, focus ? smGold : smInk);
            smText(mid, "<", right - SM_VALUE + 6, y + 5, 17, focus ? smGold : smDim);
            smText(mid, ">", right - 6 - smTextW(mid, ">", 17), y + 5, 17, focus ? smGold : smDim);
        }
        const float foot = SM_TOP + n * SM_ROW + 8;
        smBox(L, foot, PW, 1, smLine);
        smText(small, pt ? list[smFocus]->descPt : list[smFocus]->descEn, L, foot + 9, 13, smInk);
        smText(small, pt ? "Resolução, gráficos, brilho e botões ficam no launcher."
                         : "Resolution, graphics, brightness and buttons are in the launcher.", L, foot + 28, 13, smDim);
    }
    re.SetColor(NULL);
    // The pointer, drawn by the game under this (on the Deck with a mouse, the system draws it).
    if (IN_IsCursorActive() && (!smOpen || !pad)) {
        re.DrawStretchPic(cl.mousex, cl.mousey, 32, 32, 0, 0, 1, 1, re.RegisterShaderNoMip("gfx/2d/mouse_cursor.tga"));
    }
}
