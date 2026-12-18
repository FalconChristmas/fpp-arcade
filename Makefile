SRCDIR ?= /opt/fpp/src
include $(SRCDIR)/makefiles/common/setup.mk
include $(SRCDIR)/makefiles/platform/*.mk

all: libfpp-arcade.$(SHLIB_EXT)
debug: all

CFLAGS+=-I.
OBJECTS_fpp_arcade_so += src/FPPArcade.o src/FPPArcadeGame.o src/FPPTetris.o src/FPPPong.o src/FPPSnake.o src/FPPBreakout.o src/FPPSimpleGames.o src/FPPFrogger.o src/FPPMazeChase.o src/FPPBarrelClimb.o src/FPPStarDefenders.o src/FPPAsteroidOrbit.o src/FPPStickBridge.o src/FPPSkyJump.o src/FPPReindeerRun.o src/FPPRoadRace.o src/FPPSnowballFight.o src/ArcadeSound.o
LIBS_fpp_arcade_so += -L$(SRCDIR) -lfpp -ljsoncpp -ldrogon -ltrantor
CXXFLAGS_src/FPPArcade.o += -I$(SRCDIR)
CXXFLAGS_src/FPPArcadeGame.o += -I$(SRCDIR)
CXXFLAGS_src/ArcadeSound.o += -I$(SRCDIR)

# SDL is only used for game-controller input on macOS, where there is no
# /dev/input/jsN. Linux/Pi use the raw Linux joystick API and don't link SDL.
ifeq '$(ARCH)' 'OSX'
LIBS_fpp_arcade_so += -lSDL2
else
# Sound effects play through PipeWire, or ALSA where there is no PipeWire
# (src/ArcadeSound.h); there is no sound on macOS. A build without PipeWire's
# headers plays through ALSA only.
LIBS_fpp_arcade_so += -lasound
CXXFLAGS_src/ArcadeSound.o += $(shell pkg-config --cflags libpipewire-0.3 2>/dev/null)
LIBS_fpp_arcade_so += $(shell pkg-config --libs libpipewire-0.3 2>/dev/null)
endif


%.o: %.cpp Makefile
	$(CCACHE) $(CC) $(CFLAGS) $(CXXFLAGS) $(CXXFLAGS_$@) -c $< -o $@

# Linked beside the old library and renamed over it, so a running fppd keeps
# the copy it has loaded until it restarts. Linking straight onto it rewrote
# the file fppd was running from, and it died of a bus error.
libfpp-arcade.$(SHLIB_EXT): $(OBJECTS_fpp_arcade_so) $(SRCDIR)/libfpp.$(SHLIB_EXT)
	$(CCACHE) $(CC) -shared $(CFLAGS_$@) $(OBJECTS_fpp_arcade_so) $(LIBS_fpp_arcade_so) $(LDFLAGS) -o $@.new
	mv -f $@.new $@

clean:
	rm -f libfpp-arcade.$(SHLIB_EXT) libfpp-arcade.$(SHLIB_EXT).new $(OBJECTS_fpp_arcade_so)

