// Starlet reads every vertex array in host order; the retail bytes left big-endian are registered here.
#include "starlet/compat/gx_fifo.h"

extern "C" void GXPC_AddBigEndianRange(const void* base, unsigned long bytes) {
    starlet_gx_big_endian_array(base, bytes);
}
