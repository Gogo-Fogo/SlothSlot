// SlothSlot app: auto-launch on/off, and (CIA build) install, update and remove the HOME Menu patch.
//
// Drawn with citro2d. The top screen is stereoscopic: every layer has a depth, from the dark
// background behind the screen to the sloth popping out of it, and the 3D slider scales the effect.
// The bottom screen has touch buttons that mirror the physical ones.
#include <3ds.h>
#include <citro2d.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "lumaconfig.h"
#include "setting.h"
#include "ui_t3x.h"
#include "version.h"

#ifdef SLOTHSLOT_INSTALLER
#include "installer.h"
static InstallState installState;
static unsigned homeVersion;
static bool changedFiles;   // installed, updated or removed this session: restart to apply
static bool confirmRemove;  // Y pressed once
#endif

typedef struct {
    bool enabled;
    Result readResult, writeResult;
    int patching;  // Luma "game patching": 1 on, 0 off, -1 unknown
} Status;

// ---------------------------------------------------------------- settings and files

// FS reports "already exists" with FS-specific codes, so check by opening instead.
static Result ensureDirectory(FS_Archive archive, const char* name) {
    FS_Path path = fsMakePath(PATH_ASCII, name);
    Handle dir;
    if (R_SUCCEEDED(FSUSER_OpenDirectory(&dir, archive, path))) {
        FSDIR_Close(dir);
        return 0;
    }
    return FSUSER_CreateDirectory(archive, path, 0);
}

static bool exists(FS_Archive archive, const char* name) {
    Handle file;
    if (R_FAILED(FSUSER_OpenFile(&file, archive, fsMakePath(PATH_ASCII, name), FS_OPEN_READ, 0))) return false;
    FSFILE_Close(file);
    return true;
}

// Earlier builds were called AutoCart and kept their off switch in the SD root. Their status
// logs (/AutoCart.txt, /3ds/SlothSlot/status.txt) are no longer written by anything.
static void migrate(void) {
    FS_Archive sd;
    if (R_FAILED(FSUSER_OpenArchive(&sd, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, NULL)))) return;
    if (exists(sd, "/AutoCart.off") && R_SUCCEEDED(ensureDirectory(sd, "/3ds")) &&
        R_SUCCEEDED(ensureDirectory(sd, SLOTHSLOT_DIR)) &&
        (exists(sd, SLOTHSLOT_OFF_PATH) ||
         R_SUCCEEDED(FSUSER_CreateFile(sd, fsMakePath(PATH_ASCII, SLOTHSLOT_OFF_PATH), 0, 0))))
        FSUSER_DeleteFile(sd, fsMakePath(PATH_ASCII, "/AutoCart.off"));
    FSUSER_DeleteFile(sd, fsMakePath(PATH_ASCII, "/AutoCart.txt"));
    FSUSER_DeleteFile(sd, fsMakePath(PATH_ASCII, SLOTHSLOT_DIR "/status.txt"));
    FSUSER_CloseArchive(sd);
}

static Result writeSetting(bool enabled) {
    FS_Archive sd;
    Result result = FSUSER_OpenArchive(&sd, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, NULL));
    if (R_FAILED(result)) return result;
    FS_Path path = fsMakePath(PATH_ASCII, SLOTHSLOT_OFF_PATH);
    if (enabled) {
        result = FSUSER_DeleteFile(sd, path);
        if (R_SUMMARY(result) == RS_NOTFOUND) result = 0;
    } else {
        result = ensureDirectory(sd, "/3ds");
        if (R_SUCCEEDED(result)) result = ensureDirectory(sd, SLOTHSLOT_DIR);
        if (R_SUCCEEDED(result) && !exists(sd, SLOTHSLOT_OFF_PATH)) result = FSUSER_CreateFile(sd, path, 0, 0);
    }
    FSUSER_CloseArchive(sd);
    return result;
}

static void readLuma(Status* s) {
    static char text[4096];
    s->patching = -1;
    FILE* file = fopen("sdmc:/luma/config.ini", "r");
    if (!file) return;
    size_t n = fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    text[n] = 0;
    s->patching = lumaFlag(text, "enable_game_patching");
}

static void refresh(Status* s) {
    s->readResult = slothSlotReadSetting(&s->enabled);
    readLuma(s);
}

// ---------------------------------------------------------------- what the screens show

enum { STYLE_PRIMARY, STYLE_NORMAL, STYLE_DANGER };
typedef struct {
    u32 key;
    const char* glyph;  // the system font's button icons
    char label[40];
    int style;
} Action;

#define GLYPH_A "\xEE\x80\x80"
#define GLYPH_B "\xEE\x80\x81"
#define GLYPH_X "\xEE\x80\x82"
#define GLYPH_Y "\xEE\x80\x83"

static void addAction(Action* list, int* n, u32 key, const char* glyph, const char* label, int style) {
    list[*n].key = key;
    list[*n].glyph = glyph;
    snprintf(list[*n].label, sizeof(list[*n].label), "%s", label);
    list[*n].style = style;
    (*n)++;
}

