#pragma once
#include "motore.h"
// Aggiornamento automatico dalle release di GitHub + disinstallazione.
extern volatile LONG agg_pronto; extern wchar_t agg_ver[32];
void aggiorna_avvia(const wchar_t *base,const wchar_t *api,HWND h,UINT msg);   // api: solo per le prove, altrimenti 0
int  aggiorna_installa(void);        // scambia l'exe con quello scaricato e verificato
void installazione_ricorda(const wchar_t *base);
int  disinstalla(const wchar_t *base);
