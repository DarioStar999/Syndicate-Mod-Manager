// Motore del Mod Manager: legge i .forge, decide cosa cambiare e li ricostruisce in un file temporaneo verificato.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64;
#define LP 1024
typedef struct { wchar_t rel[96]; u64 id; u8 sha[32]; wchar_t nome[160]; } Voce;
typedef struct { wchar_t cart[128]; wchar_t *nome,*descr,*vers,*autore; Voce *v; int n; int attiva; } Mod;
enum { E_NO, E_GENERICO, E_ANNULLATO, E_SCONOSCIUTO };
typedef struct { wchar_t base[LP], gioco[LP]; Mod *mod; int n; } Motore;   // mod[] e' in ordine di priorita'
extern Motore G;
extern int g_errtipo; extern wchar_t g_err[1024];
extern volatile LONG g_ferma, g_permille;
void *xalloc(size_t n);
wchar_t *xdup(const wchar_t *s);
int  motore_apri(const wchar_t *base, const wchar_t *gioco);
int  motore_valido(void);
int  gioco_aperto(void);                       // 1 si', 0 no
int  salva_config(void);
int  motore_piano(const u8 *on);               // numero di voci da cambiare, -1 errore
void motore_conflitti(const u8 *on, int k, wchar_t *out, int max);
int  motore_applica(const u8 *on);             // numero di forge cambiati, -1 errore
int  motore_accetta(void);
int  motore_sposta(int k, int passo);
int  motore_elimina(int k);
int  motore_esporta(int k, const wchar_t *dst);
int  motore_importa(wchar_t **f, int n, wchar_t *nomi, int max);
int  motore_cartella(const wchar_t *d);
void motore_avvio(wchar_t *out);                // indirizzo del launcher o percorso di ACS.exe
void motore_ritrova(void);
int  scrivi_file(const wchar_t *p,const void *b,u64 n);
void sha(const void *b,u64 n,u8 o[32]);
int  da_esa(const wchar_t *t,u8 o[32]);
int  rimuovi_albero(const wchar_t *d);
int  motore_rilascio(const char *b,int n,const wchar_t *nome,wchar_t ver[32],wchar_t url[600],wchar_t dig[80]);
int  esiste(const wchar_t *p);
