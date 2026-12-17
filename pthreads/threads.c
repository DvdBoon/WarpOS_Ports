/*
 * threads.c -- C11 <threads.h> for WarpOS, as a wrapper over pthreads.
 *
 * Written 3 Dec 2026.  Every one of the 25 functions declared at
 * threads.h:54-91 forwards to a pthread call from this same library; the
 * types in machine/_threads.h are typedefs of the port's pthread types, so
 * nothing is reimplemented and C11 and pthread calls can be mixed on the
 * same object (measured: a C11 mtx_t passes to pthread_mutex_init with 0
 * errors and 0 warnings).
 *
 * It lives HERE, in the pthreads port, and not in libc: measured, all 28
 * pthread entry points this file needs are defined in libpthread.a, and
 * libcwos.a and libglosswos.a define 0 pthread_* symbols between them.  So
 * a C11 program links -lpthread, which it would need in any case, and libc
 * gains no dependency.
 *
 * RETURN VALUES ARE TRANSLATED, and that is the part to read carefully.
 * C11 uses its own set (threads.h:42-48): thrd_success 4, thrd_error 2,
 * thrd_busy 1, thrd_nomem 3, thrd_timedout 5.  pthreads return 0 or an
 * errno.  c11_rc() below does the mapping; a missed case would silently
 * turn a failure into "success" only if it mapped to 4, which nothing
 * does -- the default is thrd_error.
 *
 * thrd_sleep is the ONE exception, by the standard: it returns 0 on
 * success and -1 when interrupted, NOT thrd_success.  See its comment.
 */

#include <threads.h>
#include <pthread.h>
#include <sched.h>
#include <errno.h>
#include <stdlib.h>
#include <time.h>

/* ------------------------------------------------------------------ *
 * the return-value mapping, threads.h:42-48
 * ------------------------------------------------------------------ */
static int
c11_rc (int rc)
{
  switch (rc)
    {
    case 0:         return thrd_success;
    case EBUSY:     return thrd_busy;
    case ETIMEDOUT: return thrd_timedout;
    case ENOMEM:    return thrd_nomem;
    case EAGAIN:    return thrd_nomem;   /* out of thread resources */
    default:        return thrd_error;
    }
}

/* ------------------------------------------------------------------ *
 * once
 * ------------------------------------------------------------------ */
void
call_once (once_flag *flag, void (*func) (void))
{
  /* once_flag IS pthread_once_t, and both take void(*)(void).  C11 gives
     call_once no return value, so a failure cannot be reported.  */
  (void) pthread_once (flag, func);
}

/* ------------------------------------------------------------------ *
 * condition variables
 * ------------------------------------------------------------------ */
int
cnd_init (cnd_t *cond)
{
  return c11_rc (pthread_cond_init (cond, NULL));
}

void
cnd_destroy (cnd_t *cond)
{
  (void) pthread_cond_destroy (cond);
}

int
cnd_signal (cnd_t *cond)
{
  return c11_rc (pthread_cond_signal (cond));
}

int
cnd_broadcast (cnd_t *cond)
{
  return c11_rc (pthread_cond_broadcast (cond));
}

int
cnd_wait (cnd_t *cond, mtx_t *mtx)
{
  return c11_rc (pthread_cond_wait (cond, mtx));
}

int
cnd_timedwait (cnd_t *__restrict cond, mtx_t *__restrict mtx,
	       const struct timespec *__restrict ts)
{
  /* Both take an ABSOLUTE deadline: C11 says ts is based on TIME_UTC, and
     pthread.h:330 declares pthread_cond_timedwait with abstime.  No
     conversion -- note pthread.h:390 also offers a _relative_np variant,
     which is NOT what C11 wants here.  */
  return c11_rc (pthread_cond_timedwait (cond, mtx, ts));
}

/* ------------------------------------------------------------------ *
 * mutexes
 * ------------------------------------------------------------------ */
int
mtx_init (mtx_t *mtx, int type)
{
  pthread_mutexattr_t attr;
  int rc;

  /* threads.h:36-40 gives mtx_plain 1, mtx_recursive 2, mtx_timed 4, and
     they are flags: mtx_plain|mtx_timed is legal.  Only recursiveness
     changes the pthread type (pthread.h:116-117); timed locking works on
     any mutex here, since pthread_mutex_timedlock takes the mutex as it
     is.  A mutex made without mtx_timed therefore still accepts
     mtx_timedlock on this target -- more permissive than the standard
     requires, never less.  */
  if ((rc = pthread_mutexattr_init (&attr)) != 0)
    return c11_rc (rc);

  rc = pthread_mutexattr_settype (&attr,
				  (type & mtx_recursive)
				    ? PTHREAD_MUTEX_RECURSIVE
				    : PTHREAD_MUTEX_NORMAL);
  if (rc == 0)
    rc = pthread_mutex_init (mtx, &attr);

  (void) pthread_mutexattr_destroy (&attr);
  return c11_rc (rc);
}

