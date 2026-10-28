/*
 * syscalls.c
 * newlib-nano stubs (CubeMX generates the same file). Nothing here uses
 * files or stdio; these only exist so the linker stops warning about them.
 */
#include <errno.h>
#include <sys/stat.h>

int _close(int fd)                    { (void)fd; return -1; }
int _lseek(int fd, int p, int dir)    { (void)fd; (void)p; (void)dir; return 0; }
int _read(int fd, char *b, int n)     { (void)fd; (void)b; (void)n; return 0; }
int _write(int fd, char *b, int n)    { (void)fd; (void)b; return n; }
int _fstat(int fd, struct stat *st)   { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _isatty(int fd)                   { (void)fd; return 1; }
int _getpid(void)                     { return 1; }
int _kill(int pid, int sig)           { (void)pid; (void)sig; errno = EINVAL; return -1; }
void _exit(int status)                { (void)status; while (1) ; }

/* heap grows up from the end of .bss (`end`, from the linker script) and must
 * stay below the stack reserve (_estack - _Min_Stack_Size) */
extern char end;
extern char _estack;
extern char _Min_Stack_Size;

void *_sbrk(int incr)
{
    static char *heap_end = &end;
    char *limit = &_estack - (unsigned)&_Min_Stack_Size;
    char *prev = heap_end;

    if (heap_end + incr > limit) {
        errno = ENOMEM;
        return (void *)-1;
    }
    heap_end += incr;
    return prev;
}
