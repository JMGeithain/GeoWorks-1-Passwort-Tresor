/***********************************************************************
 *
 *  PROJEKT:   Passwort-Tresor fuer GeoWorks 1.*
 *  DATEI:     geos.h  -  Typen, Farben und Funktionen aus geruest.nasm
 *
 ***********************************************************************/

typedef unsigned char   byte;
typedef signed char     sbyte;
typedef unsigned int    word;
typedef int             sword;
typedef unsigned long   dword;
typedef long            sdword;
typedef unsigned char   Boolean;
#define TRUE    1
#define FALSE   0
#define NULL    0

#define MK_FP(s, o)     ((s):>((void __based(void) *)(o)))

/* Die 16 Standardfarben von GEOS */
#define C_BLACK         0
#define C_BLUE          1
#define C_GREEN         2
#define C_CYAN          3
#define C_RED           4
#define C_VIOLET        5
#define C_BROWN         6
#define C_LIGHT_GRAY    7
#define C_DARK_GRAY     8
#define C_LIGHT_BLUE    9
#define C_LIGHT_GREEN   10
#define C_LIGHT_CYAN    11
#define C_LIGHT_RED     12
#define C_LIGHT_VIOLET  13
#define C_YELLOW        14
#define C_WHITE         15

/* ---------- Zeichnen (geruest.nasm). Gezeichnet wird in das Fenster, das
 * geruest.nasm vor GameDraw oder GamePaint geoeffnet hat. ---------- */
void __cdecl KAreaColor(word col);
void __cdecl KTextColor(word col);
/* Rechteck; r und b gehoeren mit dazu */
void __cdecl KFillRect(sword l, sword t, sword r, sword b);
void __cdecl KSetFont(word points);             /* Berkeley */
void __cdecl KDrawText(sword x, sword y, const char *s, word len);
/* Bitmap am Anfang des Segments seg zeichnen */
void __cdecl KDrawBitmap(sword x, sword y, word seg);
/* n Bytes: aus je zwei Punkten (ein Byte je Punkt) wird ein Byte; das
 * Ergebnis beginnt an derselben Stelle. n = Bytes danach */
void __cdecl PackNibbles(byte __far *p, word n);

/* ---------- Speicher: Bloecke, die GEOS verschieben, aber nicht auslagern
 * darf. KLock liefert das Segment; zwischen KUnlock und KLock kann es sich
 * aendern. ---------- */
word __cdecl KAlloc(word bytes);                /* Handle, 0 = keiner frei */
void __cdecl KFree(word handle);
word __cdecl KLock(word handle);
void __cdecl KUnlock(word handle);

/* ---------- Dateien im Ordner GEOWORKS\dir ---------- */
word __cdecl KOpen(const char *dir, const char *name, word create); /* 0 = Fehler */
word __cdecl KRead(word fh, void *buf, word n);         /* gelesene Bytes */
word __cdecl KWrite(word fh, const void *buf, word n);  /* 1 = alles da */
word __cdecl KClose(word fh);                           /* 1 = geklappt */
dword __cdecl KSize(word fh);                           /* Laenge */
void __cdecl KDelete(const char *dir, const char *name);
/* Naechste Datei DOCUMENT\*.TRS suchen; ihr Name steht danach in dirEntry ab
 * DIR_NAME. next = 0: von vorn. RUECKGABE: 0 = keine mehr */
word __cdecl KFind(word next);
extern char dirEntry[];
#define DIR_NAME    0x1e

/* ---------- Zwischenablage ---------- */
void __cdecl KCopyText(const char *s, word len);
/* RUECKGABE: Anzahl Zeichen in buf, hoechstens max; 0 = dort ist kein Text */
word __cdecl KPasteText(char *buf, word max);

/* ---------- Sonstiges ---------- */
void __cdecl KMaximize(void);                   /* Fenster so gross es geht */
dword __cdecl KTicks(void);                     /* GEOS-Uhr, 60 je Sekunde */
word __cdecl KPit(void);                        /* Zeitgeberbaustein, 1,19 MHz */
void __cdecl KToday(word *d);                   /* Jahr, Monat, Tag, Uhrzeit */

/* Breiten der Schrift Berkeley ab ' ' (berkwidth.inc) */
extern const byte bw10[], bw12[], bw14[], bw18[];

/* ---------- Ersatz fuer die C-Bibliothek ---------- */

/* n Bytes auf v setzen */
extern void FillFar(byte __far *d, byte v, word n);
#pragma aux FillFar =           \
    "mov ah,al"                 \
    "shr cx,1"                  \
    "rep stosw"                 \
    "adc cx,cx"                 \
    "rep stosb"                 \
    parm [es di] [al] [cx]      \
    modify exact [ax cx di];

/* n Bytes kopieren, vorwaerts */
extern void CopyFar(byte __far *d, const byte __far *s, word n);
#pragma aux CopyFar =           \
    "push ds"                   \
    "mov ds,dx"                 \
    "shr cx,1"                  \
    "rep movsw"                 \
    "adc cx,cx"                 \
    "rep movsb"                 \
    "pop ds"                    \
    parm [es di] [dx si] [cx]   \
    modify exact [cx si di];

static void
memset(void *d, byte v, word n)
{
    byte *p = d;
    while (n--) *p++ = v;
}

/* Von vorn nach hinten; d darf also vor s liegen und es ueberlappen */
extern void memcpy(void *d, const void *s, word n);
#pragma aux memcpy =            \
    "push ds"                   \
    "pop es"                    \
    "shr cx,1"                  \
    "rep movsw"                 \
    "adc cx,cx"                 \
    "rep movsb"                 \
    parm [di] [si] [cx]         \
    modify exact [cx si di es];

static word
strlen(const char *s)
{
    word n = 0;
    while (s[n]) n++;
    return n;
}

static void
strcpy(char *d, const char *s)
{
    while ((*d++ = *s++) != 0) ;
}

static void
strcat(char *d, const char *s)
{
    strcpy(d + strlen(d), s);
}

static Boolean
SameStr(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}
