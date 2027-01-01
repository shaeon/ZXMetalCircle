#!/bin/bash
#
# build.sh - Compila ZXMetalCircle para todos los modelos de Raspberry Pi y prepara la SD
#
# Un único código para 32 bits (AArch32) y 64 bits (AArch64). Cada "objetivo"
# es una combinación de modelo y arquitectura, con su propio kernel:
#
#   Objetivo  Modelos                        Bits  Kernel
#   1         Pi 1, Zero, Zero W             32    kernel.img
#   2         Pi 2                           32    kernel7.img
#   3-32      Pi 3, Zero 2 W                 32    kernel8-32.img
#   4-32      Pi 4, 400                      32    kernel7l.img
#   3-64      Pi 3, Zero 2 W                 64    kernel8.img
#   4-64      Pi 4, 400                      64    kernel8-rpi4.img
#   5         Pi 5, 500                      64    kernel_2712.img
#
# config.txt elige el kernel de cada modelo: por defecto, 64 bits en la Pi 3,
# Zero 2 W, 4, 400 y 5; los de 32 bits de la Pi 3 y 4 quedan en la SD como
# alternativa (ver boot/config.txt).
#
# Circle va dentro de circle-stdlib (versión fija, CSTDLIB_TAG): la biblioteca
# de C es la newlib de circle-stdlib y la de C++, la libstdc++ del compilador.
#
# Requisitos: Arm GNU Toolchain (arm-none-eabi para 32 bits y aarch64-none-elf
# para 64 bits; probado con la 14.2 y la 15.2), git, wget, make, python3,
# mtools y dosfstools
#
# Uso: ./build.sh                 (todos los objetivos; descarga circle-stdlib y el firmware si no están)
#      ./build.sh 3-64            (solo uno)
#      ./build.sh "1 3-64 5"      (varios)
#      QEMU=1 ./build.sh "1 3-64" (kernels para probar en QEMU, en qemu/: sin
#                                  sonido, que QEMU no emula; ver README)
#      LIMPIO=1 ./build.sh 3-64   (desde cero; sin LIMPIO, solo se recompila lo que ha cambiado)
#
set -e

ROOT="$(cd "$(dirname "$0")" && pwd)"
WORK="${WORK:-$ROOT/build}"
# circle-stdlib v21 = Circle Step51.1.1 + circle-newlib
CSTDLIB_REPO="https://github.com/smuehlst/circle-stdlib.git"
CSTDLIB_TAG="${CSTDLIB_TAG:-v21}"
PREFIX32="${PREFIX32:-${PREFIX:-arm-none-eabi-}}"
PREFIX64="${PREFIX64:-aarch64-none-elf-}"
JOBS="${JOBS:-$(nproc)}"
QEMU="${QEMU:-0}"
LIMPIO="${LIMPIO:-0}"

# Zona reservada para el kernel (código + datos + BSS), en MB: KERNEL_MAX_SIZE
# de Circle (--kernel-max-size del configure de circle-stdlib). Con 8 hay
# margen para las máquinas nuevas; solo quita esa memoria al heap.
KERNEL_MB=8
KERNEL_MAX_HEX=$(printf "0x%X" $((KERNEL_MB * 0x100000)))

# Tamaños de los bloques del heap de Circle (HEAP_BLOCK_BUCKET_SIZES): un
# bloque liberado solo se vuelve a usar si cabe en uno de estos, y los de
# fábrica acaban en 512 KB. Más grandes se perdían al liberarlos: las páginas
# de la web de una carpeta con muchos ficheros (CString crece de una vez en
# otra), las búsquedas y descargas de ZXDB (16 MB) o el ZIP que se abre en la
# web. Con estos, hasta 32 MB se reutilizan.
HEAP_BUCKETS="0x40,0x400,0x1000,0x4000,0x10000,0x40000,0x80000,0x100000,0x200000,0x400000,0x800000,0x1000000,0x2000000"

TARGETS="${1:-1 2 3-32 4-32 3-64 4-64 5}"

# Por objetivo: modelo para ./configure -r, bits, kernel y carpeta de
# circle-stdlib (cada objetivo compila su propia newlib y su propia Circle)
declare -A RASPPI=( [1]=1 [2]=2 [3-32]=3 [4-32]=4 [3-64]=3 [4-64]=4 [5]=5 )
declare -A BITS=(   [1]=32 [2]=32 [3-32]=32 [4-32]=32 [3-64]=64 [4-64]=64 [5]=64 )
declare -A KERNEL=( [1]=kernel.img [2]=kernel7.img [3-32]=kernel8-32.img [4-32]=kernel7l.img
		    [3-64]=kernel8.img [4-64]=kernel8-rpi4.img [5]=kernel_2712.img )
declare -A SDIR=(   [1]=cstdlib-r1 [2]=cstdlib-r2 [3-32]=cstdlib-r3 [4-32]=cstdlib-r4
		    [3-64]=cstdlib-r3-64 [4-64]=cstdlib-r4-64 [5]=cstdlib-r5 )

for T in $TARGETS; do
	if [ -z "${RASPPI[$T]}" ]; then
		echo "Objetivo desconocido: $T (válidos: 1 2 3-32 4-32 3-64 4-64 5)"
		exit 1
	fi
	if [ "${BITS[$T]}" = 64 ]; then P="$PREFIX64"; else P="$PREFIX32"; fi
	if ! command -v "${P}gcc" > /dev/null; then
		echo "Falta el compilador ${P}gcc para el objetivo $T (Arm GNU Toolchain en el PATH)"
		exit 1
	fi
done

mkdir -p "$WORK" "$ROOT/sdcard"
# ruta absoluta (configure y make se lanzan desde otras carpetas)
WORK="$(cd "$WORK" && pwd)"
SRC="$WORK/circle-stdlib-src"
CSRC="$SRC/libs/circle"

# circle-stdlib con sus submódulos de Circle y newlib (no los de mbed TLS ni
# los de sus pruebas: el emulador trae su propio mbed TLS)
if [ ! -d "$SRC" ]; then
	git clone --depth 1 -b "$CSTDLIB_TAG" "$CSTDLIB_REPO" "$SRC"
fi
if [ ! -f "$CSRC/Rules.mk" ] || [ ! -f "$SRC/libs/circle-newlib/configure" ]; then
	git -C "$SRC" submodule update --init --depth 1 libs/circle libs/circle-newlib
fi

# FatFs con f_mkfs y f_expand (esxDOS sobre una carpeta crea su imagen FAT) y
# con "fast seek" (las imágenes de disco duro del +3e). Se cambia en el
# original, antes de copiarlo para cada objetivo: así todo lo que usa la
# estructura FIL (también la WiFi y wpa_supplicant) se compila ya con ello.
if ! grep -q "define FF_USE_FASTSEEK.1" "$CSRC/addon/fatfs/ffconf.h"; then
	sed -i 's/#define FF_USE_MKFS\t\t0/#define FF_USE_MKFS\t\t1/' "$CSRC/addon/fatfs/ffconf.h"
	sed -i 's/#define FF_USE_EXPAND\t0/#define FF_USE_EXPAND\t1/' "$CSRC/addon/fatfs/ffconf.h"
	sed -i 's/#define FF_USE_FASTSEEK\t0/#define FF_USE_FASTSEEK\t1/' "$CSRC/addon/fatfs/ffconf.h"
