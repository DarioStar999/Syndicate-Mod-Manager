#include "motore.h"
#include <stdio.h>
#include <stdarg.h>
#include <wctype.h>
#include <bcrypt.h>
#include <tlhelp32.h>
#define MB (1u<<20)
Motore G; int g_errtipo; wchar_t g_err[1024]; volatile LONG g_ferma, g_permille;
static const u8 MAGIC[8]={0x33,0xaa,0xfb,0x57,0x99,0xfa,0x04,0x10};

// ---------- utilita' ----------
void *xalloc(size_t n){ void *p=calloc(1,n?n:1); if(!p){ MessageBoxW(0,L"Not enough memory.",L"Syndicate Mod Manager",MB_ICONERROR); ExitProcess(3);} return p; }
static void *xgrow(void *p,size_t n){ p=realloc(p,n?n:1); if(!p){ MessageBoxW(0,L"Not enough memory.",L"Syndicate Mod Manager",MB_ICONERROR); ExitProcess(3);} return p; }
wchar_t *xdup(const wchar_t *s){ size_t n=wcslen(s)+1; wchar_t *p=xalloc(n*2); memcpy(p,s,n*2); return p; }
static int errt(int t,const wchar_t *f,...){ va_list a; va_start(a,f); _vsnwprintf_s(g_err,1024,_TRUNCATE,f,a); va_end(a); g_errtipo=t; return 0; }
#define err(...) errt(E_GENERICO,__VA_ARGS__)
static void unisci(wchar_t *o,const wchar_t *a,const wchar_t *b){ _snwprintf_s(o,LP,_TRUNCATE,L"%s\\%s",a,b); }
static const wchar_t *base_di(const wchar_t *p){ const wchar_t *a=wcsrchr(p,L'\\'),*b=wcsrchr(p,L'/'); if(b>a)a=b; return a?a+1:p; }
static int finisce(const wchar_t *p,const wchar_t *e){ size_t a=wcslen(p),b=wcslen(e); return a>=b&&!_wcsicmp(p+a-b,e); }
int esiste(const wchar_t *p){ return GetFileAttributesW(p)!=INVALID_FILE_ATTRIBUTES; }
static int cartella(const wchar_t *p){ DWORD a=GetFileAttributesW(p); return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY); }
static HANDLE apri(const wchar_t *p){ return CreateFileW(p,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,0,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,0); }
static int leggi_a(HANDLE h,u64 off,void *b,u64 n){ LARGE_INTEGER l; l.QuadPart=(LONGLONG)off; u8 *p=b; if(!SetFilePointerEx(h,l,0,FILE_BEGIN)) return 0;
  while(n){ DWORD r,q=n>8*MB?8*MB:(DWORD)n; if(!ReadFile(h,p,q,&r,0)||!r) return 0; p+=r; n-=r; } return 1; }
static int scrivi_h(HANDLE h,const void *b,u64 n){ const u8 *p=b; while(n){ DWORD w,q=n>8*MB?8*MB:(DWORD)n; if(!WriteFile(h,p,q,&w,0)||w!=q) return 0; p+=w; n-=w; } return 1; }
static u8 *leggi_file(const wchar_t *p,u64 *n){ HANDLE h=apri(p); LARGE_INTEGER s; if(h==INVALID_HANDLE_VALUE) return 0;
  if(!GetFileSizeEx(h,&s)||s.QuadPart>(1LL<<31)){ CloseHandle(h); return 0; } u8 *b=xalloc((size_t)s.QuadPart+4); int ok=leggi_a(h,0,b,s.QuadPart); CloseHandle(h); if(!ok){free(b);return 0;} *n=s.QuadPart; return b; }
int scrivi_file(const wchar_t *p,const void *b,u64 n){   // temporaneo + scambio
  wchar_t t[LP]; _snwprintf_s(t,LP,_TRUNCATE,L"%s.tmp",p); HANDLE h=CreateFileW(t,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0); if(h==INVALID_HANDLE_VALUE) return err(L"Can't write %s",p);
  int ok=scrivi_h(h,b,n)&&FlushFileBuffers(h); CloseHandle(h); if(ok) ok=MoveFileExW(t,p,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH); if(!ok){ DeleteFileW(t); return err(L"Can't write %s",p);} return 1; }
void sha(const void *b,u64 n,u8 o[32]){ BCRYPT_HASH_HANDLE h; const u8 *p=b; BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&h,0,0,0,0,0);
  while(n){ ULONG q=n>(1u<<30)?(1u<<30):(ULONG)n; BCryptHashData(h,(PUCHAR)p,q,0); p+=q; n-=q; } BCryptFinishHash(h,o,32,0); BCryptDestroyHash(h); }
static void esa(const u8 s[32],wchar_t o[65]){ for(int i=0;i<32;i++) swprintf(o+i*2,3,L"%02x",s[i]); }
int da_esa(const wchar_t *t,u8 o[32]){ if(!t||wcslen(t)!=64) return 0; for(int i=0;i<64;i++){ int c=t[i],v=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1; if(v<0) return 0; if(i&1) o[i/2]|=(u8)v; else o[i/2]=(u8)(v<<4);} return 1; }
static int rel_ok(const wchar_t *r){ if(!r||wcslen(r)>=96) return 0; if(!wcsncmp(r,L"dlc_",4)){ r+=4; if(!iswdigit(*r)) return 0; while(*r>='0'&&*r<='9') r++; if(*r++!='\\') return 0; }
  if(wcsncmp(r,L"DataPC",6)) return 0; r+=6; while((*r>='0'&&*r<='9')||(*r>='A'&&*r<='Z')||(*r>='a'&&*r<='z')||*r=='_') r++; return !wcscmp(r,L".forge"); }
int rimuovi_albero(const wchar_t *d){ wchar_t q[LP]; WIN32_FIND_DATAW f; unisci(q,d,L"*"); HANDLE h=FindFirstFileW(q,&f); int ok=1;
  if(h!=INVALID_HANDLE_VALUE){ do{ if(!wcscmp(f.cFileName,L".")||!wcscmp(f.cFileName,L"..")) continue; unisci(q,d,f.cFileName);
      if(f.dwFileAttributes&FILE_ATTRIBUTE_READONLY) SetFileAttributesW(q,FILE_ATTRIBUTE_NORMAL);
      if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) ok&=(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)?RemoveDirectoryW(q):rimuovi_albero(q); else ok&=DeleteFileW(q); }while(FindNextFileW(h,&f)); FindClose(h);} 
  return RemoveDirectoryW(d)&&ok; }
typedef struct { wchar_t **p; int n; } Lista;
static void agg(Lista *l,const wchar_t *s){ l->p=xgrow(l->p,(l->n+1)*sizeof*l->p); l->p[l->n++]=xdup(s); }
static void svuota(Lista *l){ for(int i=0;i<l->n;i++) free(l->p[i]); free(l->p); l->p=0; l->n=0; }
static void cammina(const wchar_t *d,Lista *l){ wchar_t q[LP]; WIN32_FIND_DATAW f; unisci(q,d,L"*"); HANDLE h=FindFirstFileW(q,&f); if(h==INVALID_HANDLE_VALUE) return;
  do{ if(!wcscmp(f.cFileName,L".")||!wcscmp(f.cFileName,L"..")||(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)) continue; unisci(q,d,f.cFileName); if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) cammina(q,l); else agg(l,q); }while(FindNextFileW(h,&f)); FindClose(h); }
static int esegui(const wchar_t *exe,const wchar_t *arg){ wchar_t c[4*LP]; STARTUPINFOW s={sizeof s}; PROCESS_INFORMATION p; DWORD r=1; _snwprintf_s(c,4*LP,_TRUNCATE,L"\"%s\" %s",exe,arg);
  if(!CreateProcessW(exe,c,0,0,0,CREATE_NO_WINDOW,0,0,&s,&p)) return 0; WaitForSingleObject(p.hProcess,INFINITE); GetExitCodeProcess(p.hProcess,&r); CloseHandle(p.hThread); CloseHandle(p.hProcess); return r==0; }
int gioco_aperto(void){ HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); PROCESSENTRY32W e={sizeof e}; int r=0; if(h==INVALID_HANDLE_VALUE) return 1; if(Process32FirstW(h,&e)) do if(!_wcsicmp(e.szExeFile,L"ACS.exe")) r=1; while(!r&&Process32NextW(h,&e)); CloseHandle(h); return r; }

