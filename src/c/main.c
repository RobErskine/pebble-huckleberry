#include <pebble.h>

// Huckleberry for Pebble — read-only v1. (v1.2.0)
// The phone (pkjs) fetches GET /api/latest and sends four summary cards plus a
// set of "left" breakdown cards as compact pipe/newline strings. The watch
// renders four colored cards (diaper / feed / sleep / pump) with a live
// "time ago" computed from each card's epoch timestamp, and a read-only detail
// screen per card. No writing/logging in this version.

// ---- Colors that degrade to white on 2-color (B&W) displays ---------------
#define RND_INSET PBL_IF_ROUND_ELSE(14, 0)

// ---- Status codes (must match index.js) -----------------------------------
#define ST_LOADING     0
#define ST_OK          1
#define ST_NEED_CONFIG 2
#define ST_AUTH        3
#define ST_NET         4

// ---- Persist keys ---------------------------------------------------------
// persist_write_* caps at 256 bytes/key, so we store one Card struct per slot
// (each ~124B) rather than the full multi-card string. Left/breakdown cards are
// not cached — they refresh on the fetch fired at launch.
#define PK_CHILD      1
#define PK_BLOCKED    2    // ST_AUTH / ST_NEED_CONFIG while access is blocked
#define PK_CARD_BASE  10   // slot i uses PK_CARD_BASE + i

// ---- Buffer budgets (aplite is RAM-tight) ---------------------------------
#if defined(PBL_PLATFORM_APLITE)
  #define INBOX_SZ  1536
#else
  #define INBOX_SZ  2048
#endif

#define NUM_SLOTS   4
#define MAX_LEFT    6
#define CHILD_LEN   32
#define LABEL_LEN   24
#define DETAIL_LEN  64
#define AT_LEN      12
#define KEY_LEN     16

typedef struct {
  char key[KEY_LEN];
  char label[LABEL_LEN];
  char detail[DETAIL_LEN];
  char at[AT_LEN];
  time_t ts;
  bool present;
} Card;

// ---- Slot metadata: canonical order + color + icon ------------------------
typedef enum { ICON_DIAPER, ICON_DRIP, ICON_MOON, ICON_PUMP } IconType;

typedef struct {
  const char *title;
  IconType icon;
} SlotMeta;

static const SlotMeta SLOTS[NUM_SLOTS] = {
  { "Diaper", ICON_DIAPER },
  { "Feeding", ICON_DRIP },
  { "Sleep", ICON_MOON },
  { "Pump", ICON_PUMP },
};

static GColor slot_color(int slot) {
  switch (slot) {
    // A darker mustard/gold (not near-white pure yellow) so white text stays
    // legible; the other cards are already dark enough for white text.
    case 0: return PBL_IF_COLOR_ELSE(GColorLimerick, GColorWhite);
    case 1: return PBL_IF_COLOR_ELSE(GColorOrange, GColorWhite);
    case 2: return PBL_IF_COLOR_ELSE(GColorVividCerulean, GColorWhite);
    default: return PBL_IF_COLOR_ELSE(GColorLavenderIndigo, GColorWhite);
  }
}

// ---- State ----------------------------------------------------------------
static Window *s_summary_window;
static Window *s_detail_window;
static MenuLayer *s_menu_layer;
static Layer *s_detail_layer;
static Layer *s_warning_layer;

static char s_child[CHILD_LEN] = "";
static Card s_cards[NUM_SLOTS];
static Card s_left[MAX_LEFT];
static int  s_left_count = 0;
static int  s_status = ST_LOADING;
static bool s_have_data = false;
// ST_AUTH or ST_NEED_CONFIG once the phone reports it, else 0. Unlike s_status it
// survives ST_LOADING / ST_NET (and an app restart): only ST_OK clears it, so the
// warning doesn't flicker on each poll and old cards never pass for current data.
static int  s_blocked = 0;
static int  s_detail_slot = 0;
static time_t s_last_request = 0;

static int s_screen_h = 168;

// ---- String parsing helpers (compact pipe/newline transport) --------------
static void get_field(const char *row, int idx, char *out, size_t n) {
  int cur = 0;
  const char *p = row;
  size_t o = 0;
  while (*p && cur < idx) { if (*p == '|') cur++; p++; }
  while (*p && *p != '|' && *p != '\n' && o < n - 1) out[o++] = *p++;
  out[o] = '\0';
}

