// mhui: shared menu framework for Forge plugins.
// Own code. Kat's KatEquipmentBox was studied as a layout reference only.
//
// Use: #include "../../mhui/mhui.c" once in a plugin. Everything is static, so each plugin carries its own copy and
// state and two plugins with mhui don't clash. mhui declares the ImGui / Forge functions it uses (mu32 / MuiV2 types),
// so a plugin that includes it must not declare those same functions itself.
//
// Coordinates: every call takes DESIGN units, a 1280 x 720 screen. mhui scales them uniformly to the real window and
// centres the result (k = min(W/1280, H/720)). Text sizes are design pixels too (16 = body text).
//
// Frame:   mui_frame_begin(dt) once per ImGui frame before drawing (reads the window size, polls input);
//          then draw; nothing to end.
// Screen:  mui_open() / mui_close(): while open (and after closing, until every button is let go) the game's own
//          input is held off. Call mui_block_install() once from forge_onInit.
// Input:   g_mui_in.dx / dy (-1, 0, +1 with key repeat, d-pad, left stick, arrows), g_mui_in.pressed[MUI_BTN_*].
//          Confirm = the bottom button, Cancel = the right button, whatever the pad.
// Draw:    panels, banners, rows, icon wells, cursor, bars, text, dividers, modal overlays, a prompt bar.
// Widgets: MuiList (vertical list with scrolling), MuiGrid (cells with paging).
// Theme:   mui_set_theme(&MUI_THEME_SLATE) or &MUI_THEME_PARCHMENT (or your own MuiTheme).
// Glyphs:  mui_set_glyphs(MUI_GLYPH_PS / _XBOX / _SWITCH): drawn shapes, no texture needed.
#ifndef MHUI_H
#define MHUI_H

#ifndef MUI_TYPES_DONE
typedef unsigned int mu32; typedef unsigned short mu16; typedef unsigned char mu8;
#endif

#define MUI_RGBA(r, g, b, a) ((mu32)(r) | ((mu32)(g) << 8) | ((mu32)(b) << 16) | ((mu32)(a) << 24))   /* ImGui's ABGR word */
#define MUI_DW 1280.0f
#define MUI_DH 720.0f

typedef struct { float x, y, w, h; } MuiRect;
static inline MuiRect mui_r(float x, float y, float w, float h) { MuiRect r = {x, y, w, h}; return r; }
static inline MuiRect mui_rr(float x0, float y0, float x1, float y1) { MuiRect r = {x0, y0, x1 - x0, y1 - y0}; return r; }

// ---- logical buttons (mapped from Forge's Nintendo-order bits; positions, not letters)
enum {
    MUI_BTN_CONFIRM,   // bottom face button (Forge bit 1, Nintendo B)
    MUI_BTN_CANCEL,    // right face button (bit 0, Nintendo A)
    MUI_BTN_NORTH,     // top face button (bit 2, Nintendo X)
    MUI_BTN_WEST,      // left face button (bit 3, Nintendo Y)
    MUI_BTN_L3, MUI_BTN_R3, MUI_BTN_L1, MUI_BTN_R1, MUI_BTN_L2, MUI_BTN_R2,
    MUI_BTN_PLUS,      // Options / Menu
    MUI_BTN_MINUS,     // Create / View
    MUI_BTN_N,
    MUI_GLYPH_DPAD = MUI_BTN_N,   // prompt-only glyphs
    MUI_GLYPH_LSTICK, MUI_GLYPH_RSTICK, MUI_GLYPH_L1R1, MUI_GLYPH_UPDOWN,
    MUI_GLYPH_N
};
enum { MUI_GLYPH_PS, MUI_GLYPH_XBOX, MUI_GLYPH_SWITCH };

typedef struct {
    int dx, dy;                 // one step per press, then repeats while held
    mu8 pressed[MUI_BTN_N];     // this frame (pad or keyboard)
    mu8 held[MUI_BTN_N];
    float rx, ry;               // right stick (-1..1)
    int any_held;               // any button or menu key down (for the block tail)
} MuiInput;

// ---- theme: colours (ImGui ABGR words, use MUI_RGBA) and sizes
typedef struct {
    const char *name;
    mu32 backdrop;              // whole screen behind the frame (0: none)
    mu32 frame, frame_edge, frame_accent;   // the outer frame
    float frame_round;
    mu32 panel, panel_edge;     // inner panels
    float panel_round;
    mu32 banner, banner_edge, banner_text, banner_accent;
    float banner_round;
    mu32 text, text_dim, text_hi, text_shadow;
    int text_engrave;           // 1: light copy 1 px below the ink (parchment look); 0: dark drop shadow
    mu32 row, row_sel, row_edge, row_dim;
    float row_round;
    mu32 well, well_edge;
    mu32 cursor, cursor_inner;
    float cursor_th;
    mu32 divider;
    mu32 bar_back, prompt_back, prompt_text;
    mu32 modal_dim;
    mu32 good, bad, warn, accent;
    int spr_frame, spr_panel, spr_banner;   // atlas sprites (mui_atlas_load), -1: flat colour
    float spr_tile;             // design px per tile of spr_frame / spr_panel
} MuiTheme;

// ---- list / grid state (owned by the caller)
typedef struct { int cur, top, n, vis; } MuiList;          // vis = rows on screen
typedef struct { int cur, cols, n, top_row, vis_rows; } MuiGrid;

#endif