static int buildActions(const Status* s, Action* list) {
    int n = 0;
    bool readOk = R_SUCCEEDED(s->readResult);
#ifdef SLOTHSLOT_INSTALLER
    bool lumaOff = s->patching == 0;
    if (confirmRemove) {
        addAction(list, &n, KEY_Y, GLYPH_Y, "Remove SlothSlot", STYLE_DANGER);
        addAction(list, &n, KEY_B, GLYPH_B, "Cancel", STYLE_NORMAL);
        return n;
    }
    if ((installState == INSTALL_NEEDED || installState == INSTALL_MERGE) && !lumaOff)
        addAction(list, &n, KEY_A, GLYPH_A, "Install SlothSlot", STYLE_PRIMARY);
    else if (installState == INSTALL_UPGRADE && !lumaOff)
        addAction(list, &n, KEY_A, GLYPH_A, "Update SlothSlot", STYLE_PRIMARY);
    else if (installState == INSTALL_ERROR)
        addAction(list, &n, KEY_A, GLYPH_A, "Check again", STYLE_PRIMARY);
    if (installState == INSTALL_READY && readOk)
        addAction(list, &n, KEY_A, GLYPH_A, s->enabled ? "Turn auto-launch off" : "Turn auto-launch on", STYLE_PRIMARY);
    if (changedFiles) addAction(list, &n, KEY_X, GLYPH_X, "Restart", STYLE_NORMAL);
    if (installState == INSTALL_READY || installState == INSTALL_UPGRADE || installState == INSTALL_STALE)
        addAction(list, &n, KEY_Y, GLYPH_Y, "Uninstall", STYLE_NORMAL);
#else
    if (readOk)
        addAction(list, &n, KEY_A, GLYPH_A, s->enabled ? "Turn auto-launch off" : "Turn auto-launch on", STYLE_PRIMARY);
#endif
    addAction(list, &n, KEY_B, GLYPH_B, "Exit", STYLE_NORMAL);
    return n;
}

#define CREAM C2D_Color32(248, 241, 224, 255)
#define MUTED C2D_Color32(160, 184, 172, 255)
#define GREEN C2D_Color32(127, 209, 155, 255)
#define YELLOW C2D_Color32(242, 204, 110, 255)
#define RED C2D_Color32(240, 112, 100, 255)
#define INK C2D_Color32(14, 30, 24, 255)
#define PANEL C2D_Color32(6, 20, 16, 205)
#define PANEL_EDGE C2D_Color32(255, 255, 255, 22)

typedef struct {
    char text[120];
    u32 color;
} Message;

static Message buildMessage(const Status* s) {
    Message m = {"", MUTED};
#define SAY(c, ...) do { snprintf(m.text, sizeof(m.text), __VA_ARGS__); m.color = (c); return m; } while (0)
    if (R_FAILED(s->writeResult)) SAY(RED, "Couldn't save the setting (%08lX).", (unsigned long)(u32)s->writeResult);
    if (R_FAILED(s->readResult)) SAY(RED, "Couldn't read the setting (%08lX).", (unsigned long)(u32)s->readResult);
#ifdef SLOTHSLOT_INSTALLER
    if (confirmRemove) {
        if (installerHasOtherPatch()) SAY(YELLOW, "Remove only SlothSlot? Your other patch will stay.");
        SAY(YELLOW, "Remove the HOME Menu patch? Restart afterwards to finish.");
    }
    if (changedFiles) SAY(YELLOW, "Restart the console to apply the change.");
#endif
    if (s->patching == 0) SAY(YELLOW, "Turn on \"Enable game patching\": hold SELECT while powering on.");
    if (s->patching < 0) SAY(YELLOW, "Couldn't read Luma's settings. Game patching must be on.");
#ifdef SLOTHSLOT_INSTALLER
    switch (installState) {
    case INSTALL_CONFLICT: SAY(RED, "Another HOME Menu patch uses the same spot. SlothSlot won't replace it.");
    case INSTALL_UNSUPPORTED: SAY(RED, "SlothSlot needs the USA HOME Menu v%u (system 11.17).", (unsigned)SLOTHSLOT_HOME_VERSION);
    case INSTALL_STALE:
        if (installerHasOtherPatch()) SAY(RED, "The HOME Menu has changed. Remove SlothSlot; your other patch stays.");
        SAY(RED, "The HOME Menu has changed. Remove SlothSlot before you restart.");
    case INSTALL_ERROR: SAY(RED, "Couldn't check or write the SD card.");
    case INSTALL_NEEDED: SAY(MUTED, "Not installed yet.");
    case INSTALL_MERGE: SAY(MUTED, "Another HOME Menu patch is installed. SlothSlot can keep it.");
    case INSTALL_UPGRADE: SAY(MUTED, "An older version is installed.");
    case INSTALL_READY: break;
    }
#endif
    if (s->enabled) SAY(MUTED, "Insert a cartridge at the HOME Menu.");
    SAY(MUTED, "Auto-launch is off. The cartridge waits for you.");
#undef SAY
}

typedef struct {
    const char* label;
    char value[40];
    u32 color;
} Row;

