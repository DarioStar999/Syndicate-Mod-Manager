// Finestra del Mod Manager: senza bordo, disegnata a mano. Disegno: Tavola, "Mod Manager Syndicate", pagina "Evie".
#include "motore.h"
#include "grafica.h"
#include "aggiorna.h"
#define TITOLO L"Syndicate Mod Manager"
#define WM_FATTO (WM_APP+1)
#define WM_MOSTRA (WM_APP+2)
#define WM_NUOVA (WM_APP+3)

// ---------- lavori: un solo thread tocca il motore, la finestra riceve una fotografia ----------
enum { J_STATO, J_APPLICA, J_SPOSTA, J_ELIMINA, J_ESPORTA, J_IMPORTA, J_ACCETTA, J_CARTELLA };
typedef struct { int tipo, k, passo, n, non; u8 *on; wchar_t **f; } Lavoro;
typedef struct { wchar_t cart[128], *nome, *descr, confl[256]; int attiva, on; HBITMAP img; } Riga;
typedef struct { Riga *r; int n, valido, aperto, da_fare, accettabile, tipo, ok; wchar_t problema[1024], avviso[1024], avvio[LP]; } Foto;
static HWND W0; static HANDLE mutex; static HANDLE ev; static Lavoro *corrente, *attesa; static Foto *S; static int ricontrolla, chiudendo, prova; static wchar_t avviso[1024];

static void libera_lavoro(Lavoro *j){ if(!j) return; for(int i=0;i<j->n;i++) free(j->f[i]); free(j->f); free(j->on); free(j); }
static Foto *scatta(const Lavoro *j){ Foto *f=xalloc(sizeof*f); f->n=G.n; f->r=xalloc(G.n*sizeof(Riga)); u8 *on=xalloc(G.n+1); f->tipo=j->tipo;
  for(int i=0;i<G.n;i++){ Riga *r=f->r+i; wcscpy(r->cart,G.mod[i].cart); r->nome=xdup(G.mod[i].nome); CharUpperW(r->nome); r->descr=xdup(G.mod[i].descr); r->attiva=G.mod[i].attiva; on[i]=(u8)(j->tipo==J_STATO&&j->on&&j->non==G.n?j->on[i]:r->attiva); }
  if(!prova) motore_ritrova(); f->valido=motore_valido(); if(f->valido) motore_avvio(f->avvio); f->aperto=gioco_aperto();
  if(f->valido){ g_errtipo=0; int p=motore_piano(on); if(p<0){ f->accettabile=g_errtipo==E_SCONOSCIUTO; wcscpy(f->problema,g_err); } f->da_fare=p>0; for(int i=0;i<G.n;i++) motore_conflitti(on,i,f->r[i].confl,256); }
  free(on); return f; }
static DWORD WINAPI operaio(void *x){ (void)x; for(;;){ WaitForSingleObject(ev,INFINITE); Lavoro *j=corrente; wchar_t msg[1024]=L"",nomi[600]; int ok=1; g_errtipo=0; g_err[0]=0;
    switch(j->tipo){ case J_APPLICA: ok=motore_applica(j->on)>=0; break; case J_SPOSTA: ok=motore_sposta(j->k,j->passo); break; case J_ELIMINA: ok=motore_elimina(j->k); break; case J_ACCETTA: ok=motore_accetta(); break; case J_CARTELLA: ok=motore_cartella(j->f[0]); break;
      case J_ESPORTA: ok=motore_esporta(j->k,j->f[0]); if(ok) wcscpy(msg,L"Mod exported."); break; case J_IMPORTA: ok=motore_importa(j->f,j->n,nomi,600); if(ok) swprintf(msg,1024,L"Added: %s",nomi); break; }
    if(!ok) wcscpy(msg,g_err[0]?g_err:L"Something went wrong."); Foto *f=scatta(j); f->ok=ok; wcscpy(f->avviso,msg); PostMessageW(W0,WM_FATTO,0,(LPARAM)f); } }
