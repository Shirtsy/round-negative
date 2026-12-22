#include <pebble.h>

// Layout tuning for Pebble Round 2 (260x260)
// 10x10 total grid * 17 px = 170x170 px (bump CELL_SIZE to 18 for 180x180 px)
#define DIGIT_COLS    5
#define DIGIT_ROWS    5
#define CELL_SIZE     26
#define GAP_X         0
#define GAP_Y         0
#define CORNER_RADIUS 0 // Try 3 or 4 for softer blocks

// Persistent storage key (bumped for new struct layout)
#define SETTINGS_KEY     2

typedef struct WatchSettings {
  GColor BackgroundColor;
  GColor ForegroundColor;
  bool AnimEnabled;
  uint16_t AnimDuration;
} WatchSettings;

typedef struct BlockRect {
  int8_t x;
  int8_t y;
  int8_t w;
  int8_t h;
} BlockRect;

static WatchSettings s_settings;
static Window *s_main_window;
static Layer *s_canvas_layer;

// Track previous and current digits [H1, H2, M1, M2]
static int s_prev_digits[4] = { 0, 0, 0, 0 };
static int s_curr_digits[4] = { 0, 0, 0, 0 };
static bool s_initialized = false;

static Animation *s_anim = NULL;
static AnimationProgress s_anim_progress = ANIMATION_NORMALIZED_MAX;

// Exact 2-rectangle negative space for each thickened 5x5 digit (in grid units)
static const BlockRect DIGIT_BLOCKS[10][2] = {
  { { 2, 1, 1, 3 }, { 2, 1, 1, 3 } }, // 0
  { { 0, 0, 1, 5 }, { 4, 0, 1, 5 } }, // 1
  { { 0, 1, 3, 1 }, { 2, 3, 3, 1 } }, // 2
  { { 0, 1, 3, 1 }, { 0, 3, 3, 1 } }, // 3
  { { 2, 0, 1, 2 }, { 0, 3, 3, 2 } }, // 4
  { { 2, 1, 3, 1 }, { 0, 3, 3, 1 } }, // 5
  { { 2, 1, 3, 1 }, { 2, 3, 1, 1 } }, // 6
  { { 0, 2, 3, 3 }, { 0, 2, 3, 3 } }, // 7
  { { 2, 1, 1, 1 }, { 2, 3, 1, 1 } }, // 8
  { { 2, 1, 1, 1 }, { 0, 3, 3, 1 } }  // 9
};

static int lerp_int(int a, int b, int32_t t) {
  return a + (int)(((int32_t)(b - a) * t) / ANIMATION_NORMALIZED_MAX);
}

static void prv_default_settings(void) {
  s_settings.BackgroundColor = GColorBlack;
  s_settings.ForegroundColor = GColorWhite;
  s_settings.AnimEnabled = true;
  s_settings.AnimDuration = 500;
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

  Tuple *anim_en_t = dict_find(iter, MESSAGE_KEY_AnimEnabled);
  if (anim_en_t) {
    s_settings.AnimEnabled = (anim_en_t->value->int32 != 0);
  }

  Tuple *anim_dur_t = dict_find(iter, MESSAGE_KEY_AnimDuration);
  if (anim_dur_t) {
    int32_t dur = anim_dur_t->value->int32;
    if (dur < 50) dur = 50;
    if (dur > 2000) dur = 2000;
    s_settings.AnimDuration = (uint16_t)dur;
  }

  prv_save_settings();
}

static void anim_update(Animation *anim, const AnimationProgress progress) {
  s_anim_progress = progress;
  if (s_canvas_layer) {
    layer_mark_dirty(s_canvas_layer);
  }
}

static void anim_stopped(Animation *anim, bool finished, void *context) {
  if (finished) {
    s_anim_progress = ANIMATION_NORMALIZED_MAX;
    for (int i = 0; i < 4; i++) {
      s_prev_digits[i] = s_curr_digits[i];
    }
    if (s_canvas_layer) {
      layer_mark_dirty(s_canvas_layer);
    }
  }
  animation_destroy(anim);
  if (s_anim == anim) {
    s_anim = NULL;
  }
}

static const AnimationImplementation s_anim_impl = {
  .update = anim_update
};

