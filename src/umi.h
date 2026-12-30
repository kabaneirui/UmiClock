#ifndef UMI_H
#define UMI_H
#include <stdint.h>
#include <time.h>
#include "weather.h"

enum { SHORT_EDGE = 240, LONG_EDGE = 1536, FOCUS_SECONDS = 25 * 60 };
enum Theme { BLUE, SUNSET, AURORA, BLOSSOM, AUTOMATIC, THEME_COUNT };
extern const char *const theme_names[THEME_COUNT];
typedef struct { int fps, cpu, gpu; } Performance;  // -1 means no valid sample.
typedef struct {
    int w, h, seconds, still, dim;
    double heart, arrival, finish;
    enum Theme theme;
    Weather weather;
    int effectsOff;
    int showPerformance;
    Performance performance;
    enum SkyKind preview;
    double previewUntil;
    int catX, catY;
    uint32_t pixels[SHORT_EDGE * LONG_EDGE];
} Scene;

void viewport(Scene *s, int width, int height);
void render(Scene *s, const struct tm *local, double elapsed);
void interact(Scene *s, double elapsed, int x, int y);
void focus(Scene *s, double elapsed);
int cadence(const Scene *s, double elapsed);
#endif
