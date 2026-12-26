// Installer con la stessa interfaccia del programma. Disegno: Tavola, "Mod Manager Syndicate", pagina "Evie", schermate "Setup".
#include "motore.h"
#include "grafica.h"
#include "versione.h"
#include <compressapi.h>
#include <shlobj.h>
#define TITOLO L"Syndicate Mod Manager Setup"
#define WM_FINE (WM_APP+1)
enum { SCELTA, LAVORO, FATTO }; enum { V_CARTELLA, V_ICONE, V_EVIE, V_COLLEG };
typedef struct { const wchar_t *nome,*descr; int gruppo,on; } Opz;
static Opz O[4]={{L"INSTALL FOLDER",0,-1,1},{L"DUALSENSE ICONS",L"PS5 buttons in every menu",1,1},{L"EVIE HD",L"4K face and more natural hair",2,1},{L"DESKTOP SHORTCUT",L"Open it from the desktop",-1,1}};
static HWND W0; static int stato,prova,nO=4; static wchar_t dir[LP],msg[1024]; static const u8 *pacco; static u64 grande; static volatile LONG chiude;
static void rifai(void){ InvalidateRect(W0,0,0); }
// ---------- pacco ----------
typedef struct { u32 g,nn,k,c; const u8 *h,*z; wchar_t nome[LP]; } File;
static const u8 *prossimo(const u8 *p,File *f){ memcpy(&f->g,p,16); f->h=p+16; if(f->nn>=LP) f->nn=0; memcpy(f->nome,p+48,f->nn*2); f->nome[f->nn]=0; f->z=p+48+f->nn*2; return f->z+f->c; }
static int scelto(u32 g){ if(!g) return 1; for(int i=0;i<4;i++) if(O[i].gruppo==(int)g) return O[i].on; return 0; }
static void conta(void){ u32 n=*(const u32*)(pacco+4); const u8 *p=pacco+8; File f; grande=0; while(n--){ p=prossimo(p,&f); if(scelto(f.g)) grande+=f.k; } }
static int ha_gruppo(int g){ u32 n=*(const u32*)(pacco+4); const u8 *p=pacco+8; File f; while(n--){ p=prossimo(p,&f); if((int)f.g==g) return 1; } return 0; }
// ---------- installazione ----------
static int errore(const wchar_t *t){ wcscpy_s(msg,1024,t); return 0; }
static int crea_cartelle(const wchar_t *p){ wchar_t q[LP]; wcscpy_s(q,LP,p); for(wchar_t *c=q+3;*c;c++) if(*c=='\\'){ *c=0; CreateDirectoryW(q,0); *c='\\'; } CreateDirectoryW(q,0); DWORD a=GetFileAttributesW(p); return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY); }
static int chiudi_programma(void){ for(int i=0;i<60;i++){ HANDLE m=OpenMutexW(SYNCHRONIZE,0,MUTEX_APP); if(!m) return 1; CloseHandle(m); if(prova) return 1; HWND h=FindWindowW(CLASSE_APP,0); if(h&&!i) PostMessageW(h,WM_CLOSE,0,0); Sleep(250); } return 0; }
static int collegamento(int dove,const wchar_t *exe){ wchar_t p[LP]; IShellLinkW *l; IPersistFile *f; int ok=0; if(prova) _snwprintf_s(p,LP,_TRUNCATE,L"%s\\prova-%d",dir,dove),CreateDirectoryW(p,0); else if(FAILED(SHGetFolderPathW(0,dove|CSIDL_FLAG_CREATE,0,0,p))) return 0; wcscat_s(p,LP,L"\\Syndicate Mod Manager.lnk");
  if(FAILED(CoCreateInstance(&CLSID_ShellLink,0,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)&l))) return 0; IShellLinkW_SetPath(l,exe); IShellLinkW_SetWorkingDirectory(l,dir); if(SUCCEEDED(IShellLinkW_QueryInterface(l,&IID_IPersistFile,(void**)&f))){ ok=SUCCEEDED(IPersistFile_Save(f,p,TRUE)); IPersistFile_Release(f); } IShellLinkW_Release(l); return ok; }
