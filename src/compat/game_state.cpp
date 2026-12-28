#include <GC2D/CardLoad.hpp>
#include <System/Application.hpp>
#include <System/MarDirector.hpp>

// Read from the host's thread, which can see the director half-built or freed: follow only pointers inside
// MEM1.
static bool in_mem1(const void* p, unsigned long size) {
    const unsigned long a = (unsigned long)p;
    return a >= 0x80000000ul && a + size <= 0x84000000ul && a % sizeof(void*) == 0;
}

// Bits 24-31: TCardLoad progress + 1, or 0; 16-23: TApplication state; 8-15: stage; 0-7: scenario.
extern "C" unsigned sunshine_game_state() {
    const unsigned state = __atomic_load_n(&gpApplication.mAppState, __ATOMIC_RELAXED);
    const unsigned stage = __atomic_load_n(&gpApplication.mCurrArea.unk0, __ATOMIC_RELAXED);
    const unsigned scenario = __atomic_load_n(&gpApplication.mCurrArea.unk1, __ATOMIC_RELAXED);
    unsigned progress = 0;
    if (state == TApplication::APP_STATE_GAMEPLAY && stage == 15) {
        TMarDirector* director = __atomic_load_n(&gpMarDirector, __ATOMIC_RELAXED);
        TCardLoad* load =
            in_mem1(director, sizeof(TMarDirector)) ? __atomic_load_n(&director->unk70, __ATOMIC_RELAXED) : nullptr;
        if (in_mem1(load, sizeof(TCardLoad)))
            progress = (unsigned(__atomic_load_n((int*)&load->unk1C, __ATOMIC_RELAXED)) + 1) & 0xff;
    }
    return progress << 24 | state << 16 | stage << 8 | scenario;
}

// Called on the game thread. code: (stage + 1) << 8
// scenario.
static int warp_code;

extern "C" void sunshine_request_warp(int code) { __atomic_store_n(&warp_code, code, __ATOMIC_RELEASE); }

static void goop_clean_sweep();

extern "C" void sunshine_pad_read_hook() {
    goop_clean_sweep();
    const int code = __atomic_load_n(&warp_code, __ATOMIC_ACQUIRE);
    if (!code || gpApplication.mAppState != TApplication::APP_STATE_GAMEPLAY || !gpMarDirector) return;
    __atomic_store_n(&warp_code, 0, __ATOMIC_RELAXED);
    gpMarDirector->setNextStage(code, nullptr);
}

#include <Map/MapEventSink.hpp>
#include <Map/PollutionManager.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// SMS_GOOP_CLEAN=SECONDS cleans every ground layer through TPollutionManager::clean, SECONDS after a stage
// with goop is set up. After the coarse passes it cleans each texel that still holds goop.
static void goop_clean_sweep() {
    static const char* setting = getenv("SMS_GOOP_CLEAN");
    if (!setting) return;
    static TPollutionManager* seen;
    static double started;
    static int layer, s, t;
    static unsigned passes;
    TPollutionManager* pollution = gpPollution;
    if (!pollution || pollution->getJointModelNum() <= 0 || gpApplication.mAppState != TApplication::APP_STATE_GAMEPLAY)
        return;
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    const double seconds = now.tv_sec + now.tv_nsec * 1e-9;
    if (pollution != seen) {
        seen = pollution;
        started = seconds;
        layer = s = t = 0;
        passes = 0;
    }
    if (seconds - started < atof(setting)) return;
    const int size = 16;
    for (int stamps = 0, visited = 0; stamps < 64 && visited < 65536; ++visited) {
        if (layer >= pollution->getJointModelNum()) {
            layer = 0;
            if (++passes == 1 || passes % 10 == 0) printf("goop: clean sweep %u done\n", passes);
        }
        TPollutionLayer* l = pollution->getLayer(layer);
        TPollutionPos& pos = l->getPos();
        if (l->getPlaneType() != 0 || t >= pos.getHeight()) {
            ++layer;
            s = t = 0;
            continue;
        }
        // The middle of the texel's step, so the stamp's height test passes.
        const bool coarse = passes < 3;
        const int step = coarse ? 6 : 1;
        const int depth = pos.getDepth(s, t);
        if (depth < 0xff && (coarse || l->mPollutionMap[pos.index(s, t)] != 0)) {
            const f32 y = pos.mVerticalOffset + (depth + 0.5f) * 40.0f;
            pollution->clean(l->getWorldPosX(s), y, l->getWorldPosZ(t), pos.texToWorldSize(size));
            ++stamps;
        }
        s += step;
        if (s >= pos.getWidth()) {
            s = 0;
            t += step;
        }
    }
}

static bool goop_readable(const void* p, unsigned long size) {
    const unsigned long a = (unsigned long)p;
    return a >= 0x80000000ul && a + size <= 0x84000000ul && a % 4 == 0;
}

extern "C" unsigned sunshine_goop_state(char* out, unsigned size) {
    TPollutionManager* pollution = __atomic_load_n(&gpPollution, __ATOMIC_RELAXED);
    if (!size || !goop_readable(pollution, sizeof(TPollutionManager))) return 0;
    const int layers = pollution->getJointModelNum();
    if (layers < 0 || layers > 20) return 0;
    unsigned total = 0;
    int n = snprintf(out, size, "layers");
    for (int i = 0; i < layers && n < (int)size; ++i) {
        TPollutionLayer* layer = pollution->getLayer(i);
        if (!goop_readable(layer, sizeof(TPollutionLayer))) return 0;
        total += layer->mCounter;
        n += snprintf(out + n, size - n, " %d", (int)layer->mCounter);
    }
    const TPollutionCounterObj& objects = pollution->getCounterObj();
    if (n < (int)size && objects.mCounterNum > 0 && objects.mCounterNum <= 30 &&
        goop_readable(objects.mCounters, objects.mCounterNum * sizeof(u32*))) {
        n += snprintf(out + n, size - n, " objects");
        for (int i = 0; i < objects.mCounterNum && n < (int)size; ++i) {
            const u32* counter = objects.mCounters[i];
            if (goop_readable(counter, sizeof(u32))) n += snprintf(out + n, size - n, " %d", (int)*counter);
        }
    }
    if (n < (int)size)
        n += snprintf(out + n, size - n, " total %d cleaned-below %u cleaned-all %d", (int)total,
                      TMapEventSink::mCleanedDegree, pollution->cleanedAll() ? 1 : 0);
    // Per layer: texels above its polluted threshold, those in rows 448 and below, and a byte sum. The maps are
    // I8 tiles of 8x4 texels, so rows 448 and below start at 448 * width.
    if (n < (int)size) n += snprintf(out + n, size - n, " maps");
    for (int i = 0; i < layers && n < (int)size; ++i) {
        const TPollutionLayer* layer = pollution->getLayer(i);
        const int w = layer->mPos.getWidth(), h = layer->mPos.getHeight();
        const u8* map = layer->mPollutionMap;
        if (w <= 0 || h <= 0 || w > 1024 || h > 1024 || !goop_readable(map, (unsigned long)w * h)) continue;
        unsigned polluted = 0, low = 0, sum = 0;
        const unsigned long tail = h > 448 ? 448ul * w : (unsigned long)w * h;
        for (unsigned long b = 0; b < (unsigned long)w * h; ++b) {
            const unsigned v = map[b];
            sum += v;
            if (v > layer->mPollutedThreshold) {
                ++polluted;
                if (b >= tail) ++low;
            }
        }
        n += snprintf(out + n, size - n, " %u/%u/%u", polluted, low, sum);
    }
    return n < (int)size ? (unsigned)n : size - 1;
}
