/***********************************************************************
 *
 *  PROJEKT:   Passwort-Tresor 1.0 fuer GeoWorks 1.*
 *  DATEI:     tresor.c  -  Hauptdatei: Konstanten, Typen, Zustand und
 *                          alles, was geruest.nasm aufruft
 *
 *  Verwahrt Zugangsdaten verschluesselt hinter einem Hauptpasswort.
 *  Entstanden aus dem Passwort-Tresor 1.1 fuer FreeGEOS; die Tresordatei
 *  ist bei beiden gleich aufgebaut.
 *
 *  SPDX-License-Identifier: Apache-2.0
 *  2026-2027 (c) Johannes Moeller, Syhra
 *
 ***********************************************************************/

/* So liest sich das Programm:
 *   tresor.c      diese Datei: Konstanten, Typen, globaler Zustand, ganz
 *                 unten alles, was geruest.nasm aufruft (Game...)
 *   trtexte.h     alle Texte, deutsch und englisch
 *   trkrypto.c    Verschluesselung und Zufall (Rechenkern: sha.inc)
 *   trdatei.c     Eintraege im Speicher, Tresordatei, Sicherung
 *   trbild.c      die Tresortuer
 *   trfenster.c   Bedienelemente: Knoepfe, Textfelder, Listen, Tafeln
 *   trablauf.c    Ablauf: oeffnen, verschliessen, bearbeiten, kopieren
 *   geruest.nasm  die Verbindung zu GEOS: Nachrichten, Kernelaufrufe,
 *                 Info-Dialog; dazu geos.h
 *
 * Ablauf: geruest.nasm schickt sich selbst immer wieder MSG_TICK. Dort
 * erledigt GameStep(), was von selbst passiert (rechnen, Zwischenablage
 * leeren, verschliessen), danach zeichnet GamePaint() nur, was sich
 * geaendert hat. Maus, Tasten und Menues aendern nur den Zustand. sState
 * sagt, was gerade los ist (ST_...). Nur bei ST_OPEN stehen Eintraege und
 * Schluessel im Speicher; LockVault() ueberschreibt beides.
 *
 * Tresordatei DOCUMENT\TRESOR.DAT, wie unter FreeGEOS:
 *   THead      Kennung, Durchgaenge, Salz, Nonce, Laenge   (unverschluesselt)
 *   64 Byte    Startwert fuer den Zufall, Zahl der Eintraege    (ChaCha20)
 *   TEntry     alle Eintraege                                   (ChaCha20)
 *   32 Byte    HMAC-SHA-256 ueber alles davor
 *
 * Warum zeichnet das Programm seine Textfelder selbst? Textobjekte von GEOS
 * duerfen auf die Platte ausgelagert werden, und GeoWorks speichert ihren
 * Inhalt beim Beenden in GEOWORKS\STATE. So stehen Passwoerter nur in
 * Speicher, den GEOS nicht auslagert.
 *
 * Speicher: Code und Daten liegen zusammen in einem Segment (hoechstens
 * 64 KB), der Stapel in einem anderen. Ein Zeiger auf eine lokale Variable
 * wuerde also ins falsche Segment zeigen. Darum ist hier alles "static",
 * wovon eine Adresse gebraucht wird, auch jedes Feld.
 */

#include "geos.h"

/***********************************************************************
 *              Konstanten
 ***********************************************************************/

/* Dateien */
#define DIR_DOC      "DOCUMENT"
#define DIR_STATE    "STATE"
#define FILE_VAULT   "TRESOR.DAT"
#define FILE_OLD     "TRESOR.BAK"           /* Stand vor dem letzten Speichern */
#define FILE_NEW     "TRESOR.NEU"           /* nur waehrend des Speicherns */
#define FILE_SETUP   "TRESOR.SAV"           /* Einstellung, in STATE */

/* Groessen. NICHT aendern: TEntry steht so in der Datei. */
#define TITLE_LEN    32                     /* Feldlaengen mit Nullbyte */
#define USER_LEN     48
#define PASS_LEN     48
#define URL_LEN      56
#define NOTE_LEN     120
#define MAX_ENTRY    200
#define BLOCK_N      25                     /* Eintraege je Speicherblock */
#define NUM_BLOCKS   (MAX_ENTRY / BLOCK_N)

#define MASTER_LEN   64                     /* Hauptpasswort mit Nullbyte */
#define MASTER_MIN   10                     /* so lang muss es sein */

/* Durchgaenge fuer den Schluessel. Wie viele es werden, misst Calibrate()
 * auf dem jeweiligen Rechner: rund KDF_TICKS lang. */
