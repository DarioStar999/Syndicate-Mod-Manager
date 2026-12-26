// Prova del motore da riga di comando: prova <base> <gioco> <comando> ...
#include "motore.h"
#include <stdio.h>
#include <io.h>
#include <fcntl.h>
static DWORD WINAPI stop(void *x){ (void)x; while(g_permille<100) Sleep(5); g_ferma=1; return 0; }
int wmain(int c,wchar_t **a){ _setmode(1,_O_U8TEXT); int r=1; if(_wgetenv(L"SMM_REG")){ HKEY k; RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\SMM_prova\\LM",0,0,0,KEY_ALL_ACCESS,0,&k,0); RegOverridePredefKey(HKEY_LOCAL_MACHINE,k); RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\SMM_prova\\CU",0,0,0,KEY_ALL_ACCESS,0,&k,0); RegOverridePredefKey(HKEY_CURRENT_USER,k); } if(c<4||!motore_apri(a[1],wcscmp(a[2],L"-")?a[2]:0)){ wprintf(L"ERR %s\n",g_err); return 1; }
  u8 *on=xalloc(G.n+1); const wchar_t *k=a[3]; int lista=!wcscmp(k,L"piano")||!wcscmp(k,L"applica")||!wcscmp(k,L"ferma")||!wcscmp(k,L"conflitti"); if(lista) for(int i=4;i<c;i++) for(int j=0;j<G.n;j++) if(!wcscmp(G.mod[j].cart,a[i])) on[j]=1; int m=0; if(!lista&&c>4) for(int j=0;j<G.n;j++) if(!wcscmp(G.mod[j].cart,a[4])) m=j;
  if(!wcscmp(k,L"stato")){ wprintf(L"%s aperto=%d\n",G.gioco,gioco_aperto()); for(int j=0;j<G.n;j++) wprintf(L"%d %s | %s | %d\n",G.mod[j].attiva,G.mod[j].cart,G.mod[j].nome,G.mod[j].n); }
  else if(!wcscmp(k,L"dove")){ wchar_t o[LP]=L""; r=motore_valido(); if(r) motore_avvio(o); wprintf(L"[%s] [%s]\n",G.gioco,o); }
  else if(!wcscmp(k,L"piano")) r=motore_piano(on); else if(!wcscmp(k,L"applica")) r=motore_applica(on); else if(!wcscmp(k,L"ferma")){ CreateThread(0,0,stop,0,0,0); r=motore_applica(on); }
  else if(!wcscmp(k,L"conflitti")){ wchar_t o[500]; for(int j=0;j<G.n;j++){ motore_conflitti(on,j,o,500); if(*o) wprintf(L"%s <- %s\n",G.mod[j].cart,o);} }
  else if(!wcscmp(k,L"importa")){ wchar_t o[500]; r=motore_importa(a+4,c-4,o,500); if(r) wprintf(L"%s\n",o); } else if(!wcscmp(k,L"esporta")) r=motore_esporta(m,a[5]); else if(!wcscmp(k,L"elimina")) r=motore_elimina(m); else if(!wcscmp(k,L"su")) r=motore_sposta(m,-1); else if(!wcscmp(k,L"accetta")) r=motore_accetta();
  wprintf(L"= %d%s%s\n",r,g_errtipo?L" ERR ":L"",g_errtipo?g_err:L""); return 0; }