static void scrivi_reg(HKEY k,const wchar_t *n,const wchar_t *v){ RegSetValueExW(k,n,0,REG_SZ,(const BYTE*)v,(DWORD)(wcslen(v)+1)*2); }
static void registra(const wchar_t *exe){ HKEY k; wchar_t t[LP+40]; DWORD u=1,kb=(DWORD)(grande/1024); if(!RegCreateKeyExW(HKEY_CURRENT_USER,CHIAVE_DIS,0,0,0,KEY_WRITE,0,&k,0)){ scrivi_reg(k,L"DisplayName",L"Syndicate Mod Manager"); scrivi_reg(k,L"DisplayVersion",LL(V_STR)); scrivi_reg(k,L"Publisher",L"DarioStar999"); scrivi_reg(k,L"DisplayIcon",exe); scrivi_reg(k,L"InstallLocation",dir); scrivi_reg(k,L"URLInfoAbout",L"https://github.com/" LL(REPO)); swprintf(t,LP+40,L"\"%s\" /uninstall",exe); scrivi_reg(k,L"UninstallString",t); RegSetValueExW(k,L"NoModify",0,REG_DWORD,(BYTE*)&u,4); RegSetValueExW(k,L"NoRepair",0,REG_DWORD,(BYTE*)&u,4); RegSetValueExW(k,L"EstimatedSize",0,REG_DWORD,(BYTE*)&kb,4); RegCloseKey(k); } }
static int installa(void){ wchar_t p[LP],exe[LP]; ULARGE_INTEGER lib; u32 n=*(const u32*)(pacco+4),nc=0; const u8 *q=pacco+8; File f; u64 fatto=0; int ok=1; DECOMPRESSOR_HANDLE D=0; wchar_t **creati=xalloc(n*sizeof*creati); int era=esiste(dir);
  if(!chiudi_programma()){ free(creati); return errore(L"Close Syndicate Mod Manager first, then try again."); }
  if(!crea_cartelle(dir)){ free(creati); return errore(L"This folder can't be used. Choose another one."); }
  if(GetDiskFreeSpaceExW(dir,&lib,0,0)&&lib.QuadPart<grande+(50u<<20)) ok=errore(L"There is not enough free space on this drive."); if(ok&&!CreateDecompressor(COMPRESS_ALGORITHM_LZMS,0,&D)) ok=errore(L"The installer could not start. Windows 10 or later is needed.");
  // mod.json per ultimo in ogni mod: cosi' una mod a meta' non viene mai letta
  for(int giro=0;giro<2&&ok;giro++){ q=pacco+8; for(u32 i=0;i<n&&ok;i++){ q=prossimo(q,&f); const wchar_t *b=wcsrchr(f.nome,'\\'); int ultimo=f.g&&b&&!wcscmp(b,L"\\mod.json"); if(ultimo!=giro||!scelto(f.g)) continue; if(g_ferma){ ok=errore(L"Installation stopped."); break; }
      u8 *d=xalloc(f.k),h[32]; SIZE_T r=0; if(!Decompress(D,f.z,f.c,d,f.k,&r)||r!=f.k||(sha(d,f.k,h),memcmp(h,f.h,32))){ free(d); ok=errore(L"The installer is damaged. Download it again."); break; }
      _snwprintf_s(p,LP,_TRUNCATE,L"%s\\%s",dir,f.nome); wchar_t c[LP]; wcscpy(c,p); *wcsrchr(c,'\\')=0; int nuovo=!esiste(p); if(!crea_cartelle(c)||!scrivi_file(p,d,f.k)) ok=errore(L"Can't write in this folder. Choose another one."); else if(nuovo) creati[nc++]=xdup(p); free(d); fatto+=f.k; g_permille=(LONG)(fatto*1000/(grande?grande:1)); } }
  if(D) CloseDecompressor(D); _snwprintf_s(exe,LP,_TRUNCATE,L"%s\\%s",dir,LL(ESE));
  if(ok){ collegamento(CSIDL_PROGRAMS,exe); if(O[V_COLLEG].on&&!collegamento(CSIDL_DESKTOPDIRECTORY,exe)) {} registra(exe); errore(L"Installed. Open it to choose your mods."); }
  else { for(u32 i=0;i<nc;i++){ DeleteFileW(creati[i]); for(int k=0;k<3;k++){ *wcsrchr(creati[i],'\\')=0; if(wcslen(creati[i])<=wcslen(dir)||!RemoveDirectoryW(creati[i])) break; } } if(!era){ RemoveDirectoryW(dir); } }
  for(u32 i=0;i<nc;i++) free(creati[i]); free(creati); return ok; }