static int lungo(void){ return corrente&&(corrente->tipo==J_APPLICA||corrente->tipo==J_ESPORTA||corrente->tipo==J_IMPORTA||corrente->tipo==J_ACCETTA); }
static void avvia(Lavoro *j){ if(corrente){ if(j->tipo==J_STATO){ ricontrolla=1; libera_lavoro(j); } else { libera_lavoro(attesa); attesa=j; } return; } corrente=j; g_ferma=0; g_permille=0; SetEvent(ev); }
static Lavoro *lavoro(int tipo,int k){ Lavoro *j=xalloc(sizeof*j); j->tipo=tipo; j->k=k; return j; }
static u8 *scelte(void){ u8 *o=xalloc(S->n+1); for(int i=0;i<S->n;i++) o[i]=(u8)S->r[i].on; return o; }
static void controlla_stato(void){ Lavoro *j=lavoro(J_STATO,0); if(S){ j->on=scelte(); j->non=S->n; } avvia(j); }
static int cambiato(void){ if(S) for(int i=0;i<S->n;i++) if(S->r[i].on!=S->r[i].attiva) return 1; return 0; }

// ---------- immagini e caratteri ----------
static void anteprima(Riga *r){ wchar_t p[LP]; _snwprintf_s(p,LP,_TRUNCATE,L"%s\\mods\\%s\\anteprima.png",G.base,r->cart); if(esiste(p)) r->img=carica_img(p,0,0,px(60),px(60)); }
static void risorse(void){ caratteri(); if(S) for(int i=0;i<S->n;i++){ if(S->r[i].img) DeleteObject(S->r[i].img); S->r[i].img=0; anteprima(S->r+i); } }

