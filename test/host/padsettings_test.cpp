// Filas "Mando del jugador" de la configuración (CSettings, "*pad") con dos
// mandos iguales: cada uno con su puerto (045e:028e@1-1.3) y se puede elegir
#include "settings.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

int main (void)
{
	CSettings S;
	int n = S.Find ("pad1");
	const char Ids[3][SETTING_PAD_ID] = {"045e:028e@1-1.3", "045e:028e@1-1.2", "054c:09cc@1-1.4"};
	const char Names[3][SETTING_NAME_LEN] = {"XBOX, puerto 1-1.3", "XBOX, puerto 1-1.2", "PS4, puerto 1-1.4"};
	S.SetPads (2, Ids, Names);

	chk ("empieza en automático", strcmp (S.GetValue (n), "auto") == 0);
	S.Step (n, 1);
	chk ("-> el primero (045e:028e@1-1.3)", strcmp (S.GetValue (n), "045e:028e@1-1.3") == 0 && strcmp (S.GetValueName (n), "XBOX, puerto 1-1.3") == 0);
	S.Step (n, 1);
	chk ("-> el segundo igual, por su puerto (045e:028e@1-1.2)", strcmp (S.GetValue (n), "045e:028e@1-1.2") == 0 && strcmp (S.GetValueName (n), "XBOX, puerto 1-1.2") == 0);
	S.Step (n, 1);
	chk ("-> vuelve a automático", strcmp (S.GetValue (n), "auto") == 0);
	S.Step (n, -1);
	chk ("<- desde automático, el segundo", strcmp (S.GetValue (n), "045e:028e@1-1.2") == 0);
	S.SetPads (1, Ids, Names);
	chk ("el elegido desconectado, pero queda otro igual (el único): se ve ese",
	     strcmp (S.GetValueName (n), "XBOX, puerto 1-1.3") == 0);
	S.SetPads (1, Ids + 2, Names + 2);
	chk ("sin ninguno de ese modelo: se ve su código \"(no conectado)\"", strstr (S.GetValueName (n), "045e:028e@1-1.2") != 0
	     && strstr (S.GetValueName (n), "no conectado") != 0);

	// valores de antes de recordar el puerto
	S.SetPads (2, Ids, Names);
	S.SetValue (n, "045e:028e#2");
	chk ("«045e:028e#2» de antes: el segundo de ese modelo", strcmp (S.GetValueName (n), "XBOX, puerto 1-1.2") == 0);
	S.SetValue (n, "045e:028e");
	chk ("«045e:028e» de antes: el primero de ese modelo", strcmp (S.GetValueName (n), "XBOX, puerto 1-1.3") == 0);

	// La fila del mando del jugador 2 nunca en gris, como la del 1
	int n2 = S.Find ("pad2");
	chk ("\"Mando del jugador 2\" se puede elegir aunque su joystick sea \"ninguno\"",
	     strcmp (S.GetValue (S.Find ("joystick2")), "none") == 0 && S.IsApplicable (n2));

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails ? 1 : 0;
}
