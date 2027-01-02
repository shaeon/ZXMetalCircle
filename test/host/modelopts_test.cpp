// «Marca», «Modelo» y «Opciones del modelo» de la configuración (CSettings):
// la ROM de cada modelo, la versión de la ROM del +2A y el +3 y «Acelerar
// disquetes» están en las opciones de su modelo; la marca sale del registro;
// izquierda/derecha en «Marca» pasa a la siguiente con su primer modelo y en
// «Modelo» se mueve solo entre los de la marca (el ZX81, con los de Sinclair).
// La página 8 se queda con las ROMs de los periféricos.
//
//   g++ -O2 -std=c++17 -I. -I$S -o modelopts_test modelopts_test.cpp $S/settings.cpp t_stub.cpp
#include "settings.h"
#include "cmdlinetok.h"
#include <initializer_list>
#include <stdio.h>
#include <string.h>

static int fails = 0;
static void chk (const char *pWhat, bool bOK)
{
	printf ("%s  %s\n", bOK ? "ok   " : "FALLO", pWhat);
	if (!bOK) fails++;
}

static CSettings S;

static void Model (const char *pKey)	{ S.SetValue ("model", pKey); }
static bool Shows (const char *pKey)	{ int n = S.Find (pKey); return n >= 0 && S.IsApplicable (n); }
static bool ModelIs (const char *pKey)	{ return strcmp (S.GetValue (S.Find ("model")), pKey) == 0; }
static const char *Brand (void)		{ return S.GetValueName (S.Find ("_marca")); }

