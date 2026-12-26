// Crea il pacco dell'installer: impacca <uscita> <cartella> [senza-mod]. Formato: "SMP1", n, poi per ogni file: gruppo, lunghezza nome, dimensione, compressa, sha256, nome, dati LZMS.
#include "motore.h"
#include <stdio.h>
#include <compressapi.h>
static FILE *o; static u32 n; static COMPRESSOR_HANDLE C;
static u8 *leggi(const wchar_t *p,u32 *k){ FILE *f=_wfopen(p,L"rb"); if(!f) return 0; _fseeki64(f,0,SEEK_END); *k=(u32)_ftelli64(f); rewind(f); u8 *b=xalloc(*k+1ull); size_t r=fread(b,1,*k,f); fclose(f); return r==*k?b:0; }
static void metti(const wchar_t *base,const wchar_t *rel,u32 g){ wchar_t p[LP]; u32 k; SIZE_T c=0; u8 h[32]; swprintf(p,LP,L"%s\\%s",base,rel); u8 *b=leggi(p,&k); if(!b){ wprintf(L"non leggo %s\n",p); exit(1); } sha(b,k,h); Compress(C,b,k,0,0,&c); u8 *z=xalloc(c); if(!Compress(C,b,k,z,c,&c)){ wprintf(L"compressione %lu\n",GetLastError()); exit(1); }
  u32 t[4]={g,(u32)wcslen(rel),k,(u32)c}; fwrite(t,4,4,o); fwrite(h,1,32,o); fwrite(rel,2,t[1],o); fwrite(z,1,c,o); free(b); free(z); n++; }
static void cartella(const wchar_t *base,const wchar_t *rel,u32 g){ wchar_t q[LP]; WIN32_FIND_DATAW f; swprintf(q,LP,L"%s\\%s\\*",base,rel); HANDLE h=FindFirstFileW(q,&f); if(h==INVALID_HANDLE_VALUE) return; do{ if(f.cFileName[0]=='.') continue; swprintf(q,LP,L"%s\\%s",rel,f.cFileName); if(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) cartella(base,q,g); else metti(base,q,g); }while(FindNextFileW(h,&f)); FindClose(h); }
int wmain(int c,wchar_t **a){ if(c<3||!CreateCompressor(COMPRESS_ALGORITHM_LZMS,0,&C)||!(o=_wfopen(a[1],L"wb"))) return 1; fwrite("SMP1",1,4,o); fwrite(&n,4,1,o); metti(a[2],L"Syndicate Mod Manager.exe",0); metti(a[2],L"README.txt",0); if(c<4){ cartella(a[2],L"mods\\Icone DualSense",1); cartella(a[2],L"mods\\Evie HD",2); } fseek(o,4,SEEK_SET); fwrite(&n,4,1,o); fclose(o); wprintf(L"%u file\n",n); return 0; }