static void start_morph_animation(void) {
  if (s_anim) {
    animation_unschedule(s_anim);
  }

  s_anim_progress = 0;
  s_anim = animation_create();
  animation_set_duration(s_anim, s_settings.AnimDuration);
  animation_set_curve(s_anim, AnimationCurveLinear);
  animation_set_implementation(s_anim, &s_anim_impl);
  animation_set_handlers(s_anim, (AnimationHandlers) {
    .stopped = anim_stopped
  }, NULL);
  animation_schedule(s_anim);
}

static void draw_morphing_digit(GContext *ctx, int from_digit, int to_digit,
                                int origin_x, int origin_y,
                                int32_t prog_x, int32_t prog_y) {
  if (from_digit < 0 || from_digit > 9 || to_digit < 0 || to_digit > 9) return;

  for (int b = 0; b < 2; b++) {
    BlockRect a = DIGIT_BLOCKS[from_digit][b];
    BlockRect d = DIGIT_BLOCKS[to_digit][b];

    int x = origin_x + lerp_int(a.x * CELL_SIZE, d.x * CELL_SIZE, prog_x);
    int w = lerp_int(a.w * CELL_SIZE, d.w * CELL_SIZE, prog_x);
    int y = origin_y + lerp_int(a.y * CELL_SIZE, d.y * CELL_SIZE, prog_y);
    int h = lerp_int(a.h * CELL_SIZE, d.h * CELL_SIZE, prog_y);

    graphics_fill_rect(ctx, GRect(x, y, w, h), CORNER_RADIUS,
                       CORNER_RADIUS > 0 ? GCornersAll : GCornerNone);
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

  // Split animation into horizontal phase (0-50%) then vertical phase (50-100%)
  const int32_t half = ANIMATION_NORMALIZED_MAX / 2;
  int32_t prog_x = (s_anim_progress <= half)
    ? (int32_t)s_anim_progress * 2
    : ANIMATION_NORMALIZED_MAX;
  int32_t prog_y = (s_anim_progress <= half)
    ? 0
    : (int32_t)(s_anim_progress - half) * 2;

  const int origins[4][2] = {
    { start_x,                   start_y },
    { start_x + digit_w + GAP_X, start_y },
    { start_x,                   start_y + digit_h + GAP_Y },
    { start_x + digit_w + GAP_X, start_y + digit_h + GAP_Y }
  };

  graphics_context_set_fill_color(ctx, s_settings.ForegroundColor);

  for (int i = 0; i < 4; i++) {
    draw_morphing_digit(ctx, s_prev_digits[i], s_curr_digits[i],
                        origins[i][0], origins[i][1], prog_x, prog_y);
  }
}

static void update_time(struct tm *tick_time) {
  int hours = tick_time->tm_hour;
  if (!clock_is_24h_style()) {
    hours %= 12;
    if (hours == 0) hours = 12;
  }
  int minutes = tick_time->tm_min;

  int next_digits[4] = {
    hours / 10,
    hours % 10,
    minutes / 10,
    minutes % 10
  };

  if (!s_initialized) {
    for (int i = 0; i < 4; i++) {
      s_prev_digits[i] = next_digits[i];
      s_curr_digits[i] = next_digits[i];
    }
    s_initialized = true;
    s_anim_progress = ANIMATION_NORMALIZED_MAX;
    if (s_canvas_layer) {
      layer_mark_dirty(s_canvas_layer);
    }
    return;
  }

  bool changed = false;
  for (int i = 0; i < 4; i++) {
    if (s_curr_digits[i] != next_digits[i]) {
      s_prev_digits[i] = s_curr_digits[i];
      s_curr_digits[i] = next_digits[i];
      changed = true;
    }
  }

  if (changed) {
    if (s_settings.AnimEnabled) {
      start_morph_animation();
    } else {
      for (int i = 0; i < 4; i++) {
        s_prev_digits[i] = s_curr_digits[i];
      }
      s_anim_progress = ANIMATION_NORMALIZED_MAX;
      if (s_canvas_layer) {
        layer_mark_dirty(s_canvas_layer);
      }
    }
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
  if (s_anim) {
    animation_unschedule(s_anim);
  }
  tick_timer_service_unsubscribe();
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}