static int buildRows(const Status* s, Row* rows) {
    int n = 0;
#ifdef SLOTHSLOT_INSTALLER
    rows[n].label = "HOME Menu";
    if (installState == INSTALL_UNSUPPORTED || installState == INSTALL_STALE) {
        if (homeVersion) snprintf(rows[n].value, sizeof(rows[n].value), "v%u, unsupported", homeVersion);
        else snprintf(rows[n].value, sizeof(rows[n].value), "Not USA");
        rows[n++].color = RED;
    } else {
        snprintf(rows[n].value, sizeof(rows[n].value), "USA 11.17");
        rows[n++].color = GREEN;
    }
#endif
    rows[n].label = "Luma game patching";
    snprintf(rows[n].value, sizeof(rows[n].value), "%s", s->patching == 1 ? "On" : s->patching == 0 ? "Off" : "Unknown");
    rows[n++].color = s->patching == 1 ? GREEN : s->patching == 0 ? RED : YELLOW;
#ifdef SLOTHSLOT_INSTALLER
    rows[n].label = "HOME patch";
    const char* v = "Installed";
    u32 c = GREEN;
    switch (installState) {
    case INSTALL_READY:
        if (changedFiles) { v = "Restart to apply"; c = YELLOW; }
        else if (installerHasOtherPatch()) { v = "Installed + other"; }
        break;
    case INSTALL_NEEDED: v = changedFiles ? "Removed" : "Not installed"; c = YELLOW; break;
    case INSTALL_MERGE: v = "Other patch (OK)"; c = YELLOW; break;
    case INSTALL_UPGRADE: v = "Update ready"; c = YELLOW; break;
    case INSTALL_CONFLICT: v = "Conflicts"; c = RED; break;
    case INSTALL_UNSUPPORTED: v = "Can't install"; c = RED; break;
    case INSTALL_STALE: v = "Out of date"; c = RED; break;
    case INSTALL_ERROR: v = "SD card error"; c = RED; break;
    }
    snprintf(rows[n].value, sizeof(rows[n].value), "%s", v);
    rows[n++].color = c;
#endif
    return n;
}

// ---------------------------------------------------------------- drawing helpers

static C2D_TextBuf textBuf;
static C2D_SpriteSheet sheet;
enum { IMG_BG, IMG_LEAVES, IMG_SLOTH };
static float eyeShift;  // pixels per depth unit for the eye being drawn: + left eye, - right eye

// Screen x for something at depth d: > 0 pops out of the screen, < 0 sits behind it.
static float dx(float x, float d) { return x + eyeShift * d; }

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float easeOut(float t) { t = clampf(t, 0, 1); return 1 - (1 - t) * (1 - t) * (1 - t); }
static float approach(float v, float target, float rate) { return v + (target - v) * rate; }

static u32 mix(u32 a, u32 b, float t) {
    t = clampf(t, 0, 1);
    u32 out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        float ca = (a >> shift) & 0xFF, cb = (b >> shift) & 0xFF;
        out |= (u32)(ca + (cb - ca) * t + 0.5f) << shift;
    }
    return out;
}

static u32 withAlpha(u32 color, float alpha) {
    return (color & 0x00FFFFFF) | ((u32)(((color >> 24) & 0xFF) * clampf(alpha, 0, 1)) << 24);
}

// A rounded rectangle from non-overlapping pieces, so translucent colours stay even.
static void roundRect(float x, float y, float w, float h, float r, u32 c) {
    if (w <= 0 || h <= 0) return;
    r = fminf(r, fminf(w, h) / 2);
    C2D_DrawRectSolid(x + r, y, 0.5f, w - 2 * r, h, c);
    C2D_DrawRectSolid(x, y + r, 0.5f, r, h - 2 * r, c);
    C2D_DrawRectSolid(x + w - r, y + r, 0.5f, r, h - 2 * r, c);
    const float cx[4] = {x + r, x + w - r, x + w - r, x + r};
    const float cy[4] = {y + r, y + r, y + h - r, y + h - r};
    for (int k = 0; k < 4; k++) {
        float start = (float)M_PI * (1.0f + 0.5f * k);
        for (int i = 0; i < 6; i++) {
            float a0 = start + (float)M_PI / 12 * i, a1 = a0 + (float)M_PI / 12;
            C2D_DrawTriangle(cx[k], cy[k], c, cx[k] + cosf(a0) * r, cy[k] + sinf(a0) * r, c,
                             cx[k] + cosf(a1) * r, cy[k] + sinf(a1) * r, c, 0.5f);
        }
    }
}

static void text(const char* s, float x, float y, float size, u32 color, u32 flags) {
    C2D_Text t;
    C2D_TextParse(&t, textBuf, s);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor | flags, x, y, 0.5f, size, size, color);
}

static void textWrapped(const char* s, float x, float y, float size, u32 color, float width) {
    C2D_Text t;
    C2D_TextParse(&t, textBuf, s);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, x, y, 0.5f, size, size, color, width);
}

static void image(int index, float x, float y, float sx, float sy) {
    C2D_DrawImageAt(C2D_SpriteSheetGetImage(sheet, index), x, y, 0.5f, NULL, sx, sy);
}

// ---------------------------------------------------------------- animation state