fi

# FatFs con los nombres largos en UTF-8 (FF_LFN_UNICODE 2): así se ven bien
# los nombres con letras que no están en la página 850, como las rusas, y
# los que llegan por la web (que ya vienen en UTF-8). Los ficheros de texto
# que se leen con f_gets (excluir.txt...) también en UTF-8, sin convertir.
if ! grep -q "define FF_LFN_UNICODE.2" "$CSRC/addon/fatfs/ffconf.h"; then
	sed -i 's/#define FF_LFN_UNICODE\t0/#define FF_LFN_UNICODE\t2/' "$CSRC/addon/fatfs/ffconf.h"
	sed -i 's/#define FF_STRF_ENCODE\t0/#define FF_STRF_ENCODE\t3/' "$CSRC/addon/fatfs/ffconf.h"
fi

# WiFi: wpa_supplicant (submódulo hostap) y firmware de los chips Broadcom
if [ ! -f "$CSRC/addon/wlan/hostap/wpa_supplicant/Makefile.circle" ]; then
	git -C "$CSRC" submodule update --init --depth 1 addon/wlan/hostap
fi
if [ ! -f "$CSRC/addon/wlan/firmware/brcmfmac43430-sdio.bin" ]; then
	make -C "$CSRC/addon/wlan/firmware" firmware
fi
# firmware propio de la Pi 5 (mismo chip 43455, otros nombres de fichero)
if [ ! -f "$CSRC/addon/wlan/firmware/brcmfmac43455-sdio.raspberrypi,5-model-b.bin" ]; then
	make -C "$CSRC/addon/wlan/firmware" firmware5
fi

# Bibliotecas de Circle que usa el emulador
CIRCLE_LIBS="lib lib/usb lib/input lib/fs lib/sound lib/net lib/sched addon/SDCard addon/fatfs addon/wlan"
# y en las Pi 1 a 4, VCHIQ (el servicio de TV, para el modo HDMI al vuelo)
CIRCLE_LIBS_VCHIQ="addon/linux addon/vc4/vchiq"

build_circle_libs ()
{
	local C="$1" ACTION="$2"
	local LIBS="$CIRCLE_LIBS"
	[ "$3" != 5 ] && LIBS="$LIBS $CIRCLE_LIBS_VCHIQ"
	for D in $LIBS; do
		[ "$ACTION" = clean ] && make -C "$C/$D" clean > /dev/null
		make -C "$C/$D" -j"$JOBS" > /dev/null
	done
	[ "$ACTION" = clean ] && make -C "$C/addon/wlan/hostap/wpa_supplicant" -f Makefile.circle clean > /dev/null
	make -C "$C/addon/wlan/hostap/wpa_supplicant" -f Makefile.circle -j"$JOBS" > /dev/null
}

