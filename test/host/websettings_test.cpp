// Configuración desde la web (CSettings: IsWebRow, GetChoice, SetFromWeb)
#include "settings.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

// el valor de la opción elegida
static const char *Selected (CSettings &S, unsigned n)
{
	static char Value[SETTING_VALUE_LEN];
	char Name[80];
	const char *pGroup;
	int i = S.GetChoiceSelected (n);
	if (i < 0) return "";
	S.GetChoice (n, (unsigned) i, Value, sizeof Value, Name, sizeof Name, &pGroup);
	return Value;
}

int main (void)
{
	CSettings S;
	int nBorder = S.Find ("border"), nJoy = S.Find ("joystick"), nJoy2 = S.Find ("joystick2");
	int nModel = S.Find ("model"), nIP = S.Find ("ip"), nPad = S.Find ("pad1"), nTS = S.Find ("turbosound");

	// qué filas salen
	chk ("Borde sale", CSettings::IsWebRow (nBorder));
	chk ("las acciones no salen", !CSettings::IsWebRow (S.Find ("_padtest")) && !CSettings::IsWebRow (S.Find ("_updcheck")));
	chk ("«Marca» no sale (el modelo va en una lista)", !CSettings::IsWebRow (S.Find ("_marca")));
	chk ("lo de la web, solo en la Pi", CSettings::IsWebLocked (S.Find ("web")) && CSettings::IsWebLocked (S.Find ("webpass"))
	     && CSettings::IsWebLocked (S.Find ("webprotect")) && CSettings::IsWebLocked (S.Find ("webedit"))
	     && CSettings::IsWebLocked (S.Find ("webconfig")) && !CSettings::IsWebLocked (nBorder));

	// una lista normal
	chk ("Borde: 4 opciones", S.GetChoiceCount (nBorder) == 4);
	chk ("Borde: la elegida, completo", strcmp (Selected (S, nBorder), "full") == 0);
	chk ("Borde: poner estándar", S.SetFromWeb (nBorder, "standard") && strcmp (S.GetValue (nBorder), "standard") == 0 && S.IsDirty ());
	S.ClearDirty ();
	chk ("Borde: un valor que no está, no", !S.SetFromWeb (nBorder, "gigante") && strcmp (S.GetValue (nBorder), "standard") == 0);
	chk ("Borde: el mismo, sin cambios", S.SetFromWeb (nBorder, "standard") && !S.IsDirty ());

	// un valor de cmdline.txt que no está en la lista se conserva
	S.SetValue (nBorder, "raro");
	chk ("valor de fuera: una opción más", S.GetChoiceCount (nBorder) == 5 && strcmp (Selected (S, nBorder), "raro") == 0);
	chk ("valor de fuera: guardarlo igual no lo cambia", S.SetFromWeb (nBorder, "raro") && strcmp (S.GetValue (nBorder), "raro") == 0);

	// joysticks: el del otro jugador no se puede
	S.SetFromWeb (nJoy, "kempston");
	char V[40], N[80];
	const char *G;
	int nKemp = -1;
	for (unsigned i = 0; i < S.GetChoiceCount (nJoy2); i++)
	{
		S.GetChoice (nJoy2, i, V, sizeof V, N, sizeof N, &G);
		if (strcmp (V, "kempston") == 0) nKemp = (int) i;
	}
	chk ("jugador 2: Kempston, no elegible", nKemp >= 0 && !S.GetChoice (nJoy2, nKemp, V, sizeof V, N, sizeof N, &G));
	chk ("jugador 2: Kempston, rechazado", !S.SetFromWeb (nJoy2, "kempston"));
	chk ("jugador 2: Fuller, sí", S.SetFromWeb (nJoy2, "fuller"));

	// el modelo: todos, con su marca; los que no tienen ROM, no
	unsigned nModels = S.GetChoiceCount (nModel);
	chk ("modelos: una lista con todos", nModels >= 10);
	S.GetChoice (nModel, 0, V, sizeof V, N, sizeof N, &G);
	chk ("el primero, con su marca (Sinclair)", strcmp (G, "Sinclair") == 0);
	S.GetChoice (nModel, nModels - 3, V, sizeof V, N, sizeof N, &G);
	chk ("el antepenúltimo, ZX81+ (ZX80/ZX81)", strcmp (V, "zx81plus") == 0 && strcmp (G, "ZX80/ZX81") == 0);
	S.GetChoice (nModel, nModels - 2, V, sizeof V, N, sizeof N, &G);
	chk ("el penúltimo, el Jupiter Ace (Otros)", strcmp (V, "ace") == 0 && strcmp (G, "Otros") == 0);
	S.GetChoice (nModel, nModels - 1, V, sizeof V, N, sizeof N, &G);
	chk ("el último, el SAM Coupé (Otros)", strcmp (V, "sam") == 0 && strcmp (G, "Otros") == 0);
	chk ("poner el 48K", S.SetFromWeb (nModel, "48k") && strcmp (S.GetValue (nModel), "48k") == 0);
	S.SetModelAvailable (1U);		// solo el primero
	S.GetChoice (nModel, 2, V, sizeof V, N, sizeof N, &G);
	chk ("un modelo sin ROM, rechazado", !S.GetChoice (nModel, 2, V, sizeof V, N, sizeof N, &G) && !S.SetFromWeb (nModel, V));
	chk ("el elegido sí, aunque no tenga ROM", S.SetFromWeb (nModel, "48k"));
	S.SetModelAvailable (~0U);

	// los de cada modelo: no o sí
	chk ("TurboSound: 2 opciones, 0 y 1", S.GetChoiceCount (nTS) == 2);
	chk ("TurboSound: sí en este modelo", S.SetFromWeb (nTS, "1") && strcmp (Selected (S, nTS), "1") == 0);
	chk ("TurboSound: otro valor, no", !S.SetFromWeb (nTS, "2"));

	// las que se escriben
	chk ("IP: sin opciones (se escribe)", S.GetChoiceCount (nIP) == 0);
	chk ("IP válida", S.SetFromWeb (nIP, "192.168.1.50") && strcmp (S.GetValue (nIP), "192.168.1.50") == 0);
	chk ("IP mala, no", !S.SetFromWeb (nIP, "192.168.1") && strcmp (S.GetValue (nIP), "192.168.1.50") == 0);
	chk ("IP vacía (DHCP)", S.SetFromWeb (nIP, "") && S.GetValue (nIP)[0] == '\0');
	chk ("servidor de hora", S.SetFromWeb (S.Find ("ntp"), "hora.roa.es") && !S.SetFromWeb (S.Find ("ntp"), "mal nombre"));
	chk ("la contraseña de la web, no desde la web", !S.SetFromWeb (S.Find ("webpass"), "abc123"));
	chk ("la web, no desde la web", !S.SetFromWeb (S.Find ("web"), "0"));

	// mandos
	const char Ids[1][SETTING_PAD_ID] = {"045e:028e@1-1.3"};
	const char Names[1][SETTING_NAME_LEN] = {"XBOX 1-1.3"};
	S.SetPads (1, Ids, Names);
	chk ("mando: automático y el conectado", S.GetChoiceCount (nPad) == 2 && strcmp (Selected (S, nPad), "auto") == 0);
	chk ("mando: elegir el conectado", S.SetFromWeb (nPad, "045e:028e@1-1.3") && strcmp (S.GetValue (nPad), "045e:028e@1-1.3") == 0);
	S.SetValue (nPad, "054c:09cc@1-1.4");
	chk ("mando guardado sin conectar: una opción más, la elegida", S.GetChoiceCount (nPad) == 3 && strcmp (Selected (S, nPad), "054c:09cc@1-1.4") == 0);
	chk ("mando que no está, no", !S.SetFromWeb (nPad, "1234:5678"));

	// la máquina de ahora frente a «Modelo al arrancar»
	S.SetValue (nModel, "128k");
	S.SetRunningModel ("128k", "");
	chk ("la misma: nada que avisar", S.GetRunningModelName () == 0);
	S.SetRunningModel ("48k", "manic.z80");
	chk ("otra: su nombre y el fichero", S.GetRunningModelName () != 0 && strstr (S.GetRunningModelName (), "48K") != 0
	     && strcmp (S.GetRunningModelFrom (), "manic.z80") == 0);
	S.SetRunningModel ("zx81", "juego.p");
	chk ("un ZX81 también", S.GetRunningModelName () != 0 && strstr (S.GetRunningModelName (), "ZX81") != 0);

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
