/*
 * shoetest: checks whether the camera's second serial port reaches the hot shoe.
 *
 *   shoetest [SECONDS]
 *
 * Part 1 joins the port's output to its input inside the chip, which shows that
 * the port itself works. Part 2 sends numbered lines on shoe pin 11 (115200
 * baud, 8N1) and counts those that come back on pin 12. With the pins joined
 * through 1 kOhm they all should; without the link none may.
 *
 * /dev/ttyAM1 cannot be used: the recorder holds its interrupt (152), so Linux
 * cannot start the port. This program works the port's registers directly, with
 * the port's interrupts masked, and puts them back afterwards. It writes no
 * settings and no flash.
 *
 * The recorder has its own driver for this port and may have set it up. The
 * test borrows the port only while its clock or its interrupts are off, or if
 * it raises no interrupt for two seconds, which means that the recorder is not
 * using it at the moment. The test ends without touching the port again if the
 * recorder takes it back.
 *
 * Linux system calls only, so it needs no libraries from the camera.
 */
enum {
    SYS_EXIT = 1, SYS_READ = 3, SYS_WRITE = 4, SYS_OPEN = 5, SYS_UNLINK = 10, SYS_MKNOD = 14,
    SYS_SIGNAL_ACTION = 67, SYS_NANOSLEEP = 162, SYS_MMAP2 = 192
};

#define NODE "/tmp/shoetest-mem"
#define OPEN_FLAGS 04010002 /* read/write, uncached */

/* ARM PL011 serial port: "UART2" in the service manual */
#define PORT_ADDRESS 0xf2002000
enum {
    DR = 0x00, FR = 0x18, IBRD = 0x24, FBRD = 0x28, LCRH = 0x2c, CR = 0x30,
    IMSC = 0x38, ICR = 0x44, DMACR = 0x48, ID0 = 0xfe0, ID1 = 0xfe4
};
#define FR_BUSY 0x08
#define FR_RX_EMPTY 0x10
#define FR_TX_FULL 0x20
#define CR_ON 0x301 /* port, sender and receiver on */
#define CR_LOOP 0x80
#define LCRH_8N1_FIFO 0x70

/* Switches: state, then 4 bytes on set and 8 bytes on clear. The recorder uses these for the port. */
#define CLOCK_ADDRESS 0xf2a30000
#define SWITCHES 3
static const struct { int reg; unsigned bit; } switches[SWITCHES] = {
    {0xa0, 1u << 11},
    {0x40, 1u << 9}, /* shared with the other serial ports, so never switched off */
    {0x60, 1u << 28} /* the port's clock */
};
enum { SHARED = 1, PORT_CLOCK = 2 };
#define SOURCE 0x1170 /* low byte 0x3f: the port's input clock is 12 MHz, otherwise 48 MHz */

#define PER_SECOND 10
#define LINE 14 /* with the newline 15, so a line always fits the port's 16-byte buffer */

static long sys6(long number, long a, long b, long c, long d, long e, long f) {
    register long r0 __asm__("r0") = a;
    register long r1 __asm__("r1") = b;
    register long r2 __asm__("r2") = c;
    register long r3 __asm__("r3") = d;
    register long r4 __asm__("r4") = e;
    register long r5 __asm__("r5") = f;
    register long r7 __asm__("r7") = number;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory");
    return r0;
}

static long sys(long number, long a, long b, long c) { return sys6(number, a, b, c, 0, 0, 0); }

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

static void hex(const char *name, unsigned v) {
    char b[9];
    int i;
    for (i = 7; i >= 0; i--, v >>= 4) b[i] = "0123456789abcdef"[v & 15];
    b[8] = 0;
    text(name);
    text(b);
}

static void pause_ms(long ms) {
    long t[2] = {ms / 1000, ms % 1000 * 1000000};
    sys(SYS_NANOSLEEP, (long)t, 0, 0);
}

static volatile int stop;

static void on_signal(int number) {
    (void)number;
    stop = 1;
}

static volatile unsigned char *port, *clock;

/* The camera's own driver uses 16-bit accesses on the port and 32-bit ones on the clock. */
static unsigned get(int reg) { return *(volatile unsigned short *)(port + reg); }

static void put(int reg, unsigned v) {
    *(volatile unsigned short *)(port + reg) = v;
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(0) : "memory");
}

static unsigned clock_get(int reg) { return *(volatile unsigned *)(clock + reg); }

static int is_on(int i) { return !!(clock_get(switches[i].reg) & switches[i].bit); }

static void turn(int i, int on) {
    *(volatile unsigned *)(clock + switches[i].reg + (on ? 4 : 8)) = switches[i].bit;
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(0) : "memory");
}

static void show_switches(const char *name) {
    int i;
    text(name);
    for (i = 0; i < SWITCHES; i++) text(is_on(i) ? " on" : " off");
}

