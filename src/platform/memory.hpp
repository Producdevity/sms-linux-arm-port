#pragma once

namespace sms::platform {

// MEM1 at 0x80000000, 64 MiB because native objects are larger than the console's. Guest stacks come from a
// pool below 2 GiB. Call before the GPU driver and SDL map anything low.
void initialize_memory();

}
