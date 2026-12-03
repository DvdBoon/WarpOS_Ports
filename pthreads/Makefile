CC = ppc-morphos-gcc --specs=warpup
AR = ppc-morphos-ar
DEBUG = 0
OSTYPE = $(shell uname -s)

# -D_POSIX_THREADS was only added on an OSTYPE of MorphOS below, so a
# cross build never got it.  WARPUP itself comes from the spec file.
CFLAGS = -Wall -I. -D_POSIX_THREADS

ifneq ($(DEBUG), 0)
CFLAGS += -g -DDEBUG
else
CFLAGS += -O2
endif

ifeq ($(OSTYPE), MorphOS)
CFLAGS += -DAROS_ALMOST_COMPATIBLE -D_POSIX_THREADS
endif

ifeq ($(OSTYPE), AROS)
# I shouldn't need to do this manually
CFLAGS += -march=i586
endif

OBJ = \
	pthread.o \
	sched.o \
	semaphore.o \
	threads.o

all: libpthread.a

libpthread.a: $(OBJ)
	$(AR) rcs $@ $?

clean:
	rm -f $(OBJ)