#define KDF_TICKS    120                    /* 2 Sekunden */
#define KDF_MIN      1000
#define KDF_MAX      2000000UL

/* Arten von Eintraegen; zugleich Nummer in StrArten */
#define NUM_KINDS    7
#define KIND_ALL     NUM_KINDS              /* Filter: alle */

/* Zustand (sState); die ersten vier auch Nummer in StrTuer */
#define ST_NONE      0                      /* es gibt noch keinen Tresor */
#define ST_LOCKED    1                      /* verschlossen */
#define ST_GATHER    2                      /* neu: sammelt Zufall */
#define ST_WORK      3                      /* Schluessel wird berechnet */
#define ST_SWING     4                      /* die Tuer schwingt auf */
#define ST_OPEN      5                      /* offen */

#define GATHER_ALL   240                    /* so viele Mausbewegungen */

/* Zeiten in Ticks zu 1/60 Sekunde */
#define TPS          60
#define CLIP_TICKS   (30 * TPS)             /* Zwischenablage leeren */
#define SHOW_TICKS   (30 * TPS)             /* Passwort wieder verdecken */
#define SWING_TICKS  40                     /* Tuer schwingt auf */

/* Passwort erzeugen: Kaestchen */
#define GEN_UPPER    1
#define GEN_DIGIT    2
#define GEN_SPECIAL  4

/* Tasten: was kein Zeichen ist, hat oben 0xff */
#define KEY_BACK     0xff08
#define KEY_TAB      0xff09
#define KEY_ENTER    0xff0d
#define KEY_ESC      0xff1b
#define KEY_UP       0xff90
#define KEY_DOWN     0xff91
#define KEY_RIGHT    0xff92
#define KEY_LEFT     0xff93
#define KEY_HOME     0xff94
#define KEY_END      0xff95
#define KEY_PGUP     0xff96
#define KEY_PGDN     0xff97
#define KEY_INS      0xff98
#define KEY_DEL      0xff9a

/* Bits von again in GameKey */
#define KF_AGAIN     1                      /* Wiederholung */
#define KF_SHIFT     2                      /* Umschalttaste gehalten */
#define KF_CTRL      4                      /* Strg gehalten */

/***********************************************************************
 *              Typen
 ***********************************************************************/

/* ein Eintrag, 320 Bytes */
typedef struct {
    char title[TITLE_LEN];
    char user[USER_LEN];
    char pass[PASS_LEN];
    char url[URL_LEN];
    char note[NOTE_LEN];
    byte kind;                              /* Art, 0 .. NUM_KINDS - 1 */
    byte flags;                             /* frei */
    word year;                              /* Passwort geaendert am */
    byte month, day;
    byte spare[10];
} TEntry;
#define VAULT_SIZE(n)   ((word) (64 + (n) * sizeof(TEntry)))

/* Kopf der Datei, 44 Bytes */
typedef struct {
    char  magic[8];                         /* "PWTRESOR" */
    byte  version;                          /* 1 */
    byte  method;                           /* 1 = PBKDF2, ChaCha20, HMAC */
    dword rounds;                           /* Durchgaenge von PBKDF2 */
    byte  salt[16];
    byte  nonce[12];
    word  size;                             /* Laenge des verschluesselten Teils */
} THead;

typedef struct {
    sword l, t, r, b;                       /* r, b ausschliesslich */
} Rect;

#include "trtexte.h"

/***********************************************************************
 *              Globaler Zustand
 ***********************************************************************/

static byte    sState = ST_NONE;        /* ST_... */

/* Tresor */
static word    sBlocks[NUM_BLOCKS];     /* Handles, siehe trdatei.c */
static byte    sOrder[MAX_ENTRY];       /* Platz des n-ten Eintrags */
static word    sCount;                  /* Zahl der Eintraege */
static THead   sHead;                   /* Kopf der Datei */
static byte    sKey[32];                /* Schluessel aus dem Hauptpasswort */
static Boolean sDirty;                  /* letztes Speichern misslungen */

/* Eingaben fuer das Hauptpasswort, nur kurz belegt */
static char    sPwOld[MASTER_LEN];      /* oeffnen, bisheriges */
static char    sPw[MASTER_LEN];         /* neues */
static char    sPw2[MASTER_LEN];        /* ... noch einmal */

/* Liste */
static byte    sVis[MAX_ENTRY];         /* Nummern der gezeigten Eintraege */
static word    sNumVis;
static word    sSel;                    /* Zeile in sVis */
static byte    sFilter = KIND_ALL;
static char    sFind[TITLE_LEN];        /* Suchfeld */

