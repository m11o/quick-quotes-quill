#include <mrubyc.h>

// CoreS3 は mruby VM のみ。dual-VM の include 分岐が通るようスタブを置く
void
mrbc_m5_init(mrbc_vm *vm)
{
  (void)vm;
}