typedef struct {
    float t;            // seconds since start
    float awake;        // 0 asleep .. 1 awake, eased
    float knob;         // switch position, eased
    float hop;          // > 0 while hopping, counts down
    float shake;        // > 0 while shaking the head no
    float flash;        // > 0 after a success
    float dialog;       // 0 .. 1, the remove prompt
    float blinkUntil;   // eyes closed until this time
    float nextBlink;
    float listAge;      // seconds since the button list last changed, for the slide-in
    float press[8];     // per button: squish amount
    int touching;       // button under the stylus, -1 for none
    char listKey[64];   // detects a changed button list
} Anim;

static Anim anim = {.touching = -1, .nextBlink = 2.5f};

// ---------------------------------------------------------------- the top screen

#define SLOTH_X 14.0f
#define SLOTH_Y 70.0f
// Eye centres inside the 128x128 sloth sprite (from make_art.py's scene geometry).
static const float eyeX[2] = {50.2f, 77.8f};
static const float eyeY = 43.6f;

static void drawSloth(void) {
    const Anim* a = &anim;
    float awake = a->awake;
    float breathe = sinf(a->t * (1.2f + 0.8f * awake));
    float bob = breathe * (1.2f + 1.4f * awake);
    float hop = a->hop > 0 ? sinf((1 - a->hop) * (float)M_PI) * 16 : 0;
    float sy = 1 + 0.018f * breathe;
    if (a->hop > 0 && a->hop < 0.18f) sy -= (0.18f - a->hop) * 0.5f;  // a little squash on landing
    float sx = 2 - sy;
    float shake = a->shake > 0 ? sinf(a->t * 42) * 4 * a->shake : 0;
    float w = 128 * sx, h = 128 * sy;
    float x = dx(SLOTH_X + (128 - w) / 2 + shake, 5);
    float y = SLOTH_Y + (128 - h) + bob - hop;

    // Soft shadow on the "ground", further back than the sloth.
    float shadowW = 70 - hop * 1.2f;
    C2D_DrawEllipseSolid(dx(SLOTH_X + 64 - shadowW / 2, 2), SLOTH_Y + 122, 0.5f, shadowW, 10, C2D_Color32(0, 0, 0, 70));
    image(IMG_SLOTH, x, y, sx, sy);

    bool closed = awake < 0.5f || a->t < a->blinkUntil;
    if (closed) {
        u32 patch = C2D_Color32(58, 40, 30, 255), lid = C2D_Color32(150, 118, 92, 255);
        for (int i = 0; i < 2; i++) {
            float ex = x + eyeX[i] * sx, ey = y + eyeY * sy;
            C2D_DrawCircleSolid(ex, ey, 0.5f, 4.3f, patch);
            C2D_DrawRectSolid(ex - 3.4f, ey - 0.2f, 0.5f, 2.2f, 1.4f, lid);
            C2D_DrawRectSolid(ex - 1.1f, ey + 0.7f, 0.5f, 2.2f, 1.4f, lid);
            C2D_DrawRectSolid(ex + 1.2f, ey - 0.2f, 0.5f, 2.2f, 1.4f, lid);
        }
    }
    // Asleep: z's drift up from the head.
    if (awake < 0.99f) {
        for (int k = 0; k < 3; k++) {
            float phase = fmodf(a->t * 0.45f + k / 3.0f, 1.0f);
            float alpha = sinf(phase * (float)M_PI) * (1 - awake);
            text("z", dx(SLOTH_X + 100 + phase * 18, 6 + phase * 2), SLOTH_Y + 6 - phase * 34,
                 0.45f + phase * 0.35f, withAlpha(CREAM, alpha), 0);
        }
    }
}

static void drawTop(const Status* s) {
    const Anim* a = &anim;
    // Background behind the screen, oversized so the eye shift never shows an edge.
    image(IMG_BG, dx(-12, -8), -7, 1.06f, 1.06f);
    image(IMG_LEAVES, dx(-8 + sinf(a->t * 0.25f) * 3, -4), -5 + cosf(a->t * 0.2f) * 2, 1.04f, 1.04f);

    drawSloth();

    // Title.
    text("SlothSlot", dx(160, 1.5f), 14, 1.0f, CREAM, 0);
    text("v" SLOTHSLOT_VERSION_STRING, dx(388, 1.5f), 26, 0.45f, MUTED, C2D_AlignRight);

    // The auto-launch panel with its switch.
    float cx = dx(158, 2.5f), cy = 58;
    u32 edge = mix(PANEL_EDGE, withAlpha(GREEN, 0.9f), a->flash);
    roundRect(cx - 1, cy - 1, 232, 66, 13, edge);
    roundRect(cx, cy, 230, 64, 12, PANEL);
    text("Auto-launch", cx + 14, cy + 9, 0.5f, MUTED, 0);
    if (R_SUCCEEDED(s->readResult)) {
        text(s->enabled ? "On" : "Off", cx + 14, cy + 26, 0.85f, mix(CREAM, GREEN, a->knob), 0);
        float tx = cx + 158, ty = cy + 18;
        roundRect(tx, ty, 58, 28, 14, mix(C2D_Color32(70, 84, 78, 255), GREEN, a->knob));
        float kx = tx + 14 + a->knob * 30;
        C2D_DrawCircleSolid(kx + 1, ty + 15.5f, 0.5f, 11, C2D_Color32(0, 0, 0, 60));
        C2D_DrawCircleSolid(kx, ty + 14, 0.5f, 11, CREAM);
    } else {
        text("Unknown", cx + 14, cy + 26, 0.85f, RED, 0);
    }

    // Status rows.
    Row rows[4];
    int n = buildRows(s, rows);
    float ry = 134;
    for (int i = 0; i < n; i++, ry += 21) {
        text(rows[i].label, dx(166, 1), ry, 0.48f, MUTED, 0);
        text(rows[i].value, dx(386, 1), ry, 0.48f, rows[i].color, C2D_AlignRight);
        C2D_DrawCircleSolid(dx(160, 1), ry + 8, 0.5f, 2.6f, rows[i].color);
    }

    // One line of guidance, wrapped.
    Message m = buildMessage(s);
    textWrapped(m.text, dx(160, 0.5f), 200, 0.45f, m.color, 228);
}