/* Bearbeiten */
static TEntry  sEdit;
static word    sEditNum;                /* Eintrag, MAX_ENTRY = neuer */
static byte    sGenLen = 16;            /* Passwort erzeugen */
static byte    sGenSets = GEN_UPPER | GEN_DIGIT | GEN_SPECIAL;

/* Zeiten */
static dword   sNow;                    /* KTicks beim letzten GameStep */
static dword   sLast;                   /* letzte Bedienung */
static word    sLockMin = 3;            /* nach so vielen Minuten zu, 0 = nie */
static dword   sShowEnd;                /* so lange ist das Passwort zu sehen */
static Boolean sShow;
static dword   sClipEnd;                /* dann wird die Zwischenablage leer */
static char    sClip[PASS_LEN];         /* das haben wir hineingelegt */
static Boolean sClipUser;               /* Benutzer statt Passwort */
static const char *sNote;               /* Hinweis in der Fusszeile */

static word    sGather;                 /* gesammelte Mausbewegungen */
static sword   sLastX, sLastY;
static Boolean sHidden;                 /* das Fenster ist ein Symbol */
static Boolean sWantMax;                /* Fenster vergroessern */

/* Funktionen, die schon weiter oben gebraucht werden */
static void    Touch(void);
static void    Search(void);
static void    Press(word i);
static void    SelectRow(word row);

#include "trkrypto.c"
#include "trdatei.c"
#include "trbild.c"
#include "trfenster.c"
#include "trablauf.c"

/***********************************************************************
 *              Von hier an: aufgerufen aus geruest.nasm
 ***********************************************************************/

/***********************************************************************
 *              GameInit
 ***********************************************************************
 * ZWECK:       Programmstart: Speicher holen, nach der Tresordatei sehen.
 * RUECKGABE:   0 = zu wenig Speicher; geruest.nasm versucht es beim
 *              naechsten Zeichnen noch einmal
 ***********************************************************************/
word __cdecl
GameInit(void)
{
    static word d[5];

    sCanvas = KAlloc(CANVAS_MAX + BM_HEAD);
    if (!sCanvas) return 0;
    CpuTest();
    /* Grundstock fuer den Zufall. Das allein ist kein brauchbarer, der kommt
     * aus den Mausbewegungen und aus dem Startwert in der Tresordatei. */
    KToday(d);
    PoolMix(d, sizeof(d));
    MixEvent(0, 0);
    LoadSetup();
    sNow = sLast = KTicks();
    sState = VaultExists() ? ST_LOCKED : ST_NONE;
    sFocus = W_FIND;
    return 1;
}

/***********************************************************************
 *              GameStep
 ***********************************************************************
 * ZWECK:       Der Herzschlag: alles, was von selbst passiert.
 * AUFGERUFEN:  MSG_TICK, auch wenn das Fenster ein Symbol ist
 * RUECKGABE:   0 = es hat sich nichts geaendert, Zeichnen ist unnoetig
 ***********************************************************************/
word __cdecl
GameStep(void)
{
    dword now = KTicks();
    word  n = (now - sNow > 30) ? 30 : (word) (now - sNow);

    sNow = now;
    if (sWantMax) {
        sWantMax = FALSE;
        if (!sHidden) KMaximize();
    }
    BarTick(n);
    TextTick(n);
    Timeouts();
    if (sState == ST_WORK) WorkSome();
    if (sState == ST_SWING) SwingStep();
    return sFull || sDirt || (DoorVisible() && DoorMoved());
}

/* RUECKGABE: so viele 1/60 s darf das Programm jetzt schlafen */
word __cdecl
GameSleep(void)
{
    if (sState == ST_WORK || sState == ST_SWING) return 1;
    return sHidden ? 15 : 3;
}

/* Im Fenster zeichnen, was sich geaendert hat; w, h = Groesse des Fensters */
void __cdecl
GamePaint(word w, word h)
{
    if (w != (word) W || h != (word) H) Place(w, h);
    PaintWindow();
}

/* GEOS will das Fenster neu gezeichnet haben */
void __cdecl
GameDraw(word w, word h)
{
    sHidden = FALSE;
    Timeouts();                         /* laengst abgelaufen? Dann gar nicht
                                         * erst zeigen */
    sFull = TRUE;
    GamePaint(w, h);
}

/* Fenster zu oder Symbol. Der Tick laeuft weiter, zeichnet aber nicht. */
void __cdecl
GameHide(void)
{
    sHidden = TRUE;
    sShow = FALSE;
}