static long field_long(const char *row, int idx) {
  char b[24];
  get_field(row, idx, b, sizeof b);
  return atol(b);
}

// Parse one "key|label|detail|ts|at|present" row into a Card.
static void parse_card(const char *row, Card *c) {
  get_field(row, 0, c->key, KEY_LEN);
  get_field(row, 1, c->label, LABEL_LEN);
  get_field(row, 2, c->detail, DETAIL_LEN);
  c->ts = (time_t) field_long(row, 3);
  get_field(row, 4, c->at, AT_LEN);
  c->present = field_long(row, 5) != 0;
}

// Walk a newline-delimited buffer, calling fn(line) for each line.
static void parse_summary(const char *buf) {
  int slot = 0;
  const char *line = buf;
  while (*line && slot < NUM_SLOTS) {
    parse_card(line, &s_cards[slot]);
    slot++;
    const char *nl = strchr(line, '\n');
    if (!nl) break;
    line = nl + 1;
  }
}

static void parse_left(const char *buf) {
  s_left_count = 0;
  const char *line = buf;
  while (*line && s_left_count < MAX_LEFT) {
    // Skip empty lines.
    if (*line != '\n' && *line != '\0') {
      parse_card(line, &s_left[s_left_count]);
      if (s_left[s_left_count].key[0]) s_left_count++;
    }
    const char *nl = strchr(line, '\n');
    if (!nl) break;
    line = nl + 1;
  }
}

// ---- Live "time ago" ------------------------------------------------------
static void format_ago(time_t ts, char *out, size_t n) {
  if (ts <= 0) { snprintf(out, n, "--"); return; }
  time_t now = time(NULL);
  long d = (long)(now - ts);
  if (d < 0) d = 0;
  if (d < 60) snprintf(out, n, "just now");
  else if (d < 3600) snprintf(out, n, "%ldm ago", d / 60);
  else if (d < 86400) snprintf(out, n, "%ldh %ldm ago", d / 3600, (d % 3600) / 60);
  else snprintf(out, n, "%ldd %ldh ago", d / 86400, (d % 86400) / 3600);
}

// ---- Icons (drawn with primitives; scale to any display, work on B&W) -----
static void draw_icon(GContext *ctx, IconType icon, GRect r, GColor fg, GColor bg) {
  int cx = r.origin.x + r.size.w / 2;
  int cy = r.origin.y + r.size.h / 2;
  graphics_context_set_stroke_color(ctx, fg);
  graphics_context_set_fill_color(ctx, fg);
  graphics_context_set_stroke_width(ctx, 2);

  switch (icon) {
    case ICON_DIAPER: {
      // Filled diaper/brief silhouette: wide waist at top, two legs at the
      // bottom, with a crotch notch dipping up in the center.
      int left = r.origin.x;
      int right = r.origin.x + r.size.w;
      int top = r.origin.y + 4;
      int bot = r.origin.y + r.size.h - 2;
      GPoint pts[6] = {
        { left + 1,      top },          // top-left waistband
        { right - 1,     top },          // top-right waistband
        { right - 4,     bot },          // bottom-right (right leg)
        { cx + 2,        bot - 6 },      // inner right (crotch)
        { cx - 2,        bot - 6 },      // inner left (crotch)
        { left + 4,      bot },          // bottom-left (left leg)
      };
      GPathInfo info = { 6, pts };
      GPath *p = gpath_create(&info);
      graphics_context_set_fill_color(ctx, fg);
      gpath_draw_filled(ctx, p);
      gpath_destroy(p);
      // A thin waistband line for a little detail.
      graphics_context_set_stroke_color(ctx, bg);
      graphics_draw_line(ctx, GPoint(left + 3, top + 3), GPoint(right - 3, top + 3));
      break;
    }
    case ICON_DRIP: {
      // Teardrop: round bottom + tapered top.
      int rad = r.size.w / 3;
      int by = r.origin.y + r.size.h - rad - 1;
      graphics_fill_circle(ctx, GPoint(cx, by), rad);
      graphics_draw_line(ctx, GPoint(cx - rad, by - 2), GPoint(cx, r.origin.y + 2));
      graphics_draw_line(ctx, GPoint(cx + rad, by - 2), GPoint(cx, r.origin.y + 2));
      break;
    }
    case ICON_MOON: {
      // Crescent: full disc, then carve with a bg-colored disc offset.
      int rad = r.size.w / 2 - 1;
      graphics_fill_circle(ctx, GPoint(cx, cy), rad);
      graphics_context_set_fill_color(ctx, bg);
      graphics_fill_circle(ctx, GPoint(cx + rad / 2 + 1, cy - 2), rad);
      break;
    }
    case ICON_PUMP: {
      // Simple bottle: body + neck + angled handle.
      int bw = r.size.w / 2;
      GRect body = GRect(cx - bw / 2, cy, bw, r.size.h / 2 - 1);
      graphics_draw_round_rect(ctx, body, 2);
      GRect neck = GRect(cx - bw / 4, cy - 5, bw / 2, 5);
      graphics_draw_rect(ctx, neck);
      graphics_draw_line(ctx, GPoint(cx - bw / 4, cy - 5),
                         GPoint(r.origin.x + 1, cy - 8));
      break;
    }
  }
  graphics_context_set_stroke_width(ctx, 1);
}

