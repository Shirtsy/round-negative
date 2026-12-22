#include <pebble.h>

// Layout tuning for Pebble Round 2 (260x260)
// 10x10 total grid * 17 px = 170x170 px (bump CELL_SIZE to 18 for 180x180 px)
#define DIGIT_COLS    5
#define DIGIT_ROWS    5
#define CELL_SIZE     26
#define GAP_X         0
#define GAP_Y         0
#define CORNER_RADIUS 0 // Try 3 or 4 for softer blocks

// Persistent storage key
#define SETTINGS_KEY  1

typedef struct ClaySettings {
  GColor BackgroundColor;
  GColor ForegroundColor;
} ClaySettings;

static ClaySettings s_settings;
static Window *s_main_window;
static Layer *s_canvas_layer;
static int s_hours = 0;
static int s_minutes = 0;

// Thickened 5x5 bitmasks (1 = background stroke, 0 = foreground negative space)
static const uint8_t DIGITS[10][DIGIT_ROWS] = {
  { 0b11111, 0b11011, 0b11011, 0b11011, 0b11111 }, // 0
  { 0b01110, 0b01110, 0b01110, 0b01110, 0b01110 }, // 1
  { 0b11111, 0b00011, 0b11111, 0b11000, 0b11111 }, // 2
  { 0b11111, 0b00011, 0b11111, 0b00011, 0b11111 }, // 3
  { 0b11011, 0b11011, 0b11111, 0b00011, 0b00011 }, // 4
  { 0b11111, 0b11000, 0b11111, 0b00011, 0b11111 }, // 5
  { 0b11111, 0b11000, 0b11111, 0b11011, 0b11111 }, // 6
  { 0b11111, 0b11111, 0b00011, 0b00011, 0b00011 }, // 7
  { 0b11111, 0b11011, 0b11111, 0b11011, 0b11111 }, // 8
  { 0b11111, 0b11011, 0b11111, 0b00011, 0b11111 }  // 9
};

static void prv_default_settings(void) {
  s_settings.BackgroundColor = GColorBlack;
  s_settings.ForegroundColor = GColorWhite;
}

static void prv_load_settings(void) {
  prv_default_settings();
  persist_read_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
}

static void prv_save_settings(void) {
  persist_write_data(SETTINGS_KEY, &s_settings, sizeof(s_settings));
  if (s_main_window) {
    window_set_background_color(s_main_window, s_settings.BackgroundColor);
  }
  if (s_canvas_layer) {
    layer_mark_dirty(s_canvas_layer);
  }
}

static void prv_inbox_received_handler(DictionaryIterator *iter, void *context) {
  Tuple *bg_color_t = dict_find(iter, MESSAGE_KEY_BackgroundColor);
  if (bg_color_t) {
    s_settings.BackgroundColor = GColorFromHEX(bg_color_t->value->int32);
  }

  Tuple *fg_color_t = dict_find(iter, MESSAGE_KEY_ForegroundColor);
  if (fg_color_t) {
    s_settings.ForegroundColor = GColorFromHEX(fg_color_t->value->int32);
  }

  prv_save_settings();
}

static void draw_negative_digit(GContext *ctx, int digit, int origin_x, int origin_y) {
  if (digit < 0 || digit > 9) return;

  for (int row = 0; row < DIGIT_ROWS; row++) {
    uint8_t row_bits = DIGITS[digit][row];
    for (int col = 0; col < DIGIT_COLS; col++) {
      bool is_stroke = (row_bits >> (DIGIT_COLS - 1 - col)) & 1;

      if (!is_stroke) {
        GRect cell = GRect(
          origin_x + col * CELL_SIZE,
          origin_y + row * CELL_SIZE,
          CELL_SIZE,
          CELL_SIZE
        );
        graphics_fill_rect(ctx, cell, CORNER_RADIUS,
                           CORNER_RADIUS > 0 ? GCornersAll : GCornerNone);
      }
    }
  }
}

static void canvas_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  // Fill background
  graphics_context_set_fill_color(ctx, s_settings.BackgroundColor);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Compute centered 2x2 grid origin
  const int digit_w = DIGIT_COLS * CELL_SIZE;
  const int digit_h = DIGIT_ROWS * CELL_SIZE;
  const int total_w = (digit_w * 2) + GAP_X;
  const int total_h = (digit_h * 2) + GAP_Y;

  const int start_x = bounds.origin.x + (bounds.size.w - total_w) / 2;
  const int start_y = bounds.origin.y + (bounds.size.h - total_h) / 2;

  // Draw negative space in foreground color
  graphics_context_set_fill_color(ctx, s_settings.ForegroundColor);

  // Top row: Hours
  draw_negative_digit(ctx, s_hours / 10, start_x, start_y);
  draw_negative_digit(ctx, s_hours % 10, start_x + digit_w + GAP_X, start_y);

  // Bottom row: Minutes
  draw_negative_digit(ctx, s_minutes / 10, start_x, start_y + digit_h + GAP_Y);
  draw_negative_digit(ctx, s_minutes % 10, start_x + digit_w + GAP_X, start_y + digit_h + GAP_Y);
}

static void update_time(struct tm *tick_time) {
  s_hours = tick_time->tm_hour;
  if (!clock_is_24h_style()) {
    s_hours %= 12;
    if (s_hours == 0) s_hours = 12;
  }
  s_minutes = tick_time->tm_min;

  if (s_canvas_layer) {
    layer_mark_dirty(s_canvas_layer);
  }
}

static void tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  update_time(tick_time);
}

static void main_window_load(Window *window) {
  Layer *root_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root_layer);

  s_canvas_layer = layer_create(bounds);
  layer_set_update_proc(s_canvas_layer, canvas_update_proc);
  layer_add_child(root_layer, s_canvas_layer);
}

static void main_window_unload(Window *window) {
  layer_destroy(s_canvas_layer);
  s_canvas_layer = NULL;
}

static void init(void) {
  prv_load_settings();

  app_message_register_inbox_received(prv_inbox_received_handler);
  app_message_open(128, 128);

  s_main_window = window_create();
  window_set_background_color(s_main_window, s_settings.BackgroundColor);
  window_set_window_handlers(s_main_window, (WindowHandlers) {
    .load = main_window_load,
    .unload = main_window_unload
  });
  window_stack_push(s_main_window, true);

  time_t now = time(NULL);
  update_time(localtime(&now));
  tick_timer_service_subscribe(MINUTE_UNIT, tick_handler);
}

static void deinit(void) {
  tick_timer_service_unsubscribe();
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}