int main (void)
{
	// En las opciones del modelo
	const char *ModelKeys[] = {"rom48", "rom48es", "rom128", "rom128es", "romplus2", "romplus2a", "romplus3",
				   "romplus3e", "rominves", "rompentagon", "plus2aver", "plus3ver", "diskaccel"};
	bool bPage = true;
	for (const char *pKey : ModelKeys)
	{
		bPage = bPage && S.GetDef (S.Find (pKey)).nPage == SETTINGS_MODEL_PAGE;
	}
	chk ("las ROMs de los modelos, sus versiones y «Acelerar disquetes», en las opciones del modelo", bPage);

	Model ("48k");
	chk ("48K: su ROM, y no las de los demás", Shows ("rom48") && !Shows ("rom128") && !Shows ("romplus3"));
	Model ("16k");
	chk ("16K: la ROM del 48K", Shows ("rom48"));
	Model ("48kes");
	chk ("Spectrum+ español: su ROM, y no la del 48K", Shows ("rom48es") && !Shows ("rom48") && !Shows ("rom128es"));
	Model ("plus2a");
	chk ("+2A: su ROM y su versión, sin «Acelerar disquetes»",
	     Shows ("romplus2a") && Shows ("plus2aver") && !Shows ("plus3ver") && !Shows ("diskaccel"));
	Model ("plus3");
	chk ("+3: su ROM, su versión y «Acelerar disquetes»",
	     Shows ("romplus3") && Shows ("plus3ver") && !Shows ("plus2aver") && Shows ("diskaccel"));
	chk ("versión por defecto: 4.1 en el +2A y 4.0 en el +3 (las de antes)",
	     strcmp (S.GetValue (S.Find ("plus2aver")), "41") == 0 && strcmp (S.GetValue (S.Find ("plus3ver")), "40") == 0);
	Model ("plus3e");
	chk ("+3e: su ROM, idioma, disco duro y «Acelerar disquetes»",
	     Shows ("romplus3e") && Shows ("p3elang") && Shows ("hdd") && Shows ("diskaccel") && !Shows ("plus3ver"));
	Model ("inves");
	chk ("Inves: su ROM y el error de brillo", Shows ("rominves") && Shows ("invesbright"));
	chk ("Inves: sin interfaz AY", !Shows ("ay48"));
	// la carga turbo de la v3, solo en el TK90X y con esa ROM
	Model ("tk90x");
	S.SetValue ("tkrom", "v3");
	chk ("TK90X con la v3: «Carga turbo v3»", Shows ("tkturbo"));
	S.SetValue ("tkrom", "v1");
	chk ("TK90X con la v1: sin «Carga turbo v3»", !Shows ("tkturbo"));
	S.SetValue ("tkrom", "v3");
	Model ("tk95");
	chk ("TK95 (su ROM es la v2): sin «Carga turbo v3»", !Shows ("tkturbo"));
	Model ("48k");
	chk ("48K: sin «Carga turbo v3»", !Shows ("tkturbo") && S.GetDef (S.Find ("tkturbo")).nPage == SETTINGS_MODEL_PAGE);

	Model ("pentagon");
	chk ("Pentagon: «Acelerar disquetes» (el Beta 128), sin interfaz AY (lo lleva)", Shows ("diskaccel") && !Shows ("ay48"));
	Model ("pentagon512");
	chk ("Pentagon 512: la ROM del 128 (rompentagon), «Acelerar disquetes», sin interfaz AY",
	     Shows ("rompentagon") && Shows ("diskaccel") && !Shows ("ay48"));
	chk ("«Puerto FF» en el 512; por defecto, FF (de fábrica)",
	     Shows ("pentff") && strcmp (S.GetValue (S.Find ("pentff")), "0") == 0);
	Model ("tc2068");
	chk ("TC2068 con su ROM: la divMMC sí (esxDOS del TC2068); la Spectranet, el IF1, el Multiface y la LEC, no",
	     Shows ("divmmc") && !Shows ("spectranet") && !Shows ("if1") && !Shows ("multiface") && !Shows ("lec"));
	Model ("pentagon1024");
	chk ("Pentagon 1024: la ROM del 128, puerto FF y «Acelerar disquetes»",
	     Shows ("rompentagon") && Shows ("pentff") && Shows ("diskaccel") && !Shows ("ay48"));
	bool bGluk = Shows ("gluk");
	Model ("pentagon512");
	bGluk = bGluk && Shows ("gluk");
	Model ("pentagon");
	chk ("«Arranque» (la Gluk) en el 512 y el 1024, no en el 128; por defecto, la Gluk",
	     bGluk && !Shows ("gluk") && strcmp (S.GetValue (S.Find ("gluk")), "1") == 0
	     && S.Find ("romgluk") >= 0 && S.GetDef ((unsigned) S.Find ("romgluk")).nPage == 7);
	// Beta 128 (beta128=, de cada modelo): los 48K y 128K, como ESPectrum
	bool bBeta = true;
	for (const char *pModel : {"16k", "48k", "48kes", "tk90x", "tk95", "128k", "128kes", "plus2"})
	{
		Model (pModel);
		bBeta = bBeta && Shows ("beta128");
	}
	for (const char *pModel : {"plus2a", "plus3", "plus3e", "pentagon", "tc2048", "tc2068", "inves", "zx81"})
	{
		Model (pModel);
		bBeta = bBeta && !Shows ("beta128");
	}
	chk ("«Beta 128 (TR-DOS)» en los 48K y 128K; no en el +2A/+3/+3e, el Pentagon, los Timex, el Inves ni el ZX81", bBeta);
	Model ("48k");
	bool bAccelOff = !Shows ("diskaccel");
	S.ChooseValue ((unsigned) S.Find ("beta128"), 1);
	chk ("beta128: el 48K lo pone (48k) y sale «Acelerar disquetes»",
	     bAccelOff && strcmp (S.GetValue (S.Find ("beta128")), "48k") == 0 && Shows ("diskaccel"));
	Model ("128k");
	chk ("el 128K, aún no", S.GetValueItem ((unsigned) S.Find ("beta128")) == 0 && !Shows ("diskaccel"));
	S.ChooseValue ((unsigned) S.Find ("beta128"), 0);
	S.SetValue ("model", "48k");
	S.ChooseValue ((unsigned) S.Find ("beta128"), 0);
	chk ("y quitado, 0", strcmp (S.GetValue (S.Find ("beta128")), "0") == 0);

	Model ("pentagon512");
	bool bCovox = Shows ("covox");
	Model ("scorpion");
	bool bCovoxZS = Shows ("covox");
	bool bFFZS = Shows ("pentff");
	bool bTSZS = Shows ("turbosound") && Shows ("divmmc");
	Model ("128k");
	chk ("«Covox» en los Pentagon y el Scorpion, no en el 128K; por defecto, no",
	     bCovox && bCovoxZS && !Shows ("covox") && strcmp (S.GetValue (S.Find ("covox")), "0") == 0);
	chk ("el «Puerto FF» del Pentagon, no en el Scorpion (el suyo da siempre el atributo)", !bFFZS);
	chk ("el Scorpion, con TurboSound y divMMC", bTSZS);
	chk ("«General Sound» en «Periféricos», en el PC (versión de 64 bits) sí: no|128 KB|512 KB|1 MB|2 MB, por defecto no",
	     S.Find ("gs") >= 0 && S.GetDef ((unsigned) S.Find ("gs")).nPage == 5 && Shows ("gs")
	     && strcmp (S.GetDef ((unsigned) S.Find ("gs")).pValues, "0|128|512|1024|2048") == 0
	     && strcmp (S.GetValue (S.Find ("gs")), "0") == 0);

	Model ("pentagon1024");
	bool bTurbo = Shows ("pentturbo");
	Model ("pentagon512");
	chk ("«Turbo 7 MHz» solo en el 1024; por defecto, no",
	     bTurbo && !Shows ("pentturbo") && strcmp (S.GetValue (S.Find ("pentturbo")), "0") == 0);
	Model ("pentagon");
	bool bFF = Shows ("pentff");
	Model ("128k");
	chk ("«Puerto FF» en el Pentagon 128, no en el 128K", bFF && !Shows ("pentff"));
	bool bAY = true;
	for (const char *pModel : {"16k", "48k", "48kes", "tk90x", "tk95"})
	{
		Model (pModel);
		bAY = bAY && Shows ("ay48");
	}
	for (const char *pModel : {"128k", "plus2", "plus3", "tc2048", "tc2068"})
	{
		Model (pModel);
		bAY = bAY && !Shows ("ay48");
	}
	chk ("interfaz AY: en 16K, 48K, 48ES, TK90X y TK95 (no en los que ya lo llevan ni en los Timex)", bAY);
	chk ("interfaz AY: por defecto, no", strcmp (S.GetValue (S.Find ("ay48")), "0") == 0);

	// TurboSound: con el AY en los puertos del 128K
	bool bTS = true;
	for (const char *pModel : {"128k", "128kes", "plus2", "plus2a", "plus3", "plus3e", "pentagon", "pentagon512", "pentagon1024"})
	{
		Model (pModel);
		bTS = bTS && Shows ("turbosound");
	}
	for (const char *pModel : {"48k", "tk90x", "inves", "tc2048", "tc2068", "zx81"})
	{
		Model (pModel);
		bTS = bTS && !Shows ("turbosound");
	}
	Model ("48k");
	S.SetValue ("ay48", "1");
	bTS = bTS && Shows ("turbosound");
	S.SetValue ("ay48", "0");
	chk ("TurboSound: en los modelos con AY en los puertos del 128K y los 48K con la interfaz AY", bTS);
	chk ("TurboSound: por defecto, no", strcmp (S.GetValue (S.Find ("turbosound")), "0") == 0);

	// y cada modelo el suyo: la lista de los que lo tienen
	int nTS = S.Find ("turbosound");
	Model ("pentagon");
	S.Step (nTS, 1);
	bool bPent = strcmp (S.GetValue (nTS), "pentagon") == 0 && S.GetValueItem (nTS) == 1;
	Model ("128k");
	bool b128 = S.GetValueItem (nTS) == 0;
	S.ChooseValue (nTS, 1);
	bool bBoth = strcmp (S.GetValue (nTS), "128k,pentagon") == 0;
	Model ("pentagon");
	S.Step (nTS, -1);
	chk ("TurboSound: de cada modelo (pentagon; el 128K no; 128k,pentagon; quitado del Pentagon, 128k)",
	     bPent && b128 && bBoth && strcmp (S.GetValue (nTS), "128k") == 0 && S.GetValueItem (nTS) == 0);
	// TurboSound FM: solo con la TurboSound puesta en ese modelo
	Model ("pentagon");
	S.SetValue ("turbosound", "128k");
	bool bNoFM = !Shows ("tsfm");
	S.SetValue ("turbosound", "pentagon");
	int nFM = S.Find ("tsfm");
	S.ChooseValue (nFM, 1);
	chk ("TurboSound FM: con la TurboSound del modelo; de cada modelo (tsfm=pentagon)",
	     bNoFM && Shows ("tsfm") && strcmp (S.GetValue (nFM), "pentagon") == 0);
	S.SetValue ("tsfm", "0");
	S.SetValue ("turbosound", "1");
	Model ("plus3");
	chk ("TurboSound: 1 = todos; el nombre, sí", S.GetValueItem (nTS) == 1 && strcmp (S.GetValueName (nTS), "sí") == 0);
	S.SetValue ("turbosound", "0");

	const char *All[] = {"16k", "48k", "48kes", "128k", "128kes", "plus2", "plus2a", "plus3", "plus3e", "tk90x", "tk95", "inves", "tc2048", "tc2068", "ts2068", "uk2086", "pentagon"};
	bool bAll = true;
	for (const char *pKey : All)
	{
		Model (pKey);
		bAll = bAll && S.HasModelOptions ();
	}
	chk ("todos los modelos del registro tienen opciones", bAll);
	Model ("zx81plus");
	chk ("la ZX81+, «sin opciones»", !S.HasModelOptions ()
	     && strcmp (S.GetValueName (S.Find ("_modelopts")), "sin opciones") == 0);

	// Marca
	Model ("tk95");
	chk ("marca del TK95: Microdigital", strcmp (Brand (), "Microdigital") == 0);
	Model ("zx81");
	chk ("marca del ZX81: ZX80/ZX81", strcmp (Brand (), "ZX80/ZX81") == 0);
	Model ("zx81plus");
	chk ("marca de la ZX81+: ZX80/ZX81", strcmp (Brand (), "ZX80/ZX81") == 0);
	Model ("zx81");
	chk ("ZX81: los periféricos y la ULAplus del Spectrum, en gris",
	     !Shows ("divmmc") && !Shows ("spectranet") && !Shows ("if1") && !Shows ("multiface") && !Shows ("ulaplus")
	     && !Shows ("zx81kbd"));
	chk ("ZX81: sus opciones (ROM, memoria, 50/60 Hz, ritmo)",
	     S.HasModelOptions () && Shows ("_modelopts") && Shows ("zx81rom") && Shows ("zx81ram") && Shows ("zx81hz")
	     && Shows ("zx81fps") && !Shows ("issue") && !Shows ("snow")
	     && strcmp (S.GetValueName (S.Find ("_modelopts")), "ENTER: ZX81") == 0
	     && strcmp (S.GetModelName (), "Sinclair ZX81") == 0);
	chk ("ulatiming, no en el ZX81", !Shows ("ulatiming"));
	Model ("128k");
	bool bTiming = Shows ("ulatiming");
	Model ("plus2");
	bTiming = bTiming && Shows ("ulatiming");
	Model ("plus2a");
	bTiming = bTiming && !Shows ("ulatiming");
	Model ("48k");
	chk ("ulatiming, en el 128K y el +2, y no en el 48K ni el +2A", bTiming && !Shows ("ulatiming"));
	Model ("zx81plus");
	chk ("ZX81+ (en el 128K): sí, y su teclado; sin opciones del modelo",
	     Shows ("divmmc") && Shows ("ulaplus") && Shows ("zx81kbd") && !Shows ("zx81ram") && !S.HasModelOptions ());
	Model ("48k");
	S.Step (S.Find ("_marca"), 1);
	chk ("Marca ->: Amstrad, con su primer modelo (+2)", ModelIs ("plus2") && strcmp (Brand (), "Amstrad") == 0);
	Model ("48k");
	S.Step (S.Find ("_marca"), -1);
	chk ("Marca <- desde Sinclair: Otros (Spec256)", ModelIs ("spec256") && strcmp (Brand (), "Otros") == 0);
	S.Step (S.Find ("_marca"), -1);
	chk ("Marca <- desde Otros: ZX80/ZX81, con su primer modelo (ZX80)", ModelIs ("zx80"));
	S.Step (S.Find ("_marca"), -1);
	chk ("Marca <- desde ZX80/ZX81: Pentagon (el Pentagon 128)", ModelIs ("pentagon"));
	S.Step (S.Find ("_marca"), -1);
	chk ("Marca <- desde Pentagon: Timex, con su primer modelo (TC2048)", ModelIs ("tc2048"));
	S.Step (S.Find ("_marca"), -1);
	chk ("Marca <- desde Timex: Investrónica (Inves)", ModelIs ("inves"));
	Model ("uk2086");
	S.Step (S.Find ("_marca"), 1);
	chk ("Marca -> desde Timex: Pentagon", ModelIs ("pentagon"));
	S.Step (S.Find ("_marca"), 1);
	chk ("Marca -> desde Pentagon: ZX80/ZX81 (el ZX80)", ModelIs ("zx80"));
	S.Step (S.Find ("_marca"), 1);
	chk ("Marca -> desde ZX80/ZX81: Otros (Spec256)", ModelIs ("spec256"));
	S.Step (S.Find ("_marca"), 1);
	chk ("Marca -> desde Otros: Sinclair (el 16K)", ModelIs ("16k"));
	chk ("Spec256: sus opciones (Colores, Mezcla, Créditos), sin ULAplus ni interfaz AY",
	     (Model ("spec256"), Shows ("spec256col") && Shows ("spec256mix") && Shows ("spec256credit")
	      && !Shows ("ulaplus") && !Shows ("ay48") && Shows ("turbosound")));
	chk ("las opciones de Spec256, solo en él", (Model ("48k"), !Shows ("spec256col")) && Shows ("ay48"));
	chk ("Spec256 128K: las mismas, y su marca",
	     (Model ("spec256-128"), Shows ("spec256col") && Shows ("spec256mix") && Shows ("spec256credit")
	      && !Shows ("ulaplus") && !Shows ("ay48") && Shows ("turbosound") && strcmp (Brand (), "Otros") == 0));
	Model ("pentagon");
	chk ("Pentagon: su ROM en sus opciones", Shows ("rompentagon") && !Shows ("rom128"));

	// Modelo, dentro de su marca
	int nModel = S.Find ("model");
	Model ("48k");
	S.Step (nModel, 1);
	chk ("Modelo -> desde el 48K: el Spectrum+ español", ModelIs ("48kes"));
	S.Step (nModel, 1);
	chk ("Modelo -> desde el Spectrum+ español: el 128K", ModelIs ("128k"));
	Model ("128kes");
	S.Step (nModel, 1);
	chk ("Modelo -> desde el 128K ES: el 16K (la vuelta, en Sinclair)", ModelIs ("16k"));
	Model ("zx81");
	S.Step (nModel, 1);
	chk ("Modelo -> desde el ZX81: la ZX81+", ModelIs ("zx81plus"));
	S.Step (nModel, 1);
	chk ("Modelo -> desde la ZX81+: el ZX80 (la vuelta)", ModelIs ("zx80"));
	S.Step (nModel, 1);
	chk ("Modelo -> desde el ZX80: el ZX80 con la ROM de 8K", ModelIs ("zx80-8k"));
	chk ("ZX80/8K: sus opciones, con la edición de la ROM (la del ZX81)", Shows ("zx81rom") && Shows ("zx81ram"));
	Model ("zx80");
	chk ("ZX80 (4K): sus opciones, sin la edición de la ROM; sin periféricos",
	     !Shows ("zx81rom") && Shows ("zx81ram") && Shows ("zx81hz") && !Shows ("divmmc") && !Shows ("ulaplus"));
	Model ("plus3e");
	S.Step (nModel, 1);
	chk ("Modelo -> desde el +3e: el +2 (la vuelta, en Amstrad)", ModelIs ("plus2"));
	Model ("inves");
	S.Step (nModel, 1);
	chk ("Modelo -> en Investrónica: sigue el Inves", ModelIs ("inves"));
	Model ("tc2048");
	S.Step (nModel, 1);
	chk ("Modelo -> desde el TC2048: el TC2068", ModelIs ("tc2068"));
	chk ("TC2068: su ROM (ts2068.rom)", Shows ("romts2068") && !Shows ("romtc2048"));
	chk ("TC2068: y el Cartucho Spectrum", Shows ("spectrumcart"));
	S.Step (nModel, 1);
	chk ("Modelo -> desde el TC2068: el TS2068", ModelIs ("ts2068"));
	chk ("TS2068: la ROM del TC2068 (ts2068.rom) y el Cartucho Spectrum", Shows ("romts2068") && Shows ("spectrumcart"));
	chk ("Timex: «Oír la carga» en gris (cargan en silencio)", !Shows ("tapesound"));
	S.Step (nModel, 1);
	chk ("Modelo -> desde el TS2068: el UK2086", ModelIs ("uk2086"));
	chk ("UK2086: su ROM (uk2086.rom) y el Cartucho Spectrum", Shows ("romuk2086") && !Shows ("romts2068") && Shows ("spectrumcart"));
	S.Step (nModel, 1);
	chk ("Modelo -> desde el UK2086: el TC2048 (la vuelta, en Timex)", ModelIs ("tc2048"));

	// «Modo del SAVE»: el ZX80/ZX81 y el Ace, con «SAVE a la SD» (con ella
	// no, el de la ROM, que no se guarda)
	Model ("zx81");
	S.SetValue ("savetrap", "1");
	bool bSave = Shows ("zx81save");
	S.SetValue ("savetrap", "0");
	bSave = bSave && !Shows ("zx81save");
	Model ("ace");
	bSave = bSave && !Shows ("zx81save");
	S.SetValue ("savetrap", "1");
	bSave = bSave && Shows ("zx81save");
	chk ("Ace: «Memoria» y «Sonido» en sus opciones", Shows ("aceram") && Shows ("acesound") && S.HasModelOptions ());
	Model ("sam");
	chk ("SAM Coupé: «Memoria» en sus opciones; «Acelerar disquetes» y las cintas; ni las del Ace ni «Acelerar cargadores»", Shows ("samram") && Shows ("samext") && Shows ("samdos") && Shows ("samhdd") && Shows ("samsid") && Shows ("samblue") && !Shows ("hdd") && Shows ("diskaccel") && S.HasModelOptions ()
	     && !Shows ("aceram") && !Shows ("acesound") && Shows ("tape") && Shows ("tapesound") && Shows ("savetrap") && !Shows ("tapeaccel") && !Shows ("savefmt") && !Shows ("zx81save"));
	S.SetMousePresent (TRUE);
	S.SetValue ("joystick", "kempston");
	bool bMIDI = Shows ("midi"), bMouse = Shows ("mousesens");
	Model ("48k");
	chk ("SAM Coupé: la salida MIDI y la sensibilidad del ratón, también con un Kempston; el 48K no", bMIDI && bMouse && !Shows ("midi") && !Shows ("mousesens"));
	S.SetMousePresent (FALSE);
	chk ("«Modo del SAVE»: ZX81 y Ace con «SAVE a la SD»; sin ella o en el 48K, en gris", bSave && !Shows ("zx81save") && !Shows ("acesound"));

	// Página 8
	unsigned nPage8 = 0;
	for (unsigned i = 0; i < S.GetCount (); i++)
	{
		nPage8 += S.GetDef (i).nPage == 7;
	}
	chk ("«ROMs de periféricos»: 8 opciones (con las de TR-DOS, la Gluk, la ProfROM y el General Sound)",
	     nPage8 == 8 && S.Find ("romgs") >= 0 && S.GetDef ((unsigned) S.Find ("romgs")).nPage == 7 && S.Find ("romprof") >= 0 && S.GetDef ((unsigned) S.Find ("romprof")).nPage == 7 && strcmp (CSettings::GetPageTitle (7), "ROMs de periféricos") == 0
	     && S.Find ("romtrdos") >= 0 && S.GetDef ((unsigned) S.Find ("romtrdos")).nPage == 7);

	// kbdfire= (la opción de antes) se quita al guardar: ya está en tabkey=,
	// winkeys=... (que se escriben si no son las de por defecto)
	{
		S.SetValue ("rctrlkey", "fire");
		S.SetValue ("winkeys", "none");
		char Out[512];
		S.Merge ("tape=fast kbdfire=rctrl logdev=ttyS1\n", Out, sizeof Out);
		chk ("guardar: sin kbdfire=", strstr (Out, "kbdfire") == 0);
		chk ("guardar: con rctrlkey=fire y winkeys=none",
		     strstr (Out, "rctrlkey=fire") != 0 && strstr (Out, "winkeys=none") != 0);
		chk ("guardar: tabkey= y altgrkey= por defecto, no se escriben",
		     strstr (Out, "tabkey") == 0 && strstr (Out, "altgrkey") == 0);
		chk ("guardar: lo que no es de la tabla, igual", strstr (Out, "logdev=ttyS1") != 0);
	}

	// autorun= con espacios: entre comillas en cmdline.txt, como una sola opción
	{
		chk ("autorun: ruta con espacios válida", CSettings::IsValidPath ("juegos/Manic Miner.tap"));
		chk ("autorun: con comillas, \\ o |, no", !CSettings::IsValidPath ("a\"b.tap") && !CSettings::IsValidPath ("a\\b.tap")
		     && !CSettings::IsValidPath ("a|b.tap"));
		const char *pLine = "tape=fast autorun=\"juegos/Manic Miner.tap\" logdev=ttyS1\n";
		const char *pEnd = CmdLineTokenEnd (pLine + 10);
		chk ("cmdline: entre comillas, los espacios no separan", strncmp (pEnd, " logdev", 7) == 0);
		char Value[128];
		CmdLineUnquote (pLine + 18, pEnd - pLine - 18, Value, sizeof Value);
		chk ("cmdline: el valor sin las comillas", strcmp (Value, "juegos/Manic Miner.tap") == 0);
		S.SetValue ("autorun", "juegos/Manic Miner.tap");
		char Out[512];
		S.Merge (pLine, Out, sizeof Out);
		chk ("guardar: autorun con comillas, una vez y en su sitio",
		     strstr (Out, " autorun=\"juegos/Manic Miner.tap\" logdev=ttyS1") != 0 && strstr (Out, "Miner.tap\"\"") == 0);
		S.SetValue ("autorun", "juegos/manic.z80");
		S.Merge (pLine, Out, sizeof Out);
		chk ("guardar: sin espacios, sin comillas", strstr (Out, "autorun=juegos/manic.z80 logdev") != 0);
		chk ("web: se quitan las comillas que se escriban",
		     S.SetFromWeb ((unsigned) S.Find ("autorun"), "\"SD:/juegos/Manic Miner.tap\"")
		     && strcmp (S.GetValue ((unsigned) S.Find ("autorun")), "juegos/Manic Miner.tap") == 0);
		S.SetValue ("autorun", "");
	}

	// «Sin jugar, recargar» (kioskidle), en gris sin el modo kiosco
	S.SetValue ("kiosk", "0");
	chk ("sin el modo kiosco, «Sin jugar, recargar» en gris", !Shows ("kioskidle"));
	S.SetValue ("kiosk", "1");
	chk ("con el modo kiosco, «Sin jugar, recargar» se usa", Shows ("kioskidle"));
	S.SetValue ("kiosk", "0");

	printf (fails ? "%d fallos\n" : "todo OK\n", fails);
	return fails != 0;
}
