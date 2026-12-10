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
	chk ("sin ella: se añade antes de la primera sección",
	     Set (pNo, "6") == "arm_64bit=0\ndisable_overscan=1\n\nscaling_kernel=6\n[pi4]\narm_64bit=1\n");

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

	printf ("%s\n", fails ? "FALLOS" : "todo bien");
	return fails != 0;
}