static unsigned divisor, divisor_64ths;

/* The test keeps interrupts off, so any other value means that the recorder has the port again. */
static int taken(void) {
    return !is_on(PORT_CLOCK) || get(IMSC) || get(IBRD) != divisor || get(LCRH) != LCRH_8N1_FIFO;
}

/* "UUUU shoe 0000", then a newline. U gives a square wave. */
static void make_line(char *p, int n) {
    const char *s = "UUUU shoe ";
    int i;
    for (i = 0; s[i]; i++) p[i] = s[i];
    for (i = LINE - 1; i >= LINE - 4; i--, n /= 10) p[i] = '0' + n % 10;
    p[LINE] = '\n';
}

static long received, damaged, matched, next_line;
#define KEEP 8
static unsigned first[KEEP]; /* the first characters received, with their error bits */
static int lost; /* the recorder took the port back */
static char partial[LINE + 1];
static int filled;

/* Counts complete lines that we sent and have not counted yet. */
static void take(char c, int sent) {
    char want[LINE + 1];
    int i, k;
    if (c != '\n') {
        if (filled <= LINE) partial[filled++] = c; /* LINE + 1 marks a line that is too long */
        return;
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

static void drain(int sent) {
    int limit = 64; /* more than the buffer holds, but never endless */
    while (limit-- && !(get(FR) & FR_RX_EMPTY)) {
        unsigned v = get(DR);
        if (received < KEEP) first[received] = v;
        received++;
        if (v & 0xf00) damaged++; /* framing, parity, break or overrun */
        take(v, sent);
    }
}

/* Waits until everything is sent. */
static int idle(void) {
    int i;
    for (i = 0; i < 50 && (get(FR) & FR_BUSY); i++) pause_ms(1);
    return i < 50;
}

static void set_up(unsigned mode) {
    put(CR, 0);
    put(IMSC, 0);
    put(DMACR, 0);
    put(LCRH, 0); /* empties the buffers */
    put(ICR, 0x7ff);
    put(IBRD, divisor);
    put(FBRD, divisor_64ths);
    put(LCRH, LCRH_8N1_FIFO); /* must follow the divisor */
    put(CR, CR_ON | mode);
}

/* Returns 1 if all lines came back. */
static int exchange(const char *name, unsigned mode, int lines, int gap_ms) {
    char line[LINE + 1];
    long written = 0, seen_received = 0, seen_matched = 0;
    int i, k;
    received = damaged = matched = next_line = filled = 0;
    set_up(mode);
    for (i = 0; i < lines && !stop; i++) {
        make_line(line, i);
        if ((lost = taken())) break;
        for (k = 0; k <= LINE && !(get(FR) & FR_TX_FULL); k++) put(DR, (unsigned char)line[k]);
        written += k;
        pause_ms(gap_ms);
        if ((lost = taken())) break;
        drain(i + 1);
        if (k <= LINE) stop = 1; /* the port does not send */
        if (!mode && i % PER_SECOND == PER_SECOND - 1) { /* one sign each second */
            text(matched > seen_matched ? "+" : received > seen_received ? "?" : ".");
            seen_received = received;
            seen_matched = matched;
        }
    }
    if (!mode) text("\n");
    if (lost) return 0;
    lines = i;
    k = idle();
    drain(lines);
    text(name);
    text(": bytes sent ");
    number(written);
    text(", received ");
    number(received);
    text(", damaged ");
    number(damaged);
    text("; lines sent ");
    number(lines);
    text(", returned intact ");
    number(matched);
    text("\n");
    if (damaged) {
        /* 1xx framing, 2xx parity, 4xx break (line held low), 8xx overrun */
        text("first characters:");
        for (i = 0; i < KEEP && i < received; i++) hex(" ", first[i]);
        text("\n");
    }
    if (!k || written != (long)lines * (LINE + 1)) text("the port did not send everything\n");
    return lines && matched == lines;
}

/* How many interrupts the port has raised since the camera started, or -1 if unknown. */
static long interrupt_count(void) {
    static char b[16384];
    long n, size = 0, total = 0, fd = sys(SYS_OPEN, (long)"/proc/interrupts", 0, 0);
    const char *p = b;
    if (fd < 0) return -1;
    while (size < (long)sizeof b - 1 && (n = sys(SYS_READ, fd, (long)b + size, sizeof b - 1 - size)) > 0) size += n;
    b[size] = 0;
    for (;;) {
        while (*p == ' ') p++;
        if (p[0] == '1' && p[1] == '5' && p[2] == '2' && p[3] == ':') break;
        while (*p && *p != '\n') p++;
        if (!*p++) return -1;
    }
    p += 4;
    while (*p == ' ') p++;
    if (*p < '0' || *p > '9') return -1;
    while (*p >= '0' && *p <= '9') { /* one column for each processor core */
        for (n = 0; *p >= '0' && *p <= '9'; p++) n = n * 10 + *p - '0';
        total += n;
        while (*p == ' ') p++;
    }
    return total;
}

static long map(long fd, unsigned address, int size) {
    return sys6(SYS_MMAP2, 0, size, 3, 1, fd, address >> 12); /* read/write, shared */
}

static int bad(long v) { return (unsigned long)v > (unsigned long)-4096; }

static int run(int seconds) {
    static const int saved[] = {DMACR, IBRD, FBRD, LCRH, CR, IMSC}; /* in the order of restoring */
    static unsigned old[6];
    static long action[5]; /* handler, then no mask and no flags */
    int i, inside, outside = 0, was_on[SWITCHES];
    long count = interrupt_count(), later;
    long m, fd = sys(SYS_OPEN, (long)"/dev/mem", OPEN_FLAGS, 0);
    if (fd == -2) {
        sys(SYS_MKNOD, (long)NODE, 020600, 1 << 8 | 1);
        fd = sys(SYS_OPEN, (long)NODE, OPEN_FLAGS, 0);
        sys(SYS_UNLINK, (long)NODE, 0, 0);
    }
    if (fd < 0) return fail("opening the memory device", fd);
    if (bad(m = map(fd, CLOCK_ADDRESS, 8192))) return fail("reaching the clock", m);
    clock = (volatile unsigned char *)m;
    if (bad(m = map(fd, PORT_ADDRESS, 4096))) return fail("reaching the port", m);
    port = (volatile unsigned char *)m;

    /* Ctrl-C, hang-up and terminate end the test early but still restore the port. */
    action[0] = (long)on_signal;
    sys(SYS_SIGNAL_ACTION, 1, (long)action, 0);
    sys(SYS_SIGNAL_ACTION, 2, (long)action, 0);
    sys(SYS_SIGNAL_ACTION, 15, (long)action, 0);

    for (i = 0; i < SWITCHES; i++) was_on[i] = is_on(i);
    show_switches("switches");
    text(", interrupts so far ");
    number(count);
    pause_ms(2000);
    later = interrupt_count();
    text(", two seconds later ");
    number(later);
    text("\n");
    for (i = 0; i < SWITCHES; i++) was_on[i] = is_on(i); /* may have changed meanwhile */
    if (was_on[PORT_CLOCK] && get(IMSC) && (count < 0 || count != later)) {
        text("result: PORT IN USE, nothing sent\n");
        return 1;
    }
    for (i = 0; i < SWITCHES; i++)
        if (!was_on[i]) turn(i, 1);
    pause_ms(1);
    for (i = 0; i < 6; i++) old[i] = get(saved[i]);
    put(IMSC, 0);
    show_switches("now");
    hex(", source ", clock_get(SOURCE));
    hex("\nport id ", (get(ID1) & 0xff) << 8 | (get(ID0) & 0xff));
    hex(", control ", old[4]);
    hex(", line ", old[3]);
    hex(", interrupts ", old[5]);
    hex(", flags ", get(FR));
    text(", divisor ");
    number(old[1]);
    text("+");
    number(old[2]);
    text("/64\n");

    /* 115200 baud: 12 MHz / (16 * 115200) = 6 + 33/64, 48 MHz / (16 * 115200) = 26 + 3/64 */
    i = (clock_get(SOURCE) & 0xff) == 0x3f;
    divisor = i ? 6 : 26;
    divisor_64ths = i ? 33 : 3;

    inside = exchange("inside the chip", CR_LOOP, 20, 20);
    if (inside) {
        text("sending on shoe pin 11 for ");
        number(seconds);
        text(" seconds, each second shows + intact, ? damaged, . nothing\n");
        outside = exchange("through the shoe", 0, seconds * PER_SECOND, 1000 / PER_SECOND);
    }
    if (lost || taken()) {
        text("result: THE CAMERA TOOK THE PORT BACK\n");
        return 1;
    }

    /* Switching the port on can raise an interrupt, so clear that before allowing interrupts again. */
    put(CR, 0);
    for (i = 0; i < 6; i++) {
        if (saved[i] == IMSC) {
            pause_ms(5);
            put(ICR, 0x7ff);
        }
        put(saved[i], old[i]);
    }
    for (i = SWITCHES - 1; i >= 0; i--)
        if (!was_on[i] && i != SHARED) turn(i, 0);

    text(!inside    ? "result: THE PORT ITSELF DOES NOT WORK\n"
         : outside  ? "result: LINK WORKS\n"
         : matched  ? "result: SOME LINES LOST\n"
         : received ? "result: RECEIVED SOMETHING ELSE\n"
                    : "result: NOTHING RECEIVED\n");
    return !outside;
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