// ---- Access warning (covers the whole screen while s_blocked) -------------
static void draw_warning(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  const char *title = s_blocked == ST_AUTH ? "Access code expired"
                                           : "Access code needed";
  const char *body = s_blocked == ST_AUTH
      ? "Create a new one on the dashboard, then paste it in settings on your phone."
      : "Create one on the dashboard, then paste it in settings on your phone.";
  GFont title_font = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  GFont body_font = fonts_get_system_font(FONT_KEY_GOTHIC_18);

  // Solid red on color, inverted (black on white) on B&W, so it can't be
  // mistaken for the normal black summary screen.
  graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorWhite));
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorWhite, GColorBlack));

  int x = PBL_IF_ROUND_ELSE(24, 8);
  GRect box = GRect(x, 0, b.size.w - 2 * x, b.size.h);
  int title_h = graphics_text_layout_get_content_size(
      title, title_font, box, GTextOverflowModeWordWrap, GTextAlignmentCenter).h;
  int body_h = graphics_text_layout_get_content_size(
      body, body_font, box, GTextOverflowModeWordWrap, GTextAlignmentCenter).h;
  int gap = 4;
  int y = (b.size.h - title_h - gap - body_h) / 2 - 4;  // -4: Gothic's top padding

  graphics_draw_text(ctx, title, title_font, GRect(x, y, box.size.w, title_h + 6),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, body, body_font,
                     GRect(x, y + title_h + gap, box.size.w, body_h + 6),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void set_blocked(int status) {
  if (status != s_blocked) {
    s_blocked = status;
    if (status) persist_write_int(PK_BLOCKED, status);
    else persist_delete(PK_BLOCKED);
  }
  if (s_warning_layer) layer_set_hidden(s_warning_layer, !s_blocked);
}

// ---- Summary MenuLayer callbacks ------------------------------------------
static uint16_t menu_num_sections(MenuLayer *ml, void *ctx) { return 1; }

static uint16_t menu_num_rows(MenuLayer *ml, uint16_t section, void *ctx) {
  return s_have_data ? NUM_SLOTS : 1;
}

static int16_t menu_header_height(MenuLayer *ml, uint16_t section, void *ctx) {
  return 24;
}

static int16_t menu_cell_height(MenuLayer *ml, MenuIndex *idx, void *ctx) {
  if (!s_have_data) return s_screen_h - 24;
  return (s_screen_h - 24) / NUM_SLOTS;
}

static void menu_draw_header(GContext *ctx, const Layer *cell_layer,
                             uint16_t section, void *data) {
  GRect b = layer_get_bounds(cell_layer);
  char hdr[CHILD_LEN + 20];
  snprintf(hdr, sizeof hdr, "%s's activity", s_child[0] ? s_child : "Baby");
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, hdr, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(b.origin.x + 6 + RND_INSET, b.origin.y,
                           b.size.w - 12 - 2 * RND_INSET, 22),
                     GTextOverflowModeTrailingEllipsis,
                     PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft),
                     NULL);
}

static const char *status_message(void) {
  switch (s_status) {
    case ST_NET: return "Can't reach the dashboard. Retrying soon.";
    case ST_LOADING: return "Loading...";
    default: return "No data yet.";
  }
}