for T in $TARGETS; do
	R="${RASPPI[$T]}"
	if [ "${BITS[$T]}" = 64 ]; then P="$PREFIX64"; else P="$PREFIX32"; fi
	echo "=== Objetivo $T: Raspberry Pi $R, ${BITS[$T]} bits ==="
	S="$WORK/${SDIR[$T]}"
	C="$S/libs/circle"
	if [ "${BITS[$T]}" = 64 ]; then NL=aarch64-none-circle; else NL=arm-none-circle; fi
	# USB por FIQ en las Pi 1, Zero, 2 y 3 (las del controlador DWHCI; en la
	# 4 y la 5 no influye): con la IRQ, las interrupciones del USB (8000 por
	# segundo) se pueden retrasar y perder microtramas, y en la Pi 3 un
	# teclado con hub y ratón dejaba de responder a las pocas horas (#756 de
	# Circle). Con USE_USB_FIQ aguantó 24 h sin un error. Rene Stange lo está
	# mirando: cuando lo deje en una versión publicada de Circle, se quita de
	# aquí. (El FIQ no se puede usar para otra cosa: el emulador no lo usa.)
	USBFIQ=0
	if [ "$R" -le 3 ]; then
		USBFIQ=1
	fi
	MULTICORE=0
	if [ "$R" -ge 2 ]; then
		MULTICORE=1
	fi
	# Se rehace todo si faltan las bibliotecas o si se compilaron con otro
	# tamaño de kernel, con o sin el USB por FIQ o los varios núcleos, con otros bloques del heap
	# o con FatFs sin UTF-8 (una compilación incremental de antes de cambiarlo)
	if [ ! -f "$C/lib/libcircle.a" ] || [ ! -f "$S/install/$NL/lib/libc.a" ] \
	   || ! grep -q "KERNEL_MAX_SIZE=$KERNEL_MAX_HEX\b" "$C/Config.mk" \
	   || [ "$(grep -c -- "-DUSE_USB_FIQ" "$C/Config.mk")" != "$USBFIQ" ] \
	   || [ "$(grep -c -- "-DARM_ALLOW_MULTI_CORE" "$C/Config.mk")" != "$MULTICORE" ] \
	   || ! grep -q -- "-DHEAP_BLOCK_BUCKET_SIZES=$HEAP_BUCKETS\b" "$C/Config.mk" \
	   || ! grep -q "define FF_LFN_UNICODE.2" "$C/addon/fatfs/ffconf.h"; then
		rm -rf "$S"
		cp -a "$SRC" "$S"
		# Pi 2 a 5: soporte multinúcleo de Circle (cada núcleo, a lo suyo: ver
		# src/cores.h)
		OPT="-o HEAP_BLOCK_BUCKET_SIZES=$HEAP_BUCKETS"
		if [ "$R" -ge 2 ]; then
			OPT="$OPT -o ARM_ALLOW_MULTI_CORE"
		fi
		if [ "$USBFIQ" = 1 ]; then
			OPT="$OPT -o USE_USB_FIQ"
		fi
		( cd "$S" && ./configure -r "$R" -p "$P" --kernel-max-size "$KERNEL_MB" $OPT \
				> "$S/configure.log" 2>&1 ) \
			|| { tail -30 "$S/configure.log"; exit 1; }
		echo "Compilando newlib (unos minutos)..."
		# MAKEINFO=true: sin texinfo (solo hace la documentación de newlib)
		make -C "$S" newlib MAKEINFO=true > "$S/newlib.log" 2>&1 || { tail -50 "$S/newlib.log"; exit 1; }
		build_circle_libs "$C" "" "$R"
	fi
	# Desenchufar un aparato USB en las Pi 1, Zero, 2 y 3 (Circle 51.1): si le
	# pillaba una transferencia a medias, el canal parado avisaba dos veces y
	# Circle se paraba (dwhcidevice.cpp, "pStageData != 0"); además, la
	# transferencia volvía a la cola cuando el aparato ya no existía. Con el
	# parche solo se paran los canales de ese aparato, y la cola se vacía después
	if [ "$R" -le 3 ] && ! grep -q "AbortActiveChannels (CUSBDevice" "$C/include/circle/usb/dwhcidevice.h"; then
		patch -d "$C" -p1 -s < "$ROOT/tools/circle/dwhci_zxmc_unplug.patch" \
			|| { echo "No se pudo aplicar dwhci_zxmc_unplug.patch a Circle"; exit 1; }
		make -C "$C/lib/usb" -j"$JOBS" > /dev/null
	fi
	# VCHIQ (Pi 1-4): en una compilación incremental de antes de añadirlo
	if [ "$R" != 5 ] && [ ! -f "$C/addon/vc4/vchiq/libvchiq.a" ]; then
		for D in $CIRCLE_LIBS_VCHIQ; do
			make -C "$C/$D" -j"$JOBS" > /dev/null
		done
	fi

	# Pantalla Sistema: el nombre de la red WiFi y su señal. Se añaden dos
	# funciones al controlador de la WiFi de Circle (tools/circle/ether4330_zxmc.c)
	# y una línea que guarda su controlador al crearlo.
	if ! grep -q "zxmc_ether4330_ctlr" "$C/addon/wlan/ether4330.c"; then
		sed -i 's/^\tedev->ctlr = ctlr;$/\tedev->ctlr = ctlr;\n\t{ extern void *zxmc_ether4330_ctlr; zxmc_ether4330_ctlr = ctlr; }/' \
			"$C/addon/wlan/ether4330.c"
		cat "$ROOT/tools/circle/ether4330_zxmc.c" >> "$C/addon/wlan/ether4330.c"
		grep -q "zxmc_ether4330_ctlr = ctlr" "$C/addon/wlan/ether4330.c" \
			|| { echo "No se pudo añadir lo de la WiFi a ether4330.c"; exit 1; }
		make -C "$C/addon/wlan" -j"$JOBS" > /dev/null
	fi

	# Y la velocidad del enlace y el canal, para las medidas de red del registro
	if ! grep -q "^ether4330_get_link" "$C/addon/wlan/ether4330.c"; then
		cat "$ROOT/tools/circle/ether4330_zxmc_link.c" >> "$C/addon/wlan/ether4330.c"
		make -C "$C/addon/wlan" -j"$JOBS" > /dev/null
	fi

	# Estado de la conexión WiFi (buscando, conectando, contraseña rechazada)
	# y búsqueda de redes: unas funciones al final de main_circle.cpp de
	# wpa_supplicant (tools/circle/wpa_zxmc_main.cpp) y otra en events.c que
	# apunta cuando la red rechaza la contraseña (tools/circle/wpa_zxmc_events.c),
	# con su llamada después de wpas_notify_psk_mismatch. Si main_circle.cpp
	# tiene las de una versión anterior (sin zxmc_wpa_get_bss), se quitan antes
	# de poner las nuevas (compilaciones incrementales).
	W="$C/addon/wlan/hostap/wpa_supplicant"
	if ! grep -q "zxmc_wpa_get_bss" "$W/main_circle.cpp"; then
		N=$(grep -n "ZXMetalCircle: lo añade build.sh" "$W/main_circle.cpp" | head -1 | cut -d: -f1)
		if [ -n "$N" ]; then
			head -n $((N - 3)) "$W/main_circle.cpp" > "$W/main_circle.cpp.tmp"
			mv "$W/main_circle.cpp.tmp" "$W/main_circle.cpp"
		fi
		cat "$ROOT/tools/circle/wpa_zxmc_main.cpp" >> "$W/main_circle.cpp"
		make -C "$W" -f Makefile.circle -j"$JOBS" > /dev/null
	fi
	if ! grep -q "zxmc_wpa_psk_mismatch" "$W/events.c"; then
		sed -i '1i void zxmc_wpa_psk_mismatch (void *p);' "$W/events.c"
		sed -i 's/^\(\t*\)wpas_notify_psk_mismatch(wpa_s);$/&\n\1zxmc_wpa_psk_mismatch(wpa_s);/' "$W/events.c"
		cat "$ROOT/tools/circle/wpa_zxmc_events.c" >> "$W/events.c"
		[ "$(grep -c "zxmc_wpa_psk_mismatch(wpa_s);" "$W/events.c")" = 1 ] \
			|| { echo "No se pudo añadir lo de la WiFi a events.c"; exit 1; }
		make -C "$W" -f Makefile.circle -j"$JOBS" > /dev/null
	fi
	# Registro de la WiFi (wifilog=): los mensajes de wpa_supplicant, lo que
	# escribe el controlador del chip y los eventos del firmware van también a
	# un búfer que el emulador pasa a SD:/wifi-diag.txt (tools/circle/wpa_zxmc_debug.c,
	# al final de wpa_debug_circle.c; y una llamada en p9util.cpp y otra en
	# ether4330.c). Si wpa_debug_circle.c tiene el de una versión anterior (sin
	# zxmc_escan_count, que cuenta las redes de cada búsqueda), se quita antes
	# de poner el nuevo.
	WDBG="$C/addon/wlan/hostap/src/utils/wpa_debug_circle.c"
	if ! grep -q "zxmc_escan_count" "$WDBG"; then
		if grep -q "zxmc_wpa_vprintf (level, fmt, ap);" "$WDBG"; then
			N=$(grep -n "ZXMetalCircle: lo añade build.sh" "$WDBG" | head -1 | cut -d: -f1)
			head -n $((N - 3)) "$WDBG" > "$WDBG.tmp" && mv "$WDBG.tmp" "$WDBG"
		else
			sed -i 's/^#include "common.h"$/&\nvoid zxmc_wpa_vprintf (int level, const char *fmt, va_list ap);/' "$WDBG"
			sed -i 's/^\t\tvprintf (fmt, ap);$/\t\tzxmc_wpa_vprintf (level, fmt, ap);/' "$WDBG"
		fi
		cat "$ROOT/tools/circle/wpa_zxmc_debug.c" >> "$WDBG"
		[ "$(grep -c "zxmc_wpa_vprintf (level, fmt, ap);" "$WDBG")" = 2 ] \
			|| { echo "No se pudo añadir el registro de la WiFi a wpa_debug_circle.c"; exit 1; }
		make -C "$W" -f Makefile.circle -j"$JOBS" > /dev/null
	fi
	WP9="$C/addon/wlan/p9util.cpp"
	WETH="$C/addon/wlan/ether4330.c"
	if ! grep -q "zxmc_wlan_log" "$WP9" || ! grep -q "zxmc_wlan_event" "$WETH"; then
		if ! grep -q "zxmc_wlan_log" "$WP9"; then
			sed -i '1i extern "C" void zxmc_wlan_log (const char *pText);' "$WP9"
			sed -i 's/^\t\tCLogger::Get ()->Write (From, LogDebug, "%s", pLine);$/&\n\t\tzxmc_wlan_log (pLine);/' "$WP9"
		fi
		if ! grep -q "zxmc_wlan_event" "$WETH"; then
			sed -i '1i void zxmc_wlan_event (const char *name, long event, long status, int flags, long reason);' "$WETH"
			sed -i 's/^\treason = nhgetl(p + 12);$/&\n\tzxmc_wlan_event(evstring(event), event, status, flags, reason);/' "$WETH"
		fi
		[ "$(grep -c "zxmc_wlan_log (pLine);" "$WP9")" = 2 ] \
		&& [ "$(grep -c "zxmc_wlan_event(evstring(event)" "$WETH")" = 1 ] \
			|| { echo "No se pudo añadir el registro de la WiFi al controlador del chip"; exit 1; }
		make -C "$C/addon/wlan" -j"$JOBS" > /dev/null
	fi

	# Órdenes al chip de la WiFi con tiempo máximo: wlcmd (ether4330.c) esperaba
	# la respuesta del chip sin límite, y si se perdía, la tarea que la pidió se
	# quedaba colgada para siempre (wpa_supplicant al poner las claves tras el
	# mensaje 3: «conectando...» hasta reiniciar). Ahora, a los 5 s, error
	# («wlcmd timeout»), que wpa_supplicant ve como un fallo normal y reintenta.
	# Antes de cada orden se tira la respuesta de una anterior que llegara tarde.
	if ! grep -q "zxmc_wlcmd_timeout" "$WETH"; then
		sed -i 's/^\tput2(q->id, ++ctl->reqid);$/\tif(ctl->rsp != nil){ freeb(ctl->rsp); ctl->rsp = nil; }\t\/* zxmc_wlcmd_timeout *\/\n&/' "$WETH"
		sed -i 's/^\tsleep(&ctl->cmdr, cmddone, ctl);$/\ttsleep(\&ctl->cmdr, cmddone, ctl, 5000);\n\tif(ctl->rsp == nil){\n\t\tprint("ether4330: cmd %d: el chip no responde\\n", op);\n\t\terror("wlcmd timeout");\n\t}/' "$WETH"
		[ "$(grep -c "zxmc_wlcmd_timeout" "$WETH")" = 1 ] \
		&& [ "$(grep -c "tsleep(&ctl->cmdr, cmddone, ctl, 5000);" "$WETH")" = 1 ] \
			|| { echo "No se pudo poner el tiempo máximo a las órdenes de la WiFi (ether4330.c)"; exit 1; }
		make -C "$C/addon/wlan" -j"$JOBS" > /dev/null
	fi

	# Asociarse a la red («join», ether4330.c) también con tiempo máximo: wljoin
	# esperaba sin límite el evento del chip que dice cómo ha ido (E_SET_SSID),
	# y si no llegaba, wpa_supplicant se quedaba en «conectando a ...» para
	# siempre. A los 15 s, error (wpa_supplicant: «Association request to the
	# driver failed», y lo vuelve a intentar). Antes de cada «join» se olvida un
	# evento que llegara tarde del anterior (o de un cambio de punto de acceso).
	if ! grep -q "zxmc_join_timeout" "$WETH"; then
		sed -i 's/^\twlsetvar(ctl, "join", params, chan? sizeof params : sizeof params - 4);$/\tctl->joinstatus = 0;\t\/* zxmc_join_timeout *\/\n&/' "$WETH"
		sed -i 's/^\tsleep(&ctl->joinr, joindone, ctl);$/\ttsleep(\&ctl->joinr, joindone, ctl, 15000);\n\tif(ctl->joinstatus == 0)\n\t\tprint("ether4330: join: el chip no responde\\n");/' "$WETH"
		[ "$(grep -c "zxmc_join_timeout" "$WETH")" = 1 ] \
		&& [ "$(grep -c "tsleep(&ctl->joinr, joindone, ctl, 15000);" "$WETH")" = 1 ] \
			|| { echo "No se pudo poner el tiempo máximo al join de la WiFi (ether4330.c)"; exit 1; }
		make -C "$C/addon/wlan" -j"$JOBS" > /dev/null
	fi

	# Los errores del controlador de la WiFi: las tareas que no son suyas (la
	# red, la web, wpa_supplicant) compartían una sola pila de saltos, y como se
	# alternan mientras esperan al chip, el error de una («wlcmd timeout») podía
	# acabar en la función de otra y parar el emulador. Con el parche, cada
	# tarea tiene la suya, y wlcmd suelta el envío (pktlock) si falla a medias.
	# (Después de lo de wlcmd de arriba: el parche cuenta con ello)
	if ! grep -q "task_errstack_t" "$C/addon/wlan/p9proc.cpp"; then
		patch -d "$C" -p1 -s < "$ROOT/tools/circle/wlan_zxmc_errors.patch" \
			|| { echo "No se pudo aplicar wlan_zxmc_errors.patch a Circle"; exit 1; }
		make -C "$C/addon/wlan" -j"$JOBS" > /dev/null
	fi

	# DHCP con un checksum UDP mal puesto: hay routers que mandan la oferta de
	# DHCP con un checksum UDP fijo y erróneo; Circle la tiraba y la Pi se
	# quedaba sin IP («conectando» para siempre). En el puerto del cliente de
	# DHCP (68) se acepta: DHCP ya comprueba lo suyo (el número de la petición
	# y la MAC), y la red ya comprueba la trama (CRC de Ethernet, FCS de la
	# WiFi). Del parche 0002 de MetalNext (David Crespo, GPLv3); se quita
	# cuando esté en Circle.
	UDPC="$C/lib/net/udpconnection.cpp"
	if ! grep -q "zxmc_dhcp_checksum" "$UDPC"; then
		sed -i 's/^\tif (pHeader->nChecksum != UDP_CHECKSUM_NONE)$/\tif (   pHeader->nChecksum != UDP_CHECKSUM_NONE\t\/\/ zxmc_dhcp_checksum\n\t    \&\& m_nOwnPort != 68)/' "$UDPC"
		[ "$(grep -c "zxmc_dhcp_checksum" "$UDPC")" = 1 ] \
		&& [ "$(grep -c "m_nOwnPort != 68)" "$UDPC")" = 1 ] \
			|| { echo "No se pudo aceptar el checksum de DHCP (udpconnection.cpp)"; exit 1; }
		make -C "$C/lib/net" -j"$JOBS" > /dev/null
	fi

	# La ventana de recepción de TCP (lo que el otro puede mandar sin esperar
	# respuesta): Circle la tiene fija en 10 segmentos (14600 bytes). Para
	# probar si una mayor acelera las subidas por la web, el emulador la puede
	# cambiar al arrancar (tcpwin= en cmdline.txt, en segmentos: 10 a 44, el
	# máximo sin la opción de escala de ventana). Sin tcpwin=, como siempre.
	TCPC="$C/lib/net/tcpconnection.cpp"
	if ! grep -q "zxmc_tcp_window" "$TCPC"; then
		sed -i 's/^#define TCP_CONFIG_WINDOW\t\t(TCP_CONFIG_MSS \* 10)$/unsigned g_nZXTCPWindow = TCP_CONFIG_MSS * 10;\t\/\/ zxmc_tcp_window (tcpwin=)\n#define TCP_CONFIG_WINDOW\t\tg_nZXTCPWindow/' "$TCPC"
		[ "$(grep -c "zxmc_tcp_window" "$TCPC")" = 1 ] \
		&& [ "$(grep -c "^#define TCP_CONFIG_WINDOW\s*g_nZXTCPWindow$" "$TCPC")" = 1 ] \
			|| { echo "No se pudo hacer elegible la ventana de TCP (tcpconnection.cpp)"; exit 1; }
		make -C "$C/lib/net" -j"$JOBS" > /dev/null
	fi
	# Y dos contadores para las medidas de red: los segmentos con datos que la
	# Pi ha tenido que repetir y los que le han llegado fuera de orden o
	# repetidos (los dos, señal de que la red pierde paquetes). Solo cuentan.
	if ! grep -q "g_nZXTCPResent" "$TCPC"; then
		sed -i 's/^#define TCP_CONFIG_WINDOW\t\tg_nZXTCPWindow$/&\nunsigned g_nZXTCPResent = 0;\nunsigned g_nZXTCPOutOfOrder = 0;/' "$TCPC"
		sed -i 's/^\tSendSegment (nFlags, m_nSND_UNA, m_nRCV_NXT, pNetBuffer2);$/&\n\tg_nZXTCPResent++;/' "$TCPC"
		sed -i 's/^\t\t\t\tif (   nDataLength > 0$/\t\t\t\tif (nDataLength > 0) g_nZXTCPOutOfOrder++;\n&/' "$TCPC"
		[ "$(grep -c "g_nZXTCPResent" "$TCPC")" = 2 ] && [ "$(grep -c "g_nZXTCPOutOfOrder" "$TCPC")" = 2 ] \
			|| { echo "No se pudieron poner los contadores de TCP (tcpconnection.cpp)"; exit 1; }
		make -C "$C/lib/net" -j"$JOBS" > /dev/null
	fi
	# Un paquete perdido al final de una subida: los que llegan detrás esperan en
	# la cola de desordenados y, al llegar el repetido, pasan todos a la de
	# lectura, pero Circle solo avisaba a quien espera si el repetido llevaba la
	# marca PSH. Con todo ya recibido, el servidor web seguía dormido (la página,
	# parada al 100 %) hasta cerrar la página o 60 s. Ahora avisa también entonces.
	if ! grep -q "zxmc_tcp_wake" "$TCPC"; then
		patch -d "$C" -p1 -s < "$ROOT/tools/circle/tcp_zxmc_wake.patch" \
			|| { echo "No se pudo aplicar tcp_zxmc_wake.patch a Circle"; exit 1; }
		make -C "$C/lib/net" -j"$JOBS" > /dev/null
	fi

	# Lectores de tarjetas con varias ranuras: cada ranura es una unidad lógica
	# (LUN) y Circle solo usaba la 0, así que si la tarjeta estaba en otra no
	# la veía (el firmware de la Pi 5 sí: arrancaba desde ella, pero el
	# emulador se quedaba sin SD). Ahora se usa la primera con tarjeta
	# (tools/circle/usbmass_zxmc_lun.inc). Con una sola LUN (pinchos, lectores
	# de una ranura) no cambia nada ni tarda más: solo una pregunta al aparato.
	UMSD="$C/lib/usb/usbmassdevice.cpp"
	UMSDH="$C/include/circle/usb/usbmassdevice.h"
	if ! grep -q "zxmc_multi_lun" "$UMSD"; then
		sed -i 's/^\tunsigned m_nDeviceNumber;$/&\n\tunsigned m_nLUN;\t\/\/ zxmc_multi_lun/' "$UMSDH"
		sed -i 's/^\tpCBW->bCBWLUN\t\t     = CBWLUN;$/\tpCBW->bCBWLUN\t\t     = m_nLUN;/' "$UMSD"
		sed -i "/^\tTSCSIInquiry SCSIInquiry;\$/{
r $ROOT/tools/circle/usbmass_zxmc_lun.inc
}" "$UMSD"
		[ "$(grep -c "zxmc_multi_lun" "$UMSDH")" = 1 ] \
		&& [ "$(grep -c "= m_nLUN;" "$UMSD")" = 1 ] \
		&& [ "$(grep -c "zxmc_multi_lun" "$UMSD")" = 1 ] \
			|| { echo "No se pudieron poner las LUN de los lectores de tarjetas (usbmassdevice.cpp)"; exit 1; }
		rm -f "$C/lib/usb/usbmassdevice.o" "$C/lib/usb/usbdevicefactory.o"	# (la clase ha crecido)
		make -C "$C/lib/usb" -j"$JOBS" > /dev/null
	fi

	# El puerto USB de cada mando (su ruta desde la Pi, «1-1.3»: pad1= y pad2=
	# lo recuerdan): el hub y el puerto al que está conectado un aparato son
	# privados en CUSBDevice; se añaden dos funciones para leerlos (solo la
	# cabecera: la clase no cambia).
	UDEVH="$C/include/circle/usb/usbdevice.h"
	if ! grep -q "zxmc_port_path" "$UDEVH"; then
		sed -i 's/^\tCUSBDevice \*GetTTHubDevice (void) const;$/&\n\tCUSBStandardHub *GetParentHub (void) const\t{ return m_pHub; }\t\/\/ zxmc_port_path\n\tunsigned GetParentPortIndex (void) const\t{ return m_nHubPortIndex; }/' "$UDEVH"
		[ "$(grep -c "zxmc_port_path" "$UDEVH")" = 1 ] \
			|| { echo "No se pudo leer el puerto de los aparatos USB (usbdevice.h)"; exit 1; }
	fi

	# Carpeta de trabajo de cada objetivo (la de QEMU, aparte: compila con otra
	# definición). Se conserva entre compilaciones para que make solo recompile
	# lo que ha cambiado (los .d de Circle dicen qué cabeceras usa cada fichero).
	# El código se copia con tar, que conserva las fechas de los ficheros sin
	# cambios y deja fuera los objetos que hubiera en src (de una compilación a
	# mano). LIMPIO=1 la rehace desde cero.
	B="$WORK/zxcircle-$T"
	if [ "$QEMU" = 1 ]; then
		B="$B-qemu"
	fi
	if [ "$LIMPIO" = 1 ]; then
		rm -rf "$B"
	fi
	mkdir -p "$B"
	# (boot/config.txt y boot/cmdline.txt van dentro del kernel: los de fábrica de
	# mayúsculas + R al arrancar, ver src/factory.S)
	tar -C "$ROOT" --exclude='*.o' --exclude='*.d' -cf - Makefile src roms third_party boot/config.txt boot/cmdline.txt | tar -C "$B" -xf -
	if [ "$QEMU" = 1 ]; then
		# QEMU no emula el sonido HDMI ni PWM (al fallar, Circle toca registros
		# HDMI que no existen y se cuelga) ni responde al DHCP
		echo "DEFINE += -DZX_QEMU" >> "$B/Makefile"
	fi
	make -C "$B" CIRCLESTDLIB="$S" -j"$JOBS"

	# De dónde sale cada función de la biblioteca de C (newlib o Circle), según
	# el mapa del enlazador: newlib debe ganar (ver Makefile). Al resumen del
	# run si se compila en GitHub.
	python3 "$ROOT/tools/origen_simbolos.py" "$B/${KERNEL[$T]%.img}.map" "$B/${KERNEL[$T]%.img}.elf" "${P}nm" \
		> "$B/origen.txt"
	cat "$B/origen.txt"
	if [ -n "$GITHUB_STEP_SUMMARY" ]; then
		{
			echo "#### ${KERNEL[$T]}: origen de las funciones de C"
			echo '```'
			cat "$B/origen.txt"
			echo '```'
		} >> "$GITHUB_STEP_SUMMARY"
	fi

	# Zona reservada para el kernel (código + datos + BSS): KERNEL_MB (ver
	# arriba). Si se pasa, Circle se detiene al arrancar.
	ELF="$B/${KERNEL[$T]%.img}.elf"
	TOTAL=$(${P}size "$ELF" | awk 'NR==2 {print $4}')
	if [ "$TOTAL" -ge $((KERNEL_MB * 1024 * 1024)) ]; then
		echo "ERROR: el kernel ocupa $TOTAL bytes (máximo $KERNEL_MB MB). Mueve búferes grandes al heap."
		exit 1
	fi
	echo "Tamaño del kernel en memoria: $TOTAL bytes ($((TOTAL * 100 / (KERNEL_MB * 1024 * 1024))) % de $KERNEL_MB MB)"

	if [ "$QEMU" = 1 ]; then
		mkdir -p "$ROOT/qemu"
		cp "$B/${KERNEL[$T]}" "$ROOT/qemu/"
	else
		cp "$B/${KERNEL[$T]}" "$ROOT/sdcard/"
	fi
