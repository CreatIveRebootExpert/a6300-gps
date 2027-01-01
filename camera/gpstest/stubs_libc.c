/* Link-time stand-in: names only, so that building needs no files from the camera. */
void *stdout;
void printf(void) {}
void setvbuf(void) {}
void sleep(void) {}
void signal(void) {}
void __libc_start_main(void) {}
void time(void) {}
void open(void) {}
void close(void) {}
void dup2(void) {}
void fork(void) {}
void setsid(void) {}
void _exit(void) {}