// ---------------------------------------------------------------- the bottom screen

// Layout: the main action is a big tile at the top, a "how it works" strip (or the remove warning)
// fills the middle, and the other actions share a row at the bottom.
typedef struct { float x, y, w, h; } Rect;
#define ROW_Y 190.0f
#define ROW_H 40.0f

static bool hasHero(const Action* list, int n) { return n > 0 && list[0].style != STYLE_NORMAL; }

static void layout(const Action* list, int n, Rect* r) {
    int first = 0;
    if (hasHero(list, n)) {
        r[0] = (Rect){12, 10, 296, 92};
        first = 1;
    }
    int m = n - first;
    float gap = 8, w = (296 - gap * (m - 1)) / (m > 0 ? m : 1);
    for (int i = 0; i < m; i++) r[first + i] = (Rect){12 + i * (w + gap), ROW_Y, w, ROW_H};
}

static int buttonAt(const Action* list, int n, int px, int py) {
    Rect r[8];
    layout(list, n, r);
    for (int i = 0; i < n; i++)
        if (px >= r[i].x && px < r[i].x + r[i].w && py >= r[i].y && py < r[i].y + r[i].h) return i;
    return -1;
}

static bool removing(void) {
#ifdef SLOTHSLOT_INSTALLER
    return confirmRemove;
#else
    return false;
#endif
}

static bool isToggle(const Action* a) { return a->key == KEY_A && !strncmp(a->label, "Turn", 4); }

static const char* heroNote(const Action* a, const Status* s) {
    if (isToggle(a)) return s->enabled ? "Tap to turn it off" : "Tap to turn it on";
    if (!strcmp(a->label, "Install SlothSlot")) {
#ifdef SLOTHSLOT_INSTALLER
        if (installState == INSTALL_MERGE) return "Keeps your other HOME Menu patch";
#endif
        return "Adds one small HOME Menu patch";
    }
    if (!strcmp(a->label, "Update SlothSlot")) return "Replaces the older version";
    if (!strcmp(a->label, "Check again")) return "Reads the SD card again";
    if (a->style == STYLE_DANGER) return "Deletes the HOME Menu patch";
    return "";
}

// Where a squished, sliding-in element ends up this frame.
static Rect animated(Rect r, float press, float in, float squishBy) {
    float s = 1 - squishBy * press;
    Rect o = {0, 0, r.w * s, r.h * s};
    o.x = r.x + (r.w - o.w) / 2 + (1 - in) * 36;
    o.y = r.y + (r.h - o.h) / 2;
    return o;
}