// ---------- JSON ----------
typedef struct J { int t; wchar_t *k,*s; u64 n; struct J *c,*next; } J;   // t: o a s n x
static void jlibera(J *j){ while(j){ J *n=j->next; jlibera(j->c); free(j->k); free(j->s); free(j); j=n; } }
static const wchar_t *spazi(const wchar_t *p){ while(*p==' '||*p=='\n'||*p=='\r'||*p=='\t') p++; return p; }
static wchar_t *jstr(const wchar_t **pp){ const wchar_t *p=*pp+1,*e=p; while(*e&&*e!='"'){ if(*e=='\\'&&e[1]) e++; e++; } if(!*e) return 0; wchar_t *o=xalloc((e-p+1)*2),*w=o;
  while(p<e){ if(*p!='\\'){ *w++=*p++; continue; } p++; switch(*p){ case 'n':*w++='\n';break; case 't':*w++='\t';break; case 'r':*w++='\r';break; case 'b':*w++=8;break; case 'f':*w++=12;break;
      case 'u':{ int v=0; for(int i=0;i<4;i++){ int c=p+1<e?towlower(p[1]):0,d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1; if(d<0){free(o);return 0;} v=v*16+d; p++; } *w++=(wchar_t)v; break; } default:*w++=*p; } p++; } *pp=e+1; return o; }
static J *jval(const wchar_t **pp,int prof){ const wchar_t *p=spazi(*pp); J *j=xalloc(sizeof*j),**ult=&j->c;
  if(prof>40) goto no;
  if(*p=='{'||*p=='['){ int ob=*p=='{'; wchar_t fine=ob?'}':']'; j->t=ob?'o':'a'; p=spazi(p+1); if(*p==fine) p++; else for(;;){ wchar_t *k=0; if(ob){ if(*p!='"'||!(k=jstr(&p))) goto no; p=spazi(p); if(*p!=':'){free(k);goto no;} p++; }
        J *v=jval(&p,prof+1); if(!v){free(k);goto no;} v->k=k; *ult=v; ult=&v->next; p=spazi(p); if(*p==','){ p=spazi(p+1); continue; } if(*p==fine){p++;break;} goto no; } }
  else if(*p=='"'){ j->t='s'; if(!(j->s=jstr(&p))) goto no; }
  else if(*p>='0'&&*p<='9'){ j->t='n'; while(*p>='0'&&*p<='9') j->n=j->n*10+(*p++-'0'); if(*p=='.'||*p=='e'||*p=='E'){ j->t='x'; while(*p&&wcschr(L"0123456789.eE+-",*p)) p++; } }
  else { j->t='x'; const wchar_t *q=p; while(iswalnum(*p)||*p=='-'||*p=='.'||*p=='+') p++; if(p==q) goto no; }
  *pp=p; return j;
no: jlibera(j); return 0; }
static J *jleggi(const wchar_t *f){ u64 n; u8 *b=leggi_file(f,&n); if(!b) return 0; u64 s=n>=3&&b[0]==0xEF&&b[1]==0xBB?3:0; int w=MultiByteToWideChar(CP_UTF8,0,(char*)b+s,(int)(n-s),0,0); wchar_t *t=xalloc((w+1)*2ull); MultiByteToWideChar(CP_UTF8,0,(char*)b+s,(int)(n-s),t,w); free(b);
  const wchar_t *p=t; J *j=jval(&p,0); if(j&&*spazi(p)){ jlibera(j); j=0; } free(t); return j; }
static J *jk(J *o,const wchar_t *k){ if(o&&o->t=='o') for(J *c=o->c;c;c=c->next) if(!wcscmp(c->k,k)) return c; return 0; }
static const wchar_t *jks(J *o,const wchar_t *k,const wchar_t *d){ J *j=jk(o,k); return j&&j->t=='s'?j->s:d; }
// risposta di GitHub -> versione, indirizzo e impronta del file cercato
int motore_rilascio(const char *b,int n,const wchar_t *nome,wchar_t ver[32],wchar_t url[600],wchar_t dig[80]){ int w=MultiByteToWideChar(CP_UTF8,0,b,n,0,0),ok=0; wchar_t *t=xalloc((w+1)*2ull); MultiByteToWideChar(CP_UTF8,0,b,n,t,w); const wchar_t *p=t; J *j=jval(&p,0),*A=jk(j,L"assets"); const wchar_t *v=jks(j,L"tag_name",L""); if(*v=='v') v++;
  if(A&&*v) for(J *a=A->c;a&&!ok;a=a->next) if(!wcscmp(jks(a,L"name",L""),nome)){ wcsncpy_s(ver,32,v,_TRUNCATE); wcsncpy_s(url,600,jks(a,L"browser_download_url",L""),_TRUNCATE); wcsncpy_s(dig,80,jks(a,L"digest",L""),_TRUNCATE); ok=1; } jlibera(j); free(t); return ok; }
typedef struct { wchar_t *b; size_t n,m; } T;
static void put(T *t,const wchar_t *s){ size_t k=wcslen(s); if(t->n+k+1>t->m){ t->m=(t->n+k+1)*2; t->b=xgrow(t->b,t->m*2);} memcpy(t->b+t->n,s,(k+1)*2); t->n+=k; }
static void puts_(T *t,const wchar_t *s){ wchar_t c[8]; put(t,L"\""); for(;*s;s++){ if(*s=='"'||*s=='\\'){c[0]='\\';c[1]=*s;c[2]=0;} else if(*s<32) swprintf(c,8,L"\\u%04x",*s); else {c[0]=*s;c[1]=0;} put(t,c);} put(t,L"\""); }
static int jsalva(const wchar_t *p,T *t){ int n=WideCharToMultiByte(CP_UTF8,0,t->b,(int)t->n,0,0,0,0); char *u=xalloc(n+1); WideCharToMultiByte(CP_UTF8,0,t->b,(int)t->n,u,n,0,0); int ok=scrivi_file(p,u,n); free(u); free(t->b); return ok; }

// ---------- formato .forge ----------
typedef struct { u64 off,id,idx,nom; u32 size; char nome[129]; } Ent;
typedef struct { wchar_t rel[96]; FILETIME mt; u64 sz; Ent *e; int n; int *ord; u8 (*h)[32]; u8 *ha; } Forge;
static Forge *FF; static int nF;
#define U32(p) (*(const u32 UNALIGNED*)(p))
#define U64(p) (*(const u64 UNALIGNED*)(p))
static int voci_forge(const wchar_t *p,Ent **out,int *no){ HANDLE h=apri(p); u8 b[48]; Ent *E=0; int n=0,giri=0; LARGE_INTEGER s; if(h==INVALID_HANDLE_VALUE) return err(L"Can't read %s",p); GetFileSizeEx(h,&s);
  if(!leggi_a(h,0,b,0x15)||memcmp(b,"scimitar",8)) goto no; u64 nx=U64(b+13)+0x2c;
  while(nx&&nx!=~0ull){ if(++giri>1000||!leggi_a(h,nx,b,48)) goto no; u32 k=U32(b); u64 ix=U64(b+8),nm=U64(b+32); nx=U64(b+16); if((u64)k*192>(u64)s.QuadPart) goto no;
    u8 *I=xalloc(20ull*k),*N=xalloc(192ull*k); if(k&&(!leggi_a(h,ix,I,20ull*k)||!leggi_a(h,nm,N,192ull*k))){ free(I);free(N);goto no; } E=xgrow(E,(n+(size_t)k)*sizeof*E);
    for(u32 i=0;i<k;i++){ Ent *e=E+n++; e->off=U64(I+i*20); e->id=U64(I+i*20+8); e->size=U32(I+i*20+16); e->idx=ix+i*20ull; e->nom=nm+i*192ull; memcpy(e->nome,N+i*192+44,128); e->nome[128]=0; if(e->off+e->size>(u64)s.QuadPart){ free(I);free(N);goto no; } } free(I); free(N); if((int64_t)nx<=0) break; }
  if(!n) goto no; CloseHandle(h); *out=E; *no=n; return 1;
no: CloseHandle(h); free(E); return err(L"%s is not a valid .forge file.",base_di(p)); }
static Ent *cmpE; static int perid(const void *a,const void *b){ int x=*(const int*)a,y=*(const int*)b; return cmpE[x].id<cmpE[y].id?-1:cmpE[x].id>cmpE[y].id?1:x-y; }
static void fpath(const wchar_t *r,wchar_t *o){ unisci(o,G.gioco,r); }
static Forge *forge(const wchar_t *r){ wchar_t p[LP]; WIN32_FILE_ATTRIBUTE_DATA a; Forge *f=0; if(!rel_ok(r)){ err(L"Invalid path: %s",r); return 0; } fpath(r,p); if(!GetFileAttributesExW(p,GetFileExInfoStandard,&a)){ err(L"Can't read %s",r); return 0; }
  u64 sz=(u64)a.nFileSizeHigh<<32|a.nFileSizeLow; for(int i=0;i<nF;i++) if(!wcscmp(FF[i].rel,r)) f=FF+i;
  if(f&&f->e&&f->sz==sz&&!CompareFileTime(&f->mt,&a.ftLastWriteTime)) return f;
  if(!f){ FF=xgrow(FF,(nF+1)*sizeof*FF); f=FF+nF++; memset(f,0,sizeof*f); wcscpy(f->rel,r); }
  free(f->e); free(f->ord); free(f->h); free(f->ha); f->e=0; f->ord=0; f->h=0; f->ha=0; if(!voci_forge(p,&f->e,&f->n)) return 0;
  f->sz=sz; f->mt=a.ftLastWriteTime; f->ord=xalloc(f->n*sizeof(int)); for(int i=0;i<f->n;i++) f->ord[i]=i; cmpE=f->e; qsort(f->ord,f->n,sizeof(int),perid); f->h=xalloc(32ull*f->n); f->ha=xalloc(f->n); return f; }
