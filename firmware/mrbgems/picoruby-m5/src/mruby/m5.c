#include <mruby.h>
#include <mruby/presym.h>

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
}

void
mrb_picoruby_m5_gem_final(mrb_state *mrb)
{
  (void)mrb;
}