// ---------- disegno: ogni passata ridisegna tutto e rifa' l'elenco dei controlli ----------
enum { A_NO, A_GIOCA, A_APPLICA, A_CARTELLA, A_ACCETTA, A_ANNULLA, A_FERMA };
static int menu=-1, conferma, scorri, scorriMax, azUno, azDue; static RECT rMenu, rElenco;
static void disegna(HDC d){ wchar_t msg[1100]=L"",uno[40]=L"",due[40]=L""; int L=lungo(),unoOk=1,agg1=!L,forte=0; nC=0; azUno=azDue=A_NO; RECT t={0,0,pw,ph}; int s; fondo(d,L"MOD MANAGER");
  // stato
  int cam=cambiato(),n=0;
  if(!S) wcscpy(msg,L"Checking game files\x2026"),wcscpy(uno,L"PLAY"),unoOk=0;
  else if(L){ if(corrente->tipo==J_APPLICA){ swprintf(msg,1100,L"Updating game files, %ld%%",g_permille/10); wcscpy(due,L"STOP"); azDue=A_FERMA; } else wcscpy(msg,corrente->tipo==J_ESPORTA?L"Exporting mod\x2026":corrente->tipo==J_IMPORTA?L"Adding mod\x2026":L"Saving originals\x2026"); }
  else if(!S->valido){ wcscpy(msg,L"Assassin's Creed Syndicate was not found."); wcscpy(uno,L"CHOOSE FOLDER"); azUno=A_CARTELLA; }
  else if(S->problema[0]){ wcscpy(msg,S->problema); forte=1; if(S->accettabile){ wcscpy(uno,L"USE AS ORIGINALS"); azUno=A_ACCETTA; unoOk=!S->aperto; } }
  else if(cam||S->da_fare){ wcscpy(msg,S->aperto?L"Close the game before applying":cam?L"Changes not applied yet":L"Game files have changed. Apply your mods again."); wcscpy(uno,L"APPLY"); azUno=A_APPLICA; unoOk=!S->aperto; if(cam){ wcscpy(due,L"CANCEL"); azDue=A_ANNULLA; agg1=0; } }
  else { for(int i=0;i<S->n;i++) n+=S->r[i].attiva; if(S->aperto) wcscpy(msg,L"Game running"); else if(!n) wcscpy(msg,L"No mods active"); else swprintf(msg,1100,n==1?L"1 mod active":L"%d mods active",n); wcscpy(uno,L"PLAY"); azUno=A_GIOCA; unoOk=!S->aperto; }
  if(agg_pronto&&!L&&!cam&&!forte&&S&&S->valido&&!S->da_fare&&!S->aperto){ swprintf(msg,1100,L"Version %s is ready to install",agg_ver); forte=1; }
  if(!L&&avviso[0]){ wcscpy(msg,avviso); forte=1; }
  RECT m={px(48),0,px(536),0}; SelectObject(d,fTesto); DrawTextW(d,msg,-1,&m,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX); int hm=m.bottom,fm=px(L?520:538); m=(RECT){px(48),fm-hm,px(536),fm};
  // elenco
  rElenco=(RECT){px(48),px(176),px(540),m.top-px(12)}; int hr=px(92),vis=rElenco.bottom-rElenco.top; scorriMax=S?max(0,S->n*hr-vis):0; scorri=max(0,min(scorri,scorriMax)); int sv=SaveDC(d); IntersectClipRect(d,rElenco.left-px(4),rElenco.top,rElenco.right,rElenco.bottom);
  if(S&&!S->n) testo(d,fTesto,NEBBIA,R(48,184,400,60),L"No mods yet. Press Add mod and choose a .zip, .data or .forge file.",DT_WORDBREAK);
  if(S) for(int i=0;i<S->n;i++){ Riga *g=S->r+i; int y=rElenco.top+i*hr-scorri; if(y>=rElenco.bottom||y+hr<=rElenco.top){ if(!L){ agg_ctl((RECT){0},C_OPZ+i,1); agg_ctl((RECT){0},C_LEVA+i,1);} continue; } RECT q={px(48),y+px(16),px(108),y+px(76)}; if(g->img) figura(d,g->img,q.left,q.top,px(60),px(60)); else campo(d,q,CUCITURA);
      wchar_t ds[400]; if(g->on&&!g->attiva) wcscpy(ds,L"Will be added"); else if(!g->on&&g->attiva) wcscpy(ds,L"Will be removed"); else _snwprintf_s(ds,400,_TRUNCATE,L"%s",g->descr); if(g->on&&g->confl[0]) _snwprintf_s(ds,400,_TRUNCATE,L"Partly overridden by %s",g->confl);
      testo(d,fNome,ARGENTO,(RECT){px(126),y+px(21),px(414),y+px(47)},g->nome,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS); testo(d,fTesto,NEBBIA,(RECT){px(126),y+px(49),px(414),y+px(70)},ds,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
      campo(d,(RECT){px(48),y+hr-max(1,px(1)),px(536),y+hr},CUCITURA); RECT o={px(429),y+px(26),px(469),y+px(66)},v,e={px(487),y+px(35),px(533),y+px(57)},w; IntersectRect(&v,&o,&rElenco); s=L?0:agg_ctl(v,C_OPZ+i,1); for(int k=0;k<3;k++) campo(d,(RECT){o.left+px(10+8*k),y+px(44),o.left+px(10+8*k)+px(4),y+px(44)+px(4)},s||menu==i?ARGENTO:NEBBIA); if(!L) anello(d,o,C_OPZ+i);
      w=e; InflateRect(&w,px(6),px(9)); IntersectRect(&v,&w,&rElenco); if(!L) agg_ctl(v,C_LEVA+i,1); campo(d,e,g->on?CREMISI:CUCITURA); int x=e.left+px(g->on?27:3); campo(d,(RECT){x,e.top+px(3),x+px(16),e.top+px(3)+px(16)},g->on?ARGENTO:NEBBIA); if(!L) anello(d,e,C_LEVA+i); }
  RestoreDC(d,sv); if(L){ RECT q=rElenco; q.left-=px(4); velo(d,(RECT){q.left,q.top,px(524),q.bottom},NOTTE,140); velo(d,(RECT){px(524),q.top,px(540),q.bottom},NOTTE,140); }
  if(scorriMax){ int h=max(px(24),vis*vis/(S->n*hr)),y=rElenco.top+(vis-h)*scorri/scorriMax; campo(d,(RECT){px(542),y,px(545),y+h},FERRO); }
  testo(d,fTesto,forte?ARGENTO:NEBBIA,m,msg,DT_WORDBREAK);
  if(L&&corrente->tipo==J_APPLICA){ campo(d,(RECT){px(48),px(536),px(536),px(538)},CUCITURA); campo(d,(RECT){px(48),px(536),px(48)+(px(536)-px(48))*g_permille/1000,px(538)},ROSSO); }
  double x=48; if(uno[0]) x=pulsante(d,x,uno,1,C_UNO,unoOk); if(due[0]) x=pulsante(d,x,due,0,C_DUE,1); if(agg1) x=pulsante(d,x,L"ADD MOD",0,C_AGG,S!=0&&S->valido); if(agg_pronto&&!L&&!cam) pulsante(d,x,L"UPDATE",0,C_NUOVA,1);
  // menu
  if(menu>=0&&S&&menu<S->n&&!L){ int y=rElenco.top+menu*hr-scorri+px(70),h=px(172); if(y+h>ph-px(12)) y=ph-px(12)-h; rMenu=(RECT){px(269),y,px(469),y+h}; campo(d,rMenu,MENUBG); bordo(d,rMenu,FERRO,max(1,px(1))); Riga *g=S->r+menu; const wchar_t *V[]={L"Move up",L"Move down",L"Export as zip",conferma?L"Click again to delete":L"Delete"}; int si[]={menu>0,menu<S->n-1,1,!g->on&&!g->attiva}; nC=0;
    for(int i=0;i<4;i++){ RECT q={rMenu.left+1,y+px(6+40*i),rMenu.right-1,y+px(46+40*i)}; s=agg_ctl(q,C_MENU+i,si[i])||(tastiera&&fuoco==C_MENU+i); if(s) campo(d,q,CREMISI); q.left+=px(16); testo(d,fTesto,si[i]?ARGENTO:FERRO,q,V[i],DT_SINGLELINE|DT_VCENTER); } } else menu=-1;
  bordo(d,t,CUCITURA,max(1,px(1))); }
static void dipingi(HWND h){ PAINTSTRUCT p; HDC d=BeginPaint(h,&p); RECT c; GetClientRect(h,&c); pw=c.right; ph=c.bottom; if(pw&&ph){ HDC m=CreateCompatibleDC(d); void *b; HBITMAP o=bitmap(pw,ph,&b); if(o){ pix=b; HGDIOBJ v=SelectObject(m,o); disegna(m); BitBlt(d,0,0,pw,ph,m,0,0,SRCCOPY); SelectObject(m,v); DeleteObject(o); } DeleteDC(m); } EndPaint(h,&p); }
static void rifai(void){ InvalidateRect(W0,0,0); }

// ---------- azioni ----------
static void importa(wchar_t **f,int n){ Lavoro *j=lavoro(J_IMPORTA,0); j->f=f; j->n=n; avvia(j); }
static void scegli_mod(void){ static wchar_t b[32768]; OPENFILENAMEW o={sizeof o}; b[0]=0; o.hwndOwner=W0; o.lpstrFile=b; o.nMaxFile=32768; o.lpstrTitle=L"Choose a mod"; o.lpstrFilter=L"Mods\0*.zip;*.7z;*.rar;*.data;*.forge\0All files\0*.*\0"; o.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY; if(!GetOpenFileNameW(&o)) return;
  int n=0; wchar_t **f=0,*p=b+wcslen(b)+1; if(!*p){ f=xalloc(sizeof*f); f[n++]=xdup(b); } else for(;*p;p+=wcslen(p)+1){ wchar_t q[LP]; _snwprintf_s(q,LP,_TRUNCATE,L"%s\\%s",b,p); f=realloc(f,(n+1)*sizeof*f); if(!f) ExitProcess(3); f[n++]=xdup(q); } importa(f,n); }
static void scegli_cartella(void){ IFileOpenDialog *d; IShellItem *i; wchar_t *p; if(FAILED(CoCreateInstance(&CLSID_FileOpenDialog,0,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&d))) return; IFileOpenDialog_SetOptions(d,FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM); IFileOpenDialog_SetTitle(d,L"Assassin's Creed Syndicate folder");
  if(SUCCEEDED(IFileOpenDialog_Show(d,W0))&&SUCCEEDED(IFileOpenDialog_GetResult(d,&i))){ if(SUCCEEDED(IShellItem_GetDisplayName(i,SIGDN_FILESYSPATH,&p))){ Lavoro *j=lavoro(J_CARTELLA,0); j->f=xalloc(sizeof*j->f); j->f[0]=xdup(p); j->n=1; CoTaskMemFree(p); avvia(j); } IShellItem_Release(i); } IFileOpenDialog_Release(d); }
static void esporta(int k){ wchar_t b[LP]; wcscpy(b,S->r[k].cart); OPENFILENAMEW o={sizeof o}; o.hwndOwner=W0; o.lpstrFile=b; o.nMaxFile=LP; o.lpstrTitle=L"Export mod"; o.lpstrFilter=L"Zip\0*.zip\0"; o.lpstrDefExt=L"zip"; o.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST; if(!GetSaveFileNameW(&o)) return; Lavoro *j=lavoro(J_ESPORTA,k); j->f=xalloc(sizeof*j->f); j->f[0]=xdup(b); j->n=1; avvia(j); }
static void agisci(int a){ avviso[0]=0; switch(a){ case A_GIOCA: if(prova) wcscpy(avviso,L"(test) Play"); else { wchar_t d[LP]; wcscpy(d,S->avvio); wchar_t *b=wcsrchr(d,L'\\'); if(b) *b=0; if((INT_PTR)ShellExecuteW(W0,L"open",S->avvio,0,b?d:0,SW_SHOWNORMAL)<=32) wcscpy(avviso,L"The game could not be started. Open it from your launcher."); } break; case A_APPLICA:{ Lavoro *j=lavoro(J_APPLICA,0); j->on=scelte(); avvia(j); break; } case A_CARTELLA: scegli_cartella(); break; case A_ACCETTA: avvia(lavoro(J_ACCETTA,0)); break; case A_ANNULLA: for(int i=0;i<S->n;i++) S->r[i].on=S->r[i].attiva; controlla_stato(); break; case A_FERMA: g_ferma=1; break; } }
static void aggiorna(void){ wchar_t p[LP],c[LP+200]; GetModuleFileNameW(0,p,LP); if(!aggiorna_installa()){ wcscpy(avviso,L"The update could not be installed. It will be tried again next time."); return; }   // il nuovo programma parte quando questo ha lasciato il posto
  if(mutex){ CloseHandle(mutex); mutex=0; } wcscpy(c,GetCommandLineW()); STARTUPINFOW s={sizeof s}; PROCESS_INFORMATION i; if(CreateProcessW(p,c,0,0,0,0,0,0,&s,&i)){ AllowSetForegroundWindow(i.dwProcessId); CloseHandle(i.hThread); CloseHandle(i.hProcess); } DestroyWindow(W0); }
static void clic(int id){ int t=id/1000*1000,k=id-t; if(t!=C_MENU&&t!=C_OPZ) menu=-1; switch(t){ case C_CHIUDI: SendMessageW(W0,WM_CLOSE,0,0); return; case C_RIDUCI: ShowWindow(W0,SW_MINIMIZE); return; case C_UNO: agisci(azUno); break; case C_DUE: agisci(azDue); break; case C_AGG: avviso[0]=0; scegli_mod(); break; case C_NUOVA: if(!corrente||corrente->tipo==J_STATO) aggiorna(); break;
    case C_OPZ: menu=menu==k?-1:k; conferma=0; if(tastiera) fuoco=C_MENU+2; break; case C_LEVA: avviso[0]=0; S->r[k].on=!S->r[k].on; controlla_stato(); break;
    case C_MENU:{ int m=menu; if(k==3&&!conferma){ conferma=1; break; } menu=-1; fuoco=C_OPZ+m; avviso[0]=0; if(k<2){ Lavoro *j=lavoro(J_SPOSTA,m); j->passo=k?1:-1; avvia(j); } else if(k==2) esporta(m); else avvia(lavoro(J_ELIMINA,m)); break; } } rifai(); }
static void libera_foto(Foto *f){ if(!f) return; for(int i=0;i<f->n;i++){ free(f->r[i].nome); free(f->r[i].descr); if(f->r[i].img) DeleteObject(f->r[i].img); } free(f->r); free(f); }
static void arriva(Foto *f){ Lavoro *j=corrente; corrente=0; int reset=j->tipo==J_APPLICA&&f->ok; libera_lavoro(j);
  for(int i=0;i<f->n;i++){ Riga *r=f->r+i; r->on=r->attiva; if(S) for(int k=0;k<S->n;k++) if(!wcscmp(S->r[k].cart,r->cart)){ if(!reset&&!(S->r[k].on==S->r[k].attiva)) r->on=S->r[k].on; r->img=S->r[k].img; S->r[k].img=0; } if(!r->img) anteprima(r); }
  if(f->tipo!=J_STATO){ wcscpy(avviso,f->avviso); menu=-1; } int primo=!S; libera_foto(S); S=f; if(chiudendo){ DestroyWindow(W0); return; } if(attesa){ Lavoro *a=attesa; attesa=0; ricontrolla=0; if(a->k<S->n) avvia(a); else libera_lavoro(a); } else if(ricontrolla||(f->tipo!=J_STATO&&cambiato())){ ricontrolla=0; controlla_stato(); } if(primo&&!tastiera) fuoco=0; rifai(); }
static void mostra(int id){ int t=id/1000*1000,k=id-t; if(t==C_OPZ||t==C_LEVA){ int y=k*px(92),v=rElenco.bottom-rElenco.top; if(y<scorri) scorri=y; if(y+px(92)>scorri+v) scorri=y+px(92)-v; } }
static void tab(int d){ int i=-1; for(int k=0;k<nC;k++) if(ctl[k].id==fuoco) i=k; if(i<0&&d<0) i=nC; for(int g=0;g<nC;g++){ i=(i+d+nC)%nC; if(ctl[i].attivo) break; } if(nC) fuoco=ctl[i].id; tastiera=1; conferma=0; mostra(fuoco); rifai(); }
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){ POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; Ctl *c; switch(m){
  case WM_PAINT: dipingi(h); return 0; case WM_ERASEBKGND: return 1;
  case WM_NCHITTEST: ScreenToClient(h,&p); c=sotto(p); return c||menu>=0||(PtInRect(&rElenco,p)&&S&&p.y<rElenco.top+S->n*px(92)-scorri)?HTCLIENT:HTCAPTION;
  case WM_MOUSEMOVE:{ c=sotto(p); int n=c&&c->attivo?c->id:0; if(n!=sopra){ sopra=n; rifai(); } TRACKMOUSEEVENT t={sizeof t,TME_LEAVE,h,0}; TrackMouseEvent(&t); return 0; }
  case WM_MOUSELEAVE: if(sopra){ sopra=0; rifai(); } return 0;
  case WM_SETCURSOR: if(LOWORD(l)==HTCLIENT&&sopra){ SetCursor(LoadCursorW(0,IDC_HAND)); return 1; } break;
  case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: tastiera=0; c=sotto(p); if(menu>=0&&!PtInRect(&rMenu,p)){ menu=-1; rifai(); return 0; } premuto=c&&c->attivo?c->id:0; if(premuto) SetCapture(h); return 0;
  case WM_LBUTTONUP:{ int q=premuto; premuto=0; ReleaseCapture(); c=sotto(p); if(q&&c&&c->id==q&&c->attivo){ fuoco=q; clic(q); } return 0; }
  case WM_CAPTURECHANGED: premuto=0; return 0;
  case WM_MOUSEWHEEL: if(menu<0){ scorri-=GET_WHEEL_DELTA_WPARAM(w)*px(60)/WHEEL_DELTA; rifai(); } return 0;
  case WM_KEYDOWN: if(w==VK_TAB) tab(GetKeyState(VK_SHIFT)<0?-1:1); else if(menu>=0&&(w==VK_DOWN||w==VK_UP)) tab(w==VK_UP?-1:1); else if(w==VK_ESCAPE){ if(menu>=0){ fuoco=C_OPZ+menu; menu=-1; rifai(); } } else if((w==VK_RETURN||w==VK_SPACE)&&tastiera&&!(l&0x40000000)) for(int i=0;i<nC;i++) if(ctl[i].id==fuoco&&ctl[i].attivo){ clic(fuoco); break; } return 0;
  case WM_DROPFILES:{ HDROP d=(HDROP)w; int n=DragQueryFileW(d,~0u,0,0); if(S&&S->valido&&!lungo()&&n){ wchar_t **f=xalloc(n*sizeof*f),b[LP]; for(int i=0;i<n;i++){ DragQueryFileW(d,i,b,LP); f[i]=xdup(b); } avviso[0]=0; importa(f,n); rifai(); } DragFinish(d); return 0; }
  case WM_TIMER: if(w==1){ if(!corrente&&!IsIconic(h)) controlla_stato(); } else if(lungo()) rifai(); return 0;
  case WM_ACTIVATE: if(LOWORD(w)&&S&&!corrente) controlla_stato(); break;
  case WM_FATTO: arriva((Foto*)l); return 0; case WM_NUOVA: rifai(); return 0;
  case WM_MOSTRA: if(IsIconic(h)) ShowWindow(h,SW_RESTORE); SetForegroundWindow(h); return 0;
  case WM_DPICHANGED:{ RECT *r=(RECT*)l; K=LOWORD(w)/96.0; risorse(); SetWindowPos(h,0,r->left,r->top,px(LARGO),px(ALTO),SWP_NOZORDER|SWP_NOACTIVATE); rifai(); return 0; }
  case WM_CLOSE: if(lungo()){ chiudendo=1; ShowWindow(h,SW_HIDE); } else DestroyWindow(h); return 0;   // un lavoro iniziato finisce sempre
  case WM_DESTROY: aggiorna_installa(); PostQuitMessage(0); return 0; }   // se l'aggiornamento e' pronto, vale dalla prossima apertura
  return DefWindowProcW(h,m,w,l); }
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE pr,LPWSTR cl,int mostra_){ (void)pr;(void)cl; int nA,via=0; wchar_t **A=CommandLineToArgvW(GetCommandLineW(),&nA),base[LP],*gioco=0; prova=nA==3; via=nA==2&&!wcscmp(A[1],L"/uninstall");   // argomenti solo per le prove: <base> <gioco>
  if(prova){ wcscpy_s(base,LP,A[1]); gioco=A[2]; } else { GetModuleFileNameW(0,base,LP); *wcsrchr(base,L'\\')=0; mutex=CreateMutexW(0,0,L"ModManagerSyndicate"); if(GetLastError()==ERROR_ALREADY_EXISTS){ HWND h=FindWindowW(L"SyndicateModManager",0); if(h){ AllowSetForegroundWindow(ASFW_ANY); PostMessageW(h,WM_MOSTRA,0,0); } else MessageBoxW(0,L"The Mod Manager is still finishing its last task. Try again in a moment.",TITOLO,MB_ICONINFORMATION); return 0; } }
  if(FAILED(CoInitializeEx(0,COINIT_APARTMENTTHREADED))||FAILED(CoCreateInstance(&CLSID_WICImagingFactory,0,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&wic))||!motore_apri(base,gioco)){ MessageBoxW(0,g_err[0]?g_err:L"The program could not start.",TITOLO,MB_ICONERROR); return 1; }
  if(via&&disinstalla(base)) return 0; if(!prova) installazione_ricorda(base);
  WNDCLASSEXW k={sizeof k}; k.style=CS_DROPSHADOW|CS_DBLCLKS; k.lpfnWndProc=proc; k.hInstance=hi; k.hCursor=LoadCursorW(0,IDC_ARROW); k.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1)); k.hIconSm=LoadImageW(hi,MAKEINTRESOURCEW(1),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0); k.lpszClassName=L"SyndicateModManager"; RegisterClassExW(&k);
  POINT z; GetCursorPos(&z); MONITORINFO mi={sizeof mi}; GetMonitorInfoW(MonitorFromPoint(z,MONITOR_DEFAULTTOPRIMARY),&mi); RECT a=mi.rcWork; W0=CreateWindowExW(WS_EX_APPWINDOW|WS_EX_ACCEPTFILES,k.lpszClassName,TITOLO,WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX,a.left,a.top,LARGO,ALTO,0,0,hi,0); if(!W0) return 1;
  K=GetDpiForWindow(W0)/96.0; if(prova&&_wgetenv(L"SMM_SCALA")) K=_wtof(_wgetenv(L"SMM_SCALA")); SetWindowPos(W0,0,a.left+(a.right-a.left-px(LARGO))/2,max(a.top,a.top+(a.bottom-a.top-px(ALTO))/2),px(LARGO),px(ALTO),SWP_NOZORDER); risorse(); ev=CreateEventW(0,0,0,0); CloseHandle(CreateThread(0,0,operaio,0,0,0)); controlla_stato(); if(prova) SetWindowPos(W0,0,-20000,0,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE); ShowWindow(W0,prova?SW_SHOWNOACTIVATE:mostra_); SetTimer(W0,1,2500,0); SetTimer(W0,2,200,0); if(!prova) aggiorna_avvia(base,0,W0,WM_NUOVA); else if(_wgetenv(L"SMM_API")) aggiorna_avvia(base,_wgetenv(L"SMM_API"),W0,WM_NUOVA);
  MSG m; while(GetMessageW(&m,0,0,0)>0){ TranslateMessage(&m); DispatchMessageW(&m); } ExitProcess(0); }
