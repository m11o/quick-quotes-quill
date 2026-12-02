#include "../include/m5.h"

#if defined(PICORB_VM_MRUBY)

#include "mruby/m5.c"

#elif defined(PICORB_VM_MRUBYC)

#include "mrubyc/m5.c"

#endif
