#include "aggiorna.h"
#include "versione.h"
#include <winhttp.h>
#include <shlobj.h>
#include <stdio.h>
volatile LONG agg_pronto; wchar_t agg_ver[32]; static wchar_t A_base[LP],A_exe[LP],A_api[300],A_tmp[LP],A_old[LP]; static HWND A_h; static UINT A_m;
#define MAXAPI (2u<<20)
#define MAXEXE (64u<<20)
// GET con redirect; solo https, tranne che nelle prove
static u8 *prendi(const wchar_t *url,u32 max,u32 *n){ URL_COMPONENTS c={sizeof c}; wchar_t host[256],path[2048]; u8 *b=0; u32 k=0; int ok=0; HINTERNET s=0,h=0,r=0; c.lpszHostName=host; c.dwHostNameLength=256; c.lpszUrlPath=path; c.dwUrlPathLength=2048;
  if(!WinHttpCrackUrl(url,0,0,&c)||(c.nScheme!=INTERNET_SCHEME_HTTPS&&!A_api[0])) return 0;
  s=WinHttpOpen(L"SyndicateModManager/" LL(V_STR),WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,0,0,0); if(!s) return 0; WinHttpSetTimeouts(s,10000,10000,15000,30000);
  if((h=WinHttpConnect(s,host,c.nPort,0))!=0&&(r=WinHttpOpenRequest(h,L"GET",path,0,0,0,c.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0))!=0){ DWORD st=0,z=4,pol=WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP; WinHttpSetOption(r,WINHTTP_OPTION_REDIRECT_POLICY,&pol,4);
    if(WinHttpSendRequest(r,L"Accept: application/vnd.github+json, application/octet-stream\r\n",(DWORD)-1,0,0,0,0)&&WinHttpReceiveResponse(r,0)&&WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&st,&z,0)&&st==200){ b=xalloc((size_t)max+4); for(;;){ DWORD q=0; if(k>=max){ break; } if(!WinHttpReadData(r,b+k,min(max-k,1u<<16),&q)) break; if(!q){ ok=1; break; } k+=q; } } }
  if(r) WinHttpCloseHandle(r); if(h) WinHttpCloseHandle(h); WinHttpCloseHandle(s); if(!ok){ free(b); return 0; } *n=k; return b; }
static int piu_nuova(const wchar_t *v){ int a[3]={0},b[3]={0}; if(swscanf(v,L"%d.%d.%d",a,a+1,a+2)<2||swscanf(LL(V_STR),L"%d.%d.%d",b,b+1,b+2)<2) return 0; for(int i=0;i<3;i++) if(a[i]!=b[i]) return a[i]>b[i]; return 0; }
static DWORD WINAPI controlla_thread(void *x){ (void)x; for(int i=0;i<20&&esiste(A_old)&&!DeleteFileW(A_old);i++) Sleep(250); DeleteFileW(A_tmp);
  wchar_t url[600],ver[32],dig[80],api[300]; u8 h[32],v[32]; u32 n; wcscpy(api,A_api[0]?A_api:L"https://api.github.com/repos/" LL(REPO) L"/releases/latest");
  u8 *b=prendi(api,MAXAPI,&n); if(!b) return 0; int ok=motore_rilascio((char*)b,(int)n,LL(ASSET),ver,url,dig); free(b); if(!ok||!piu_nuova(ver)) return 0;
  if(!A_api[0]&&wcsncmp(url,L"https://github.com/" LL(REPO) L"/releases/download/",wcslen(L"https://github.com/" LL(REPO) L"/releases/download/"))) return 0;
  if(wcsncmp(dig,L"sha256:",7)||!da_esa(dig+7,v)) return 0;   // senza impronta non si installa
  b=prendi(url,MAXEXE,&n); if(!b) return 0; sha(b,n,h); ok=n>1024&&b[0]=='M'&&b[1]=='Z'&&!memcmp(h,v,32)&&scrivi_file(A_tmp,b,n); free(b); if(!ok) return 0; wcscpy(agg_ver,ver); InterlockedExchange(&agg_pronto,1); PostMessageW(A_h,A_m,0,0); return 0; }