static int trova(Forge *f,u64 id){ int a=0,b=f->n; while(a<b){ int m=(a+b)/2; if(f->e[f->ord[m]].id<=id) a=m+1; else b=m; } return a&&f->e[f->ord[a-1]].id==id?f->ord[a-1]:-1; }
static u8 *voce(const wchar_t *r,u64 id,u32 *n){ Forge *f=forge(r); if(!f) return 0; int i=trova(f,id); if(i<0){ err(L"%s: entry %llu not found",r,id); return 0; } wchar_t p[LP]; fpath(r,p); HANDLE h=apri(p); u8 *b=xalloc(f->e[i].size); int ok=h!=INVALID_HANDLE_VALUE&&leggi_a(h,f->e[i].off,b,f->e[i].size); if(h!=INVALID_HANDLE_VALUE) CloseHandle(h);
  if(!ok){ free(b); err(L"Can't read %s",r); return 0; } *n=f->e[i].size; return b; }
static const u8 *attuale(const wchar_t *r,u64 id){ Forge *f=forge(r); if(!f) return 0; int i=trova(f,id); if(i<0){ err(L"%s: entry %llu not found",r,id); return 0; } if(!f->ha[i]){ u32 n; u8 *b=voce(r,id,&n); if(!b) return 0; sha(b,n,f->h[i]); f->ha[i]=1; free(b);} return f->h[i]; }
static int c_e(const wchar_t *r){ wchar_t p[LP]; fpath(r,p); return esiste(p); }
static int c_e_voce(const wchar_t *r,u64 id){ if(!c_e(r)) return 0; Forge *f=forge(r); return !f?-1:trova(f,id)>=0; }
static u32 adler(const u8 *p,size_t n){ u32 a=0,b=0; while(n){ size_t k=n>5552?5552:n; n-=k; while(k--){ a+=*p++; b+=a; } a%=65521; b%=65521; } return b<<16|a; }
static int lzo(const u8 *s,size_t ns,u8 *o,size_t no){ size_t p=0,q=0,n,d,tr; int st=0; u32 v;
#define SERVE(k) if(p+(k)>ns) return 0
#define LIT(k) do{ size_t k_=(k); if(k_>ns-p||k_>no-q) return 0; memcpy(o+q,s+p,k_); p+=k_; q+=k_; }while(0)
#define EXT(base) do{ n=0; for(;;){ SERVE(1); if(s[p]) break; n+=255; p++; } n+=(base)+s[p++]; }while(0)
#define COPIA(dd,k) do{ size_t d_=(dd),k_=(k); if(d_>q||k_>no-q) return 0; while(k_--){ o[q]=o[q-d_]; q++; } }while(0)
  SERVE(1); if(s[0]>17){ n=s[0]-17; p=1; LIT(n); st=n<4?(int)n:4; }
  for(;;){ SERVE(1); u32 c=s[p++];
    if(c<16){ if(!st){ if(!c) EXT(15); else n=c; LIT(n+3); st=4; continue; } SERVE(1); d=(c>>2)+((size_t)s[p++]<<2)+1; if(st==4) COPIA(d+0x800,3); else COPIA(d,2); tr=c&3; }
    else if(c>=64){ SERVE(1); d=((c>>2)&7)+((size_t)s[p++]<<3)+1; COPIA(d,(c>>5)+1); tr=c&3; }
    else if(c>=32){ n=c&31; if(!n) EXT(31); SERVE(2); v=s[p]|s[p+1]<<8; p+=2; COPIA((v>>2)+1,n+2); tr=v&3; }
    else { n=c&7; if(!n) EXT(7); SERVE(2); v=s[p]|s[p+1]<<8; p+=2; d=((c&8)<<11)+(v>>2); if(!d) return p==ns&&q==no; COPIA(d+0x4000,n+2); tr=v&3; }
    LIT(tr); st=(int)tr; } }
// controlla tutti i blocchi di una voce; id = primo id nella tabella
static int controlla(const u8 *d,size_t n,u64 *id){ size_t p=0; int primo=1; while(p<n){ if(n-p<19||memcmp(d+p,MAGIC,8)) return 0; u32 k=U32(d+p+15); p+=19; if((u64)k*8>n-p) return 0; const u8 *t=d+p; p+=8ull*k; u8 *g=0; size_t ng=0;
    for(u32 i=0;i<k;i++){ u32 u=U32(t+i*8),c=U32(t+i*8+4); if(n-p<4||c>n-p-4||u>64*MB){ free(g); return 0; } const u8 *r=d+p+4; int ok=adler(r,c)==U32(d+p); p+=4+(size_t)c; u8 *x=xalloc(u); if(ok){ if(u==c) memcpy(x,r,c); else ok=lzo(r,c,x,u); }
      if(ok&&primo&&ng<10){ g=xgrow(g,ng+u+1); memcpy(g+ng,x,u); ng+=u; } free(x); if(!ok){ free(g); return 0; } }
    if(primo){ if(ng<10){ free(g); return 0; } if(id) *id=U64(g+2); primo=0; } free(g); } return !primo; }