done

if [ "$QEMU" = 1 ]; then
	echo
	echo "Kernels de prueba en $ROOT/qemu (no van a la SD). Ejemplos:"
	echo "  qemu-system-aarch64 -M raspi3b -kernel qemu/kernel8.img -drive file=sd.img,if=sd,format=raw -serial stdio -device usb-kbd -append \"logdev=ttyS1\""
	echo "  qemu-system-arm -M raspi0 -bios qemu/kernel.img -drive file=sd.img,if=sd,format=raw -serial stdio -device usb-kbd"
	exit 0
fi

# Firmware y armstub (solo hace falta una vez). El firmware incluye ya los
# ficheros de la Pi 5 y 500 (bcm2712*.dtb y overlays/bcm2712d0.dtbo).
if [ ! -f "$ROOT/sdcard/start.elf" ] || [ ! -f "$ROOT/sdcard/overlays/bcm2712d0.dtbo" ]; then
	make -C "$CSRC/boot" firmware
	cp "$CSRC/boot/"{bootcode.bin,start.elf,fixup.dat,start4.elf,fixup4.dat} "$ROOT/sdcard/"
	cp "$CSRC/boot/"*.dtb "$ROOT/sdcard/"
	mkdir -p "$ROOT/sdcard/overlays"
	cp "$CSRC/boot/bcm2712d0.dtbo" "$ROOT/sdcard/overlays/"
	cp "$CSRC/boot/LICENCE.broadcom" "$ROOT/sdcard/"
