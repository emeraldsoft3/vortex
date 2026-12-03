#ifndef _COMMON_H_
#define _COMMON_H_

#include <stdint.h>

#define FRM_WAR_ITERS 8
#define FRM_WAR_LANES 4

typedef struct {
  uint64_t dst_addr;
} kernel_arg_t;

typedef struct {
  uint32_t res[FRM_WAR_ITERS * FRM_WAR_LANES];
  uint32_t dummy;
} frm_war_out_t;

#endif

