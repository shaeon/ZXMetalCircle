// config.txt: leer y cambiar scaling_kernel= (el escalado de la GPU) sin
// tocar nada más, con el config.txt de la SD (boot/config.txt) y con casos
// sueltos: sin la opción, comentada, solo en una sección, CRLF, sin salto
// al final y sin sitio.
//
//   g++ -O2 -std=c++17 -I../../src -o configtxt_test configtxt_test.cpp ../../src/configtxt.cpp
#include "configtxt.h"
#include <stdio.h>
#include <string.h>
#include <string>

static int fails = 0;
static void chk (const char *pName, bool b)
{
	printf ("%s %s\n", b ? "ok   " : "FALLO", pName);
	if (!b) fails++;
}

static std::string Set (const char *pText, const char *pValue)
{
	static char Out[65536];
	if (!ConfigTxtSet (pText, "scaling_kernel", pValue, Out, sizeof Out)) return "(no cabe)";
	return Out;
}

static std::string Get (const char *pText)
{
	char Value[16];
	return ConfigTxtGet (pText, "scaling_kernel", Value, sizeof Value) ? Value : "(no)";
}

int main (void)
{
	// el de la SD
	FILE *f = fopen ("../../boot/config.txt", "rb");
	static char Boot[65536];
	size_t n = f ? fread (Boot, 1, sizeof Boot - 1, f) : 0;
	if (f) fclose (f);
	Boot[n] = '\0';
	chk ("boot/config.txt: scaling_kernel=8", n > 0 && Get (Boot) == "8");
	std::string s = Set (Boot, "3");
	std::string Expected = Boot;
	size_t nPos = Expected.find ("\nscaling_kernel=8");
	Expected.replace (nPos + 1, 16, "scaling_kernel=3");
	chk ("cambiar a 3: solo esa línea (los comentarios y las secciones, igual)", s == Expected && Get (s.c_str ()) == "3");
	chk ("y vuelve a 8 tal cual", Set (s.c_str (), "8") == Boot);

	// sin la opción: antes de la primera sección
	const char *pNo = "arm_64bit=0\ndisable_overscan=1\n\n[pi4]\narm_64bit=1\n";
	chk ("sin ella, no está (y la GPU usa la 6)", Get (pNo) == "(no)");
	chk ("sin ella: se añade tras la última de arriba (el blanco sigue antes de la sección)",
	     Set (pNo, "6") == "arm_64bit=0\ndisable_overscan=1\nscaling_kernel=6\n\n[pi4]\narm_64bit=1\n");

	// comentarios pegados a la sección: van con ella
	const char *pTail = "enable_uart=1\n\n# Pi 3 y Zero 2 W: 64 bits\n[pi3]\narm_64bit=1\n";
	chk ("con un comentario encima de la sección: la nueva, antes del blanco y del comentario",
	     Set (pTail, "6") == "enable_uart=1\nscaling_kernel=6\n\n# Pi 3 y Zero 2 W: 64 bits\n[pi3]\narm_64bit=1\n");
	chk ("comentario pegado sin blanco: antes de él",
	     Set ("a=1\n# de la sección\n[pi4]\n", "6") == "a=1\nscaling_kernel=6\n# de la sección\n[pi4]\n");
	chk ("un comentario con un blanco detrás no va con la sección",
	     Set ("# config\n\n# Pi 4\n[pi4]\n", "6") == "# config\nscaling_kernel=6\n\n# Pi 4\n[pi4]\n");
	chk ("la que dejaban mal las versiones de antes se sube",
	     Set ("enable_uart=1\n\n# Pi 3\nscaling_kernel=8\n[pi3]\nb=2\n", "6") == "enable_uart=1\nscaling_kernel=6\n\n# Pi 3\n[pi3]\nb=2\n");
	chk ("sin secciones, los comentarios del final se quedan antes",
	     Set ("a=1\n# fin\n", "6") == "a=1\n# fin\nscaling_kernel=6\n");

	// comentada: no cuenta
	const char *pComment = "#scaling_kernel=8\nenable_uart=1\n";
	chk ("comentada no cuenta", Get (pComment) == "(no)");
	chk ("y se añade al final", Set (pComment, "8") == "#scaling_kernel=8\nenable_uart=1\nscaling_kernel=8\n");

	// solo en una sección: no es la de todos
	const char *pSection = "enable_uart=1\n[pi4]\nscaling_kernel=3\n";
	chk ("solo en [pi4]: no cuenta", Get (pSection) == "(no)");
	chk ("se añade arriba y la de [pi4] queda", Set (pSection, "8") == "enable_uart=1\nscaling_kernel=8\n[pi4]\nscaling_kernel=3\n");

	// CRLF, espacios y comentario detrás
	const char *pCRLF = "a=1\r\n  scaling_kernel = 6  # suave\r\nb=2\r\n";
	chk ("CRLF con espacios: 6", Get (pCRLF) == "6");
	chk ("CRLF: se cambia la línea y quedan sus CRLF", Set (pCRLF, "8") == "a=1\r\nscaling_kernel=8\r\nb=2\r\n");
	chk ("CRLF, añadida: con CRLF", Set ("a=1\r\n", "3") == "a=1\r\nscaling_kernel=3\r\n");

	// sin salto al final
	chk ("sin salto al final: se le pone", Set ("a=1", "8") == "a=1\nscaling_kernel=8\n");
	chk ("vacío", Set ("", "8") == "scaling_kernel=8\n");

	// no confundir con otra opción que empiece igual
	chk ("scaling_kernel_x= no es ella", Get ("scaling_kernel_x=1\n") == "(no)");

	// sin sitio
	char Small[8];
	chk ("sin sitio: false", !ConfigTxtSet (Boot, "scaling_kernel", "8", Small, sizeof Small));

	// quitar una opción
	auto Del = [] (const char *pText, const char *pKey) -> std::string
	{
		char Out[512];
		if (!ConfigTxtDelete (pText, pKey, Out, sizeof Out)) return "(no cabe)";
		return Out;
	};
	chk ("borrar: se quita la línea", Del ("a=1\nhdmi_mode=31\nb=2\n", "hdmi_mode") == "a=1\nb=2\n");
	chk ("borrar: todas las de arriba", Del ("hdmi_mode=4\na=1\n hdmi_mode = 31\n", "hdmi_mode") == "a=1\n");
	chk ("borrar: la comentada se queda", Del ("#hdmi_mode=31\na=1\n", "hdmi_mode") == "#hdmi_mode=31\na=1\n");
	chk ("borrar: la de una sección se queda", Del ("a=1\n[pi4]\nhdmi_mode=31\n", "hdmi_mode") == "a=1\n[pi4]\nhdmi_mode=31\n");
	chk ("borrar: no está", Del ("a=1\n", "hdmi_mode") == "a=1\n");
	chk ("borrar: CRLF", Del ("a=1\r\nhdmi_safe=1\r\nb=2\r\n", "hdmi_safe") == "a=1\r\nb=2\r\n");
	chk ("borrar: última sin salto", Del ("a=1\nhdmi_safe=1", "hdmi_safe") == "a=1\n");
	chk ("borrar: otra que empieza igual se queda", Del ("hdmi_mode_x=1\n", "hdmi_mode") == "hdmi_mode_x=1\n");
	chk ("borrar sin sitio: false", !ConfigTxtDelete (Boot, "hdmi_mode", Small, sizeof Small));

	// «Modo HDMI»: leer y poner el modo (teles, grupo 1; monitores, grupo 2)
	auto Mode = [] (const char *pText) -> std::string { return ConfigTxtHDMIMode (pText); };
	auto SetMode = [] (const char *pText, const char *pMode, bool bSafe) -> std::string
	{
		static char Out[CONFIG_TXT_HDMI_MAX];
		if (!ConfigTxtSetHDMI (pText, pMode, bSafe, Out, sizeof Out)) return "(no cabe)";
		return Out;
	};
	chk ("HDMI: sin config.txt, automático", Mode (0) == "auto");
	chk ("HDMI: el de fábrica, automático", Mode (Boot) == "auto");
	chk ("HDMI: 1080p 50", Mode ("hdmi_group=1\nhdmi_mode=31\n") == "31");
	chk ("HDMI: 576p 4:3", Mode ("hdmi_group=1\nhdmi_mode=17\n") == "17");
	chk ("HDMI: 576i 4:3 y 16:9", Mode ("hdmi_group=1\nhdmi_mode=21\n") == "21" && Mode ("hdmi_group=1\nhdmi_mode=22\n") == "22");
	chk ("HDMI: poner 576i 16:9", SetMode ("hdmi_group=1\nhdmi_mode=31\n", "22", false) == "hdmi_group=1\nhdmi_mode=22\ndisable_overscan=1\n");
	chk ("HDMI: 480p 4:3", Mode ("hdmi_group=1\nhdmi_mode=2\n") == "2");
	chk ("HDMI: 1024x768 (DMT 16)", Mode ("hdmi_group=2\nhdmi_mode=16\n") == "dmt16");
	chk ("HDMI: el 16 de las teles no es el de los monitores", Mode ("hdmi_group=1\nhdmi_mode=16\n") == "16");
	chk ("HDMI: uno que no está en la lista, automático", Mode ("hdmi_group=1\nhdmi_mode=95\n") == "auto");
	chk ("HDMI: sin grupo, automático", Mode ("hdmi_mode=17\n") == "auto");
	chk ("HDMI: seguro", Mode ("hdmi_safe=1\nhdmi_group=1\nhdmi_mode=31\n") == "safe");
	chk ("HDMI: poner 576p 4:3", SetMode ("a=1\n[pi4]\nb=2\n", "17", false) == "a=1\nhdmi_group=1\nhdmi_mode=17\ndisable_overscan=1\n[pi4]\nb=2\n");
	chk ("HDMI: poner 1280x1024", SetMode ("hdmi_group=1\nhdmi_mode=31\n", "dmt35", false) == "hdmi_group=2\nhdmi_mode=35\ndisable_overscan=1\n");
	chk ("HDMI: y se vuelve a leer", Mode (SetMode ("hdmi_group=1\nhdmi_mode=31\n", "dmt35", false).c_str ()) == "dmt35");
	chk ("HDMI: automático quita las dos", SetMode ("hdmi_group=2\nhdmi_mode=9\nc=3\n", "auto", false) == "c=3\ndisable_overscan=1\n");
	chk ("HDMI: seguro quita el modo", SetMode ("hdmi_group=1\nhdmi_mode=2\n", "auto", true) == "disable_overscan=1\nhdmi_safe=1\n");
	// lo que vale para todos: arriba y en [all]; con dos, el firmware se queda
	// con la última
	chk ("repetida arriba: vale la última", Get ("scaling_kernel=8\na=1\nscaling_kernel=3\n") == "3");
	chk ("en [all] tras una sección: vale", Get ("scaling_kernel=8\n[pi4]\nscaling_kernel=6\n[all]\nscaling_kernel=3\n") == "3");
	chk ("la de [pi4] no cuenta", Get ("scaling_kernel=8\n[pi4]\nscaling_kernel=6\n") == "8");
	chk ("cambiar con repetidas: una sola línea, la de arriba (la de [pi4] se queda)",
	     Set ("scaling_kernel=8\na=1\nscaling_kernel=3\n[pi4]\nscaling_kernel=6\n[all]\nscaling_kernel=1\nb=2\n", "6")
	     == "scaling_kernel=6\na=1\n[pi4]\nscaling_kernel=6\n[all]\nb=2\n");
	chk ("solo en [all]: se quita de ahí y va arriba",
	     Set ("a=1\n[all]\nscaling_kernel=3\n", "8") == "a=1\nscaling_kernel=8\n[all]\n");
	chk ("HDMI: dos hdmi_mode y uno mal escrito (el de la foto): queda uno", SetMode ("hmi_mode=16\n#disable_overscan=1\nhdmi_group=1\nhdmi_mode=21\nhdmi_mode=16\n", "17", false)
	     == "hmi_mode=16\n#disable_overscan=1\nhdmi_group=1\nhdmi_mode=17\ndisable_overscan=1\n");
	chk ("HDMI: el de [all] también se quita", SetMode ("a=1\n[all]\nhdmi_group=1\nhdmi_mode=4\n", "31", false)
	     == "a=1\nhdmi_group=1\nhdmi_mode=31\ndisable_overscan=1\n[all]\n");
	chk ("HDMI: con disable_overscan=0 o un overscan a mano, no se toca",
	     SetMode ("disable_overscan=0\n", "17", false) == "disable_overscan=0\nhdmi_group=1\nhdmi_mode=17\n"
	     && SetMode ("overscan_left=16\n", "17", false) == "overscan_left=16\nhdmi_group=1\nhdmi_mode=17\n");
	chk ("HDMI: el de fábrica ya lo tiene: no se repite",
	     SetMode (Boot, "17", false).find ("disable_overscan=1") == SetMode (Boot, "17", false).rfind ("disable_overscan=1"));
	chk ("HDMI: del de fábrica a 480p y vuelta", Mode (SetMode (Boot, "2", false).c_str ()) == "2"
	     && SetMode (SetMode (Boot, "2", false).c_str (), "auto", false) == SetMode (Boot, "auto", false));

	// «Salida de vídeo»: compuesto por el jack y vuelta al HDMI sin dejar nada
	auto Video = [] (const char *pText) -> std::string { return ConfigTxtVideo (pText); };
	auto SetVideo = [] (const char *pText, const char *pVideo) -> std::string
	{
		static char Out[CONFIG_TXT_HDMI_MAX];
		if (!ConfigTxtSetVideo (pText, pVideo, Out, sizeof Out)) return "(no cabe)";
		return Out;
	};
	chk ("vídeo: sin config.txt, HDMI", Video (0) == "hdmi");
	chk ("vídeo: el de fábrica, HDMI", Video (Boot) == "hdmi");
	chk ("vídeo: sdtv_mode sin forzar (compuesto solo sin HDMI), HDMI", Video ("sdtv_mode=18\n") == "hdmi");
	chk ("vídeo: PAL 288p (Pi 0-3)", Video ("sdtv_mode=18\nhdmi_ignore_hotplug=1\n") == "pal");
	chk ("vídeo: NTSC entrelazado (Pi 4)", Video ("sdtv_mode=0\nenable_tvout=1\n") == "ntsci");
	chk ("vídeo: un sdtv_mode raro, HDMI", Video ("sdtv_mode=3\nhdmi_ignore_hotplug=1\n") == "hdmi");
	chk ("vídeo: poner PAL 288p, disable_overscan detrás",
	     SetVideo ("a=1\ndisable_overscan=1\nb=2\n[pi4]\nc=3\n", "pal")
	     == "a=1\nb=2\nsdtv_mode=18\nsdtv_aspect=1\nhdmi_ignore_hotplug=1\nenable_tvout=1\ndisable_overscan=1\n[pi4]\nc=3\n");
	chk ("vídeo: compuesto sin disable_overscan lo pone a 1",
	     SetVideo ("a=1\n", "ntsc") == "a=1\nsdtv_mode=16\nsdtv_aspect=1\nhdmi_ignore_hotplug=1\nenable_tvout=1\ndisable_overscan=1\n");
	chk ("vídeo: cambiar de PAL a NTSC entrelazado", Video (SetVideo (SetVideo (Boot, "pal").c_str (), "ntsci").c_str ()) == "ntsci");
	chk ("vídeo: vuelta al HDMI, nada del compuesto",
	     SetVideo ("a=1\nsdtv_mode=2\nsdtv_aspect=1\nhdmi_ignore_hotplug=1\nenable_tvout=1\ndisable_overscan=1\n[pi4]\nenable_tvout=1\n", "hdmi")
	     == "a=1\ndisable_overscan=1\n[pi4]\nenable_tvout=1\n");
	{
		std::string Back = SetVideo (SetVideo (Boot, "pali").c_str (), "hdmi");
		chk ("vídeo: del de fábrica al compuesto y vuelta, HDMI", Video (Back.c_str ()) == "hdmi");
		chk ("vídeo: y sin sdtv_, hotplug ni tvout",
		     Back.find ("\nsdtv_") == std::string::npos && Back.find ("\nhdmi_ignore_hotplug") == std::string::npos
		     && Back.find ("\nenable_tvout") == std::string::npos);
		chk ("vídeo: y disable_overscan sigue a 1", Back.find ("\ndisable_overscan=1\n") != std::string::npos);
		chk ("vídeo: la vuelta no deja nada de más", SetVideo (Back.c_str (), "hdmi") == Back);
	}
	chk ("vídeo: R (HDMI seguro y sin compuesto)",
	     [&] { static char A[CONFIG_TXT_HDMI_MAX], B[CONFIG_TXT_HDMI_MAX];
		   std::string Comp = SetVideo (SetMode (Boot, "17", false).c_str (), "pal");
		   return ConfigTxtSetHDMI (Comp.c_str (), "auto", true, A, sizeof A)
			  && ConfigTxtSetVideo (A, "hdmi", B, sizeof B)
			  && Video (B) == "hdmi" && Mode (B) == "safe"; } ());

	printf ("%s\n", fails ? "FALLOS" : "todo bien");
	return fails != 0;
}