fi
# Todos los DTB del firmware, de la misma versión que baja Circle (Circle solo
# trae los de los modelos que los necesitan). Con el suyo en la raíz, cada
# modelo arranca con su descripción de hardware oficial y el firmware no avisa
# de que le falta (sugerencia de José Luis Sánchez, probado en todas sus Pi,
# incluida una Pi 1 B+).
FW_COMMIT=$(sed -n 's/^FIRMWARE ?= *//p' "$CSRC/boot/Makefile")
for f in bcm2708-rpi-b.dtb bcm2708-rpi-b-plus.dtb bcm2708-rpi-b-rev1.dtb bcm2708-rpi-cm.dtb \
	 bcm2708-rpi-zero.dtb bcm2708-rpi-zero-w.dtb bcm2709-rpi-2-b.dtb bcm2709-rpi-cm2.dtb \
	 bcm2710-rpi-2-b.dtb bcm2710-rpi-3-b.dtb bcm2710-rpi-3-b-plus.dtb bcm2710-rpi-cm3.dtb \
	 bcm2710-rpi-cm0.dtb bcm2710-rpi-zero-2.dtb bcm2710-rpi-zero-2-w.dtb \
	 bcm2711-rpi-4-b.dtb bcm2711-rpi-400.dtb bcm2711-rpi-cm4.dtb bcm2711-rpi-cm4-io.dtb \
	 bcm2711-rpi-cm4s.dtb bcm2712-rpi-5-b.dtb bcm2712d0-rpi-5-b.dtb bcm2712-d-rpi-5-b.dtb \
	 bcm2712-rpi-500.dtb bcm2712-rpi-cm5-cm5io.dtb bcm2712-rpi-cm5l-cm5io.dtb \
	 bcm2712-rpi-cm5-cm4io.dtb bcm2712-rpi-cm5l-cm4io.dtb; do
	if [ ! -f "$ROOT/sdcard/$f" ]; then
		wget -q -O "$ROOT/sdcard/$f.tmp" "https://github.com/raspberrypi/firmware/raw/$FW_COMMIT/boot/$f" \
			&& mv "$ROOT/sdcard/$f.tmp" "$ROOT/sdcard/$f" \
			|| { rm -f "$ROOT/sdcard/$f.tmp"; echo "ERROR: no se pudo descargar $f" >&2; exit 1; }
	fi