static void drawHero(const Action* act, Rect r0, float press, float in, const Status* s) {
    const Anim* a = &anim;
    Rect r = animated(r0, press, in, 0.04f);
    bool toggle = isToggle(act);
    u32 fill = toggle ? mix(C2D_Color32(10, 26, 21, 232), C2D_Color32(22, 62, 46, 240), a->knob)
                      : act->style == STYLE_DANGER ? RED : GREEN;
    u32 ink = toggle ? CREAM : act->style == STYLE_DANGER ? C2D_Color32(40, 8, 6, 255) : INK;
    fill = mix(fill, C2D_Color32(255, 255, 255, (fill >> 24) & 0xFF), 0.15f * press);
    roundRect(r.x, r.y + 4, r.w, r.h, 16, withAlpha(C2D_Color32(0, 0, 0, 90), in));
    if (toggle) roundRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, 17, withAlpha(mix(PANEL_EDGE, GREEN, a->knob * 0.7f), in));
    roundRect(r.x, r.y, r.w, r.h, 16, withAlpha(fill, in));
    char note[64];
    snprintf(note, sizeof(note), "%s %s", act->glyph, heroNote(act, s));

    if (toggle) {
        text("Auto-launch", r.x + 18, r.y + 12, 0.5f, withAlpha(MUTED, in), 0);
        text(s->enabled ? "On" : "Off", r.x + 18, r.y + 30, 1.0f, withAlpha(mix(CREAM, GREEN, a->knob), in), 0);
        text(note, r.x + 18, r.y + r.h - 24, 0.45f, withAlpha(MUTED, in), 0);
        float tw = 88, th = 46, tx = r.x + r.w - 18 - tw, ty = r.y + (r.h - th) / 2;
        roundRect(tx, ty, tw, th, th / 2, withAlpha(mix(C2D_Color32(70, 84, 78, 255), GREEN, a->knob), in));
        float kx = tx + 23 + a->knob * (tw - 46), ky = ty + th / 2;
        C2D_DrawCircleSolid(kx + 1, ky + 2, 0.5f, 18, withAlpha(C2D_Color32(0, 0, 0, 70), in));
        C2D_DrawCircleSolid(kx, ky, 0.5f, 18, withAlpha(CREAM, in));
        return;
    }
    float cx = r.x + 46, cy = r.y + r.h / 2;
    C2D_DrawCircleSolid(cx, cy, 0.5f, 28, withAlpha(C2D_Color32(0, 0, 0, 34), in));
    u32 ic = withAlpha(ink, in);
    if (act->key == KEY_A) {  // install / update / check: an arrow dropping into a tray
        float bob = fabsf(sinf(a->t * 3.2f)) * -5;
        C2D_DrawRectSolid(cx - 4, cy - 15 + bob, 0.5f, 8, 15, ic);
        C2D_DrawTriangle(cx - 12, cy - 1 + bob, ic, cx + 12, cy - 1 + bob, ic, cx, cy + 11 + bob, ic, 0.5f);
        C2D_DrawRectSolid(cx - 15, cy + 15, 0.5f, 30, 3, ic);
    } else {  // remove: a bin
        C2D_DrawRectSolid(cx - 12, cy - 12, 0.5f, 24, 3, ic);
        C2D_DrawRectSolid(cx - 4, cy - 16, 0.5f, 8, 3, ic);
        roundRect(cx - 9, cy - 7, 18, 22, 3, ic);
    }
    text(act->label, r.x + 86, r.y + 22, 0.72f, withAlpha(ink, in), 0);
    text(note, r.x + 86, r.y + 52, 0.45f, withAlpha(ink, 0.75f * in), 0);
}

// "At HOME" > "Insert cartridge" > "It starts": the steps light up in turn while auto-launch is on.
static void drawSteps(const Status* s, float in) {
    const Anim* a = &anim;
    Rect p = {12, 112, 296, 68};
    p.x += (1 - in) * 36;
    roundRect(p.x, p.y, p.w, p.h, 14, withAlpha(PANEL, in));
    bool on = R_SUCCEEDED(s->readResult) && s->enabled;
    float cycle = fmodf(a->t / 1.1f, 3.0f);
    int active = on ? (int)cycle : -1;
    float phase = cycle - (int)cycle;
    static const char* captions[3] = {"At HOME", "Insert cartridge", "It starts"};
    float cw = p.w / 3;
    for (int i = 0; i < 3; i++) {
        float cx = p.x + cw * (i + 0.5f), cy = p.y + 24;
        float lit = i == active ? 1 : 0;
        u32 c = withAlpha(mix(MUTED, GREEN, lit), in * (on ? 1 : 0.45f));
        u32 hole = withAlpha(C2D_Color32(8, 24, 19, 255), in);
        if (i == 0) {  // a house
            C2D_DrawTriangle(cx - 13, cy - 1, c, cx + 13, cy - 1, c, cx, cy - 13, c, 0.5f);
            C2D_DrawRectSolid(cx - 9, cy - 1, 0.5f, 18, 13, c);
            C2D_DrawRectSolid(cx - 3, cy + 4, 0.5f, 6, 8, hole);
        } else if (i == 1) {  // a cartridge sliding into the slot
            float drop = lit ? easeOut(phase / 0.6f) * 8 : 0;
            roundRect(cx - 9, cy - 14 + drop, 18, 17, 3, c);
            C2D_DrawRectSolid(cx - 5, cy - 11 + drop, 0.5f, 10, 6, hole);
            C2D_DrawRectSolid(cx - 15, cy + 4, 0.5f, 30, 3, hole);
            C2D_DrawRectSolid(cx - 15, cy + 7, 0.5f, 30, 3, c);
        } else {  // play
            float pulse = lit ? sinf(phase * (float)M_PI) * 2 : 0;
            C2D_DrawCircleSolid(cx, cy, 0.5f, 12 + pulse, c);
            C2D_DrawTriangle(cx - 4, cy - 7, hole, cx - 4, cy + 7, hole, cx + 7, cy, hole, 0.5f);
        }
        text(captions[i], cx, p.y + 44, 0.42f, c, C2D_AlignCenter);
        if (i < 2) text(">", p.x + cw * (i + 1), cy - 9, 0.5f, withAlpha(MUTED, in * 0.6f), C2D_AlignCenter);
    }
}

// When there's no main action (unsupported HOME Menu, another patch in the way): say why instead.
static void drawInfo(const Status* s, float in) {
    Message m = buildMessage(s);
    Rect p = {12, 10 + (1 - in) * 10, 296, 170};
    roundRect(p.x, p.y, p.w, p.h, 16, withAlpha(PANEL, in));
    C2D_DrawCircleSolid(p.x + 40, p.y + 40, 0.5f, 16, withAlpha(m.color, in));
    text("!", p.x + 40, p.y + 28, 0.8f, withAlpha(INK, in), C2D_AlignCenter);
    textWrapped(m.text, p.x + 70, p.y + 26, 0.55f, withAlpha(CREAM, in), p.w - 90);
}