// ---------- archivio: mod, originali, configurazione ----------
typedef struct { wchar_t rel[96]; u64 id; u8 sha[32]; } Orig;
static Orig *O; static int nO; static u8 (*noti)[32]; static int nN; static Lista ordine,attive;
static wchar_t dirM[LP],dirO[LP];
static int cmpsha(const void *a,const void *b){ return memcmp(a,b,32); }
static int noto(const u8 *h){ return nN&&bsearch(h,noti,nN,32,cmpsha)!=0; }
static Orig *orig(const wchar_t *r,u64 id){ for(int i=0;i<nO;i++) if(O[i].id==id&&!wcscmp(O[i].rel,r)) return O+i; return 0; }
static void fmod_(const wchar_t *cart,const u8 *h,wchar_t *o){ wchar_t x[65]; esa(h,x); _snwprintf_s(o,LP,_TRUNCATE,L"%s\\%s\\file\\%s.bin",dirM,cart,x); }
static void forig(const u8 *h,wchar_t *o){ wchar_t x[65]; esa(h,x); _snwprintf_s(o,LP,_TRUNCATE,L"%s\\%s.bin",dirO,x); }
static void libera_mod(Mod *m){ free(m->nome); free(m->descr); free(m->vers); free(m->autore); free(m->v); }
static int leggi_mod(const wchar_t *cart,Mod *m){ wchar_t p[LP]; _snwprintf_s(p,LP,_TRUNCATE,L"%s\\%s\\mod.json",dirM,cart); J *j=jleggi(p),*f=jk(j,L"formato"),*V=jk(j,L"voci"); memset(m,0,sizeof*m);
  if(!f||f->n!=1||!jks(j,L"nome",0)||!V||V->t!='a'||wcslen(cart)>=128){ jlibera(j); return 0; } int n=0; for(J *c=V->c;c;c=c->next) n++; m->v=xalloc(n*sizeof(Voce));
  for(J *c=V->c;c;c=c->next){ Voce *v=m->v+m->n; J *id=jk(c,L"id"); const wchar_t *r=jks(c,L"forge",0); if(!id||id->t!='n'||!rel_ok(r)||!da_esa(jks(c,L"sha",0),v->sha)) goto no; wcscpy(v->rel,r); v->id=id->n; wcsncpy_s(v->nome,160,jks(c,L"nome",L""),_TRUNCATE); fmod_(cart,v->sha,p); if(!esiste(p)) goto no; m->n++; }
  wcscpy(m->cart,cart); m->nome=xdup(jks(j,L"nome",L"")); m->descr=xdup(jks(j,L"descrizione",L"")); m->vers=xdup(jks(j,L"versione",L"")); m->autore=xdup(jks(j,L"autore",L"")); jlibera(j); return 1;
no: libera_mod(m); jlibera(j); return 0; }
static int cmpw(const void *a,const void *b){ return wcscmp(*(wchar_t**)a,*(wchar_t**)b); }
static int in(Lista *l,const wchar_t *s){ for(int i=0;i<l->n;i++) if(!wcscmp(l->p[i],s)) return i; return -1; }
static void ricorda(void){ svuota(&ordine); svuota(&attive); for(int i=0;i<G.n;i++){ agg(&ordine,G.mod[i].cart); if(G.mod[i].attiva) agg(&attive,G.mod[i].cart); } }
static void carica(void){ wchar_t q[LP]; WIN32_FIND_DATAW f; Lista D={0},N={0}; unisci(q,dirM,L"*"); HANDLE h=FindFirstFileW(q,&f); if(h!=INVALID_HANDLE_VALUE){ do if((f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&f.cFileName[0]!='.') agg(&D,f.cFileName); while(FindNextFileW(h,&f)); FindClose(h); }
  if(D.n) qsort(D.p,D.n,sizeof*D.p,cmpw); for(int i=0;i<ordine.n;i++) if(in(&D,ordine.p[i])>=0) agg(&N,ordine.p[i]); for(int i=0;i<D.n;i++) if(in(&N,D.p[i])<0) agg(&N,D.p[i]);
  for(int i=0;i<G.n;i++) libera_mod(G.mod+i); free(G.mod); G.mod=xalloc(N.n*sizeof(Mod)); G.n=0; int t=nN;
  for(int i=0;i<N.n;i++){ Mod *m=G.mod+G.n; if(!leggi_mod(N.p[i],m)) continue; m->attiva=in(&attive,m->cart)>=0; G.n++; noti=xgrow(noti,(t+(size_t)m->n)*32); for(int k=0;k<m->n;k++) memcpy(noti[t++],m->v[k].sha,32); }
  if(t){ qsort(noti,t,32,cmpsha); nN=1; for(int i=1;i<t;i++) if(memcmp(noti[i],noti[nN-1],32)) memmove(noti[nN++],noti[i],32); } svuota(&D); svuota(&N); }
static wchar_t cfg_gioco[LP];
int salva_config(void){ T t={0}; wchar_t p[LP],x[65]; put(&t,L"{\n \"ordine\": ["); for(int i=0;i<G.n;i++){ if(i)put(&t,L", "); puts_(&t,G.mod[i].cart);} put(&t,L"],\n \"attive\": ["); int k=0; for(int i=0;i<G.n;i++) if(G.mod[i].attiva){ if(k++)put(&t,L", "); puts_(&t,G.mod[i].cart);} 
  put(&t,L"],\n"); if(cfg_gioco[0]){ put(&t,L" \"gioco\": "); puts_(&t,cfg_gioco); put(&t,L",\n"); } put(&t,L" \"sha_mod\": ["); for(int i=0;i<nN;i++){ esa(noti[i],x); put(&t,i?L",\n  ":L"\n  "); puts_(&t,x);} put(&t,L"\n ]\n}\n"); unisci(p,G.base,L"config.json"); return jsalva(p,&t); }
static int cmpo(const void *a,const void *b){ const Orig *x=a,*y=b; int c=wcscmp(x->rel,y->rel); return c?c:x->id<y->id?-1:x->id>y->id; }
static int salva_orig(void){ T t={0}; wchar_t p[LP],x[80]; if(nO) qsort(O,nO,sizeof*O,cmpo); put(&t,L"{"); for(int i=0;i<nO;i++){ int nuovo=!i||wcscmp(O[i].rel,O[i-1].rel); if(nuovo){ put(&t,i?L"\n },\n ":L"\n "); puts_(&t,O[i].rel); put(&t,L": {\n  "); } else put(&t,L",\n  "); swprintf(x,80,L"\"%llu\": ",O[i].id); put(&t,x); esa(O[i].sha,x); puts_(&t,x);} put(&t,nO?L"\n }\n}\n":L"}\n"); unisci(p,dirO,L"indice.json"); return jsalva(p,&t); }
static int copia_orig(const wchar_t *r,u64 id){ u32 n; u64 m; u8 h[32],h2[32],*b=voce(r,id,&n),*c; wchar_t p[LP]; if(!b) return 0; sha(b,n,h); forig(h,p); int ok=scrivi_file(p,b,n); free(b); if(!ok) return 0; c=leggi_file(p,&m); if(!c) return err(L"Backup failed"); sha(c,m,h2); free(c); if(memcmp(h,h2,32)) return err(L"Backup failed");
  Orig *o=orig(r,id); if(!o){ O=xgrow(O,(nO+1)*sizeof*O); o=O+nO++; wcscpy(o->rel,r); o->id=id; } memcpy(o->sha,h,32); return salva_orig(); }
static u8 *blob(const u8 *h,u64 *n){ wchar_t p[LP]; u8 c[32]; for(int i=-1;i<G.n;i++){ if(i<0) forig(h,p); else fmod_(G.mod[i].cart,h,p); if(!esiste(p)) continue; u8 *b=leggi_file(p,n); if(!b){ err(L"Can't read %s",p); return 0; } sha(b,*n,c); if(memcmp(c,h,32)){ free(b); err(L"Damaged file: %s",p); return 0; } return b; } esa(h,p); p[12]=0; err(L"Missing file: %s",p); return 0; }
// ---------- dove si trova il gioco: Steam, Ubisoft Connect, Epic, poi le cartelle piu' comuni ----------
typedef int (*Prendi)(const wchar_t *dir,const wchar_t *avvio,void *x);   // 1 = basta cosi'
#define NOMEGIOCO L"Assassin's Creed Syndicate"
#define VIASTEAM L"steam://rungameid/368500"
static int e_gioco(const wchar_t *d){ wchar_t p[LP]; unisci(p,d,L"ACS.exe"); if(!esiste(p)) return 0; unisci(p,d,L"DataPC.forge"); return esiste(p); }
static void pulisci(const wchar_t *a,wchar_t *o){ if(!GetFullPathNameW(a,LP,o,0)) o[0]=0; size_t n=wcslen(o); while(n>3&&o[n-1]=='\\') o[--n]=0; }
static wchar_t *testo_file(const wchar_t *p){ u64 k; u8 *b=leggi_file(p,&k); if(!b) return 0; int w=MultiByteToWideChar(CP_UTF8,0,(char*)b,(int)k,0,0); wchar_t *t=xalloc((w+1)*2ull); MultiByteToWideChar(CP_UTF8,0,(char*)b,(int)k,t,w); free(b); return t; }
static const wchar_t *vdf(const wchar_t *t,const wchar_t *k,wchar_t *o){ wchar_t c[40]; swprintf(c,40,L"\"%s\"",k); t=wcsstr(t,c); if(!t) return 0; t=spazi(t+wcslen(c)); if(*t!='"') return t; wchar_t *v=jstr(&t); if(!v) return 0; wcsncpy_s(o,LP,v,_TRUNCATE); free(v); return t; }
static int libreria(const wchar_t *l,Prendi f,void *x){ wchar_t m[LP],d[LP]=NOMEGIOCO,p[LP]; unisci(m,l,L"steamapps\\appmanifest_368500.acf"); wchar_t *t=testo_file(m); if(t){ vdf(t,L"installdir",d); free(t); } _snwprintf_s(p,LP,_TRUNCATE,L"%s\\steamapps\\common\\%s",l,d); return e_gioco(p)&&f(p,VIASTEAM,x); }
static int cerca_steam(Prendi f,void *x){ static const struct { HKEY h; const wchar_t *k,*v; } C[]={{HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath"},{HKEY_LOCAL_MACHINE,L"SOFTWARE\\WOW6432Node\\Valve\\Steam",L"InstallPath"},{HKEY_LOCAL_MACHINE,L"SOFTWARE\\Valve\\Steam",L"InstallPath"}};
  for(int i=0;i<3;i++){ wchar_t s[LP],p[LP],l[LP]; DWORD n=sizeof s; if(RegGetValueW(C[i].h,C[i].k,C[i].v,RRF_RT_REG_SZ,0,s,&n)) continue; if(libreria(s,f,x)) return 1; unisci(p,s,L"steamapps\\libraryfolders.vdf"); wchar_t *t=testo_file(p); if(!t) continue; int ok=0; for(const wchar_t *q=t;!ok;){ l[0]=0; q=vdf(q,L"path",l); if(!q) break; if(l[0]) ok=libreria(l,f,x); } free(t); if(ok) return 1; } return 0; }
static int cerca_ubisoft(Prendi f,void *x){ static const wchar_t *C[]={L"SOFTWARE\\WOW6432Node\\Ubisoft\\Launcher\\Installs",L"SOFTWARE\\Ubisoft\\Launcher\\Installs"};
  for(int i=0;i<2;i++){ HKEY h; if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,C[i],0,KEY_READ,&h)) continue; int ok=0; wchar_t id[64],d[LP],p[LP],u[128]; for(DWORD k=0;!ok;k++){ DWORD n=64; if(RegEnumKeyExW(h,k,id,&n,0,0,0,0)) break; n=sizeof d; if(RegGetValueW(h,id,L"InstallDir",RRF_RT_REG_SZ,0,d,&n)) continue; pulisci(d,p); if(!e_gioco(p)) continue; _snwprintf_s(u,128,_TRUNCATE,L"uplay://launch/%s/0",id); ok=f(p,u,x); } RegCloseKey(h); if(ok) return 1; } return 0; }
static int cerca_epic(Prendi f,void *x){ wchar_t b[LP],q[LP],u[LP]; WIN32_FIND_DATAW w; if(!GetEnvironmentVariableW(L"ProgramData",b,LP)) return 0; wcscat_s(b,LP,L"\\Epic\\EpicGamesLauncher\\Data\\Manifests"); unisci(q,b,L"*.item"); HANDLE h=FindFirstFileW(q,&w); int ok=0; if(h==INVALID_HANDLE_VALUE) return 0;
  do{ unisci(q,b,w.cFileName); J *j=jleggi(q); const wchar_t *d=jks(j,L"InstallLocation",0),*a=jks(j,L"AppName",L""); if(d){ pulisci(d,q); if(e_gioco(q)){ int pulito=*a!=0; for(const wchar_t *c=a;*c;c++) if(!iswalnum(*c)&&*c!='_'&&*c!='-') pulito=0; _snwprintf_s(u,LP,_TRUNCATE,L"com.epicgames.launcher://apps/%s?action=launch&silent=true",a); ok=f(q,pulito?u:L"",x); } } jlibera(j); }while(!ok&&FindNextFileW(h,&w)); FindClose(h); return ok; }
static int cerca_dischi(Prendi f,void *x){ static const wchar_t *C[]={L"SteamLibrary\\steamapps\\common\\" NOMEGIOCO,L"Steam\\steamapps\\common\\" NOMEGIOCO,L"Program Files (x86)\\Steam\\steamapps\\common\\" NOMEGIOCO,L"Program Files (x86)\\Ubisoft\\Ubisoft Game Launcher\\games\\" NOMEGIOCO,L"Ubisoft\\Ubisoft Game Launcher\\games\\" NOMEGIOCO,L"Ubisoft Games\\" NOMEGIOCO,L"Ubisoft\\" NOMEGIOCO,L"Program Files\\Epic Games\\AssassinsCreedSyndicate",L"Epic Games\\AssassinsCreedSyndicate",L"Games\\" NOMEGIOCO,L"Giochi\\" NOMEGIOCO,NOMEGIOCO};
  DWORD m=GetLogicalDrives(); for(int k=0;k<26;k++){ wchar_t r[4]={(wchar_t)('A'+k),':','\\',0},p[LP]; if(!(m>>k&1)||GetDriveTypeW(r)!=DRIVE_FIXED) continue; for(int i=0;i<(int)(sizeof C/sizeof*C);i++){ _snwprintf_s(p,LP,_TRUNCATE,L"%s%s",r,C[i]); if(e_gioco(p)&&f(p,wcsstr(p,L"\\steamapps\\")?VIASTEAM:L"",x)) return 1; } } return 0; }
static int prendi_primo(const wchar_t *d,const wchar_t *a,void *x){ (void)a;(void)x; pulisci(d,G.gioco); return 1; }
typedef struct { wchar_t dir[LP],*out; } Cerca;
static int prendi_uguale(const wchar_t *d,const wchar_t *a,void *x){ Cerca *c=x; wchar_t p[LP]; pulisci(d,p); if(!a[0]||_wcsicmp(p,c->dir)) return 0; wcscpy_s(c->out,LP,a); return 1; }
static void trova_gioco(void){ if(!cerca_steam(prendi_primo,0)&&!cerca_ubisoft(prendi_primo,0)&&!cerca_epic(prendi_primo,0)) cerca_dischi(prendi_primo,0); }
// come si avvia: dal launcher che lo ha installato, altrimenti direttamente ACS.exe
void motore_avvio(wchar_t *out){ static wchar_t per[LP],ris[LP]; if(wcscmp(per,G.gioco)||!ris[0]){ static Cerca c; pulisci(G.gioco,c.dir); c.out=ris; ris[0]=0; if(!cerca_steam(prendi_uguale,&c)&&!cerca_ubisoft(prendi_uguale,&c)&&!cerca_epic(prendi_uguale,&c)){ if(wcsstr(c.dir,L"\\steamapps\\common\\")) wcscpy(ris,VIASTEAM); else unisci(ris,G.gioco,L"ACS.exe"); } wcscpy(per,G.gioco); } wcscpy_s(out,LP,ris); }
void motore_ritrova(void){ if(!motore_valido()) trova_gioco(); }
int motore_valido(void){ wchar_t p[LP]; if(!G.gioco[0]) return 0; unisci(p,G.gioco,L"DataPC.forge"); return esiste(p); }
int motore_apri(const wchar_t *base,const wchar_t *gioco){ wchar_t p[LP]; wcscpy_s(G.base,LP,base); unisci(dirM,base,L"mods"); unisci(dirO,base,L"originali"); CreateDirectoryW(dirM,0); CreateDirectoryW(dirO,0);
  unisci(p,base,L"config.json"); J *j=jleggi(p); if(!j&&esiste(p)) return err(L"config.json is damaged.");
  J *a=jk(j,L"ordine"); if(a) for(J *c=a->c;c;c=c->next) if(c->s) agg(&ordine,c->s); a=jk(j,L"attive"); if(a) for(J *c=a->c;c;c=c->next) if(c->s) agg(&attive,c->s);
  a=jk(j,L"sha_mod"); if(a) for(J *c=a->c;c;c=c->next){ noti=xgrow(noti,(nN+1)*32ull); if(da_esa(c->s,noti[nN])) nN++; } wcscpy_s(cfg_gioco,LP,jks(j,L"gioco",L"")); jlibera(j);
  unisci(p,dirO,L"indice.json"); j=jleggi(p); if(!j&&esiste(p)) return err(L"The backup index (originali\\indice.json) is damaged.");
  if(j) for(J *r=j->c;r;r=r->next) for(J *c=r->c;c;c=c->next){ O=xgrow(O,(nO+1)*sizeof*O); Orig *o=O+nO; if(!rel_ok(r->k)||!da_esa(c->s,o->sha)) continue; wcscpy(o->rel,r->k); o->id=_wcstoui64(c->k,0,10); nO++; } jlibera(j);
  if(gioco) wcscpy_s(G.gioco,LP,gioco); else { wcscpy(G.gioco,cfg_gioco); motore_ritrova(); } carica(); return 1; }
int motore_cartella(const wchar_t *d){ wchar_t v[LP]; wcscpy(v,G.gioco); wcscpy_s(G.gioco,LP,d); if(!motore_valido()){ wcscpy(G.gioco,v); return err(L"Syndicate is not in this folder."); } wcscpy(cfg_gioco,G.gioco); return salva_config(); }

// ---------- stato voluto ----------
typedef struct { wchar_t rel[96]; u64 id; const u8 *sha; int mod,seq; } Want;
typedef struct { wchar_t rel[96]; u64 id; u8 sha[32]; } Camb;
static int cmpk(const wchar_t *a,u64 i,const wchar_t *b,u64 j){ int c=wcscmp(a,b); return c?c:i<j?-1:i>j; }
static int cmpwant(const void *a,const void *b){ const Want *x=a,*y=b; int c=cmpk(x->rel,x->id,y->rel,y->id); return c?c:x->seq-y->seq; }
static Want *voluto(const u8 *on,int *n){ int t=0,k=0; for(int i=0;i<G.n;i++) if(on[i]) t+=G.mod[i].n; Want *w=xalloc(t*sizeof*w); for(int i=0;i<G.n;i++) if(on[i]) for(int j=0;j<G.mod[i].n;j++){ Voce *v=G.mod[i].v+j; wcscpy(w[k].rel,v->rel); w[k].id=v->id; w[k].sha=v->sha; w[k].mod=i; w[k].seq=k; k++; }
  if(t) qsort(w,t,sizeof*w,cmpwant); k=0; for(int i=0;i<t;i++) if(!k||cmpk(w[i].rel,w[i].id,w[k-1].rel,w[k-1].id)) w[k++]=w[i]; *n=k; return w; }
static Want *cercaw(Want *w,int n,const wchar_t *r,u64 id){ int a=0,b=n; while(a<b){ int m=(a+b)/2,c=cmpk(w[m].rel,w[m].id,r,id); if(!c) return w+m; if(c<0) a=m+1; else b=m; } return 0; }
void motore_conflitti(const u8 *on,int k,wchar_t *out,int max){ int n; out[0]=0; if(!on[k]) return; Want *w=voluto(on,&n); u8 *s=xalloc(G.n); for(int i=0;i<G.mod[k].n;i++){ Voce *v=G.mod[k].v+i; Want *x=cercaw(w,n,v->rel,v->id); if(x->mod!=k&&memcmp(x->sha,v->sha,32)) s[x->mod]=1; }
  for(int i=0;i<G.n;i++) if(s[i]){ if(out[0]) wcsncat_s(out,max,L", ",_TRUNCATE); wcsncat_s(out,max,G.mod[i].nome,_TRUNCATE); } free(s); free(w); }
static Camb *strane; static int nS;
static Camb *piano(const u8 *on,int *np){ int nw,nk=0,n=0; Want *w=voluto(on,&nw); struct { const wchar_t *r; u64 id; } *K=xalloc((nw+(size_t)nO)*sizeof*K); Orig *o0=xalloc(nO*sizeof*o0); int no0=nO; memcpy(o0,O,nO*sizeof*O); if(no0) qsort(o0,no0,sizeof*o0,cmpo);
  for(int a=0,b=0;a<nw||b<no0;){ int c=a>=nw?1:b>=no0?-1:cmpk(w[a].rel,w[a].id,o0[b].rel,o0[b].id); if(c<=0){ K[nk].r=w[a].rel; K[nk++].id=w[a].id; } else { K[nk].r=o0[b].rel; K[nk++].id=o0[b].id; } if(c<=0) a++; if(c>=0) b++; }
  Camb *P=xalloc(nk*sizeof*P); nS=0; int ok=1;
  for(int i=0;i<nk&&ok;i++){ const wchar_t *r=K[i].r; u64 id=K[i].id; int ce=c_e_voce(r,id); if(ce<0){ ok=0; break; } if(!ce) continue; const u8 *c=attuale(r,id); if(!c){ ok=0; break; } Orig *o=orig(r,id);
    if(!o){ if(noto(c)){ ok=err(L"The original copy of an entry in %s is missing. Use \"Verify integrity of game files\" in Steam, then try again.",r); break; } if(!copia_orig(r,id)){ ok=0; break; } o=orig(r,id); }
    if(memcmp(c,o->sha,32)&&!noto(c)){ strane=xgrow(strane,(nS+1)*sizeof*strane); wcscpy(strane[nS].rel,r); strane[nS++].id=id; continue; }
    Want *x=cercaw(w,nw,r,id); const u8 *v=x?x->sha:o->sha; if(memcmp(c,v,32)){ wcscpy(P[n].rel,r); P[n].id=id; memcpy(P[n++].sha,v,32); } }
  free(w); free(K); free(o0); if(ok&&nS) ok=errt(E_SCONOSCIUTO,L"The game was updated or changed by another program."); if(!ok){ free(P); return 0; } *np=n; return P; }
int motore_piano(const u8 *on){ int n; Camb *p=piano(on,&n); if(!p) return -1; free(p); return n; }
int motore_accetta(void){ if(gioco_aperto()) return err(L"Close the game and try again."); u8 *on=xalloc(G.n); int n; for(int i=0;i<G.n;i++) on[i]=(u8)G.mod[i].attiva; Camb *p=piano(on,&n); free(on); if(p){ free(p); return 1; } if(g_errtipo!=E_SCONOSCIUTO) return 0; for(int i=0;i<nS;i++) if(!copia_orig(strane[i].rel,strane[i].id)) return 0; return 1; }

// ---------- ricostruzione ----------
static u64 fatto,totale; static int passo(u64 k){ if(g_ferma) return errt(E_ANNULLATO,L"Stopped. Game files were not changed."); fatto+=k; u64 m=totale?fatto*1000/totale:0; g_permille=(LONG)(m>1000?1000:m); return 1; }
typedef struct { HANDLE h; BCRYPT_HASH_HANDLE s; } Usc;
static int emetti(Usc *u,const u8 *b,u64 n){ while(n){ u32 k=n>8*MB?8*MB:(u32)n; if(!scrivi_h(u->h,b,k)) return err(L"Can't write to the game drive (error %lu).",GetLastError()); BCryptHashData(u->s,(PUCHAR)b,k,0); if(!passo(k)) return 0; b+=k; n-=k; } return 1; }
static int riscrivi(const wchar_t *r,Camb *C,int nc,const wchar_t *dst){ Forge *f=forge(r); wchar_t p[LP]; if(!f) return 0; fpath(r,p); int ok=0; HANDLE h=INVALID_HANDLE_VALUE; Usc u={INVALID_HANDLE_VALUE,0}; u8 **B=xalloc(nc*sizeof*B),*H=0,*buf=xalloc(8*MB),h1[32],h2[32]; u64 *L=xalloc(nc*sizeof*L); Ent *E=f->e,*N=0; int nn=0; int *q=xalloc(f->n*sizeof(int));
  for(int i=0;i<nc;i++) if(!(B[i]=blob(C[i].sha,L+i))) goto fine;
  for(int i=0;i<f->n;i++){ q[i]=-1; int a=0,b=nc; while(a<b){ int m=(a+b)/2; if(C[m].id<E[i].id) a=m+1; else b=m; } if(a<nc&&C[a].id==E[i].id) q[i]=a; }
  h=apri(p); u.h=CreateFileW(dst,GENERIC_READ|GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_FLAG_SEQUENTIAL_SCAN,0); if(h==INVALID_HANDLE_VALUE||u.h==INVALID_HANDLE_VALUE){ err(L"Can't write in the game folder (%s).",r); goto fine; }
  BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&u.s,0,0,0,0,0); u64 test=E[0].off,pos=test,scr=0,c=test; H=xalloc(test); if(!leggi_a(h,0,H,test)){ err(L"Read interrupted: %s",r); goto fine; }
  for(int i=0;i<f->n;i++){ u32 z=q[i]>=0?(u32)L[q[i]]:E[i].size; if(E[i].idx+20>test||E[i].nom+4>test||(i&&E[i].off!=E[i-1].off+E[i-1].size)){ err(L"%s has an unexpected layout, so it was not changed.",r); goto fine; } memcpy(H+E[i].idx,&pos,8); memcpy(H+E[i].idx+16,&z,4); memcpy(H+E[i].nom,&z,4); pos+=z; }
  if(!emetti(&u,H,test)) goto fine; scr=test;
  for(int i=0;i<=f->n;i++) if(i==f->n||q[i]>=0){ u64 a=c,b=i==f->n?E[f->n-1].off+E[f->n-1].size:E[i].off; while(a<b){ u64 k=b-a>8*MB?8*MB:b-a; if(!leggi_a(h,a,buf,k)){ err(L"Read interrupted: %s",r); goto fine; } if(!emetti(&u,buf,k)) goto fine; a+=k; scr+=k; } if(i<f->n){ if(!emetti(&u,B[q[i]],L[q[i]])) goto fine; scr+=L[q[i]]; c=E[i].off+E[i].size; } }
  u64 pad=(32768-scr%32768)%32768; memset(buf,0,pad); if(!emetti(&u,buf,pad)) goto fine; scr+=pad; if(!FlushFileBuffers(u.h)){ err(L"Can't write to the game drive."); goto fine; } BCryptFinishHash(u.s,h1,32,0); BCryptDestroyHash(u.s); u.s=0;
  BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&u.s,0,0,0,0,0); for(u64 a=0;a<scr;){ u64 k=scr-a>8*MB?8*MB:scr-a; if(!leggi_a(u.h,a,buf,k)){ err(L"Check failed on %s",r); goto fine; } BCryptHashData(u.s,buf,(ULONG)k,0); a+=k; if(!passo(k)) goto fine; } BCryptFinishHash(u.s,h2,32,0); BCryptDestroyHash(u.s); u.s=0;
  LARGE_INTEGER sz; GetFileSizeEx(u.h,&sz); if(memcmp(h1,h2,32)||(u64)sz.QuadPart!=scr) goto male; CloseHandle(u.h); u.h=INVALID_HANDLE_VALUE;
  if(!voci_forge(dst,&N,&nn)) goto fine; if(nn!=f->n) goto male; CloseHandle(h); h=apri(dst);
  for(int i=0;i<nn;i++){ if(N[i].id!=E[i].id) goto male; if(q[i]>=0){ u8 *b=xalloc(N[i].size); int g=leggi_a(h,N[i].off,b,N[i].size); sha(b,N[i].size,h2); free(b); if(!g||memcmp(h2,C[q[i]].sha,32)) goto male; } }
  ok=1; goto fine;
