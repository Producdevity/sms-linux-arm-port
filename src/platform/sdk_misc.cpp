#include <cstdarg>
#include <cstdio>
#include <cstdlib>

extern "C" {

int DVDCheckDisk(void) { return 1; }

void port_log(const char* format, ...) {
    va_list args;
    va_start(args, format);
    std::vfprintf(stdout, format, args);
    va_end(args);
    std::fflush(stdout);
}

// sms-pc-port stores pointers in 32-bit slots and calls this when one does not fit.
void port_ptr32_trap(const void* pointer) {
    std::fprintf(stderr, "sunshine: address %p does not fit a 32-bit pointer slot\n", pointer);
    std::fflush(nullptr);
    std::abort();
}

// sms-pc-port's THPPlayer patch 0016 can skip movies.
int port_skip_movies = 0;
// sms-pc-port's SMS_NO_AUDIO.
int port_no_audio = 0;
unsigned char* port_noaudio_init_data(void) { return nullptr; }

// JAudio's DSP task names its microcode by this address; nothing reads it.
unsigned char lbl_80004600[4];

}
