// Grafica comune a programma e installer. Disegno: Tavola, "Mod Manager Syndicate", pagina "Evie".
#pragma once
#pragma warning(disable:4505)
#ifndef COBJMACROS
#define COBJMACROS
#endif
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>
#include <objbase.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <stdio.h>
#include <math.h>
#define NOTTE    RGB(11,12,16)
#define ARGENTO  RGB(236,237,239)
#define NEBBIA   RGB(162,165,172)
#define CUCITURA RGB(42,44,51)
#define FERRO    RGB(74,77,85)
#define CREMISI  RGB(165,22,31)
#define ACCESO   RGB(192,28,38)
#define ROSSO    RGB(224,68,75)
#define MENUBG   RGB(20,22,27)
#define LARGO 960
#define ALTO  640
enum { C_CHIUDI=1000, C_RIDUCI=2000, C_OPZ=3000, C_LEVA=4000, C_UNO=5000, C_DUE=6000, C_AGG=7000, C_MENU=8000, C_NUOVA=9000 };
static IWICImagingFactory *wic; static double K=1; static HFONT fTit,fNome,fTesto,fAz; static HBITMAP evie;
static int px(double v){ return (int)floor(v*K+.5); }
static HBITMAP bitmap(int w,int h,void **bits){ BITMAPINFO b={0}; b.bmiHeader.biSize=sizeof b.bmiHeader; b.bmiHeader.biWidth=w; b.bmiHeader.biHeight=-h; b.bmiHeader.biPlanes=1; b.bmiHeader.biBitCount=32; return CreateDIBSection(0,&b,DIB_RGB_COLORS,bits,0,0); }
static HBITMAP carica_img(const wchar_t *file,void *mem,DWORD nm,int w,int h){ IWICBitmapDecoder *d=0; IWICBitmapFrameDecode *f=0; IWICStream *s=0; IWICBitmapClipper *c=0; IWICBitmapScaler *z=0; IWICFormatConverter *v=0; HBITMAP o=0; void *bits; UINT a,b;
  if(file) IWICImagingFactory_CreateDecoderFromFilename(wic,file,0,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d); else if(SUCCEEDED(IWICImagingFactory_CreateStream(wic,&s))&&SUCCEEDED(IWICStream_InitializeFromMemory(s,mem,nm))) IWICImagingFactory_CreateDecoderFromStream(wic,(IStream*)s,0,WICDecodeMetadataCacheOnDemand,&d);
  if(d&&SUCCEEDED(IWICBitmapDecoder_GetFrame(d,0,&f))&&SUCCEEDED(IWICBitmapFrameDecode_GetSize(f,&a,&b))&&a&&b){ WICRect r={0,0,(INT)a,(INT)b}; if((u64)a*h>(u64)b*w){ r.Width=max(1,(INT)((u64)b*w/h)); r.X=((INT)a-r.Width)/2; } else { r.Height=max(1,(INT)((u64)a*h/w)); r.Y=((INT)b-r.Height)/2; }
    if(SUCCEEDED(IWICImagingFactory_CreateFormatConverter(wic,&v))&&SUCCEEDED(IWICFormatConverter_Initialize(v,(IWICBitmapSource*)f,&GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,0,0,WICBitmapPaletteTypeCustom))&&SUCCEEDED(IWICImagingFactory_CreateBitmapClipper(wic,&c))&&SUCCEEDED(IWICBitmapClipper_Initialize(c,(IWICBitmapSource*)v,&r))
      &&SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(wic,&z))&&SUCCEEDED(IWICBitmapScaler_Initialize(z,(IWICBitmapSource*)c,w,h,WICBitmapInterpolationModeFant))&&(o=bitmap(w,h,&bits))!=0&&FAILED(IWICBitmapScaler_CopyPixels(z,0,w*4,w*h*4,bits))){ DeleteObject(o); o=0; } }
  if(z) IWICBitmapScaler_Release(z); if(c) IWICBitmapClipper_Release(c); if(v) IWICFormatConverter_Release(v); if(f) IWICBitmapFrameDecode_Release(f); if(d) IWICBitmapDecoder_Release(d); if(s) IWICStream_Release(s); return o; }
static HFONT font(const wchar_t *f,int alt,int peso){ return CreateFontW(-px(alt),0,0,0,peso,0,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,0,ANTIALIASED_QUALITY,0,f); }
static void caratteri(void){ HFONT *F[]={&fTit,&fNome,&fTesto,&fAz}; for(int i=0;i<4;i++) if(*F[i]) DeleteObject(*F[i]); const wchar_t *c=L"Bahnschrift SemiBold SemiConden"; fTit=font(c,38,600); fNome=font(c,21,600); fAz=font(c,18,600); fTesto=font(L"Bahnschrift SemiCondensed",15,400);
  if(evie) DeleteObject(evie); HRSRC h=FindResourceW(0,MAKEINTRESOURCEW(10),RT_RCDATA); evie=carica_img(0,LockResource(LoadResource(0,h)),SizeofResource(0,h),px(440),px(620)); }
