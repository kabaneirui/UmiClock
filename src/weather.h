#ifndef UMI_WEATHER_H
#define UMI_WEATHER_H

enum { PLACE_SIZE=192, RESPONSE_SIZE=16384, STATUS_SIZE=384 };
enum SkyKind { UNKNOWN, CLEAR, CLOUDS, FOG, RAIN, SNOW, STORM, SKY_COUNT };
enum FetchResult { FETCH_OK, CITY_MISSING, UNAVAILABLE };

typedef struct {
    char place[PLACE_SIZE];
    int resolved;
    double lat, lon;
} Location;

typedef struct {
    enum SkyKind sky;
    int degrees, daylight, heavy;
} Conditions;

typedef struct {
    Location location;
    Conditions current;
    enum FetchResult result;
    double updated, next;
    int busy;
    unsigned revision;
} Weather;

// Worker receives a copy. Only weather_accept on the UI thread changes the feed.
typedef struct {
    unsigned revision;
    Location location;
    Conditions reading;
    enum FetchResult result;
} Forecast;
typedef int (*GetJSON)(const char *host, const char *path, char body[RESPONSE_SIZE]);
void weather_set(Weather *w, const char *place);
int weather_start(Weather *w, double now, Forecast *job);
void weather_fetch(Forecast *job, GetJSON get);
void weather_accept(Weather *w, double now, const Forecast *job);
void weather_status(const Weather *w, char text[STATUS_SIZE]);
extern const char *const sky_names[SKY_COUNT];
#endif
