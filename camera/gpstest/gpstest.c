/*
 * gpstest: gives the a6300's own position service a position.
 *
 * It sends messages to services that Sony's firmware already runs. It writes no
 * settings and no flash itself. The camera may change its own Area Setting when
 * a position lies in another time zone; "set" guards against that.
 *
 *   gpstest status
 *   gpstest set LAT LON [ALTITUDE_M [SECONDS]]
 *   gpstest run LAT LON [ALTITUDE_M [SECONDS]]
 *   gpstest clear
 *
 * "set" keeps the position for SECONDS (default 300), then clears it, so a
 * forgotten test cannot leave a stale position behind.
 *
 * "run" does the same on its own in the background. It keeps going when the
 * connection or the app that started it closes, and appends to /tmp/gps.log.
 *
 * Message formats: docs/findings.md.
 */
#include "camera.h"

#define Q_CTL 0x00a00212u /* power */
#define Q_GET 0x00a00214u /* the query the photo recorder uses */
#define Q_EMU 0x00a10322u /* Sony's built-in GPS emulator */

#define Q_CLOCK 0x0090013du /* reads the camera's clock and time zone */

#define QUERY_SIZE 0x5b0 /* same size as the recorder's query */
#define GET_POSITION 0x1001

#define POWER_ON 0
#define POWER_OFF 3

enum { EMU_DISABLE = 0, EMU_ENABLE = 1, EMU_POSITION = 2, EMU_CLEAR = 0x5a };

#define LOG_FILE "/tmp/gps.log"

static volatile int stop;

static void on_signal(int sig) {
    (void)sig;
    stop = 1;
}

static void zero(unsigned char *p, int n) {
    while (n--) *p++ = 0;
}

static unsigned get16(const unsigned char *p) { return p[0] | p[1] << 8; }

static void put16(unsigned char *p, unsigned v) {
    p[0] = v;
    p[1] = v >> 8;
}

static void put32(unsigned char *p, unsigned v) {
    put16(p, v);
    put16(p + 2, v >> 16);
}

static int get16s(const unsigned char *p) { return (short)get16(p); }

static unsigned get32(const unsigned char *p) {
    return get16(p) | get16(p + 2) << 16;
}

/* Sends one message, waits for the handler to finish and copies the message back. */
static int call(unsigned queue, unsigned char *data, int size) {
    unsigned char *msg = 0;
    int i, err = osal_valloc_msg_wait(queue, (void **)&msg, size, 1);
    if (err || !msg) {
        printf("queue %08x: no message buffer (%d)\n", queue, err);
        return err ? err : -1;
    }
    for (i = 0; i < size; i++) msg[i] = data[i];
    ((unsigned *)msg)[-1] = queue; /* header field that Sony's callers also fill */
    err = osal_snd_sync_msg(queue, msg);
    if (err)
        printf("queue %08x: not answered (%d)\n", queue, err);
    else
        for (i = 0; i < size; i++) data[i] = msg[i];
    osal_free_msg(queue, msg);
    return err;
}

static int set_power(int state) {
    unsigned char m[16];
    int err;
    zero(m, sizeof m);
    m[8] = state;
    err = call(Q_CTL, m, sizeof m);
    if (!err && get32(m)) {
        printf("power state %d refused (%08x)\n", state, get32(m));
        err = -1;
    }
    return err;
}

/* The emulator returns no result, so callers check with read_position(). */
static int emulator(int command, int argument) {
    unsigned char m[16];
    zero(m, sizeof m);
    put16(m, command);
    m[2] = argument;
    return call(Q_EMU, m, sizeof m);
}

static int emulator_position(int lat, int lon, int alt) {
    unsigned char m[24];
    zero(m, sizeof m);
    put16(m, EMU_POSITION);
    m[2] = 5; /* satellites used: more than 3 gives a 3D fix */
    m[3] = 0;
    put32(m + 4, lat);
    put32(m + 8, lon);
    put32(m + 12, alt);
    put32(m + 16, 1);
    return call(Q_EMU, m, sizeof m);
}