typedef struct { RECT r; int id, attivo; } Ctl;
static Ctl *ctl; static int nC, mC, sopra, premuto, fuoco, tastiera; static u32 *pix; static int pw, ph;
static RECT R(double x,double y,double w,double h){ RECT r={px(x),px(y),px(x+w),px(y+h)}; return r; }
static void campo(HDC d,RECT r,COLORREF c){ SetDCBrushColor(d,c); FillRect(d,&r,GetStockObject(DC_BRUSH)); }
static void bordo(HDC d,RECT r,COLORREF c,int s){ RECT a=r; a.bottom=a.top+s; campo(d,a,c); a=r; a.top=a.bottom-s; campo(d,a,c); a=r; a.right=a.left+s; campo(d,a,c); a=r; a.left=a.right-s; campo(d,a,c); }
static void testo(HDC d,HFONT f,COLORREF c,RECT r,const wchar_t *t,UINT m){ SelectObject(d,f); SetTextColor(d,c); DrawTextW(d,t,-1,&r,m|DT_NOPREFIX); }
static int misura(HDC d,HFONT f,const wchar_t *t){ RECT r={0}; SelectObject(d,f); DrawTextW(d,t,-1,&r,DT_CALCRECT|DT_SINGLELINE|DT_NOPREFIX); return r.right; }
static void velo(HDC d,RECT r,COLORREF c,int a){ void *b; HBITMAP m=bitmap(1,1,&b); HDC x=CreateCompatibleDC(d); HGDIOBJ o=SelectObject(x,m); *(u32*)b=GetRValue(c)<<16|GetGValue(c)<<8|GetBValue(c); BLENDFUNCTION f={AC_SRC_OVER,0,(BYTE)a,0}; AlphaBlend(d,r.left,r.top,r.right-r.left,r.bottom-r.top,x,0,0,1,1,f); SelectObject(x,o); DeleteDC(x); DeleteObject(m); }
static void figura(HDC d,HBITMAP m,int x,int y,int w,int h){ if(!m) return; HDC s=CreateCompatibleDC(d); HGDIOBJ o=SelectObject(s,m); BLENDFUNCTION f={AC_SRC_OVER,0,255,AC_SRC_ALPHA}; AlphaBlend(d,x,y,w,h,s,0,0,w,h,f); SelectObject(s,o); DeleteDC(s); }
static void linea(double x0,double y0,double x1,double y1,double sp,COLORREF c){ GdiFlush(); double dx=x1-x0,dy=y1-y0,l=dx*dx+dy*dy; for(int y=max(0,(int)(min(y0,y1)-3));y<min(ph,max(y0,y1)+3);y++) for(int x=max(0,(int)(min(x0,x1)-3));x<min(pw,max(x0,x1)+3);x++){ double t=((x+.5-x0)*dx+(y+.5-y0)*dy)/l; t=t<0?0:t>1?1:t; double a=sp/2+.5-hypot(x+.5-x0-t*dx,y+.5-y0-t*dy); if(a<=0) continue; if(a>1)a=1; u32 *q=pix+y*pw+x; int r=*q>>16&255,g=*q>>8&255,b=*q&255; r+=(int)((GetRValue(c)-r)*a); g+=(int)((GetGValue(c)-g)*a); b+=(int)((GetBValue(c)-b)*a); *q=r<<16|g<<8|b; } }
static int agg_ctl(RECT r,int id,int attivo){ if(nC==mC){ mC=mC*2+32; ctl=realloc(ctl,mC*sizeof*ctl); if(!ctl) ExitProcess(3); } ctl[nC].r=r; ctl[nC].id=id; ctl[nC++].attivo=attivo; return attivo&&sopra==id&&(!premuto||premuto==id); }
static void anello(HDC d,RECT r,int id){ if(tastiera&&fuoco==id){ InflateRect(&r,px(3),px(3)); bordo(d,r,ARGENTO,max(1,px(2))); } }
static double pulsante(HDC d,double x,const wchar_t *t,int pieno,int id,int attivo){ double w=misura(d,fAz,t)/K+(pieno?56:42); RECT r=R(x,554,w,46); int s=agg_ctl(r,id,attivo); campo(d,r,pieno?(s?ACCESO:CREMISI):NOTTE); if(!pieno) bordo(d,r,s?ARGENTO:FERRO,max(1,px(1))); testo(d,fAz,ARGENTO,r,t,DT_CENTER|DT_VCENTER|DT_SINGLELINE); if(!attivo) velo(d,r,NOTTE,140); anello(d,r,id); return x+w+12; }
static void fondo(HDC d,const wchar_t *t2){ RECT t={0,0,pw,ph}; campo(d,t,NOTTE); SetBkMode(d,TRANSPARENT); figura(d,evie,pw-px(440),ph-px(620),px(440),px(620));
  // comandi della finestra
  RECT r=R(36,18,36,36); int s=agg_ctl(r,C_CHIUDI,1); if(s) campo(d,r,CREMISI); double a=48.8*K,b=30.8*K,l=10.4*K,sp=max(1.3,1.6*K); COLORREF c=s?ARGENTO:NEBBIA; linea(a,b,a+l,b+l,sp,c); linea(a+l,b,a,b+l,sp,c); anello(d,r,C_CHIUDI);
  r=R(72,18,36,36); s=agg_ctl(r,C_RIDUCI,1); if(s) campo(d,r,CUCITURA); campo(d,(RECT){px(84),px(36)-max(1,px(1)),px(96),px(36)-max(1,px(1))+max(2,px(2))},s?ARGENTO:NEBBIA); anello(d,r,C_RIDUCI);
  testo(d,fTit,ARGENTO,R(48,68,500,40),L"SYNDICATE",DT_SINGLELINE|DT_VCENTER); testo(d,fTit,ROSSO,R(48,108,500,40),t2,DT_SINGLELINE|DT_VCENTER); }
static Ctl *sotto(POINT p){ for(int i=nC-1;i>=0;i--) if(PtInRect(&ctl[i].r,p)) return ctl+i; return 0; }
