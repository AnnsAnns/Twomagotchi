# Runs the user interface of the snake game on the PC.
#
#   make play       open a window, steer with the arrow keys, Enter and Escape
#   make shots      play the scripts in shots.py and save pictures to shots/
#   make art        draw the graphics again after a change in snake_ui/art/

APPLICATION = snake_sim

BOARD ?= native64
RIOTBASE ?= $(CURDIR)/../RIOT

EXTERNAL_MODULE_DIRS += $(CURDIR)/..
FEATURES_REQUIRED += arch_native
USEMODULE += snake_ui
USEMODULE += shell

# SDL needs a lot of stack
CFLAGS += -DTHREAD_STACKSIZE_MAIN='(64 * 1024)'
CFLAGS += -DSDL_ZOOM=3
# allow long commands
CFLAGS += -DSTDIO_RX_BUFSIZE=256
# The simulation controls the clock of LVGL and the session, see main.c
LINKFLAGS += -Wl,--wrap=lv_tick_get -Wl,--wrap=lv_tick_elaps
LINKFLAGS += -Wl,--wrap=snake_session_update

DEVELHELP ?= 1
QUIET ?= 1

include $(RIOTBASE)/Makefile.include

.PHONY: play shots art

play: all
	$(ELFFILE)

shots: all
	./shots.py $(ELFFILE) $(CURDIR)/shots

art:
	@mkdir -p $(CURDIR)/shots
	$(CURDIR)/../snake_ui/art/make_art.py $(CURDIR)/../snake_ui/art.c $(CURDIR)/shots/art.png