static void drawBottom(const Status* s, const Action* list, int n) {
    const Anim* a = &anim;
    eyeShift = 0;
    image(IMG_BG, -40, 0, 1, 1);
    image(IMG_LEAVES, -40 + sinf(a->t * 0.25f) * 3, cosf(a->t * 0.2f) * 2, 1, 1);
    C2D_DrawRectSolid(0, 0, 0.5f, 320, 240, C2D_Color32(0, 0, 0, (u8)(30 + 60 * a->dialog)));

    Rect r[8];
    layout(list, n, r);
    int first = 0;
    float in0 = easeOut(a->listAge / 0.28f);
    if (hasHero(list, n)) {
        drawHero(&list[0], r[0], a->press[0], in0, s);
        first = 1;
        float in1 = easeOut((a->listAge - 0.06f) / 0.28f);
        if (removing()) {
            Rect p = {12 + (1 - in1) * 36, 112, 296, 68};
            roundRect(p.x, p.y, p.w, p.h, 14, withAlpha(PANEL, in1));
#ifdef SLOTHSLOT_INSTALLER
            const char* note = installerHasOtherPatch()
                ? "Only SlothSlot's patch is removed. Your other HOME Menu patch stays in place. Restart to finish."
                : "SlothSlot's HOME Menu patch is deleted. Restart the console afterwards to finish.";
#else
            const char* note = "SlothSlot's HOME Menu patch is deleted. Restart the console afterwards to finish.";
#endif
            textWrapped(note, p.x + 16, p.y + 14, 0.48f, withAlpha(YELLOW, in1), p.w - 32);
        } else {
            drawSteps(s, in1);
        }
    } else {
        drawInfo(s, in0);
    }
    for (int i = first; i < n; i++) {
        float in = easeOut((a->listAge - 0.1f - (i - first) * 0.05f) / 0.28f);
        Rect b = animated(r[i], a->press[i], in, 0.08f);
        b.x = r[i].x + (r[i].w - b.w) / 2;
        b.y += (1 - in) * 20;
        u32 fill = mix(C2D_Color32(10, 26, 21, 230), C2D_Color32(60, 80, 72, 240), a->press[i]);
        roundRect(b.x - 1, b.y - 1, b.w + 2, b.h + 2, 13, withAlpha(PANEL_EDGE, in));
        roundRect(b.x, b.y + 3, b.w, b.h, 12, withAlpha(C2D_Color32(0, 0, 0, 70), in));
        roundRect(b.x, b.y, b.w, b.h, 12, withAlpha(fill, in));
        char label[56];
        snprintf(label, sizeof(label), "%s %s", list[i].glyph, list[i].label);
        float size = 0.55f * (1 - 0.08f * a->press[i]);
        text(label, b.x + b.w / 2, b.y + b.h / 2 - 9 * size / 0.55f, size, withAlpha(CREAM, in), C2D_AlignCenter);
    }
}

static void drawBusy(const char* what) {
    C2D_DrawRectSolid(0, 0, 0.5f, 320, 240, C2D_Color32(0, 0, 0, 150));
    roundRect(60, 92, 200, 56, 14, PANEL);
    text(what, 160, 108, 0.65f, CREAM, C2D_AlignCenter);
}

// ---------------------------------------------------------------- frames

static C3D_RenderTarget *topLeft, *topRight, *bottom;

static void frame(const Status* s, const Action* list, int n, const char* busy) {
    C2D_TextBufClear(textBuf);
    float slider = osGet3DSliderState();
#ifdef SLOTHSLOT_UI_EYE_TEST
    slider = SLOTHSLOT_UI_EYE_TEST;  // test builds only: show one eye's view at full depth on the 2D screen
#endif
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    u32 clear = C2D_Color32(7, 19, 16, 255);
    C2D_TargetClear(topLeft, clear);
    C2D_SceneBegin(topLeft);
    eyeShift = slider;
    drawTop(s);
    C2D_TargetClear(topRight, clear);
    C2D_SceneBegin(topRight);
    eyeShift = -slider;
    drawTop(s);
    C2D_TargetClear(bottom, clear);
    C2D_SceneBegin(bottom);
    drawBottom(s, list, n);
    if (busy) drawBusy(busy);
    C3D_FrameEnd(0);
}