done

# armstub de la Pi 4: uno para 32 bits y otro para 64 (la Pi 5 no lo necesita)
if [ ! -f "$ROOT/sdcard/armstub7-rpi4.bin" ] && command -v "${PREFIX32}gcc" > /dev/null; then
	make -C "$CSRC/boot/armstub" PREFIX="$PREFIX32" armstub7-rpi4.bin > /dev/null
	cp "$CSRC/boot/armstub/armstub7-rpi4.bin" "$ROOT/sdcard/"
fi
if [ ! -f "$ROOT/sdcard/armstub8-rpi4.bin" ] && command -v "${PREFIX64}gcc" > /dev/null; then
	make -C "$CSRC/boot/armstub" PREFIX64="$PREFIX64" armstub8-rpi4.bin > /dev/null
	cp "$CSRC/boot/armstub/armstub8-rpi4.bin" "$ROOT/sdcard/"
fi

cp "$ROOT/boot/config.txt" "$ROOT/boot/cmdline.txt" "$ROOT/sdcard/"
mkdir -p "$ROOT/sdcard/roms"
cp "$ROOT/boot/roms/LEEME.txt" "$ROOT/boot/roms/README.txt" "$ROOT/sdcard/roms/"
mkdir -p "$ROOT/sdcard/firmware"
cp "$CSRC/addon/wlan/firmware/"*.bin "$CSRC/addon/wlan/firmware/"*.txt \
   "$CSRC/addon/wlan/firmware/"*.clm_blob "$ROOT/sdcard/firmware/"

# Licencias del firmware WiFi (Broadcom y Cypress: redistribución en binario,
# sin modificar). Se sacan del debian/copyright del mismo commit de
# firmware-nonfree que usa Circle; si no se puede descargar, queda la referencia.
FWCOMMIT=$(sed -n 's/^FIRMWARE ?= *//p' "$CSRC/addon/wlan/firmware/Makefile")
FWURL="https://github.com/RPi-Distro/firmware-nonfree/tree/$FWCOMMIT"
if [ ! -f "$ROOT/sdcard/firmware/LICENCE.txt" ]; then
	{
		echo "WiFi firmware for the Broadcom/Cypress chips of the Raspberry Pi."
		echo "Source: $FWURL/debian/config/brcm80211"
		echo "Copyright Broadcom Corporation and Cypress Semiconductor Corporation."
		echo "Redistributed unmodified, in binary form, under the licences below"
		echo "(the .txt files: Linaro / Raspberry Pi, GPL-2)."
		echo
		wget -q -O - "https://github.com/RPi-Distro/firmware-nonfree/raw/$FWCOMMIT/debian/copyright" \
			| awk 'BEGIN { RS = ""; ORS = "\n\n" } /^License: binary-redist-(Broadcom-wifi|Cypress)/' \
			|| echo "(Licence text: see debian/copyright at the source above.)"
	} > "$ROOT/sdcard/firmware/LICENCE.txt"