static DWORD WINAPI lavora(void *x){ (void)x; CoInitializeEx(0,COINIT_APARTMENTTHREADED); int ok=installa(); CoUninitialize(); PostMessageW(W0,WM_FINE,ok,0); return 0; }
static void cambia(void){ IFileOpenDialog *d; IShellItem *i; wchar_t *p; if(FAILED(CoCreateInstance(&CLSID_FileOpenDialog,0,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&d))) return; IFileOpenDialog_SetOptions(d,FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM); IFileOpenDialog_SetTitle(d,L"Choose where to install");
  if(SUCCEEDED(IFileOpenDialog_Show(d,W0))&&SUCCEEDED(IFileOpenDialog_GetResult(d,&i))){ if(SUCCEEDED(IShellItem_GetDisplayName(i,SIGDN_FILESYSPATH,&p))){ wchar_t q[LP]; size_t n=wcslen(p); if(n&&p[n-1]=='\\') p[n-1]=0; _snwprintf_s(q,LP,_TRUNCATE,L"%s\\%s",p,LL(ESE)); wchar_t *b=wcsrchr(p,'\\'); if(esiste(q)||(b&&!_wcsicmp(b,L"\\Syndicate Mod Manager"))) wcscpy_s(dir,LP,p); else _snwprintf_s(dir,LP,_TRUNCATE,L"%s\\Syndicate Mod Manager",p); CoTaskMemFree(p); msg[0]=0; } IShellItem_Release(i); } IFileOpenDialog_Release(d); }
// ---------- finestra ----------
static void disegna(HDC d){ wchar_t m[1100]; RECT t={0,0,pw,ph}; nC=0; int s,forte=stato==FATTO||msg[0]; fondo(d,L"MOD MANAGER SETUP");
  if(stato==SCELTA) for(int i=0,v=0;i<nO;i++){ if(O[i].gruppo>0&&!ha_gruppo(O[i].gruppo)) continue; double y=176+72*v++; testo(d,fNome,ARGENTO,R(48,y+11,400,26),O[i].nome,DT_SINGLELINE|DT_VCENTER); testo(d,fTesto,NEBBIA,R(48,y+39,i?400:366,21),i?O[i].descr:dir,DT_SINGLELINE|DT_VCENTER|(i?DT_END_ELLIPSIS:DT_PATH_ELLIPSIS)); campo(d,(RECT){px(48),px(y+72)-max(1,px(1)),px(536),px(y+72)},CUCITURA);
      if(!i){ double w=misura(d,fAz,L"CHANGE")/K+42; RECT r=R(536-w,y+13,w,46); s=agg_ctl(r,C_OPZ,1); campo(d,r,NOTTE); bordo(d,r,s?ARGENTO:FERRO,max(1,px(1))); testo(d,fAz,ARGENTO,r,L"CHANGE",DT_CENTER|DT_VCENTER|DT_SINGLELINE); anello(d,r,C_OPZ); }
      else { RECT e=R(487,y+25,46,22),z=e; InflateRect(&z,px(6),px(9)); agg_ctl(z,C_LEVA+i,1); campo(d,e,O[i].on?CREMISI:CUCITURA); int x=e.left+px(O[i].on?27:3); campo(d,(RECT){x,e.top+px(3),x+px(16),e.top+px(3)+px(16)},O[i].on?ARGENTO:NEBBIA); anello(d,e,C_LEVA+i); } }
  if(stato==LAVORO) swprintf(m,1100,L"Installing, %ld%%",g_permille/10); else if(msg[0]) wcscpy(m,msg); else swprintf(m,1100,L"Needs %llu MB. Your game files are not touched.",grande/1000000+1);
  RECT q={px(48),0,px(536),0}; SelectObject(d,fTesto); DrawTextW(d,m,-1,&q,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX); int f=px(stato==LAVORO?520:538); testo(d,fTesto,forte&&stato!=LAVORO?ARGENTO:NEBBIA,(RECT){px(48),f-q.bottom,px(536),f},m,DT_WORDBREAK);
  if(stato==LAVORO){ campo(d,(RECT){px(48),px(536),px(536),px(538)},CUCITURA); campo(d,(RECT){px(48),px(536),px(48)+(px(536)-px(48))*g_permille/1000,px(538)},ROSSO); pulsante(d,48,L"STOP",0,C_DUE,!g_ferma); }
  else if(stato==FATTO){ double x=pulsante(d,48,L"OPEN",1,C_UNO,1); pulsante(d,x,L"CLOSE",0,C_DUE,1); } else pulsante(d,48,L"INSTALL",1,C_UNO,1);
  bordo(d,t,CUCITURA,max(1,px(1))); }
