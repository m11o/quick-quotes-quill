#include "picoruby-esp32.h"
#include "m5_board.h"

void app_main(void)
{
  m5_board_init();
  picoruby_esp32();
}
