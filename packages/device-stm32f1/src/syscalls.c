/* Stub syscall newlib untuk firmware bare-metal (tanpa OS / file system).
   Menimpa stub dari --specs=nosys.specs agar linker tidak memberi warning. */

#include <stddef.h>
#include <sys/stat.h>

void _exit(int status)
{
  (void)status;
  for (;;) {
    /* tidak ada tempat untuk kembali */
  }
}

int _close(int fd)
{
  (void)fd;
  return -1;
}

int _fstat(int fd, struct stat *st)
{
  (void)fd;
  if (st != NULL) {
    st->st_mode = S_IFCHR;
  }
  return 0;
}

int _isatty(int fd)
{
  (void)fd;
  return 1;
}

int _lseek(int fd, int offset, int whence)
{
  (void)fd;
  (void)offset;
  (void)whence;
  return -1;
}

int _read(int fd, char *ptr, int len)
{
  (void)fd;
  (void)ptr;
  (void)len;
  return 0;
}

int _write(int fd, const char *ptr, int len)
{
  (void)fd;
  (void)ptr;
  return len;
}

void *_sbrk(ptrdiff_t incr)
{
  (void)incr;
  return (void *)-1;
}

int _kill(int pid, int sig)
{
  (void)pid;
  (void)sig;
  return -1;
}

int _getpid(void)
{
  return 1;
}