static void draw_status_row(GContext *ctx, GRect b) {
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, status_message(),
                     fonts_get_system_font(FONT_KEY_GOTHIC_18),
                     GRect(b.origin.x + 10 + RND_INSET, b.origin.y + b.size.h / 2 - 30,
                           b.size.w - 20 - 2 * RND_INSET, 60),
                     GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void menu_draw_row(GContext *ctx, const Layer *cell_layer,
                          MenuIndex *idx, void *data) {
  GRect b = layer_get_bounds(cell_layer);

  if (!s_have_data) { draw_status_row(ctx, b); return; }

  int slot = idx->row;
  bool hl = menu_cell_layer_is_highlighted(cell_layer);
  GColor color = slot_color(slot);

  int pad = 3 + RND_INSET;
  GRect card = GRect(b.origin.x + pad, b.origin.y + 2,
                     b.size.w - 2 * pad, b.size.h - 4);

  GColor fg = GColorWhite;   // text + icon color
  GColor bg = color;         // used to carve the moon crescent

#ifdef PBL_COLOR
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, card, 6, GCornersAll);
  if (hl) {
    graphics_context_set_stroke_color(ctx, GColorWhite);
    graphics_context_set_stroke_width(ctx, 3);
    graphics_draw_round_rect(ctx, card, 6);
    graphics_context_set_stroke_width(ctx, 1);
  }
#else
  if (hl) {
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_rect(ctx, card, 6, GCornersAll);
    fg = GColorBlack;
    bg = GColorWhite;
  } else {
    graphics_context_set_stroke_color(ctx, GColorWhite);
    graphics_draw_round_rect(ctx, card, 6);
    bg = GColorBlack;
  }
#endif

  // Icon on the left.
  int icon_sz = 26;
  GRect icon_r = GRect(card.origin.x + 8, card.origin.y + card.size.h / 2 - icon_sz / 2,
                       icon_sz, icon_sz);
  draw_icon(ctx, SLOTS[slot].icon, icon_r, fg, bg);

  int text_x = icon_r.origin.x + icon_sz + 8;
  int text_w = card.origin.x + card.size.w - text_x - 6;

  graphics_context_set_text_color(ctx, fg);

  const Card *c = &s_cards[slot];
  char ago[24];
  if (c->present) format_ago(c->ts, ago, sizeof ago);
  else snprintf(ago, sizeof ago, "No data yet");

  // Short cards (every screen but emery) can't fit the detail line under the big
  // font, so step the "time ago" line down a size when there are two lines.
  bool has_detail = c->present && c->detail[0];
  bool compact = has_detail && card.size.h < 46;
  int top = card.origin.y;
  if (compact) top += (card.size.h - 32) / 2;
  else if (!has_detail) top += (card.size.h - 26) / 2 - 5;  // center the lone line

  // Big "time ago" line.
  graphics_draw_text(ctx, ago,
                     fonts_get_system_font(compact ? FONT_KEY_GOTHIC_18_BOLD
                                                   : FONT_KEY_GOTHIC_24_BOLD),
                     GRect(text_x, top + (compact ? -3 : 3), text_w, compact ? 20 : 26),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Sub-detail line.
  if (has_detail) {
    graphics_draw_text(ctx, c->detail, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                       GRect(text_x, top + (compact ? 13 : 28), text_w, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }
}

static void menu_select(MenuLayer *ml, MenuIndex *idx, void *ctx) {
  if (!s_have_data || s_blocked) return;
  s_detail_slot = idx->row;
  window_stack_push(s_detail_window, true);
}

// ---- Detail window --------------------------------------------------------
static void detail_update(Layer *layer, GContext *ctx) {
  // Access can be lost while a card is open; warn here too. Back still works.
  if (s_blocked) { draw_warning(layer, ctx); return; }

  GRect b = layer_get_bounds(layer);
  int x = 8 + RND_INSET;
  int w = b.size.w - 16 - 2 * RND_INSET;
  int y = 6;
  // Centered on round so lines near the top and bottom clear the curve.
  const GTextAlignment align = PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft);

  const Card *c = &s_cards[s_detail_slot];
  graphics_context_set_text_color(ctx, GColorWhite);

  // Colored title bar dot + slot title.
#ifdef PBL_COLOR
  graphics_context_set_fill_color(ctx, slot_color(s_detail_slot));
  graphics_fill_rect(ctx, GRect(x, y + 4, w, 3), 0, GCornersAll);
#endif
  y += 10;
  graphics_draw_text(ctx, SLOTS[s_detail_slot].title,
                     fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     GRect(x, y, w, 30), GTextOverflowModeTrailingEllipsis,
                     align, NULL);
  y += 32;

  char ago[24];
  if (c->present) {
    format_ago(c->ts, ago, sizeof ago);
    graphics_draw_text(ctx, ago, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
                       GRect(x, y, w, 34), GTextOverflowModeTrailingEllipsis,
                       align, NULL);
    y += 36;

    if (c->at[0]) {
      char atline[24];
      snprintf(atline, sizeof atline, "at %s", c->at);
      graphics_draw_text(ctx, atline, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                         GRect(x, y, w, 22), GTextOverflowModeTrailingEllipsis,
                         align, NULL);
      y += 24;
    }
    if (c->detail[0]) {
      graphics_draw_text(ctx, c->detail, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                         GRect(x, y, w, 44), GTextOverflowModeWordWrap,
                         align, NULL);
      y += graphics_text_layout_get_content_size(
          c->detail, fonts_get_system_font(FONT_KEY_GOTHIC_18), GRect(x, y, w, 44),
          GTextOverflowModeWordWrap, align).h + 8;
    }

    // Earlier related events ("Last poo: 5h 2m ago"): left cards whose key starts with "<slotkey>-".
    const char *slotkey = s_cards[s_detail_slot].key;
    size_t klen = strlen(slotkey);
    bool drew_sep = false;
    for (int i = 0; i < s_left_count && y < b.size.h - PBL_IF_ROUND_ELSE(36, 18); i++) {
      const Card *lc = &s_left[i];
      if (strncmp(lc->key, slotkey, klen) == 0 && lc->key[klen] == '-' && lc->present) {
        if (!drew_sep) {
          graphics_context_set_stroke_color(ctx, GColorWhite);
          graphics_draw_line(ctx, GPoint(x, y + 2), GPoint(x + w, y + 2));
          y += 8;
          drew_sep = true;
        }
        char line[LABEL_LEN + sizeof ago + 2];
        format_ago(lc->ts, ago, sizeof ago);
        snprintf(line, sizeof line, "%s: %s", lc->label, ago);
        graphics_draw_text(ctx, line, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                           GRect(x, y, w, 18), GTextOverflowModeTrailingEllipsis,
                           align, NULL);
        y += 18;
      }
    }
  } else {
    graphics_draw_text(ctx, "No data yet",
                       fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                       GRect(x, y, w, 30), GTextOverflowModeTrailingEllipsis,
                       align, NULL);
  }
}

static void detail_window_load(Window *window) {
  window_set_background_color(window, GColorBlack);
  Layer *root = window_get_root_layer(window);
  GRect b = layer_get_bounds(root);
  s_detail_layer = layer_create(b);
  layer_set_update_proc(s_detail_layer, detail_update);
  layer_add_child(root, s_detail_layer);
}

static void detail_window_unload(Window *window) {
  layer_destroy(s_detail_layer);
  s_detail_layer = NULL;
}

// ---- Summary window -------------------------------------------------------
static void summary_window_load(Window *window) {
  window_set_background_color(window, GColorBlack);
  Layer *root = window_get_root_layer(window);
  GRect b = layer_get_bounds(root);
  s_screen_h = b.size.h;

  s_menu_layer = menu_layer_create(b);
  menu_layer_set_center_focused(s_menu_layer, PBL_IF_ROUND_ELSE(true, false));
  menu_layer_set_normal_colors(s_menu_layer, GColorBlack, GColorWhite);
  menu_layer_set_highlight_colors(s_menu_layer, GColorBlack, GColorWhite);
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks) {
    .get_num_sections = menu_num_sections,
    .get_num_rows = menu_num_rows,
    .get_header_height = menu_header_height,
    .get_cell_height = menu_cell_height,
    .draw_header = menu_draw_header,
    .draw_row = menu_draw_row,
    .select_click = menu_select,
  });
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  layer_add_child(root, menu_layer_get_layer(s_menu_layer));

  s_warning_layer = layer_create(b);
  layer_set_update_proc(s_warning_layer, draw_warning);
  layer_set_hidden(s_warning_layer, !s_blocked);
  layer_add_child(root, s_warning_layer);
}