fi
# Licencia y documentación del emulador (en la raíz de la SD; el selector no las muestra)
cp "$ROOT/LICENSE" "$ROOT/README.md" "$ROOT/README_es.md" "$ROOT/CHANGELOG.md" "$ROOT/sdcard/"
# las guías (docs/), para que funcionen los enlaces del README de la SD
rm -rf "$ROOT/sdcard/docs"
cp -r "$ROOT/docs" "$ROOT/sdcard/docs"
cp "$ROOT/boot/wpa_supplicant.conf.ejemplo" "$ROOT/boot/cmdline.hlp" "$ROOT/boot/cmdline-en.hlp" "$ROOT/boot/tnfs.txt" "$ROOT/boot/excluir.txt" "$ROOT/sdcard/"
# ROMs que se cargan de la SD (solo las del 48K y el 128K van en el kernel)
mkdir -p "$ROOT/sdcard/roms"
cat "$ROOT/roms/128es-0.rom"  "$ROOT/roms/128es-1.rom"  > "$ROOT/sdcard/roms/128es.rom"
cat "$ROOT/roms/plus2-0.rom"  "$ROOT/roms/plus2-1.rom"  > "$ROOT/sdcard/roms/plus2.rom"
# +2A y +3 (las mismas ROMs; «Versión de la ROM» en las opciones de cada uno):
# 4.0 (roms/plus3-N), 4.1 (roms/plus2a-N) y la española (roms/plus3-es-N)
cat "$ROOT/roms/plus3-"[0-3].rom    > "$ROOT/sdcard/roms/plus3-40.rom"
cat "$ROOT/roms/plus2a-"[0-3].rom   > "$ROOT/sdcard/roms/plus3-41.rom"
cat "$ROOT/roms/plus3-es-"[0-3].rom > "$ROOT/sdcard/roms/plus3-es.rom"
rm -f "$ROOT/sdcard/roms/plus2a.rom" "$ROOT/sdcard/roms/plus3.rom"	# (los nombres de antes)
cat "$ROOT/roms/plus3e-es-"[0-3].rom > "$ROOT/sdcard/roms/plus3e-es.rom"
cat "$ROOT/roms/plus3e-en-"[0-3].rom > "$ROOT/sdcard/roms/plus3e-en.rom"
cp "$ROOT/roms/if1-2.rom" "$ROOT/sdcard/roms/if1.rom"
cp "$ROOT/roms/opense.rom" "$ROOT/sdcard/roms/opense.rom"	# OpenSE BASIC 3.2.1 (GPL-2+), la del paquete opense-basic de Debian (CRC32 ecae4c34): ROM libre para el 48K
cp "$ROOT/roms/zx48k_hsp.rom" "$ROOT/sdcard/roms/zx48k_hsp.rom"	# ZX48k_HSP v0.1 de ruijtunes (ruijtunes; CRC32 0297cb34): rutinas CC BY-NC 4.0, sin uso comercial
cp "$ROOT/roms/zx48k_hsp.txt" "$ROOT/sdcard/roms/zx48k_hsp.txt"	# su aviso y su licencia (van siempre con la ROM)
cp "$ROOT/roms/48es.rom" "$ROOT/sdcard/roms/48es.rom"	# Spectrum+ español (= 48es.rom de ZEsarUX, CRC32 f051746e)
cp "$ROOT/roms/inves.rom" "$ROOT/sdcard/roms/inves.rom"
cp "$ROOT/roms/tc2048.rom" "$ROOT/sdcard/roms/tc2048.rom"	# de Fuse (CRC32 f1b5fa67)
cp "$ROOT/roms/ts2068.rom" "$ROOT/sdcard/roms/ts2068.rom"	# de Fuse: tc2068-0.rom + tc2068-1.rom
cp "$ROOT/roms/uk2086.rom" "$ROOT/sdcard/roms/uk2086.rom"	# de MAME: uk2086_h.rom + ts2068_x.rom
cp "$ROOT/roms/pentagon.rom" "$ROOT/sdcard/roms/pentagon.rom"	# de MAME/ZEsarUX/ESPectrum: 128p-0 (124ad9e0) + 128p-1 (b96a36be)
cp "$ROOT/roms/scorpion.rom" "$ROOT/sdcard/roms/scorpion.rom"	# Scorpion ZS-256 2.95 de ZEsarUX (CRC32 0c6c1ef6): BASIC 128, BASIC 48, monitor y TR-DOS
cp "$ROOT/roms/profrom.rom" "$ROOT/sdcard/roms/profrom.rom"	# ProfROM 4.01 del Scorpion (MOA, 1997), los primeros 256 KB de scorp_prof401.rom de Unreal Speccy (CRC32 520f4c15)
cp "$ROOT/roms/gs.rom" "$ROOT/sdcard/roms/gs.rom"	# General Sound 1.05a (Stinger, 1997; arreglos de 2007), la gs105a.rom de ZEsarUX (CRC32 1cd490c6)
cp "$ROOT/roms/trdos.rom" "$ROOT/sdcard/roms/trdos.rom"	# TR-DOS 5.04T (e212d1e0), la del Beta 128 del Pentagon, como ZEsarUX
cp "$ROOT/roms/gluk.rom" "$ROOT/sdcard/roms/gluk.rom"	# Gluk 6.61 (la de MiSTer y Unreal Speccy Portable), servicio del Pentagon 512 y 1024
# TK90X y TK95 (Microdigital): las originales y las v3 de Rodolfo Guerra
cp "$ROOT/roms/"tk*.rom "$ROOT/sdcard/roms/"
# ROMs del Multiface (© Romantic Robot)
for MF in mf1.rom mf128.rom mfplus3.rom; do
	[ -f "$ROOT/roms/$MF" ] && cp "$ROOT/roms/$MF" "$ROOT/sdcard/roms/"