/* Programmende: speichern, was noch nicht gespeichert ist, Zwischenablage
 * leeren und alles Geheime ueberschreiben */
void __cdecl
GameExit(void)
{
    if (sState == ST_OPEN && sDirty) SaveVault();
    ClearClip();
    LockVault();
    KdfWipe();
    Wipe(sPool, sizeof(sPool));
}

/* ---------- Maus ---------- */

/* Zeiger bewegt; held = eine Maustaste ist gedrueckt */
void __cdecl
GamePtr(sword x, sword y, word held)
{
    if (x == sLastX && y == sLastY) return;
    sLastX = x;
    sLastY = y;
    Touch();
    MixEvent(x, y);
    if (sState == ST_GATHER) GatherMore(1);
    else DragTo(x, y, held);
}

void __cdecl
GameClick(sword x, sword y)
{
    Touch();
    MixEvent(x, y);
    ClickAt(x, y);
}

void __cdecl
GameRelease(sword x, sword y)
{
    ReleaseAt(x, y);
}

/* ---------- Menues ---------- */

/* cmd = MENU_...; dieselben Nummern stehen in geruest.nasm */
#define MENU_OPEN    0
#define MENU_LOCK    1
#define MENU_MASTER  2
#define MENU_BACKUP  3
#define MENU_RESTORE 4
#define MENU_NEW     5
#define MENU_EDIT    6
#define MENU_DELETE  7
#define MENU_USER    8
#define MENU_PASS    9
#define MENU_SHOW    10
#define MENU_CUT     11
#define MENU_COPY    12
#define MENU_PASTE   13
#define MENU_ALL     14
#define MENU_T1      15
#define MENU_T3      16
#define MENU_T10     17
#define MENU_T0      18
#define MENU_FULL    19
void __cdecl
GameMenu(word cmd)
{
    static const byte minutes[4] = { 1, 3, 10, 0 };

    Touch();
    MixEvent(cmd, 3);
    switch (cmd) {                      /* das geht immer */
    case MENU_LOCK:     LockByUser();           return;
    case MENU_CUT:      CutText();              return;
    case MENU_COPY:     CopyText();             return;
    case MENU_PASTE:    PasteText();            return;
    case MENU_ALL:      SelectAll();            return;
    case MENU_FULL:     sWantMax = TRUE;        return;
    case MENU_T1: case MENU_T3: case MENU_T10: case MENU_T0:
        sLockMin = minutes[cmd - MENU_T1];
        SaveSetup();
        Note(sLockMin ? StrWirdZu[cmd - MENU_T1] : StrNieZu);
        return;
    }
    if (sPanel || sAlert) return;       /* erst die Tafel beenden */
    switch (cmd) {
    case MENU_OPEN:     OpenVault();            break;
    case MENU_MASTER:   if (sState == ST_OPEN) MasterOpen();    break;
    case MENU_BACKUP:   Backup();               break;
    case MENU_RESTORE:  RestoreOpen();          break;
    case MENU_NEW:      EditOpen(TRUE);         break;
    case MENU_EDIT:     EditOpen(FALSE);        break;
    case MENU_DELETE:   AskDelete();            break;
    case MENU_USER:     CopyField(TRUE);        break;
    case MENU_PASS:     CopyField(FALSE);       break;
    case MENU_SHOW:     ToggleShow();           break;
    }
}

/***********************************************************************
 *              GameKey
 ***********************************************************************
 * ZWECK:       Taste gedrueckt (auch Wiederholung).
 * PARAMETER:   key     Zeichen oder KEY_...
 *              again   KF_...
 * RUECKGABE:   1 = verbraucht, 0 = GEOS soll sie auswerten
 ***********************************************************************/
word __cdecl
GameKey(word key, word again)
{
    Touch();
    MixEvent(key, 4);
    if (sState == ST_GATHER) {          /* ohne Maus geht es auch so */
        if (!(again & KF_AGAIN)) GatherMore(4);
        return 1;
    }
    return HandleKey(key, again);
}

#ifdef TEST                             /* Adressen fuer tests/emu.py */
#define V(x)    ((word) (void *) &(x))
const word testTab[] = {
    V(sState), V(sCount), V(sKey), V(sPwOld), V(sPw), V(sPw2), V(sNumVis), V(sSel), V(sEdit),
    V(sClip), V(sPanel), V(sAlert), V(wr), V(sHead), V(sFind), V(cpu386), V(sBlocks),
    V(sDirty), V(sShow), V(sErr), V(sPool), V(sLockMin), V(sPop), V(sFilter), V(part),
    V(sFocus), V(shaW), V(sOrder)
};
#endif