/* Camera time in UTC. The camera's menu and photos use local time. */
static void print_time(void) {
    unsigned t = (unsigned)time(0) % 86400;
    printf("%02u:%02u:%02u UTC ", t / 3600, t / 60 % 60, t % 60);
}

/* Returns 1 with a position, 0 without one, -1 on error. Prints nothing if quiet, except errors. */
static int query_position(int quiet) {
    static unsigned char m[QUERY_SIZE];
    const unsigned char *r = m + 0x1c;
    zero(m, sizeof m);
    put32(m + 4, GET_POSITION);
    if (call(Q_GET, m, sizeof m)) return -1;
    if (get32(m)) {
        printf("position query refused (%08x)\n", get32(m));
        return -1;
    }
    if (quiet) return r[0] != 0;
    if (!r[0]) {
        printf("camera reports: no position\n");
        return 0;
    }
    printf("camera reports: %u deg %u min %u/%u sec %s, %u deg %u min %u/%u sec %s, "
           "altitude %s%u/%u m, GPS time %s\n",
           get16(r + 0x0e), get16(r + 0x10), get16(r + 0x14), get16(r + 0x16),
           r[0x0c] ? "S" : "N",
           get16(r + 0x26), get16(r + 0x28), get16(r + 0x2c), get16(r + 0x2e),
           r[0x24] ? "E" : "W",
           r[0x39] ? "-" : "", get16(r + 0x3c), get16(r + 0x3e),
           r[0x2bc] ? "set" : "not set");
    return 1;
}

static int read_position(void) { return query_position(0); }

/* Reads the zone from the camera's Area Setting, in minutes east of UTC. */
static int read_zone(int *zone) {
    static unsigned char m[0x28];
    int err;
    zero(m, sizeof m);
    put32(m, sizeof m);
    put16(m + 0x10, 2);
    err = osal_snd_sync_direct(Q_CLOCK, m);
    if (!err) err = get16s(m + 0x12);
    if (err) {
        printf("cannot read the camera's time zone (%d)\n", err);
        return err;
    }
    *zone = get16s(m + 0x1e);
    printf("camera time zone: %d minutes from UTC, daylight saving %d, clock status %u/%u\n",
           *zone, get16s(m + 0x20), get16(m + 0x1c), get16(m + 0x22));
    return 0;
}

/* Parses a decimal number into units of 10^-digits. Returns 0 on success. */
static int parse(const char *s, int digits, int limit, int *out) {
    long long v = 0, max = limit;
    int neg = 0, seen = 0, left = -1, i;
    for (i = 0; i < digits; i++) max *= 10;
    if (*s == '-') {
        neg = 1;
        s++;
    }
    for (; *s; s++) {
        if (*s == '.' && left < 0) {
            left = digits;
            continue;
        }
        if (*s < '0' || *s > '9') return -1;
        seen = 1;
        if (left == 0) continue;
        if (left > 0) left--;
        v = v * 10 + (*s - '0');
        if (v > max) return -1;
    }
    if (!seen) return -1;
    for (i = left < 0 ? digits : left; i > 0; i--) v *= 10;
    if (v > max) return -1;
    *out = neg ? -(int)v : (int)v;
    return 0;
}

static int clear(void) {
    int err = 0, have;
    err |= emulator(EMU_ENABLE, 0); /* the emulator ignores "clear" while disabled */
    err |= emulator(EMU_CLEAR, 0);
    err |= emulator(EMU_CLEAR, 1);
    err |= emulator(EMU_DISABLE, 0);
    err |= set_power(POWER_OFF);
    have = read_position();
    if (err || have) {
        printf("NOT CLEARED. Remove the battery before taking photos you want to keep.\n");
        return 1;
    }
    printf("cleared\n");
    return 0;
}