static void dipingi(HWND h){ PAINTSTRUCT p; HDC d=BeginPaint(h,&p); RECT c; GetClientRect(h,&c); pw=c.right; ph=c.bottom; if(pw&&ph){ HDC m=CreateCompatibleDC(d); void *b; HBITMAP o=bitmap(pw,ph,&b); if(o){ pix=b; HGDIOBJ v=SelectObject(m,o); disegna(m); BitBlt(d,0,0,pw,ph,m,0,0,SRCCOPY); SelectObject(m,v); DeleteObject(o); } DeleteDC(m); } EndPaint(h,&p); }
static void clic(int id){ int t=id/1000*1000,k=id-t; if(t==C_CHIUDI) SendMessageW(W0,WM_CLOSE,0,0); else if(t==C_RIDUCI) ShowWindow(W0,SW_MINIMIZE); else if(t==C_OPZ) cambia(); else if(t==C_LEVA){ O[k].on=!O[k].on; msg[0]=0; conta(); }
  else if(t==C_UNO&&stato==SCELTA){ stato=LAVORO; g_ferma=0; g_permille=0; msg[0]=0; HANDLE h=CreateThread(0,0,lavora,0,0,0); if(h) CloseHandle(h); } else if(t==C_UNO){ wchar_t p[LP]; _snwprintf_s(p,LP,_TRUNCATE,L"%s\\%s",dir,LL(ESE)); if(!prova) ShellExecuteW(W0,L"open",p,0,dir,SW_SHOWNORMAL); DestroyWindow(W0); return; } else if(t==C_DUE){ if(stato==LAVORO) g_ferma=1; else { DestroyWindow(W0); return; } } rifai(); }
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){ POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)}; Ctl *c; switch(m){
  case WM_PAINT: dipingi(h); return 0; case WM_ERASEBKGND: return 1; case WM_NCHITTEST: ScreenToClient(h,&p); return sotto(p)?HTCLIENT:HTCAPTION;
  case WM_MOUSEMOVE:{ c=sotto(p); int n=c&&c->attivo?c->id:0; if(n!=sopra){ sopra=n; rifai(); } TRACKMOUSEEVENT t={sizeof t,TME_LEAVE,h,0}; TrackMouseEvent(&t); return 0; } case WM_MOUSELEAVE: if(sopra){ sopra=0; rifai(); } return 0;
  case WM_SETCURSOR: if(LOWORD(l)==HTCLIENT&&sopra){ SetCursor(LoadCursorW(0,IDC_HAND)); return 1; } break;
  case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: tastiera=0; c=sotto(p); premuto=c&&c->attivo?c->id:0; if(premuto) SetCapture(h); return 0;
  case WM_LBUTTONUP:{ int q=premuto; premuto=0; ReleaseCapture(); c=sotto(p); if(q&&c&&c->id==q&&c->attivo){ fuoco=q; clic(q); } return 0; } case WM_CAPTURECHANGED: premuto=0; return 0;
  case WM_KEYDOWN: if(w==VK_TAB&&nC){ int i=-1,k=GetKeyState(VK_SHIFT)<0?-1:1; for(int j=0;j<nC;j++) if(ctl[j].id==fuoco) i=j; if(i<0&&k<0) i=nC; for(int j=0;j<nC;j++){ i=(i+k+nC)%nC; if(ctl[i].attivo) break; } fuoco=ctl[i].id; tastiera=1; rifai(); } else if((w==VK_RETURN||w==VK_SPACE)&&tastiera&&!(l&0x40000000)) for(int i=0;i<nC;i++) if(ctl[i].id==fuoco&&ctl[i].attivo){ clic(fuoco); break; } return 0;
  case WM_TIMER: if(stato==LAVORO) rifai(); return 0; case WM_FINE: stato=w?FATTO:SCELTA; if(chiude){ DestroyWindow(h); return 0; } rifai(); return 0;
  case WM_DPICHANGED:{ RECT *r=(RECT*)l; K=LOWORD(w)/96.0; caratteri(); SetWindowPos(h,0,r->left,r->top,px(LARGO),px(ALTO),SWP_NOZORDER|SWP_NOACTIVATE); rifai(); return 0; }
  case WM_CLOSE: if(stato==LAVORO){ g_ferma=1; chiude=1; ShowWindow(h,SW_HIDE); } else DestroyWindow(h); return 0; case WM_DESTROY: PostQuitMessage(0); return 0; } return DefWindowProcW(h,m,w,l); }
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE pr,LPWSTR cl,int mostra){ (void)pr;(void)cl; int nA; wchar_t **A=CommandLineToArgvW(GetCommandLineW(),&nA); DWORD n=sizeof dir; prova=nA==3&&!wcscmp(A[1],L"/prova");   // /prova <cartella>: finestra fuori schermo, registro finto
  if(prova){ HKEY k; RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\SMM_prova",0,0,0,KEY_ALL_ACCESS,0,&k,0); RegOverridePredefKey(HKEY_CURRENT_USER,k); wcscpy_s(dir,LP,A[2]); }
  else if(RegGetValueW(HKEY_CURRENT_USER,CHIAVE_DIS,L"InstallLocation",RRF_RT_REG_SZ,0,dir,&n)||!esiste(dir)){ n=sizeof dir; if(RegGetValueW(HKEY_CURRENT_USER,CHIAVE_APP,L"Folder",RRF_RT_REG_SZ,0,dir,&n)||!esiste(dir)){ SHGetFolderPathW(0,CSIDL_LOCAL_APPDATA,0,0,dir); wcscat_s(dir,LP,L"\\Programs\\Syndicate Mod Manager"); } }
  HRSRC r=FindResourceW(0,MAKEINTRESOURCEW(20),RT_RCDATA); pacco=r?LockResource(LoadResource(0,r)):0; if(!pacco||memcmp(pacco,"SMP1",4)||FAILED(CoInitializeEx(0,COINIT_APARTMENTTHREADED))||FAILED(CoCreateInstance(&CLSID_WICImagingFactory,0,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&wic))){ MessageBoxW(0,L"The installer is damaged. Download it again.",TITOLO,MB_ICONERROR); return 1; } conta();
  WNDCLASSEXW k={sizeof k}; k.style=CS_DROPSHADOW|CS_DBLCLKS; k.lpfnWndProc=proc; k.hInstance=hi; k.hCursor=LoadCursorW(0,IDC_ARROW); k.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1)); k.hIconSm=LoadImageW(hi,MAKEINTRESOURCEW(1),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0); k.lpszClassName=L"SyndicateModManagerSetup"; RegisterClassExW(&k);
  POINT z; GetCursorPos(&z); MONITORINFO mi={sizeof mi}; GetMonitorInfoW(MonitorFromPoint(z,MONITOR_DEFAULTTOPRIMARY),&mi); RECT a=mi.rcWork; W0=CreateWindowExW(WS_EX_APPWINDOW,k.lpszClassName,TITOLO,WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX,a.left,a.top,LARGO,ALTO,0,0,hi,0); if(!W0) return 1;
  K=GetDpiForWindow(W0)/96.0; caratteri(); SetWindowPos(W0,0,prova?-20000:a.left+(a.right-a.left-px(LARGO))/2,max(a.top,a.top+(a.bottom-a.top-px(ALTO))/2),px(LARGO),px(ALTO),SWP_NOZORDER|(prova?SWP_NOACTIVATE:0)); ShowWindow(W0,prova?SW_SHOWNOACTIVATE:mostra); SetTimer(W0,1,100,0);
  MSG m; while(GetMessageW(&m,0,0,0)>0){ TranslateMessage(&m); DispatchMessageW(&m); } ExitProcess(0); }