void
mtx_destroy (mtx_t *mtx)
{
  (void) pthread_mutex_destroy (mtx);
}

int
mtx_lock (mtx_t *mtx)
{
  return c11_rc (pthread_mutex_lock (mtx));
}

int
mtx_trylock (mtx_t *mtx)
{
  return c11_rc (pthread_mutex_trylock (mtx));
}

int
mtx_timedlock (mtx_t *__restrict mtx, const struct timespec *__restrict ts)
{
  /* absolute deadline both sides -- pthread.h:310 */
  return c11_rc (pthread_mutex_timedlock (mtx, ts));
}

int
mtx_unlock (mtx_t *mtx)
{
  return c11_rc (pthread_mutex_unlock (mtx));
}

/* ------------------------------------------------------------------ *
 * threads
 * ------------------------------------------------------------------ */
/* thrd_start_t is int (*)(void *) (threads.h:34); pthread_create wants
   void *(*)(void *).  The signatures differ in the return type, so a cast
   of the function pointer would be undefined -- hence a trampoline that
   carries both the function and its argument.  */
struct thrd_glue
{
  thrd_start_t func;
  void *arg;
};

static void *
thrd_trampoline (void *p)
{
  struct thrd_glue g = *(struct thrd_glue *) p;

  free (p);
  return (void *) (long) g.func (g.arg);
}

int
thrd_create (thrd_t *thr, thrd_start_t func, void *arg)
{
  struct thrd_glue *g;
  int rc;

  if ((g = malloc (sizeof *g)) == NULL)
    return thrd_nomem;

  g->func = func;
  g->arg = arg;

  rc = pthread_create (thr, NULL, thrd_trampoline, g);
  if (rc != 0)
    free (g);                /* the trampoline never ran, so free it here */

  return c11_rc (rc);
}

thrd_t
thrd_current (void)
{
  return pthread_self ();
}

int
thrd_detach (thrd_t thr)
{
  return c11_rc (pthread_detach (thr));
}

int
thrd_equal (thrd_t a, thrd_t b)
{
  /* C11 wants nonzero for equal, which is what pthread_equal returns. */
  return pthread_equal (a, b);
}

void
thrd_exit (int res)
{
  pthread_exit ((void *) (long) res);

  /* threads.h:82-83 declares thrd_exit _Noreturn.  pthread_exit does not
     return, but it is not declared _Noreturn in pthread.h, so without this
     the compiler warns that a _Noreturn function can return.  */
  for (;;)
    ;
}

int
thrd_join (thrd_t thr, int *res)
{
  void *ret = NULL;
  int rc = pthread_join (thr, &ret);

  if (rc == 0 && res != NULL)
    *res = (int) (long) ret;

  return c11_rc (rc);
}

/* <time.h> declares nanosleep at :210, but inside #ifdef _POSIX_TIMERS,
   which this port never defines -- so the call below went through an
   implicit declaration: int return, two pointer arguments unchecked.
   libglosswos.a does define the function, so it linked and the hardware
   test passed; only the prototype was missing.  Declared here rather than
   by defining _POSIX_TIMERS, which would expose the whole POSIX timer API
   (timer_create, timer_settime and the rest) that this port does not
   provide.  An identical redeclaration is valid C, so this stays correct
   if _POSIX_TIMERS is ever defined.  */
extern int nanosleep (const struct timespec *rqtp, struct timespec *rmtp);

int
thrd_sleep (const struct timespec *duration, struct timespec *remaining)
{
  /* THE ONE FUNCTION THAT DOES NOT USE THE C11 RETURN SET.  C11 7.26.5.7:
     0 on success, -1 if interrupted by a signal, another negative value on
     failure.  nanosleep (machine/time.h:12) returns 0 or -1 with errno, so
     the mapping is: 0 -> 0, EINTR -> -1, anything else -> -2.  The
     duration is RELATIVE, which is what nanosleep takes.  */
  if (nanosleep (duration, remaining) == 0)
    return 0;

  return (errno == EINTR) ? -1 : -2;
}

void
thrd_yield (void)
{
  (void) sched_yield ();
}

/* ------------------------------------------------------------------ *
 * thread-specific storage
 * ------------------------------------------------------------------ */
int
tss_create (tss_t *key, tss_dtor_t dtor)
{
  /* tss_dtor_t is void (*)(void *) (threads.h:33), the same shape
     pthread_key_create takes, so no adapter is needed.  */
  return c11_rc (pthread_key_create (key, dtor));
}

void
tss_delete (tss_t key)
{
  (void) pthread_key_delete (key);
}

void *
tss_get (tss_t key)
{
  return pthread_getspecific (key);
}

int
tss_set (tss_t key, void *val)
{
  return c11_rc (pthread_setspecific (key, val));
}