male: err(L"Check failed on %s",r);
fine: if(u.s) BCryptDestroyHash(u.s); if(h!=INVALID_HANDLE_VALUE) CloseHandle(h); if(u.h!=INVALID_HANDLE_VALUE) CloseHandle(u.h); for(int i=0;i<nc;i++) free(B[i]); free(B); free(L); free(H); free(buf); free(N); free(q); return ok; }
int motore_applica(const u8 *on){ wchar_t p[LP],t[LP]; int n,nf=0,fatti=0,ok=1; u64 tot=0; g_permille=0; if(!motore_valido()) return err(L"Game folder not found.")-1; if(gioco_aperto()) return err(L"The game is running. Close it and try again.")-1;
  Camb *P=piano(on,&n); if(!P) return -1; int *in0=xalloc((n+1)*sizeof(int));
  for(int i=0;i<n&&ok;i++){ if(!i||wcscmp(P[i].rel,P[i-1].rel)){ in0[nf++]=i; tot+=forge(P[i].rel)->sz; } u64 k; u8 *b=blob(P[i].sha,&k); if(!b) ok=0; else { tot+=k; free(b);} } in0[nf]=n;
  if(ok&&n){ ULARGE_INTEGER lib; if(GetDiskFreeSpaceExW(G.gioco,&lib,0,0)&&lib.QuadPart<tot+2048ull*MB) ok=err(L"Not enough free space on the game drive. You need about %llu GB.",tot/(1024ull*MB)+3); }
  fatto=0; totale=2*tot;
  for(int i=0;i<nf&&ok;i++){ fpath(P[in0[i]].rel,p); _snwprintf_s(t,LP,_TRUNCATE,L"%s.modtmp",p); fatti++; ok=riscrivi(P[in0[i]].rel,P+in0[i],in0[i+1]-in0[i],t); }
  if(ok&&nf&&gioco_aperto()) ok=err(L"The game was opened, so nothing was changed.");
  int sc=0; if(ok) for(int i=0;i<nf&&ok;i++){ fpath(P[in0[i]].rel,p); _snwprintf_s(t,LP,_TRUNCATE,L"%s.modtmp",p); if(!MoveFileExW(t,p,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) ok=err(sc?L"Only part of the files was updated: %s is in use. Close other programs and press Apply again.":L"%s is in use, so nothing was changed. Close other programs and try again.",P[in0[i]].rel); else sc++; }
  for(int i=0;i<fatti;i++){ fpath(P[in0[i]].rel,p); _snwprintf_s(t,LP,_TRUNCATE,L"%s.modtmp",p); DeleteFileW(t); }
  free(P); free(in0); if(!ok) return -1; for(int i=0;i<G.n;i++) G.mod[i].attiva=on[i]; return salva_config()?nf:-1; }

// ---------- aggiungere, togliere, spostare ----------
typedef struct { wchar_t rel[96]; u64 id; wchar_t nome[160]; u8 *b; u64 n; } Nv;
typedef struct { Nv *v; int n; } LN;
static void metti(LN *l,const wchar_t *r,u64 id,const wchar_t *nome,const u8 *b,u64 n){ Nv *v=0; for(int i=0;i<l->n;i++) if(l->v[i].id==id&&!wcscmp(l->v[i].rel,r)) v=l->v+i; if(!v){ l->v=xgrow(l->v,(l->n+1)*sizeof*l->v); v=l->v+l->n++; } else free(v->b); wcscpy(v->rel,r); v->id=id; wcsncpy_s(v->nome,160,nome,_TRUNCATE); v->b=xalloc(n); memcpy(v->b,b,n); v->n=n; }
static void liberaln(LN *l){ for(int i=0;i<l->n;i++) free(l->v[i].b); free(l->v); }
static int nuova(const wchar_t *nome,LN *l,const wchar_t *vers,const wchar_t *aut,const wchar_t *descr,wchar_t *cart){ wchar_t d[80]={0},q[LP],p[LP],x[65]; int k=0,n=2; for(const wchar_t *s=nome;*s&&k<60;s++) if(iswalnum(*s)||*s=='_'||*s=='-'||(*s==' '&&k)) d[k++]=*s; while(k&&d[k-1]==' ') d[--k]=0; if(!k) wcscpy(d,L"mod");
  wcscpy(cart,d); for(;;){ unisci(q,dirM,cart); if(!esiste(q)) break; swprintf(cart,128,L"%s %d",d,n++); } unisci(p,q,L"file"); if(!CreateDirectoryW(q,0)||!CreateDirectoryW(p,0)) return err(L"Can't create the mod folder.");
  T t={0}; put(&t,L"{\n \"formato\": 1,\n \"nome\": "); puts_(&t,nome); put(&t,L",\n \"versione\": "); puts_(&t,vers); put(&t,L",\n \"autore\": "); puts_(&t,aut); put(&t,L",\n \"descrizione\": "); puts_(&t,descr); put(&t,L",\n \"voci\": [");
  for(int i=0;i<l->n;i++){ u8 h[32]; Nv *v=l->v+i; sha(v->b,v->n,h); fmod_(cart,h,p); if(!esiste(p)&&!scrivi_file(p,v->b,v->n)){ free(t.b); rimuovi_albero(q); return 0; } put(&t,i?L",\n  {\"forge\": ":L"\n  {\"forge\": "); puts_(&t,v->rel); swprintf(x,65,L", \"id\": %llu, \"nome\": ",v->id); put(&t,x); puts_(&t,v->nome); esa(h,x); put(&t,L", \"sha\": "); puts_(&t,x); put(&t,L"}"); }
  put(&t,L"\n ]\n}\n"); unisci(p,q,L"mod.json"); if(!jsalva(p,&t)){ rimuovi_albero(q); return 0; } ricorda(); carica(); return salva_config(); }
static int pronta(const wchar_t *j,wchar_t *cart){ wchar_t d[LP],p[LP]; wcscpy(d,j); *wcsrchr(d,L'\\')=0; J *m=jleggi(j),*f=jk(m,L"formato"),*V=jk(m,L"voci"); LN l={0}; int ok=1; if(!m||!f||f->n!=1||!V||V->t!='a'||!jks(m,L"nome",0)) ok=err(L"Unsupported mod format.");
  if(ok) for(J *c=V->c;c&&ok;c=c->next){ u8 h[32],h2[32]; u64 n; J *id=jk(c,L"id"); const wchar_t *s=jks(c,L"sha",0),*r=jks(c,L"forge",0); if(!id||id->t!='n'||!da_esa(s,h)||!rel_ok(r)){ ok=err(L"Invalid mod.json."); break; } _snwprintf_s(p,LP,_TRUNCATE,L"%s\\file\\%s.bin",d,s); u8 *b=leggi_file(p,&n); if(b) sha(b,n,h2); if(!b||memcmp(h,h2,32)||!controlla(b,n,0)){ free(b); ok=err(L"The mod file is damaged."); break; } metti(&l,r,id->n,jks(c,L"nome",L""),b,n); free(b); }
  if(ok&&!l.n) ok=err(L"Invalid mod.json."); if(ok) ok=nuova(jks(m,L"nome",L""),&l,jks(m,L"versione",L""),jks(m,L"autore",L""),jks(m,L"descrizione",L""),cart); if(ok){ wchar_t q[LP]; unisci(p,d,L"anteprima.png"); _snwprintf_s(q,LP,_TRUNCATE,L"%s\\%s\\anteprima.png",dirM,cart); if(esiste(p)) CopyFileW(p,q,0); } liberaln(&l); jlibera(m); return ok; }
static void forges(Lista *l){ Lista t={0}; size_t k=wcslen(G.gioco)+1; cammina(G.gioco,&t); for(int i=0;i<t.n;i++) if(wcslen(t.p[i])>k&&rel_ok(t.p[i]+k)) agg(l,t.p[i]+k); svuota(&t); }
static void segna(wchar_t *nomi,int max,const wchar_t *cart){ for(int i=0;i<G.n;i++) if(!wcscmp(G.mod[i].cart,cart)){ if(nomi[0]) wcsncat_s(nomi,max,L", ",_TRUNCATE); wcsncat_s(nomi,max,G.mod[i].nome,_TRUNCATE); } }
static int da_lista(Lista *F,const wchar_t *nome,wchar_t *nomi,int max){ wchar_t cart[128]; int pr=0; for(int i=0;i<F->n;i++) if(!_wcsicmp(base_di(F->p[i]),L"mod.json")){ pr++; if(!pronta(F->p[i],cart)) return 0; segna(nomi,max,cart); } if(pr) return 1;
  LN l={0}; Lista R={0}; int ok=1; wchar_t nm[160]; forges(&R);
  for(int i=0;i<F->n&&ok;i++){ const wchar_t *p=F->p[i]; if(finisce(p,L".forge")){ int k=-1; for(int j=0;j<R.n;j++) if(!_wcsicmp(base_di(R.p[j]),base_di(p))) k=j; if(k<0) continue; const wchar_t *r=R.p[k]; Ent *E; int n; Forge *g=forge(r); if(!g||!voci_forge(p,&E,&n)){ ok=0; break; } wchar_t q[LP]; fpath(r,q); HANDLE a=apri(p),b=apri(q); ok=a!=INVALID_HANDLE_VALUE&&b!=INVALID_HANDLE_VALUE; if(!ok) err(L"Can't read %s",p);
        for(int x=0;x<n&&ok;x++){ int y=trova(g,E[x].id); if(y<0) continue; u8 *z=xalloc(E[x].size),h[32]; int ug=0; if(!leggi_a(a,E[x].off,z,E[x].size)) ok=err(L"Can't read %s",p); else { Orig *o=orig(r,E[x].id); if(o){ sha(z,E[x].size,h); ug=!memcmp(h,o->sha,32); } else if(g->e[y].size==E[x].size){ u8 *w=xalloc(E[x].size); if(!leggi_a(b,g->e[y].off,w,E[x].size)) ok=err(L"Can't read %s",r); ug=!memcmp(w,z,E[x].size); free(w); }
            if(ok&&!ug){ MultiByteToWideChar(1252,0,E[x].nome,-1,nm,160); if(!controlla(z,E[x].size,0)) ok=err(L"Invalid entry in the .forge: %s",nm); else metti(&l,r,E[x].id,nm,z,E[x].size); } } free(z); }
        if(a!=INVALID_HANDLE_VALUE) CloseHandle(a); if(b!=INVALID_HANDLE_VALUE) CloseHandle(b); free(E); }
    else { u8 m[8]; HANDLE a=apri(p); int si=a!=INVALID_HANDLE_VALUE&&leggi_a(a,0,m,8)&&!memcmp(m,MAGIC,8); if(a!=INVALID_HANDLE_VALUE) CloseHandle(a); if(!si) continue; u64 n,id; u8 *b=leggi_file(p,&n); if(!b||!controlla(b,n,&id)){ free(b); ok=err(L"Invalid .data file: %s",base_di(p)); break; }
        for(int j=0;j<R.n&&ok;j++){ Forge *g=forge(R.p[j]); if(!g){ ok=0; break; } int y=trova(g,id); if(y>=0){ MultiByteToWideChar(1252,0,g->e[y].nome,-1,nm,160); metti(&l,R.p[j],id,nm,b,n); } } free(b); } }
  if(ok&&!l.n) ok=err(L"No changes for Syndicate found. Use .data or .forge files, or a mod exported from here."); if(ok) ok=nuova(nome,&l,L"1.0",L"",L"Imported mod",cart); if(ok) segna(nomi,max,cart); liberaln(&l); svuota(&R); return ok; }
static void senza_est(const wchar_t *p,wchar_t *o){ wcsncpy_s(o,260,base_di(p),_TRUNCATE); wchar_t *e=wcsrchr(o,L'.'); if(e&&e!=o) *e=0; }
static int archivio(const wchar_t *f,const wchar_t *t){ wchar_t exe[LP],a[3*LP]; GetSystemDirectoryW(exe,LP); wcscat_s(exe,LP,L"\\tar.exe"); _snwprintf_s(a,3*LP,_TRUNCATE,L"-xf \"%s\" -C \"%s\"",f,t); if(esiste(exe)&&esegui(exe,a)) return 1;
  static const wchar_t *Z[]={L"C:\\Program Files\\7-Zip\\7z.exe",L"C:\\Program Files (x86)\\7-Zip\\7z.exe"}; _snwprintf_s(a,3*LP,_TRUNCATE,L"x -y \"-o%s\" -- \"%s\"",t,f); for(int i=0;i<2;i++) if(esiste(Z[i])&&esegui(Z[i],a)) return 1; return err(L"This archive can't be read."); }
int motore_importa(wchar_t **f,int n,wchar_t *nomi,int max){ Lista D={0}; wchar_t nome[260]; int ok=1; nomi[0]=0; if(!motore_valido()) return err(L"Choose the game folder first.");
  for(int i=0;i<n;i++) if(finisce(f[i],L".data")) agg(&D,f[i]);
  for(int i=0;i<n&&ok;i++){ if(finisce(f[i],L".data")) continue; Lista F={0}; wchar_t t[LP]={0}; senza_est(f[i],nome);
    if(cartella(f[i])) cammina(f[i],&F); else if(finisce(f[i],L".zip")||finisce(f[i],L".7z")||finisce(f[i],L".rar")){ _snwprintf_s(t,LP,_TRUNCATE,L"%s\\importa_%lu_%d",G.base,GetTickCount(),i); if(!CreateDirectoryW(t,0)) ok=err(L"Can't write in the program folder."); else if((ok=archivio(f[i],t))!=0) cammina(t,&F); } else agg(&F,f[i]);
    if(ok) ok=da_lista(&F,nome,nomi,max); svuota(&F); if(t[0]) rimuovi_albero(t); }
  if(ok&&D.n){ if(D.n==1) senza_est(D.p[0],nome); else { wchar_t q[LP]; wcscpy_s(q,LP,D.p[0]); wchar_t *b=wcsrchr(q,L'\\'); if(b) *b=0; wcsncpy_s(nome,260,base_di(q),_TRUNCATE); } ok=da_lista(&D,nome,nomi,max); } svuota(&D); return ok; }
int motore_esporta(int k,const wchar_t *dst){ wchar_t exe[LP],a[3*LP]; GetSystemDirectoryW(exe,LP); wcscat_s(exe,LP,L"\\tar.exe"); _snwprintf_s(a,3*LP,_TRUNCATE,L"-a -cf \"%s\" -C \"%s\" \"./%s\"",dst,dirM,G.mod[k].cart); return esegui(exe,a)?1:err(L"The mod could not be exported."); }
int motore_elimina(int k){ wchar_t p[LP]; if(G.mod[k].attiva) return err(L"Turn the mod off and press Apply first."); unisci(p,dirM,G.mod[k].cart); ricorda(); int ok=rimuovi_albero(p); carica(); salva_config(); return ok?1:err(L"Some files of this mod could not be deleted."); }
int motore_sposta(int k,int passo_){ int j=k+(passo_>0?1:-1); if(j<0||j>=G.n) return 1; Mod t=G.mod[k]; G.mod[k]=G.mod[j]; G.mod[j]=t; return salva_config(); }
