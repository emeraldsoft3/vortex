// Verify that a younger frm CSR write waits for an older dynamic-rounding FP
// instruction in the same warp under FPU queue contention (WAR hazard).
#include <vortex2.h>
#include "common.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <unistd.h>

#define CHECK(expr) do { \
    vx_result_t _r = (expr); \
    if (_r != VX_SUCCESS) { \
        std::fprintf(stderr, "FAIL %s:%d: '%s' returned %s\n", \
                     __FILE__, __LINE__, #expr, vx_result_string(_r)); \
        std::exit(1); \
    } \
} while (0)

int main(int argc, char** argv) {
  const char* kernel_file = "kernel.vxbin";
  int c;
  while ((c = getopt(argc, argv, "k:h")) != -1) {
    switch (c) {
    case 'k': kernel_file = optarg; break;
    default:
      std::cout << "Usage: [-k kernel] [-h]" << std::endl;
      return (c == 'h') ? 0 : -1;
    }
  }

  vx_device_h dev = nullptr;
  CHECK(vx_device_open(0, &dev));
  vx_queue_h q = nullptr;
  vx_queue_info_t qi = { sizeof(qi), nullptr, VX_QUEUE_PRIORITY_NORMAL, 0 };
  CHECK(vx_queue_create(dev, &qi, &q));
  vx_module_h mod = nullptr;
  vx_kernel_h kern = nullptr;
  CHECK(vx_module_load_file(dev, kernel_file, &mod));
  CHECK(vx_module_get_kernel(mod, "main", &kern));

  frm_war_out_t out{};
  vx_buffer_h dst = nullptr;
  kernel_arg_t arg{};
  CHECK(vx_buffer_create(dev, sizeof(out), VX_MEM_WRITE, &dst));
  CHECK(vx_buffer_address(dst, &arg.dst_addr));

  vx_launch_info_t li{};
  li.struct_size  = sizeof(li);
  li.kernel       = kern;
  li.args_host    = &arg;
  li.args_size    = sizeof(arg);
  li.ndim         = 1;
  li.grid_dim[0]  = 1;
  li.block_dim[0] = 16; // 4 warps x 4 threads

  vx_event_h launch_ev = nullptr, read_ev = nullptr;
  CHECK(vx_enqueue_launch(q, &li, 0, nullptr, &launch_ev));
  CHECK(vx_enqueue_read(q, &out, dst, 0, sizeof(out), 1, &launch_ev, &read_ev));
  CHECK(vx_event_wait_value(read_ev, 1, VX_TIMEOUT_INFINITE));
  vx_event_release(read_ev);
  vx_event_release(launch_ev);

  int errors = 0;
  constexpr uint32_t expected = 0x3f800001u;
  for (int i = 0; i < FRM_WAR_ITERS * FRM_WAR_LANES; ++i) {
    if (out.res[i] != expected) {
      std::printf("*** iter=%d lane=%d: expected 0x%08x, actual 0x%08x\n",
                  i / FRM_WAR_LANES, i % FRM_WAR_LANES, expected, out.res[i]);
      ++errors;
    }
  }

  vx_buffer_release(dst);
  vx_kernel_release(kern);
  vx_module_release(mod);
  vx_queue_release(q);
  vx_device_release(dev);

  if (errors) {
    std::cout << "Found " << errors << " errors!\nFAILED!" << std::endl;
    return 1;
  }
  std::cout << "PASSED!" << std::endl;
  return 0;
}