static void summary_window_unload(Window *window) {
  layer_destroy(s_warning_layer);
  s_warning_layer = NULL;
  menu_layer_destroy(s_menu_layer);
  s_menu_layer = NULL;
}

// ---- Persistence ----------------------------------------------------------
static void persist_load(void) {
  if (persist_exists(PK_CHILD)) persist_read_string(PK_CHILD, s_child, CHILD_LEN);
  s_blocked = persist_read_int(PK_BLOCKED);  // 0 when unset
  for (int i = 0; i < NUM_SLOTS; i++) {
    int key = PK_CARD_BASE + i;
    if (persist_exists(key) && persist_get_size(key) == (int) sizeof(Card)) {
      persist_read_data(key, &s_cards[i], sizeof(Card));
      s_have_data = true;
    }
  }
}

static void persist_save_cards(void) {
  for (int i = 0; i < NUM_SLOTS; i++) {
    persist_write_data(PK_CARD_BASE + i, &s_cards[i], sizeof(Card));
  }
}

// ---- AppMessage -----------------------------------------------------------
static void request_summary(void) {
  DictionaryIterator *it;
  if (app_message_outbox_begin(&it) == APP_MSG_OK) {
    dict_write_uint8(it, MESSAGE_KEY_REQUEST_SUMMARY, 1);
    app_message_outbox_send();
  }
}