static void animate(const Status* s, const Action* list, int n, float dt) {
    Anim* a = &anim;
    a->t += dt;
    bool on = R_SUCCEEDED(s->readResult) && s->enabled;
    a->awake = approach(a->awake, on ? 1 : 0, 0.08f);
    a->knob = approach(a->knob, on ? 1 : 0, 0.22f);
    a->hop = fmaxf(0, a->hop - dt / 0.55f);
    a->shake = fmaxf(0, a->shake - dt / 0.5f);
    a->flash = fmaxf(0, a->flash - dt / 0.8f);
#ifdef SLOTHSLOT_INSTALLER
    a->dialog = approach(a->dialog, confirmRemove ? 1 : 0, 0.2f);
#endif
    if (a->t > a->nextBlink) {
        a->blinkUntil = a->t + 0.13f;
        a->nextBlink = a->t + 2.5f + (float)(rand() % 300) / 100;
    }
    char key[64] = "";
    for (int i = 0; i < n && i < 8; i++) {
        size_t len = strlen(key);
        snprintf(key + len, sizeof(key) - len, "%c%c", list[i].glyph[2], list[i].label[0]);
    }
    if (strcmp(key, a->listKey)) {
        strcpy(a->listKey, key);
        a->listAge = 0;
        memset(a->press, 0, sizeof(a->press));
    }
    a->listAge += dt;
    for (int i = 0; i < 8; i++)
        a->press[i] = approach(a->press[i], i == a->touching ? 1 : 0, 0.35f);
}

// ---------------------------------------------------------------- main

int main(void) {
    gfxInitDefault();
    gfxSet3D(true);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    topLeft = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    topRight = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
    bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textBuf = C2D_TextBufNew(4096);
    sheet = C2D_SpriteSheetLoadFromMem(ui_t3x, ui_t3x_size);
    if (!sheet) svcBreak(USERBREAK_PANIC);

    migrate();
#ifdef SLOTHSLOT_INSTALLER
    const bool mounted = R_SUCCEEDED(romfsInit());
    homeVersion = homeMenuVersion();
    installState = mounted ? checkInstall() : INSTALL_ERROR;
#endif
    Status status = {0};
    refresh(&status);
    anim.awake = anim.knob = status.enabled ? 1 : 0;

    Action list[8];
    u64 last = osGetTime();
    while (aptMainLoop()) {
        int n = buildActions(&status, list);
        u64 now = osGetTime();
        float dt = fminf((now - last) / 1000.0f, 0.1f);
        last = now;

        hidScanInput();
        u32 down = hidKeysDown(), up = hidKeysUp();
        u32 pressed = down & (KEY_A | KEY_B | KEY_X | KEY_Y);
        touchPosition touch;
        hidTouchRead(&touch);
        if (down & KEY_TOUCH) anim.touching = buttonAt(list, n, touch.px, touch.py);
        else if ((hidKeysHeld() & KEY_TOUCH) && anim.touching >= 0 && buttonAt(list, n, touch.px, touch.py) != anim.touching)
            anim.touching = -1;  // slid off the button: cancel
        if ((up & KEY_TOUCH) && anim.touching >= 0) {
            pressed |= list[anim.touching].key;
            anim.touching = -1;
        }
        for (int i = 0; i < n; i++)
            if (pressed & list[i].key) anim.press[i] = 1;  // physical buttons squish their touch button too

        animate(&status, list, n, dt);
        frame(&status, list, n, NULL);
        if (!pressed) continue;

        status.writeResult = 0;
#ifdef SLOTHSLOT_INSTALLER
        if (confirmRemove) {
            confirmRemove = false;
            if (pressed & KEY_Y) {
                frame(&status, list, n, "Removing...");
                InstallState removed = uninstallSlothSlot();
                changedFiles |= removed == INSTALL_NEEDED;
                if (removed == INSTALL_NEEDED) anim.flash = 1;
                else anim.shake = 1;
                installState = checkInstall();
            }
            refresh(&status);
            continue;
        }
        bool lumaOff = status.patching == 0;
        if ((pressed & KEY_Y) &&
            (installState == INSTALL_READY || installState == INSTALL_UPGRADE || installState == INSTALL_STALE)) {
            confirmRemove = true;
            continue;
        }
        if ((pressed & KEY_X) && changedFiles) {
            frame(&status, list, n, "Restarting...");
            APT_HardwareResetAsync();
            continue;
        }
        if ((pressed & KEY_A) && installState != INSTALL_READY) {
            if ((installState == INSTALL_NEEDED || installState == INSTALL_MERGE || installState == INSTALL_UPGRADE) && !lumaOff) {
                frame(&status, list, n, installState == INSTALL_UPGRADE ? "Updating..." : "Installing...");
                installState = installSlothSlot();
                changedFiles |= installState == INSTALL_READY;
                if (installState == INSTALL_READY) { anim.hop = 1; anim.flash = 1; }
                else anim.shake = 1;
            } else if (installState == INSTALL_ERROR && mounted) {
                installState = checkInstall();
                if (installState == INSTALL_ERROR) anim.shake = 1;
            } else {
                anim.shake = 1;  // nothing A can do right now
            }
            refresh(&status);
            continue;
        }
#endif
        if (pressed & KEY_B) break;
        if (pressed & KEY_A) {
            status.readResult = slothSlotReadSetting(&status.enabled);
            if (R_SUCCEEDED(status.readResult)) status.writeResult = writeSetting(!status.enabled);
            Result write = status.writeResult;
            refresh(&status);
            status.writeResult = write;
            if (R_FAILED(write)) anim.shake = 1;
            else if (status.enabled) { anim.hop = 1; anim.flash = 1; }
        }
    }

#ifdef SLOTHSLOT_INSTALLER
    if (mounted) romfsExit();
#endif
    C2D_SpriteSheetFree(sheet);
    C2D_TextBufDelete(textBuf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
