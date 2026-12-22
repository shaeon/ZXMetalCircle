
/*
 * ZXMetalCircle: lo añade build.sh al final de addon/wlan/ether4330.c de
 * Circle, después de ether4330_zxmc.c. Para las medidas de red del registro
 * («net: ...»): a qué velocidad está enlazado el chip (en unidades de 500
 * kbit/s) y en qué canal. Devuelve 0 si no hay WiFi o no está conectada.
 */
int
ether4330_get_link(int *rate, int *channel)
{
	Ctlr *ctl = (Ctlr*)zxmc_ether4330_ctlr;
	uchar buf[12];

	if(ctl == nil || ctl->status != Connected)
		return 0;
	if(waserror())
		return 0;
	memset(buf, 0, sizeof buf);
	wlcmd(ctl, 0, 12, nil, 0, buf, 4);	/* WLC_GET_RATE */
	*rate = (int)(u32int)get4(buf);
	memset(buf, 0, sizeof buf);
	wlcmd(ctl, 0, 29, nil, 0, buf, 12);	/* WLC_GET_CHANNEL: el canal, el primero de tres */
	*channel = (int)(u32int)get4(buf);
	poperror();
	return 1;
}
