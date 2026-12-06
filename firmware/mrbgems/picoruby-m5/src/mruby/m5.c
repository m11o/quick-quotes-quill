#include <mruby.h>
#include <mruby/numeric.h>
#include <mruby/presym.h>

#include <stdint.h>

#include "m5.h"

static mrb_value
mrb_m5_update(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  m5_board_update();
  return mrb_nil_value();
}

static mrb_value
mrb_display_ready_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_display_ready());
}

static mrb_value
mrb_display_width(mrb_state *mrb, mrb_value self)
{
  (void)self;
  return mrb_int_value(mrb, m5_board_display_width());
}

static mrb_value
mrb_display_height(mrb_state *mrb, mrb_value self)
{
  (void)self;
  return mrb_int_value(mrb, m5_board_display_height());
}

static mrb_value
mrb_display_clear(mrb_state *mrb, mrb_value self)
{
  mrb_int color = 0;
  mrb_get_args(mrb, "|i", &color);
  (void)self;
  m5_board_display_clear((uint16_t)color);
  return mrb_nil_value();
}

static mrb_value
mrb_display_set_text_color(mrb_state *mrb, mrb_value self)
{
  mrb_int fg;
  mrb_int bg = M5_BOARD_DISPLAY_BG_NONE;
  mrb_get_args(mrb, "i|i", &fg, &bg);
  (void)self;
  m5_board_display_set_text_color((uint16_t)fg, (int32_t)bg);
  return mrb_nil_value();
}

static mrb_value
mrb_display_set_text_size(mrb_state *mrb, mrb_value self)
{
  mrb_int size;
  mrb_get_args(mrb, "i", &size);
  (void)self;
  m5_board_display_set_text_size((uint8_t)size);
  return mrb_nil_value();
}

static mrb_value
mrb_display_set_cursor(mrb_state *mrb, mrb_value self)
{
  mrb_int x, y;
  mrb_get_args(mrb, "ii", &x, &y);
  (void)self;
  m5_board_display_set_cursor((int16_t)x, (int16_t)y);
  return mrb_nil_value();
}

static mrb_value
mrb_display_print(mrb_state *mrb, mrb_value self)
{
  const char *text;
  mrb_get_args(mrb, "z", &text);
  (void)self;
  m5_board_display_print(text);
  return mrb_nil_value();
}

static mrb_value
mrb_touch_ready_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_touch_ready());
}

static mrb_value
mrb_touch_pressed_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_touch_pressed());
}

static mrb_value
mrb_touch_was_pressed_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_touch_was_pressed());
}

static mrb_value
mrb_touch_was_released_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_touch_was_released());
}

static mrb_value
mrb_touch_x(mrb_state *mrb, mrb_value self)
{
  (void)self;
  return mrb_int_value(mrb, m5_board_touch_x());
}

static mrb_value
mrb_touch_y(mrb_state *mrb, mrb_value self)
{
  (void)self;
  return mrb_int_value(mrb, m5_board_touch_y());
}

static mrb_value
mrb_power_ready_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_power_ready());
}

static mrb_value
mrb_power_battery_present_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_power_battery_present());
}

static mrb_value
mrb_power_battery_level(mrb_state *mrb, mrb_value self)
{
  (void)self;
  int level = m5_board_power_battery_level();
  return level < 0 ? mrb_nil_value() : mrb_int_value(mrb, level);
}

static mrb_value
mrb_power_battery_voltage(mrb_state *mrb, mrb_value self)
{
  (void)self;
  int mv = m5_board_power_battery_voltage();
  return mv < 0 ? mrb_nil_value() : mrb_int_value(mrb, mv);
}

static mrb_value
mrb_power_charging_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_power_charging());
}

static mrb_value
mrb_speaker_tone(mrb_state *mrb, mrb_value self)
{
  mrb_value frequency_hz, duration_ms;
  mrb_get_args(mrb, "oo", &frequency_hz, &duration_ms);
  (void)self;
  if ((!mrb_integer_p(frequency_hz) && !mrb_bigint_p(frequency_hz))
      || (!mrb_integer_p(duration_ms) && !mrb_bigint_p(duration_ms))) {
    mrb_raise(mrb, E_TYPE_ERROR, "frequency and duration must be integers");
  }
  const mrb_value zero = mrb_int_value(mrb, 0);
  const mrb_value max = mrb_int_value(mrb, INT32_MAX);
  if (mrb_cmp(mrb, frequency_hz, zero) <= 0 || mrb_cmp(mrb, frequency_hz, max) > 0
      || mrb_cmp(mrb, duration_ms, zero) <= 0 || mrb_cmp(mrb, duration_ms, max) > 0) {
    return mrb_false_value();
  }
  return mrb_bool_value(m5_board_speaker_tone(mrb_as_int(mrb, frequency_hz),
                                              mrb_as_int(mrb, duration_ms)));
}

