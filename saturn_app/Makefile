ifeq ($(strip $(YAUL_INSTALL_ROOT)),)
  $(error Undefined YAUL_INSTALL_ROOT (install root directory): run ./compile.sh)
endif

include $(YAUL_INSTALL_ROOT)/share/build.pre.mk

SH_PROGRAM:= game
# gen/ is written by compile.sh: the same sources with the accents in their strings turned into Latin-1
SH_SRCS:= \
	gen/main.c \
	gen/gfx.c \
	gen/data.c \
	gen/save.c

SH_CFLAGS+= -O2 -I. $(EXTRA)
SH_LDFLAGS+=

IP_VERSION:= V2.000
IP_RELEASE_DATE:= 20261223
IP_AREAS:= JTUBKAEL
IP_PERIPHERALS:= JAMKST
IP_TITLE:= BIBLIA SAGRADA ACF
IP_MASTER_STACK_ADDR:= 0x06004000
IP_SLAVE_STACK_ADDR:= 0x06001E00
IP_1ST_READ_ADDR:= 0x06004000
IP_1ST_READ_SIZE:= 0

include $(YAUL_INSTALL_ROOT)/share/build.post.iso-cue.mk