/* Continues in a process of its own. Returns 0 there; the caller's process ends. */
static int detach(void) {
    int fd = open(LOG_FILE, 0x441, 0644); /* write, create, append */
    int pid;
    if (fd < 0) {
        printf("cannot open " LOG_FILE "\n");
        return -1;
    }
    pid = fork();
    if (pid < 0) {
        printf("cannot start in the background\n");
        return -1;
    }
    if (pid > 0) {
        printf("running in the background, see " LOG_FILE "\n");
        _exit(0);
    }
    setsid();
    dup2(fd, 1);
    dup2(fd, 2);
    close(fd);
    close(0);
    return 0;
}

static int set(int lat, int lon, int alt, int seconds, int background) {
    int i, have = 0, now, failed, zone, zone_after, off;
    signal(1, (void (*)(int))1); /* ignore hang-up, so a dropped Wi-Fi link cannot skip the clear */
    signal(2, on_signal);
    signal(15, on_signal);
    if (background) {
        if (detach()) return 1;
        signal(2, (void (*)(int))1);
        signal(15, (void (*)(int))1); /* closing the app must not end the test */
        print_time();
        printf("started\n");
    }

    if (read_position() != 0) {
        printf("expected no position before the test, stopping\n");
        return 1;
    }
    /* A fix far from the zone in the Area Setting makes the camera change that setting. */
    if (read_zone(&zone)) return 1;
    off = lon / 2500000 - zone; /* 15 degrees are 60 minutes; Germany is off by up to 36 */
    if (off < -40 || off > 40) {
        printf("these coordinates do not fit the camera's Area Setting, stopping\n");
        return 1;
    }
    if (!set_power(POWER_ON) && !emulator(EMU_ENABLE, 0) && !emulator_position(lat, lon, alt))
        /* The service handles the fix on another thread. */
        for (i = 0; i < 5 && have != 1; i++) {
            sleep(1);
            have = read_position();
        }
    if (have != 1) {
        printf("position was not accepted\n");
        clear();
        return 1;
    }
    print_time();
    printf("position set for %d seconds: take the test photos now\n", seconds);
    for (i = 0; i < seconds && !stop; i++) {
        sleep(1);
        now = query_position(1);
        if (now != have || i % 15 == 14) {
            print_time();
            printf("position %s\n", now == 1 ? "present" : now ? "unknown" : "GONE");
        }
        have = now;
    }
    print_time();
    printf("ending\n");
    failed = clear();
    if (read_zone(&zone_after) || zone_after != zone) {
        printf("CHECK the Area Setting in the camera's menu: it may have changed\n");
        failed = 1;
    }
    return failed;
}

static int usage(void) {
    printf("gpstest status\n"
           "gpstest set LAT LON [ALTITUDE_M [SECONDS]]\n"
           "gpstest run LAT LON [ALTITUDE_M [SECONDS]]\n"
           "gpstest clear\n");
    return 2;
}

static int is(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

int main(int argc, char **argv) {
    int lat, lon, alt = 0, seconds = 300;
    setvbuf(stdout, 0, 2, 0); /* unbuffered, so the log is complete if we are killed */
    if (argc == 2 && is(argv[1], "status")) {
        int failed = read_position() < 0;
        return read_zone(&lat) || failed;
    }
    if (argc == 2 && is(argv[1], "clear")) return clear();
    if (argc < 4 || argc > 6 || (!is(argv[1], "set") && !is(argv[1], "run"))) return usage();
    if (parse(argv[2], 7, 90, &lat) || parse(argv[3], 7, 180, &lon) ||
        (argc > 4 && (parse(argv[4], 0, 9000, &alt) || alt < 0)) ||
        (argc > 5 && (parse(argv[5], 0, 3600, &seconds) || seconds < 1)))
        return usage();
    return set(lat, lon, alt, seconds, is(argv[1], "run"));
}
