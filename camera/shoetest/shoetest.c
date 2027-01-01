/*
 * shoetest: checks whether the camera's second serial port reaches the hot shoe.
 *
 *   shoetest [SECONDS]
 *
 * Sends numbered lines on /dev/ttyAM1 (115200 baud, 8N1) and counts those that
 * come back. With shoe pins 11 and 12 joined through 1 kOhm they all should;
 * without the link none may. Writes no settings and no flash.
 *
 * Linux system calls only, so it needs no libraries from the camera.
 */
#define PORT "/dev/ttyAM1"

enum { SYS_EXIT = 1, SYS_READ = 3, SYS_WRITE = 4, SYS_OPEN = 5, SYS_IOCTL = 54, SYS_NANOSLEEP = 162 };

#define OPEN_FLAGS 04402 /* read/write, not blocking, not our terminal */
#define TCGETS 0x5401
#define TCSETS 0x5402
#define TCFLSH 0x540b
#define MODE_115200_8N1 0x18b2 /* B115200 CS8 CREAD CLOCAL, no flow control */

#define PER_SECOND 10
#define LINE 24

struct termios {
    unsigned iflag, oflag, cflag, lflag;
    unsigned char line, cc[19];
};

static long sys(long number, long a, long b, long c) {
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    register long r7 __asm__("r7") = number;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory");
    return r0;
}

static void text(const char *s) {
    int n = 0;
    while (s[n]) n++;
    sys(SYS_WRITE, 1, (long)s, n);
}

static void number(long v) {
    char b[12];
    int i = sizeof b - 1;
    unsigned long u = v < 0 ? -v : v;
    b[i] = 0;
    do b[--i] = '0' + u % 10; while (u /= 10);
    if (v < 0) b[--i] = '-';
    text(b + i);
}

static int fail(const char *what, long err) {
    text(what);
    text(" failed, error ");
    number(-err);
    text("\n");
    return 1;
}

/* "UUUUUUUU a6300 shoe 0000\n" without the newline is LINE characters. U gives a square wave. */
static void make_line(char *p, int n) {
    const char *s = "UUUUUUUU a6300 shoe ";
    int i;
    for (i = 0; s[i]; i++) p[i] = s[i];
    for (i = LINE - 1; i >= LINE - 4; i--, n /= 10) p[i] = '0' + n % 10;
    p[LINE] = '\n';
}

static long received, matched, next_line;
static char partial[LINE + 1];
static int filled;

/* Counts complete lines that we sent and have not counted yet. */
static void take(const char *p, long n, int sent) {
    char want[LINE + 1];
    int i, k;
    received += n;
    for (; n--; p++) {
        if (*p != '\n') {
            if (filled <= LINE) partial[filled++] = *p; /* LINE + 1 marks a line that is too long */
            continue;
        }
        if (filled == LINE)
            for (k = next_line; k < sent; k++) {
                make_line(want, k);
                for (i = 0; i < LINE && partial[i] == want[i]; i++) {}
                if (i == LINE) {
                    matched++;
                    next_line = k + 1;
                    break;
                }
            }
        filled = 0;
    }
}

static long drain(long fd, int sent) {
    char b[128];
    long n;
    while ((n = sys(SYS_READ, fd, (long)b, sizeof b)) > 0) take(b, n, sent);
    return n == 0 || n == -11 ? 0 : n; /* -11: nothing waiting */
}

static void pause_ms(long ms) {
    long t[2] = {ms / 1000, ms % 1000 * 1000000};
    sys(SYS_NANOSLEEP, (long)t, 0, 0);
}

static int run(int seconds) {
    static struct termios old, raw; /* static: starts as zeros without needing memset */
    char line[LINE + 1];
    long err, fd = sys(SYS_OPEN, (long)PORT, OPEN_FLAGS, 0);
    int i, lines = seconds * PER_SECOND;
    long written = 0;
    if (fd < 0) return fail("opening " PORT, fd);
    if ((err = sys(SYS_IOCTL, fd, TCGETS, (long)&old)) < 0) return fail("reading the port mode", err);
    raw.cflag = MODE_115200_8N1;
    if ((err = sys(SYS_IOCTL, fd, TCSETS, (long)&raw)) < 0) return fail("setting the port mode", err);
    sys(SYS_IOCTL, fd, TCFLSH, 2);
    text("sending on " PORT " for ");
    number(seconds);
    text(" seconds\n");
    for (i = 0; i < lines; i++) {
        make_line(line, i);
        err = sys(SYS_WRITE, fd, (long)line, sizeof line);
        if (err < 0 && err != -11) break;
        if (err > 0) written += err;
        pause_ms(1000 / PER_SECOND);
        if ((err = drain(fd, i + 1)) < 0) break;
    }
    pause_ms(200);
    if (err >= 0 || err == -11) err = drain(fd, lines);
    sys(SYS_IOCTL, fd, TCSETS, (long)&old);
    if (err < 0) return fail("using the port", err);
    text("bytes sent ");
    number(written);
    text(", bytes received ");
    number(received);
    text("\nlines sent ");
    number(lines);
    text(", lines returned intact ");
    number(matched);
    text(written != (long)lines * (LINE + 1) ? "\nresult: INCOMPLETE SEND\n"
         : matched == lines                  ? "\nresult: LINK WORKS\n"
         : matched                           ? "\nresult: SOME LINES LOST\n"
         : received                          ? "\nresult: RECEIVED SOMETHING ELSE\n"
                                             : "\nresult: NOTHING RECEIVED\n");
    return matched != lines;
}

__attribute__((used)) static void start(long *stack) {
    long argc = stack[0];
    const char *s = argc == 2 ? (const char *)stack[2] : "10";
    int seconds = 0;
    for (; *s >= '0' && *s <= '9' && seconds <= 600; s++) seconds = seconds * 10 + *s - '0';
    if (argc > 2 || *s || seconds < 1 || seconds > 600) {
        text("shoetest [SECONDS], 1 to 600\n");
        sys(SYS_EXIT, 2, 0, 0);
    }
    sys(SYS_EXIT, run(seconds), 0, 0);
}

__asm__(".globl _start\n_start:\n mov r0, sp\n bic sp, sp, #7\n b start\n");
