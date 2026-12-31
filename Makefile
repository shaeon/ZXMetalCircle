#
# Makefile - ZXCircle
#
# Uso: make CIRCLESTDLIB=/ruta/a/circle-stdlib   (configurado con ./configure -r <modelo>
#      y con la newlib y las bibliotecas de Circle ya compiladas; ver build.sh)
#

CIRCLESTDLIB ?= ../circle-stdlib

# Config.mk de circle-stdlib: CIRCLEHOME, las cabeceras de newlib (-nostdinc
# -isystem ...) y la ruta de sus bibliotecas
include $(CIRCLESTDLIB)/Config.mk

OBJS	= src/main.o src/kernel.o src/spectrum.o src/spec256file.o src/spec256video.o src/sha256.o src/ula.o src/zxmemory.o src/pagers.o src/timexdock.o src/divmmc.o src/ata.o src/smuc.o src/gsound.o src/configtxt.o src/midiout.o src/tapedeck.o src/ay8912.o src/tsfm.o src/cmos.o src/audiomixer.o \
	  src/tape.o src/inflate.o src/zipfile.o src/updater.o src/updatefs.o src/kernelupdate.o src/padassign.o src/usbport.o src/padprofile.o src/kernelpad.o src/kernelpadtest.o src/kernelhdmi.o src/kernellogitech.o src/kernellogsd.o src/kerneldebug.o src/debugctl.o src/romlabels.o src/romlabels81.o src/displaymode.o src/displaychoose.o src/kernelrefresh.o src/kernelhztest.o src/factory.o src/kernelpokes.o src/kernelsystem.o src/kernelwifi.o src/kernelbench.o src/wificonfig.o src/pokfile.o src/kernelfiles.o src/kerneltape.o src/filecopy.o src/kernelzx81.o src/kernelace.o src/kernelsam.o src/samcoupe.o src/samsid.o src/atomlite.o src/samstate.o src/samtape.o src/deflate.o src/wd1772.o src/saa1099.o src/rawfloppy.o src/kernelautorun.o src/kernelspectrum.o src/filetypes.o src/zx81.o src/zx81machine.o src/jupiterace.o src/zx8xtapeout.o src/zxprinter.o src/snapshot.o src/interface1.o src/zxkeyboard.o src/hostinput.o src/gpiokeyboard.o src/recreated.o src/video.o src/menu.o src/network.o src/summertime.o src/webserver.o src/webdaemon.o src/netstats.o src/webfiles.o src/logring.o src/plus3disk.o src/beta128.o src/wd1793.o src/sdcard.o src/harddisk.o src/tnfs.o src/tnfsbrowser.o src/earinput.o src/earsource.o src/exclusions.o src/optcheck.o src/spectranet.o src/snetcircle.o src/settings.o src/esxfolder.o src/zxnet.o src/if1link.o src/i18n.o src/videocore.o \
	  src/download/httpsclient.o src/download/zxinfo.o src/download/circleglue.o src/roms.o \
	  third_party/z80cpp/z80.o \
	  third_party/mame/upd765.o third_party/mame/fdc_pll.o third_party/mame/dskimage.o \
	  third_party/mame/compat/floppy.o third_party/mame/compat/scheduler.o \
	  third_party/ymfm/ymfm_opn.o third_party/ymfm/ymfm_ssg.o third_party/ymfm/ymfm_adpcm.o \
	  $(patsubst %.cc,%.o,$(wildcard third_party/resid/*.cc))

# Orden de enlace (el de los ejemplos de circle-stdlib): primero newlib, para
# que sus funciones (strlen, strcmp, memcmp, memchr... en ensamblador
# optimizado para ARMv7/ARMv8) ganen a las que pudiera traer Circle. Por diseño
# de circle-newlib, memcpy, memset y memmove (lib/util*.o) y malloc y free
# (lib/alloc.o) son siempre los de Circle: newlib se compila sin ellos. build.sh
# lo comprueba en el mapa del enlazador (tools/origen_simbolos.py).
LIBS	= $(CIRCLE_STDLIB_INSTALL_DIR)/lib/libm.a \
	  $(CIRCLE_STDLIB_INSTALL_DIR)/lib/libc.a \
	  $(CIRCLE_STDLIB_INSTALL_DIR)/lib/libcirclenewlib.a \
	  $(CIRCLEHOME)/addon/wlan/hostap/wpa_supplicant/libwpa_supplicant.a \
	  $(CIRCLEHOME)/addon/wlan/libwlan.a \
	  $(CIRCLEHOME)/lib/net/libnet.a \
	  $(CIRCLEHOME)/lib/sched/libsched.a \
	  $(CIRCLEHOME)/addon/fatfs/libfatfs.a \
	  $(CIRCLEHOME)/addon/SDCard/libsdcard.a \
	  $(CIRCLEHOME)/lib/usb/libusb.a \
	  $(CIRCLEHOME)/lib/input/libinput.a \
	  $(CIRCLEHOME)/lib/sound/libsound.a \
	  $(CIRCLEHOME)/lib/fs/libfs.a \
	  $(CIRCLEHOME)/lib/libcircle.a

# VCHIQ (el servicio de TV del firmware, para cambiar el modo HDMI al vuelo):
# solo en las Pi 1 a 4; la 5 no lo tiene
# (RASPPI lo define Rules.mk más abajo, tarde para LIBS: se lee del Config.mk de Circle)
ZXMC_RASPPI := $(shell sed -n 's/^RASPPI *= *//p' $(CIRCLEHOME)/Config.mk)
# Pi 5: el cambio de modo HDMI al vuelo, con el código de BMC64 (src/kms)
ifeq ($(strip $(ZXMC_RASPPI)),5)
OBJS	+= src/kms/common/filter.o src/kms/common/modes.o \
	   src/kms/pi5/dlist.o src/kms/pi5/hvs.o src/kms/pi5/modeset.o src/kms/pi5/phy.o \
	   src/pi5plane.o
endif
ifneq ($(strip $(ZXMC_RASPPI)),5)
LIBS	+= $(CIRCLEHOME)/addon/vc4/vchiq/libvchiq.a \
	   $(CIRCLEHOME)/addon/linux/liblinuxemu.a
endif

# Mbed TLS (HTTPS): se compila toda la biblioteca; lo no configurado queda vacío
OBJS	+= $(patsubst %.c,%.o,$(wildcard third_party/mbedtls/library/*.c))
# gcc 14 avisa en mbedtls_xor (inline desde ctr_drbg.c) de un índice fuera de
# un array de 48 bytes que no ocurre (falso positivo; la 15 ya no lo da)
third_party/mbedtls/library/ctr_drbg.o: CFLAGS += -Wno-array-bounds
# ymfm (TurboSound FM): un aviso de signo sin importancia en lo que no se usa (ADPCM)
third_party/ymfm/ymfm_adpcm.o: CPPFLAGS += -Wno-sign-compare

include $(CIRCLEHOME)/Rules.mk

INCLUDE	:= $(CIRCLE_STDLIB_INCLUDES) $(INCLUDE)
INCLUDE	+= -I third_party/mbedtls/include -I third_party/mbedtls -I src -I third_party/z80cpp -I third_party/compat -I third_party/mame/compat -I third_party/mame -I third_party/ymfm -I third_party/resid -I .
DEFINE	+= -DWITH_BREAKPOINT_SUPPORT -DWITH_EXEC_DONE -DMBEDTLS_CONFIG_FILE='"zxmc_config.h"'
OPTIMIZE = -O3

src/roms.o: roms/spectrum.rom roms/128-0.rom roms/128-1.rom
src/factory.o: boot/config.txt boot/cmdline.txt

-include $(DEPS)

# reSID (el SID del SAM Coupé) lleva la extensión .cc
third_party/resid/%.o: third_party/resid/%.cc
	@echo "  CPP   $@"
	@$(CPP) $(CPPFLAGS) -c -o $@ $<
