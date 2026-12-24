/* What game_end.h needs of FreeBSD's sys/event.h, for the host tests on Linux. */
#ifndef TESTS_SYS_EVENT_H
#define TESTS_SYS_EVENT_H
#include <stdint.h>
#include <time.h>
struct kevent { uintptr_t ident; short filter; unsigned short flags; unsigned fflags; intptr_t data; void *udata; };
#define EV_SET(k, a, b, c, d, e, f) (*(k) = (struct kevent){ (a), (b), (c), (d), (e), (f) })
#define EVFILT_PROC (-5)
#define EV_ADD 0x0001
#define NOTE_EXIT 0x80000000u
int kqueue(void);
int kevent(int kq, const struct kevent *in, int nin, struct kevent *out, int nout, const struct timespec *most);
#endif