void aggiorna_avvia(const wchar_t *base,const wchar_t *api,HWND h,UINT msg){ wcscpy_s(A_base,LP,base); GetModuleFileNameW(0,A_exe,LP); _snwprintf_s(A_tmp,LP,_TRUNCATE,L"%s.new",A_exe); _snwprintf_s(A_old,LP,_TRUNCATE,L"%s.old",A_exe); if(api) wcscpy_s(A_api,300,api); A_h=h; A_m=msg; HANDLE t=CreateThread(0,0,controlla_thread,0,0,0); if(t) CloseHandle(t); }
int aggiorna_installa(void){ if(!InterlockedExchange(&agg_pronto,0)) return 0; DeleteFileW(A_old); if(!MoveFileExW(A_exe,A_old,0)) return 0; if(MoveFileExW(A_tmp,A_exe,MOVEFILE_WRITE_THROUGH)) return 1; MoveFileExW(A_old,A_exe,0); return 0; }

// ---------- installazione registrata in Windows ----------
static int uguali(const wchar_t *a,const wchar_t *b){ wchar_t x[LP],y[LP]; return GetFullPathNameW(a,LP,x,0)&&GetFullPathNameW(b,LP,y,0)&&!_wcsicmp(x,y); }
void installazione_ricorda(const wchar_t *base){ wchar_t d[LP]; DWORD n=sizeof d; RegSetKeyValueW(HKEY_CURRENT_USER,CHIAVE_APP,L"Folder",REG_SZ,base,(DWORD)(wcslen(base)+1)*2); if(!RegGetValueW(HKEY_CURRENT_USER,CHIAVE_DIS,L"InstallLocation",RRF_RT_REG_SZ,0,d,&n)&&uguali(d,base)) RegSetKeyValueW(HKEY_CURRENT_USER,CHIAVE_DIS,L"DisplayVersion",REG_SZ,LL(V_STR),sizeof LL(V_STR)); }
#define TIT L"Syndicate Mod Manager"
// 1 = disinstallato, 0 = no (e il programma si apre normalmente se ci sono mod attive)
int disinstalla(const wchar_t *base){ wchar_t p[LP],q[LP],t[LP],d[LP]; for(int i=0;i<G.n;i++) if(G.mod[i].attiva){ MessageBoxW(0,L"Some mods are still active. Turn them all off and press Apply, so the game goes back to the original. Then uninstall again.",TIT,MB_ICONINFORMATION); return 0; }
  if(MessageBoxW(0,L"Remove Syndicate Mod Manager, together with every mod in its list?\n\nYour game is not changed.",TIT,MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES) return 1;
  static const wchar_t *C[]={L"mods",L"originali"},*F[]={L"README.txt",L"config.json"}; for(int i=0;i<2;i++){ _snwprintf_s(p,LP,_TRUNCATE,L"%s\\%s",base,C[i]); if(esiste(p)) rimuovi_albero(p); _snwprintf_s(p,LP,_TRUNCATE,L"%s\\%s",base,F[i]); DeleteFileW(p); }
  static const int S[]={CSIDL_DESKTOPDIRECTORY,CSIDL_PROGRAMS}; for(int i=0;i<2;i++) if(SUCCEEDED(SHGetFolderPathW(0,S[i],0,0,p))){ wcscat_s(p,LP,L"\\Syndicate Mod Manager.lnk"); DeleteFileW(p); }
  wchar_t reg[LP]; DWORD n=sizeof reg; if(!RegGetValueW(HKEY_CURRENT_USER,CHIAVE_DIS,L"InstallLocation",RRF_RT_REG_SZ,0,reg,&n)&&uguali(reg,base)) RegDeleteTreeW(HKEY_CURRENT_USER,CHIAVE_DIS); RegDeleteTreeW(HKEY_CURRENT_USER,CHIAVE_APP);
  GetModuleFileNameW(0,q,LP); _snwprintf_s(p,LP,_TRUNCATE,L"%s.old",q); DeleteFileW(p); GetTempPathW(LP,t); _snwprintf_s(d,LP,_TRUNCATE,L"%sSyndicateModManager-%lu.old",t,GetTickCount());   // un exe aperto non si cancella: si sposta tra i file temporanei
  SetCurrentDirectoryW(t); int via=MoveFileExW(q,d,0); RemoveDirectoryW(base); MessageBoxW(0,via?L"Syndicate Mod Manager was removed.":L"Syndicate Mod Manager was removed. You can delete the last file, Syndicate Mod Manager.exe, by hand.",TIT,MB_ICONINFORMATION); return 1; }