static void inbox_received(DictionaryIterator *it, void *ctx) {
  Tuple *t;
  if ((t = dict_find(it, MESSAGE_KEY_STATUS))) {
    s_status = t->value->int32;
    if (s_status == ST_AUTH || s_status == ST_NEED_CONFIG) set_blocked(s_status);
    else if (s_status == ST_OK) set_blocked(0);
    // First-time setup: any other status means a code has now been entered, and
    // there are no old cards to hide, so show the normal loading/network message.
    else if (s_blocked == ST_NEED_CONFIG && !s_have_data) set_blocked(0);
  }

  if ((t = dict_find(it, MESSAGE_KEY_CHILD))) {
    strncpy(s_child, t->value->cstring, CHILD_LEN - 1);
    s_child[CHILD_LEN - 1] = '\0';
    persist_write_string(PK_CHILD, s_child);
  }

  if ((t = dict_find(it, MESSAGE_KEY_SUMMARY))) {
    parse_summary(t->value->cstring);
    s_have_data = true;
    persist_save_cards();
  }

  if ((t = dict_find(it, MESSAGE_KEY_LEFT))) {
    parse_left(t->value->cstring);
  }

  if (s_menu_layer) {
    menu_layer_reload_data(s_menu_layer);
  }
  if (s_detail_layer) layer_mark_dirty(s_detail_layer);
}

// Keep "time ago" fresh while the app is open.
static void tick_handler(struct tm *tick_time, TimeUnits units) {
  if (s_menu_layer) menu_layer_reload_data(s_menu_layer);
  if (s_detail_layer) layer_mark_dirty(s_detail_layer);
}

// Fetch fresh data whenever the summary screen appears (app launch and
// returning from a detail card), debounced so rapid navigation doesn't spam
// the phone. This is what keeps "time ago" accurate every time you open the app.
static void summary_window_appear(Window *window) {
  time_t now = time(NULL);
  if (s_last_request != 0 && now - s_last_request < 3) return;
  s_last_request = now;
  request_summary();
}

// ---- Lifecycle ------------------------------------------------------------
static void init(void) {
  persist_load();

  app_message_register_inbox_received(inbox_received);
  app_message_open(INBOX_SZ, 128);

  s_detail_window = window_create();
  window_set_window_handlers(s_detail_window, (WindowHandlers) {
    .load = detail_window_load,
    .unload = detail_window_unload,
  });

  s_summary_window = window_create();
  window_set_window_handlers(s_summary_window, (WindowHandlers) {
    .load = summary_window_load,
    .appear = summary_window_appear,   // fetch fresh data on every open
    .unload = summary_window_unload,
  });
  window_stack_push(s_summary_window, true);

  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
  // summary_window_appear fires on the push above and issues the first fetch.
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  window_destroy(s_summary_window);
  window_destroy(s_detail_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
