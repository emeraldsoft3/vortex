#include <vx_spawn2.h>
#include <vx_intrinsics.h>
#include "common.h"

static inline __attribute__((always_inline)) float bits_to_float(uint32_t x) {
  float f;
  __builtin_memcpy(&f, &x, sizeof(f));
  return f;
}

static inline __attribute__((always_inline)) uint32_t float_to_bits(float f) {
  uint32_t x;
  __builtin_memcpy(&x, &f, sizeof(x));
  return x;
}

__kernel void kernel_main(kernel_arg_t* __UNIFORM__ arg) {
  auto out = reinterpret_cast<frm_war_out_t*>(arg->dst_addr);
  int wid = vx_warp_id();
  int tid = vx_thread_id();

  if (wid == 0) {
    float a = bits_to_float(0x3f800000u); // 1.0f
    float b = bits_to_float(0x3f800000u); // 1.0f
    float c = bits_to_float(0x33c00000u); // 1.5 * 2^-24
    for (int iter = 0; iter < FRM_WAR_ITERS; ++iter) {
      float r = 0.0f;
      __asm__ volatile(
          "csrwi frm, 0\n\t"
          "fmadd.s %0, %1, %2, %3, dyn\n\t"
          "csrwi frm, 1\n\t"
          : "=&f"(r)
          : "f"(a), "f"(b), "f"(c)
          : "memory");
      if (tid < FRM_WAR_LANES) {
        out->res[iter * FRM_WAR_LANES + tid] = float_to_bits(r);
      }
    }
  } else {
    float acc = bits_to_float(0x3faaaaabu) + (float)wid;
    float y = bits_to_float(0x40490fdbu);
    for (int k = 0; k < 64; ++k) {
      __asm__ volatile("fdiv.s %0, %0, %1" : "+f"(acc) : "f"(y));
    }
    if (tid == 0 && acc == 0.0f) {
      out->dummy = 1;
    }
  }
}