done
cp "$ROOT/third_party/esxdos/ESXMMC.BIN" "$ROOT/sdcard/roms/esxmmc.bin"
cp "$ROOT/third_party/esxdos/ROMS/esxdos-0.9.0-tc2068-divmmc.bin" "$ROOT/sdcard/roms/esxmmc2068.bin"	# la del TC2068 (Hugo Pinto), con la ROM del 2068
cp "$ROOT/third_party/esxdos/ROMS/esxdos-0.9.0-divide.bin" "$ROOT/sdcard/roms/esxide.bin"	# la de la divIDE (divmmc=divide)
cp "$ROOT/third_party/esxdos/ROMS/esxdos-0.9.0-tc2068-divide.bin" "$ROOT/sdcard/roms/esxide2068.bin"
cp "$ROOT/roms/spectranet.rom" "$ROOT/sdcard/roms/spectranet.rom"
# Emulador del ZX81 de Paul Farrow (ZX81+ v3.13), con su permiso
cp "$ROOT/roms/zx81.rom" "$ROOT/sdcard/roms/zx81.rom"
# ROM del ZX81 (3.a edicion, la de EightyOne, sz81 y 81-libretro)
cp "$ROOT/roms/"zx81-ed[123].rom "$ROOT/roms/zx80.rom" "$ROOT/sdcard/roms/"
cp "$ROOT/roms/masterdos.bin" "$ROOT/sdcard/roms/"	# MasterDOS 2.3 (CRC32 4bdb743d), del Dr. Andy Wright, que deja distribuirlo (worldofsam.org/copyrights/andy-wright)
cp "$ROOT/roms/samatom.rom" "$ROOT/sdcard/roms/"	# SAM Coupé, la ROM 3.0 que arranca del Atom Lite (AL BOOT 2.2, CRC32 9cf316a8), de Edwin Blink, que deja distribuir su software (worldofsam.org/copyrights/edwin-blink)
cp "$ROOT/roms/samcoupe.rom" "$ROOT/sdcard/roms/"	# SAM Coupé, ROM 3.0 (CRC32 e535c25d), del repositorio samrom de Simon Owen, con permiso de su autor (Dr. Andy Wright)
mkdir -p "$ROOT/sdcard/utils/spectranet"
cp "$ROOT/third_party/spectranet/installer.tap" "$ROOT/third_party/spectranet/LEEME.txt" "$ROOT/third_party/spectranet/README.txt" "$ROOT/third_party/spectranet/LICENSE.txt" "$ROOT/sdcard/utils/spectranet/"

# Tarjeta de esxDOS: imagen FAT16 de 64 MB con una partición, SYS, BIN y TMP
make_esxdos_image ()
{
	local IMG="$1"
	rm -f "$IMG"
	truncate -s 64M "$IMG"
	python3 - "$IMG" << 'PYEOF'
import struct, sys
f = open(sys.argv[1], 'r+b')
total = 64 * 1024 * 1024 // 512
start = 2048
mbr = bytearray(512)
mbr[446:462] = struct.pack('<B3sB3sII', 0, b'\0\0\0', 0x0E, b'\0\0\0', start, total - start)
mbr[510] = 0x55
mbr[511] = 0xAA
f.write(mbr)
PYEOF
	mkfs.fat -F 16 -n ESXDOS --offset 2048 -h 2048 "$IMG" $(( (64 * 1024 * 1024 / 512 - 2048) / 2 )) > /dev/null
	mcopy -s -i "$IMG@@1M" "$ROOT/third_party/esxdos/SYS" "$ROOT/third_party/esxdos/BIN" ::/
	mmd -i "$IMG@@1M" ::/TMP ::/JUEGOS
}
# Idiomas: pone al día locales/ (solo avisa de lo que falta) y la copia a la SD
python3 "$ROOT/tools/i18n/actualizar.py" || echo "AVISO: no se pudieron revisar las traducciones"
rm -rf "$ROOT/sdcard/locales"
cp -r "$ROOT/locales" "$ROOT/sdcard/locales"

# Carpeta de importación de esxDOS (divmmc=esxdos): lo que hay en ella se copia
# a la imagen hdd/esxdos.img (que crea el emulador) y se borra de la carpeta.
# Va con el sistema de esxDOS, que entra en la imagen la primera vez. La imagen
# no va en la SD: al actualizar copiando encima, machacaría la del usuario.
rm -rf "$ROOT/sdcard/esxdos" "$ROOT/sdcard/esxdos_i"
mkdir -p "$ROOT/sdcard/esxdos_i/TMP" "$ROOT/sdcard/esxdos_i/JUEGOS"
cp -r "$ROOT/third_party/esxdos/SYS" "$ROOT/third_party/esxdos/BIN" "$ROOT/sdcard/esxdos_i/"
# Copia de referencia del sistema de esxDOS: con ella el emulador pone al día una
# tarjeta que tenga otra versión (ver EsxCheckSystem)
rm -rf "$ROOT/sdcard/roms/esxdos"
mkdir -p "$ROOT/sdcard/roms/esxdos"
cp -r "$ROOT/third_party/esxdos/SYS" "$ROOT/third_party/esxdos/BIN" "$ROOT/sdcard/roms/esxdos/"
rm -f "$ROOT/sdcard/hdd/esxdos.img"

# Menú y controlador del CP/M para la imagen Mar Océana
mkdir -p "$ROOT/sdcard/utils/mar_oceana/cpm_sdhc"
cp "$ROOT/tools/mar_oceana/menu_zxmetal.tap" "$ROOT/tools/mar_oceana/LEEME.txt" "$ROOT/tools/mar_oceana/README.txt" "$ROOT/sdcard/utils/mar_oceana/"
cp "$ROOT/tools/mar_oceana/cpm_sdhc/"* "$ROOT/sdcard/utils/mar_oceana/cpm_sdhc/"
mkdir -p "$ROOT/sdcard/certs"
cp "$ROOT/boot/certs/cacert.pem" "$ROOT/sdcard/certs/"
mkdir -p "$ROOT/sdcard/hdd"
printf 'Copia aqui las imagenes de tarjeta SD: discos duros del +3e (.vhd, .img, .raw, .hdf)\ny tarjetas FAT para esxDOS. esxdos.img es la tarjeta de la divMMC: la crea el\nemulador, y lo que dejes en la carpeta esxdos_i se copia a ella.\nSe montan desde el selector (F1), la web o con hdd= en cmdline.txt.\n' > "$ROOT/sdcard/hdd/LEEME.txt"
printf 'Copy SD card images here: +3e hard disks (.vhd, .img, .raw, .hdf)\nand FAT cards for esxDOS. esxdos.img is the divMMC card: the emulator creates it,\nand whatever you leave in the esxdos_i folder is copied into it.\nThey are mounted from the file browser (F1), the web page or with hdd= in cmdline.txt.\n' > "$ROOT/sdcard/hdd/README.txt"
mkdir -p "$ROOT/sdcard/pokes"
printf 'Copia aqui los ficheros .pok (trucos) con el nombre del juego: para juegos/Barbarian.tzx,\nBarbarian.pok, o en una carpeta por inicial (b/Barbarian.pok), como la coleccion de ZXDB.\nAlt+C abre los trucos del juego cargado (si no estan aqui y hay red, los descarga de ZXDB)\ny Alt+O escribe un POKE a mano (guia 06).\n' > "$ROOT/sdcard/pokes/LEEME.txt"
printf 'Copy .pok files (cheats) here, named after the game: for games/Barbarian.tzx,\nBarbarian.pok, or in a folder by initial (b/Barbarian.pok), like the ZXDB collection.\nAlt+C opens the cheats for the loaded game (if they are not here and there is a network,\nit downloads them from ZXDB) and Alt+O types a manual POKE (guide 06).\n' > "$ROOT/sdcard/pokes/README.txt"
mkdir -p "$ROOT/sdcard/utils"
cp "$ROOT/boot/utils/"* "$ROOT/sdcard/utils/"
mkdir -p "$ROOT/sdcard/cpm"
cp "$ROOT/boot/cpm/"* "$ROOT/sdcard/cpm/"

echo
echo "Listo: copia el contenido de $ROOT/sdcard a una tarjeta FAT32."