static mrb_value
mrb_rtc_ready_p(mrb_state *mrb, mrb_value self)
{
  (void)mrb;
  (void)self;
  return mrb_bool_value(m5_board_rtc_ready());
}

static mrb_value
mrb_rtc_unixtime(mrb_state *mrb, mrb_value self)
{
  (void)self;
  int64_t unixtime;
  if (!m5_board_rtc_get_unixtime(&unixtime)) {
    return mrb_nil_value();
  }
  return mrb_int64_value(mrb, unixtime);
}

static mrb_value
mrb_rtc_set_unixtime(mrb_state *mrb, mrb_value self)
{
  mrb_value arg;
  mrb_get_args(mrb, "o", &arg);
  (void)self;
  /* word boxing の fixnum は 31bit。現在の unix 秒はすでに範囲外なので mrb_as_int64 で受ける */
  return mrb_bool_value(m5_board_rtc_set_unixtime(mrb_as_int64(mrb, arg)));
}

void
mrb_picoruby_m5_gem_init(mrb_state *mrb)
{
  struct RClass *module_M5 = mrb_define_module_id(mrb, MRB_SYM(M5));
  mrb_define_module_function_id(mrb, module_M5, MRB_SYM(update), mrb_m5_update, MRB_ARGS_NONE());

  struct RClass *module_Display = mrb_define_module_under_id(mrb, module_M5, MRB_SYM(Display));
  mrb_define_module_function_id(mrb, module_Display, MRB_SYM_Q(ready), mrb_display_ready_p, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Display, MRB_SYM(width), mrb_display_width, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Display, MRB_SYM(height), mrb_display_height, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Display, MRB_SYM(clear), mrb_display_clear, MRB_ARGS_OPT(1));
  mrb_define_module_function_id(mrb, module_Display, MRB_SYM(set_text_color), mrb_display_set_text_color, MRB_ARGS_ARG(1, 1));
  mrb_define_module_function_id(mrb, module_Display, MRB_SYM(set_text_size), mrb_display_set_text_size, MRB_ARGS_REQ(1));
  mrb_define_module_function_id(mrb, module_Display, MRB_SYM(set_cursor), mrb_display_set_cursor, MRB_ARGS_REQ(2));
  mrb_define_module_function_id(mrb, module_Display, MRB_SYM(print), mrb_display_print, MRB_ARGS_REQ(1));

  struct RClass *module_Touch = mrb_define_module_under_id(mrb, module_M5, MRB_SYM(Touch));
  mrb_define_module_function_id(mrb, module_Touch, MRB_SYM_Q(ready), mrb_touch_ready_p, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Touch, MRB_SYM_Q(pressed), mrb_touch_pressed_p, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Touch, MRB_SYM_Q(was_pressed), mrb_touch_was_pressed_p, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Touch, MRB_SYM_Q(was_released), mrb_touch_was_released_p, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Touch, MRB_SYM(x), mrb_touch_x, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Touch, MRB_SYM(y), mrb_touch_y, MRB_ARGS_NONE());

  struct RClass *module_Power = mrb_define_module_under_id(mrb, module_M5, MRB_SYM(Power));
  mrb_define_module_function_id(mrb, module_Power, MRB_SYM_Q(ready), mrb_power_ready_p, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Power, MRB_SYM_Q(battery_present), mrb_power_battery_present_p, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Power, MRB_SYM(battery_level), mrb_power_battery_level, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Power, MRB_SYM(battery_voltage), mrb_power_battery_voltage, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Power, MRB_SYM_Q(charging), mrb_power_charging_p, MRB_ARGS_NONE());

  struct RClass *module_Speaker = mrb_define_module_under_id(mrb, module_M5, MRB_SYM(Speaker));
  mrb_define_module_function_id(mrb, module_Speaker, MRB_SYM(tone), mrb_speaker_tone, MRB_ARGS_REQ(2));

  struct RClass *module_Rtc = mrb_define_module_under_id(mrb, module_M5, MRB_SYM(Rtc));
  mrb_define_module_function_id(mrb, module_Rtc, MRB_SYM_Q(ready), mrb_rtc_ready_p, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Rtc, MRB_SYM(unixtime), mrb_rtc_unixtime, MRB_ARGS_NONE());
  mrb_define_module_function_id(mrb, module_Rtc, MRB_SYM(set_unixtime), mrb_rtc_set_unixtime, MRB_ARGS_REQ(1));
}

void
mrb_picoruby_m5_gem_final(mrb_state *mrb)
{
  (void)mrb;
}
