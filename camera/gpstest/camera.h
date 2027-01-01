/* The few functions gpstest takes from the camera's own libraries. */
int osal_valloc_msg_wait(unsigned queue, void **msg, int size, int wait);
int osal_snd_sync_msg(unsigned queue, void *msg);
int osal_snd_sync_direct(unsigned queue, void *msg);
int osal_free_msg(unsigned queue, void *msg);

extern void *stdout;
int printf(const char *format, ...);
int setvbuf(void *stream, char *buffer, int mode, unsigned size);
unsigned sleep(unsigned seconds);
long time(long *t);
int open(const char *path, int flags, int mode);
int close(int fd);
int dup2(int from, int to);
int fork(void);
int setsid(void);
void _exit(int status);
void (*signal(int sig, void (*handler)(int)))(int);
int __libc_start_main(int (*main)(int, char **), int argc, char **argv, void (*init)(void),
                      void (*fini)(void), void (*rtld_fini)(void), void *stack_end);
