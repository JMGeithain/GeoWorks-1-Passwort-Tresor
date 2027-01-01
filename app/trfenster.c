/***********************************************************************
 *
 *  PROJEKT:   Passwort-Tresor fuer GeoWorks 1.*
 *  DATEI:     trfenster.c  -  Knoepfe, Textfelder, Listen, Tafeln
 *
 *  Das Programm zeichnet sein Fenster selbst. Alles, was sich anklicken
 *  laesst, hat eine Nummer W_... und in wr[] ein Rechteck, das Place()
 *  aus der Groesse des Fensters berechnet. PaintItem() zeichnet eines
 *  davon, Press() (trablauf.c) ist der Klick darauf. Dirt() merkt vor, was
 *  neu zu zeichnen ist.
 *
 *  Es gibt vier Ebenen, nur die oberste nimmt Maus und Tasten an:
 *      0   das Fenster: Suche, Liste, Karteikarte oder Tresortuer, Knoepfe
 *      1   eine Tafel (sPanel): Hauptpasswort, Eintrag, Sicherungen
 *      2   Meldung oder Frage (sAlert)
 *      3   Aufklappliste mit den Arten (sPop)
 *
 *  Textfeld, Rollbalken und Regler stammen aus der LED-Maschine 1.2.
 *
 ***********************************************************************/

/* Textfelder; ihre Nummer ist zugleich die in fields[] */
#define W_FIND      0           /* Suchfeld */
#define W_OLD       1           /* Hauptpasswort: oeffnen, bisheriges */
#define W_NEW       2           /* neues */
#define W_REP       3           /* ... noch einmal */
#define W_TITLE     4           /* Eintrag */
#define W_USER      5
#define W_PASS      6
#define W_URL       7
#define W_NOTE      8
#define NUM_FIELDS  9
/* Fenster */
#define W_FILTER    9           /* Art, klappt auf */
#define W_LIST      10
#define W_BAR       11          /* Rollbalken daneben */
#define W_VIEW      12          /* Karteikarte oder Tuer */
#define W_BUTTONS   13          /* Knopfleiste */
#define NUM_BTN     7
#define W_BOPEN     13
#define W_BNEW      14
#define W_BEDIT     15
#define W_BDEL      16
#define W_BUSER     17
#define W_BPASS     18
#define W_BSHOW     19
#define W_CUSER     20          /* Felder auf der Karteikarte */
#define W_CPASS     21
#define W_FOOT      22          /* ihre Fusszeile */
#define NUM_MAIN    23
/* Tafeln */
#define W_KIND      23          /* Art, klappt auf */
#define W_LEN       24          /* Regler */
#define W_UP        25          /* Zeichenarten */
#define W_DIG       26
#define W_SPEC      27
#define W_GEN       28
#define W_FILES     29          /* Liste der Sicherungen */
#define W_FBAR      30
#define W_OK        31
#define W_CANCEL    32
/* Meldung */
#define W_YES       33
#define W_NO        34
#define W_POP       35          /* Aufklappliste */
#define NUM_ITEMS   36
#define W_NONE      0xff

/* Tafeln (sPanel) */
#define PN_NONE     0
#define PN_LOGIN    1
#define PN_SETUP    2
#define PN_MASTER   3
#define PN_EDIT     4
#define PN_RESTORE  5

static Rect    wr[NUM_ITEMS];
static byte    dirt[NUM_ITEMS];
static Boolean sDirt;                   /* irgendetwas in dirt */
static Boolean sFull = TRUE;            /* das ganze Fenster neu */
static byte    sPanel;                  /* PN_... */
static byte    sAlert;                  /* ASK_... (trablauf.c), 0 = keine */
static Boolean sAlertAsk;               /* Ja/Nein statt OK */
static char    sAlertText[240];
static const char *sErr;                /* rote Zeile auf der Tafel */
static byte    sPop;                    /* W_FILTER oder W_KIND, 0 = zu */
static word    sPopAt;                  /* Zeile unter dem Balken */
static byte    sActive = W_NONE;        /* gedrueckt: Knopf, Regler ... */
static byte    sFocus;                  /* dorthin gehen die Tasten */

static sword   W, H;                    /* Fenster */
static sword   rh, fpt, btnPt;          /* Zeilenhoehe, Schrift, Knopfschrift */
static Rect    view;                    /* Karteikarte bzw. Tuer, innen */
static Rect    panel, alertBox;
static sword   sCapX;                   /* Beschriftungen auf der Tafel */
static sword   sErrY;                   /* dort steht sErr */
static sword   sAlertLines;

/* Teile der Tafeln, zugleich Reihenfolge fuer die Tabulatortaste */
static const byte partsLogin[]   = { W_OLD, W_OK, W_CANCEL, W_NONE };
static const byte partsSetup[]   = { W_NEW, W_REP, W_OK, W_CANCEL, W_NONE };
static const byte partsMaster[]  = { W_OLD, W_NEW, W_REP, W_OK, W_CANCEL, W_NONE };
static const byte partsEdit[]    = {
    W_TITLE, W_KIND, W_USER, W_PASS, W_URL, W_NOTE, W_LEN, W_UP, W_DIG, W_SPEC, W_GEN,
    W_OK, W_CANCEL, W_NONE
};
static const byte partsRestore[] = { W_FILES, W_OK, W_CANCEL, W_FBAR, W_NONE };
static const byte *const panelParts[] = {
    partsLogin, partsLogin, partsSetup, partsMaster, partsEdit, partsRestore
};

/* ---------- Textfelder ---------- */

typedef struct {
    char   *s;
    word    size;               /* mit Nullbyte */
    Boolean secret;             /* Sternchen zeigen, nichts herausgeben */
    word    caret;              /* Schreibmarke steht vor ... */
    word    anchor;             /* markiert ist alles zwischen hier und caret */
    word    first;              /* erstes sichtbares Zeichen */
} Field;
static Field   fields[NUM_FIELDS] = {
    { sFind, TITLE_LEN, FALSE },
    { sPwOld, MASTER_LEN, TRUE },
    { sPw, MASTER_LEN, TRUE },
    { sPw2, MASTER_LEN, TRUE },
    { sEdit.title, TITLE_LEN, FALSE },
    { sEdit.user, USER_LEN, FALSE },
    { sEdit.pass, PASS_LEN, FALSE },
    { sEdit.url, URL_LEN, FALSE },
    { sEdit.note, NOTE_LEN, FALSE }
};

/* ---------- Listen mit Rollbalken ---------- */

#define MAX_FILES   60
static char    sFiles[MAX_FILES][13];   /* Sicherungen in DOCUMENT */
static word    sFileN, sFileSel;

typedef struct {
    byte  item, bar;            /* W_LIST, W_BAR bzw. W_FILES, W_FBAR */
    word *n, *sel;              /* Zahl der Zeilen, gewaehlte */
    word  top, rows;            /* erste sichtbare, so viele passen hin */
} List;
static List    lists[2] = {
    { W_LIST, W_BAR, &sNumVis, &sSel },
    { W_FILES, W_FBAR, &sFileN, &sFileSel }
};

static void
Dirt(word i)
{
    dirt[i] = TRUE;
    sDirt = TRUE;
}

/* ---------- Ebenen ---------- */

static word
TopLayer(void)
{
    return sPop ? 3 : sAlert ? 2 : sPanel ? 1 : 0;
}

static word
LayerOf(word i)
{
    if (i == W_POP) return 3;
    if (i >= W_YES) return 2;
    return (i == W_FIND || (i >= NUM_FIELDS && i < NUM_MAIN)) ? 0 : 1;
}

/* Gehoert Teil i gerade zum Bild? */
static Boolean
Used(word i)
{
    const byte *p;

    switch (LayerOf(i)) {
    case 3:     return sPop != 0;
    case 2:     return sAlert && (i == W_YES || sAlertAsk);
    case 1:
        if (!sPanel) return FALSE;
        for (p = panelParts[sPanel]; *p != W_NONE; p++) if (*p == i) return TRUE;
        return FALSE;
    }
    return TRUE;
}

static Boolean
HasSel(void)
{
    return sState == ST_OPEN && sSel < sNumVis;
}

/* Laesst sich Teil i des Fensters gerade benutzen? */
static Boolean
Enabled(word i)
{
    if (i >= NUM_MAIN || (i && i < NUM_FIELDS)) return TRUE;
    switch (i) {
    case W_BOPEN:   return sState == ST_NONE || sState == ST_LOCKED || sState == ST_OPEN;
    case W_VIEW:    return TRUE;
    case W_BEDIT: case W_BDEL: case W_BUSER: case W_BPASS: case W_BSHOW:
    case W_CUSER: case W_CPASS:
        return HasSel();
    }
    return sState == ST_OPEN;
}

/* Ist gerade die Tuer zu sehen? */
static Boolean
DoorVisible(void)
{
    return sState != ST_OPEN && !sPanel && !sAlert && !sHidden;
}

/***********************************************************************
 *              Schrift und Grundformen
 ***********************************************************************/

static const byte *bw;                  /* Breiten der Zeichen ab ' ' */
static word    drawPt;                  /* in GEOS eingestellt, 0 = unbekannt */

/* Berkeley gibt es in 10, 12, 14 und 18 Punkt. Measure() stellt nur die
 * Breiten ein, Font() auch die Schrift zum Zeichnen. */
static void
Measure(word pt)
{
    bw = (pt == 10) ? bw10 : (pt == 12) ? bw12 : (pt == 14) ? bw14 : bw18;
}

static void
Font(word pt)
{
    Measure(pt);
    if (pt == drawPt) return;
    drawPt = pt;
    KSetFont(pt);
}

static sword
CharW(char c)
{
    return ((byte) c < ' ') ? 0 : bw[(byte) c - ' '];
}

static sword
TextW(const char *s)
{
    sword w = 0;

    while (*s) w += CharW(*s++);
    return w;
}

static void
Box(sword l, sword t, sword r, sword b, word col)
{
    if (l >= r || t >= b) return;
    KAreaColor(col);
    KFillRect(l, t, r - 1, b - 1);      /* GeoWorks 1 zaehlt den Rand mit */
}

static void
Label(sword x, sword y, const char *s, word col)
{
    if (!*s) return;
    KTextColor(col);
    KDrawText(x, y, s, strlen(s));
}

/* Berkeley gibt es nicht fett; darum um einen Punkt versetzt noch einmal */
static void
Bold(sword x, sword y, const char *s, word col)
{
    Label(x, y, s, col);
    Label(x + 1, y, s, col);
}

/* Text ab x bis hoechstens r; was nicht passt, endet mit drei Punkten */
static void
FitText(sword x, sword y, sword r, const char *s, word col)
{
    sword e = x;
    word  n;

    KTextColor(col);
    if (x + TextW(s) <= r) n = strlen(s);
    else {
        r -= CharW('\311');
        for (n = 0; s[n] && e + CharW(s[n]) <= r; n++) e += CharW(s[n]);
        KDrawText(e, y, "\311", 1);
    }
    if (n) KDrawText(x, y, s, n);
}

/***********************************************************************
 *              Wrap
 ***********************************************************************
 * ZWECK:       Text mit Zeilenumbruch, wenn moeglich an Leerzeichen.
 * PARAMETER:   x, y, w     linke obere Ecke, Breite
 *              lh, max     Zeilenhoehe, hoechstens so viele Zeilen
 *              draw        FALSE = nur zaehlen
 * RUECKGABE:   Zahl der Zeilen
 ***********************************************************************/
static word
Wrap(const char *s, sword x, sword y, sword w, sword lh, word max, word col, Boolean draw)
{
    word  lines = 0, n, k;
    sword e;

    while (*s && lines < max) {
        if (lines == max - 1 && draw) {
            FitText(x, y, x + w, s, col);
            return max;
        }
        for (n = 0, e = 0, k = 0; s[n]; n++) {
            e += CharW(s[n]);
            if (e > w) break;
            if (s[n] == ' ') k = n;
        }
        if (s[n] && k) n = k;
        if (!n) n = 1;
        if (draw) {
            KTextColor(col);
            KDrawText(x, y, s, n);
        }
        s += n;
        while (*s == ' ') s++;
        y += lh;
        lines++;
    }
    return lines;
}

/* Rahmen, der erhaben oder vertieft aussieht, innen mit fill gefuellt */
#define CL_FACE     C_LIGHT_GRAY        /* Grundfarbe des Fensters */
static void
Bevel(const Rect *q, Boolean raised, word fill)
{
    sword l = q->l, t = q->t, r = q->r, b = q->b;
    word  a = raised ? C_WHITE : C_DARK_GRAY, c = raised ? C_DARK_GRAY : C_WHITE;

    Box(l + 1, t + 1, r - 1, b - 1, fill);
    Box(l, t, r, t + 1, a);
    Box(l, t, l + 1, b, a);
    Box(l + 1, b - 1, r, b, c);
    Box(r - 1, t + 1, r, b, c);
}

static void
Frame(sword l, sword t, sword r, sword b, word col)
{
    Box(l, t, r, t + 1, col);
    Box(l, b - 1, r, b, col);
    Box(l, t, l + 1, b, col);
    Box(r - 1, t, r, b, col);
}

static sword
MidY(const Rect *q, word pt)
{
    return (q->t + q->b - (sword) pt - 3) / 2;
}

/* Hat Teil i den Fokus und gehoert er zur obersten Ebene? */
static Boolean
Focused(word i)
{
    return sFocus == i && LayerOf(i) == (sAlert ? 2 : sPanel ? 1 : 0);
}

/* Knopf mit Text in der Mitte; pop = mit dem Zeichen zum Aufklappen */
static void
Button(word i, const char *s, Boolean pop)
{
    const Rect *q = &wr[i];
    Boolean down = (sActive == i), on = Enabled(i);
    sword   x = (q->l + q->r - TextW(s) - (pop ? 14 : 0)) / 2 + down, y;
    static Rect m;

    Bevel(q, !down, CL_FACE);
    if (Focused(i)) Frame(q->l + 2, q->t + 2, q->r - 2, q->b - 2, C_BLACK);
    y = MidY(q, (i >= W_BUTTONS && i < W_BUTTONS + NUM_BTN) ? btnPt : fpt) + down;
    if (!on) Label(x + 1, y + 1, s, C_WHITE);
    Label(x, y, s, on ? C_BLACK : C_DARK_GRAY);
    if (!pop) return;
    m.l = q->r - 18;
    m.r = q->r - 6;
    m.t = (q->t + q->b) / 2 - 2;
    m.b = m.t + 5;
    Bevel(&m, TRUE, CL_FACE);
}

/* Eckiger Schalter zum Ankreuzen */
static void
Check(word i, const char *s, Boolean on)
{
    static Rect c;
    const Rect *q = &wr[i];

    Box(q->l, q->t, q->r, q->b, CL_FACE);
    c.l = q->l + 3;
    c.t = (q->t + q->b) / 2 - 5;
    c.r = c.l + 11;
    c.b = c.t + 11;
    Bevel(&c, !on, on ? C_BLUE : CL_FACE);
    Label(q->l + 19, MidY(q, fpt), s, C_BLACK);
    if (Focused(i)) Frame(q->l, q->t, q->r, q->b, C_BLACK);
}

/* Regler fuer die Passwortlaenge: Rinne, Schieber, rechts die Zahl */
#define LEN_MIN     8
#define LEN_MAX     40
#define KNOB        12
#define NUM_W       26
static void
Slider(void)
{
    static Rect c;
    static char t[6];
    const Rect *q = &wr[W_LEN];
    sword span = q->r - q->l - NUM_W - KNOB;

    Box(q->l, q->t, q->r, q->b, CL_FACE);
    c = *q;
    c.r -= NUM_W;
    c.t = (q->t + q->b) / 2 - 3;
    c.b = c.t + 6;
    Bevel(&c, FALSE, C_DARK_GRAY);
    c.l += span * (sword) (sGenLen - LEN_MIN) / (LEN_MAX - LEN_MIN);
    c.r = c.l + KNOB;
    c.t = q->t + 2;
    c.b = q->b - 2;
    Bevel(&c, TRUE, (sActive == W_LEN || Focused(W_LEN)) ? C_WHITE : CL_FACE);
    t[0] = 0;
    AddNum(t, sGenLen, FALSE);
    Label(q->r - TextW(t), MidY(q, fpt), t, C_BLACK);
}

/***********************************************************************
 *              Textfeld
 ***********************************************************************/

#define TEXT_PAD    5

static char    disp[NOTE_LEN + 1];      /* so sieht der Text im Feld aus */
static word    dispN;

static void
MakeDisp(const Field *f)
{
    for (dispN = 0; f->s[dispN]; dispN++) {
        disp[dispN] = f->secret ? '*' : ((byte) f->s[dispN] < ' ') ? ' ' : f->s[dispN];
    }
    disp[dispN] = 0;
}

/* Feld, in dem getippt wird, NULL = keines */
static Field *
CurField(void)
{
    if (sFocus >= NUM_FIELDS || !Focused(sFocus) || !Enabled(sFocus)) return NULL;
    return &fields[sFocus];
}

static word
SelLo(const Field *f)
{
    return (f->caret < f->anchor) ? f->caret : f->anchor;
}

static word
SelHi(const Field *f)
{
    return (f->caret > f->anchor) ? f->caret : f->anchor;
}

/* Zeichen a .. b-1 aus disp ab x */
static void
DispPart(sword x, sword y, word a, word b, word col)
{
    if (a >= b) return;
    KTextColor(col);
    KDrawText(x, y, disp + a, b - a);
}

static void
PaintField(word n)
{
    Field *f = &fields[n];
    const Rect *q = &wr[n];
    Boolean on = (CurField() == f);
    sword x = q->l + TEXT_PAD, y = MidY(q, fpt), e, c, room = q->r - q->l - 2 * TEXT_PAD - 2;
    word  i, k, lo = SelLo(f), hi = SelHi(f);

    MakeDisp(f);
    /* first so verschieben, dass die Schreibmarke zu sehen ist */
    if (f->caret < f->first) f->first = (f->caret > 8) ? f->caret - 8 : 0;
    for (i = f->first, e = 0; i < f->caret; i++) e += CharW(disp[i]);
    while (e > room) e -= CharW(disp[f->first++]);

    Bevel(q, FALSE, Enabled(n) ? C_WHITE : CL_FACE);
    for (i = f->first, e = c = x; disp[i]; i++) {
        if (e + CharW(disp[i]) > q->r - TEXT_PAD) break;
        e += CharW(disp[i]);
        if (i < f->caret) c = e;
    }
    /* drei Stuecke: davor, markiert (weiss auf schwarz), dahinter */
    if (lo < f->first) lo = f->first;
    if (hi > i) hi = i;
    if (!on || lo >= hi) lo = hi = i;
    DispPart(x, y, f->first, lo, C_BLACK);
    for (k = f->first; k < lo; k++) x += CharW(disp[k]);
    if (lo < hi) {
        for (e = x; k < hi; k++) e += CharW(disp[k]);
        Box(x, q->t + 3, e, q->b - 3, C_BLACK);
        DispPart(x, y, lo, hi, C_WHITE);
        DispPart(e, y, hi, i, C_BLACK);
    }
    if (on && f->caret == f->anchor) Box(c, q->t + 3, c + 1, q->b - 3, C_BLUE);
    Wipe(disp, sizeof(disp));
}

/* Der Text ist anders */
static void
FieldChanged(void)
{
    Dirt(sFocus);
    if (sErr) {
        sErr = NULL;
        sFull = TRUE;
    }
    if (sFocus == W_FIND) Search();
}

/* Schreibmarke ans Ende; all = alles markieren */
static void
ResetField(word n, Boolean all)
{
    fields[n].caret = strlen(fields[n].s);
    fields[n].anchor = all ? 0 : fields[n].caret;
    fields[n].first = 0;
}

static void
MoveCaret(Field *f, word to, Boolean keep)
{
    f->caret = to;
    if (!keep) f->anchor = to;
    Dirt(sFocus);
}

/* Markierten Text loeschen; was hinten frei wird, wird ueberschrieben.
 * RUECKGABE: FALSE = es war nichts markiert */
static Boolean
DropSel(Field *f)
{
    word lo = SelLo(f), hi = SelHi(f), n = strlen(f->s), i;

    if (lo == hi) return FALSE;
    for (i = lo; i < n; i++) f->s[i] = (i + hi - lo < n) ? f->s[i + hi - lo] : 0;
    f->caret = f->anchor = lo;
    FieldChanged();
    return TRUE;
}

/* n Zeichen von s statt der Markierung einsetzen, so viele noch passen */
static void
InsertText(Field *f, const char *s, word n)
{
    word len, i;

    DropSel(f);
    len = strlen(f->s);
    if (n > f->size - 1 - len) n = f->size - 1 - len;
    if (!n) return;
    for (i = len + 1; i > f->caret; i--) f->s[i - 1 + n] = f->s[i - 1];
    for (i = 0; i < n; i++) f->s[f->caret++] = s[i];
    f->anchor = f->caret;
    FieldChanged();
}

static void
SelectAll(void)
{
    Field *f = CurField();

    if (!f) return;
    f->anchor = 0;
    f->caret = strlen(f->s);
    Dirt(sFocus);
}

static void
CopyText(void)
{
    Field *f = CurField();

    if (!f || f->secret || f->caret == f->anchor) return;
    KCopyText(f->s + SelLo(f), SelHi(f) - SelLo(f));
}

static void
CutText(void)
{
    Field *f = CurField();

    if (!f || f->secret) return;
    CopyText();
    DropSel(f);
}

/* Die Felder haben nur eine Zeile: Zeilenenden und Tabulatoren werden zu
 * Leerzeichen, am Ende fallen sie weg */
static void
PasteText(void)
{
    static char clip[NOTE_LEN];
    Field *f = CurField();
    word   n, i;

    if (!f || f->secret) return;
    n = KPasteText(clip, NOTE_LEN);
    while (n && (byte) clip[n - 1] < ' ') n--;
    for (i = 0; i < n; i++) if ((byte) clip[i] < ' ' || clip[i] == 0x7f) clip[i] = ' ';
    if (n) InsertText(f, clip, n);
    Wipe(clip, sizeof(clip));
}

/* Anfang des Wortes links von i, Anfang des naechsten rechts davon */
static word
WordLeft(const char *s, word i)
{
    while (i && s[i - 1] == ' ') i--;
    while (i && s[i - 1] != ' ') i--;
    return i;
}

static word
WordRight(const char *s, word i)
{
    while (s[i] && s[i] != ' ') i++;
    while (s[i] == ' ') i++;
    return i;
}

/* ---------- Maus im Textfeld ---------- */
static sword   sTextX;                  /* Maus beim Markieren */
static word    sTextT;                  /* Ticks bis zum Weiterrollen */
static dword   sClickT;                 /* KTicks beim letzten Klick */
static word    sClickN;                 /* 1 = einfach, 2 = doppelt ... */
static sword   sClickX, sClickY;

/* So oft wurde kurz hintereinander auf dieselbe Stelle geklickt */
static void
CountClick(sword x, sword y)
{
    dword now = KTicks();

    sClickN = (now - sClickT < 30 && x - sClickX < 5 && sClickX - x < 5 &&
               y - sClickY < 5 && sClickY - y < 5) ? sClickN + 1 : 1;
    sClickT = now;
    sClickX = x;
    sClickY = y;
}

/* Zeichen, vor dem die Stelle x liegt. Neben dem Feld: eins weiter, als zu
 * sehen ist */
static word
TextAt(const Field *f, sword x)
{
    const Rect *q = &wr[sFocus];
    sword e = q->l + TEXT_PAD;
    word  k;

    if (x < q->l) return f->first ? f->first - 1 : 0;
    Measure(fpt);
    MakeDisp(f);
    for (k = f->first; disp[k]; k++) {
        if (e > q->r - TEXT_PAD || x < e + CharW(disp[k]) / 2) break;
        e += CharW(disp[k]);
    }
    Wipe(disp, sizeof(disp));
    return k;
}

/* Klick: Schreibmarke setzen; doppelt: das Wort, dreifach: alles markieren */
static void
TextDown(sword x)
{
    Field *f = CurField();
    word   at;

    if (!f) return;
    at = TextAt(f, x);
    sTextX = x;
    sTextT = 20;
    if (sClickN == 1) MoveCaret(f, at, FALSE);
    else if (sClickN == 2 && !f->secret) {
        for (f->anchor = at; f->anchor && f->s[f->anchor - 1] != ' '; f->anchor--) ;
        for (f->caret = at; f->s[f->caret] && f->s[f->caret] != ' '; f->caret++) ;
        Dirt(sFocus);
    } else SelectAll();
}

/* Maus bewegt, Taste gehalten: bis hierher markieren */
static void
TextDrag(sword x)
{
    Field *f = CurField();

    if (!f || sClickN != 1) return;
    sTextX = x;
    MoveCaret(f, TextAt(f, x), TRUE);
}

/* Steht die Maus neben dem Feld, rollt der Text weiter */
static void
TextTick(word n)
{
    if (sActive >= NUM_FIELDS) return;
    if (sTextT > n) {
        sTextT -= n;
        return;
    }
    sTextT = 4;
    if (sTextX < wr[sActive].l || sTextX >= wr[sActive].r) TextDrag(sTextX);
}

/***********************************************************************
 *              TextKey
 ***********************************************************************
 * ZWECK:       Taste im Textfeld. Mit der Umschalttaste markieren die
 *              Pfeiltasten, mit Strg springen sie wortweise.
 * RUECKGABE:   1 = verbraucht
 ***********************************************************************/
static word
TextKey(word key, word again)
{
    static char typed[1];
    Field  *f = CurField();
    Boolean shift = (again & KF_SHIFT) != 0, ctrl = (again & KF_CTRL) != 0;
    word    n, i;

    if (!f) return 0;
    n = strlen(f->s);
    switch (key) {
    case KEY_LEFT:
        if (ctrl && !f->secret) i = WordLeft(f->s, f->caret);
        else if (f->caret != f->anchor && !shift) i = SelLo(f);
        else i = f->caret ? f->caret - 1 : 0;
        MoveCaret(f, i, shift);
        return 1;
    case KEY_RIGHT:
        if (ctrl && !f->secret) i = WordRight(f->s, f->caret);
        else if (f->caret != f->anchor && !shift) i = SelHi(f);
        else i = (f->caret < n) ? f->caret + 1 : n;
        MoveCaret(f, i, shift);
        return 1;
    case KEY_HOME:  MoveCaret(f, 0, shift);     return 1;
    case KEY_END:   MoveCaret(f, n, shift);     return 1;
    case KEY_BACK:
        if (f->caret == f->anchor && f->caret) f->anchor = f->caret - 1;
        DropSel(f);
        return 1;
    case KEY_DEL:
        if (shift) CutText();
        else {
            if (f->caret == f->anchor && f->caret < n) f->anchor = f->caret + 1;
            DropSel(f);
        }
        return 1;
    case KEY_INS:
        if (shift) PasteText();
        else if (ctrl) CopyText();
        return 1;
    }
    if (key < ' ' || key > 0xff || key == 0x7f) return 0;
    typed[0] = (char) key;
    InsertText(f, typed, 1);
    typed[0] = 0;
    return 1;
}

/***********************************************************************
 *              Listen und Rollbalken
 ***********************************************************************
 * Der Balken sieht aus und verhaelt sich wie der von GeoWorks: Pfeile
 * rollen um eine Zeile, die Rinne ober- und unterhalb des Schiebers um eine
 * Seite, beides wiederholt sich, solange die Maustaste gedrueckt ist. Der
 * Schieber laesst sich ziehen.
 ***********************************************************************/
#define BAR_W       14
#define BAR_END     15          /* so viel gehoert oben und unten zum Pfeil */
#define BAR_MIN     8           /* so klein wird der Schieber hoechstens */
#define BAR_UP      1           /* sBarPart */
#define BAR_DOWN    2
#define BAR_PGUP    3
#define BAR_PGDN    4
#define BAR_KNOB    5

static List   *sBar = lists;            /* Liste, deren Balken gedrueckt ist */
static byte    sBarPart;
static sword   sBarY, sBarGrip;         /* Maus; Abstand zur Schieberkante */
static word    sBarT;                   /* Ticks bis zur Wiederholung */
static sword   knobT, knobH;            /* Schieber: Oberkante, Hoehe */

static void
Roll(List *p, sword by)
{
    sword n = (sword) p->top + by, max = (sword) *p->n - (sword) p->rows;

    if (n > max) n = max;
    if (n < 0) n = 0;
    if ((word) n == p->top) return;
    p->top = n;
    Dirt(p->item);
    Dirt(p->bar);
}

/* So rollen, dass die gewaehlte Zeile zu sehen ist */
static void
ShowSel(List *p)
{
    if (*p->sel < p->top) Roll(p, (sword) *p->sel - (sword) p->top);
    else if (*p->sel >= p->top + p->rows) Roll(p, *p->sel - p->top - p->rows + 1);
    else Roll(p, 0);
    Dirt(p->item);
}

/* Schieber berechnen. RUECKGABE: so viele Punkte kann er sich bewegen */
static sword
PlaceKnob(const List *p)
{
    sword room = wr[p->bar].b - wr[p->bar].t - 2 * BAR_END;
    word  rows = *p->n;

    knobT = BAR_END;
    knobH = room;
    if (rows <= p->rows) return 0;
    knobH = (sword) ((dword) (word) room * p->rows / rows);
    if (knobH < BAR_MIN) knobH = BAR_MIN;
    room -= knobH;
    knobT += (sword) ((dword) (word) room * p->top / (rows - p->rows));
    return room;
}

/* Der Balken entsteht im Speicher und erscheint auf einen Schlag */
static void
PaintBar(const List *p)
{
    const Rect *q = &wr[p->bar];
    word  seg = KLock(sCanvas);
    byte __far *d = MK_FP(seg, BM_HEAD);
    word __far *head = MK_FP(seg, 0);
    sword h = q->b - q->t, x, y, k, l, r;
    byte  c, lit, dim;
    Boolean up;

    PlaceKnob(p);
    for (y = 0; y < h; y++) {
        /* Pfeile: Zeile k von der Spitze aus, linke und rechte Kante */
        up = (y < BAR_END);
        k = up ? y - 2 : h - 3 - y;
        l = 6 - (k >> 1);
        r = 7 + (k >> 1);
        lit = C_WHITE;
        dim = C_DARK_GRAY;
        if (sActive == p->bar && sBarPart == (up ? BAR_UP : BAR_DOWN)) {
            lit = C_DARK_GRAY;              /* gedrueckt */
            dim = C_WHITE;
        }
        for (x = 0; x < BAR_W; x++) {
            c = ((x + y) & 1) ? C_DARK_GRAY : CL_FACE;      /* Rinne */
            if (y == h - 1) c = C_WHITE;
            else if (!x || !y) c = C_DARK_GRAY;
            else if (x == BAR_W - 1) c = C_WHITE;
            else if (k >= 0 && k < 12) {
                if (x == r) c = dim;
                else if (x == l) c = lit;
                else if (x > l && x < r) c = (k < 11) ? CL_FACE : up ? dim : lit;
            } else if (y >= knobT && y < knobT + knobH) {
                if (x == BAR_W - 2 || y == knobT + knobH - 1) c = C_DARK_GRAY;
                else c = (x == 1 || y == knobT) ? C_WHITE : CL_FACE;
            }
            *d++ = c;
        }
    }
    head[0] = BAR_W;
    head[1] = h;
    head[2] = 0x0100;                       /* wie in ComposeDoor */
    PackNibbles(MK_FP(seg, BM_HEAD), BAR_W / 2 * h);
    KDrawBitmap(q->l, q->t, seg);
    KUnlock(sCanvas);
}

/* Welcher Teil liegt an der Stelle y des Balkens? */
static byte
BarPart(sword y)
{
    if (y < BAR_END) return BAR_UP;
    if (y >= wr[sBar->bar].b - wr[sBar->bar].t - BAR_END) return BAR_DOWN;
    PlaceKnob(sBar);
    if (y < knobT) return BAR_PGUP;
    return (y >= knobT + knobH) ? BAR_PGDN : BAR_KNOB;
}

/* Um ein Stueck rollen, wie es zum gedrueckten Teil gehoert. Rinne: aufhoeren,
 * wenn der Schieber bei der Maus ist; Pfeil: Pause, wenn sie daneben steht. */
static void
BarRoll(void)
{
    if (BarPart(sBarY) != sBarPart) return;
    switch (sBarPart) {
    case BAR_UP:    Roll(sBar, -1);                     break;
    case BAR_DOWN:  Roll(sBar, 1);                      break;
    case BAR_PGUP:  Roll(sBar, -(sword) sBar->rows);    break;
    case BAR_PGDN:  Roll(sBar, sBar->rows);             break;
    }
}

static void
BarDown(List *p, sword y)
{
    sBar = p;
    sBarY = y - wr[p->bar].t;
    sBarPart = BarPart(sBarY);
    PlaceKnob(p);
    sBarGrip = sBarY - knobT;
    sBarT = 20;
    Dirt(p->bar);
    BarRoll();
}

static void
BarDrag(sword y)
{
    sword room = PlaceKnob(sBar);

    sBarY = y - wr[sBar->bar].t;
    if (sBarPart != BAR_KNOB || !room) return;
    y = sBarY - sBarGrip - BAR_END;
    if (y < 0) y = 0;
    if (y > room) y = room;
    y = (sword) (((dword) (word) y * (*sBar->n - sBar->rows) + room / 2) / room);
    Roll(sBar, y - (sword) sBar->top);
}

/* n Ticks sind vergangen: wiederholen */
static void
BarTick(word n)
{
    if (sActive != sBar->bar || sBarPart == BAR_KNOB) return;
    if (sBarT > n) {
        sBarT -= n;
        return;
    }
    sBarT = 5;
    BarRoll();
}

/* Farben der Arten, Reihenfolge wie StrArten */
static const byte kindCol[NUM_KINDS] = {
    C_BLUE, C_VIOLET, C_GREEN, C_DARK_GRAY, C_CYAN, C_RED, C_BROWN
};

static byte
KindOf(const TEntry *e)
{
    return (e->kind < NUM_KINDS) ? e->kind : NUM_KINDS - 1;
}

static void
PaintList(const List *p)
{
    static TEntry e;
    const Rect *q = &wr[p->item];
    sword y = q->t + 2, x;
    word  i, back, col;

    Frame(q->l, q->t, q->r, q->b, C_DARK_GRAY);
    Box(q->l + 1, q->b - 1, q->r, q->b, C_WHITE);
    Box(q->r - 1, q->t + 1, q->r, q->b, C_WHITE);
    Box(q->l + 1, q->t + 1, q->r - 1, y, C_WHITE);
    for (i = p->top; i < p->top + p->rows; i++, y += rh) {
        back = (i == *p->sel && i < *p->n) ? C_BLUE : C_WHITE;
        col = (back == C_BLUE) ? C_WHITE : C_BLACK;
        if (p->item == W_LIST && sState != ST_OPEN) back = CL_FACE;
        Box(q->l + 1, y, q->r - 1, y + rh, back);
        if (i >= *p->n) continue;
        x = q->l + 5;
        if (p->item == W_FILES) {
            Label(x, y + (rh - fpt - 3) / 2, sFiles[i], col);
            continue;
        }
        GetEntry(sVis[i], &e);              /* Farbpunkt der Art, Name */
        Box(x, y + rh / 2 - 4, x + 7, y + rh / 2 + 3, C_WHITE);
        Box(x + 1, y + rh / 2 - 3, x + 6, y + rh / 2 + 2, kindCol[KindOf(&e)]);
        FitText(x + 12, y + (rh - fpt - 3) / 2, q->r - 4, e.title, col);
    }
    Wipe(&e, sizeof(e));
    Box(q->l + 1, y, q->r - 1, q->b - 1, (p->item == W_LIST && sState != ST_OPEN) ? CL_FACE : C_WHITE);
}

/***********************************************************************
 *              Karteikarte
 ***********************************************************************/

#define MARGIN      14
#define FOOT_H      22                  /* Fusszeile */

/***********************************************************************
 *              Strength
 ***********************************************************************
 * ZWECK:       Grobe Einschaetzung eines Passworts: 0 schwach, 1 mittel,
 *              2 stark.
 * VORGEHEN:    Laenge mal Bits je Zeichen (nach den benutzten Zeichen-
 *              arten). Woerterbuch-Woerter erkennt das nicht, das Ergebnis
 *              ist also eher zu gut als zu schlecht.
 ***********************************************************************/
static word
Strength(const char *s)
{
    word n = 0, bits = 0, kinds = 0, same = 0;
    byte c, last = 0;

    for (; *s; s++, n++) {
        c = (byte) *s;
        if (c >= 'a' && c <= 'z') kinds |= 1;
        else if (c >= 'A' && c <= 'Z') kinds |= 2;
        else if (c >= '0' && c <= '9') kinds |= 4;
        else kinds |= 8;
        if (c == last) same++;              /* Wiederholungen zaehlen nicht */
        last = c;
    }
    if (kinds & 1) bits += 26;
    if (kinds & 2) bits += 26;
    if (kinds & 4) bits += 10;
    if (kinds & 8) bits += 30;
    /* Zweierlogarithmus mal 2: 10 -> 7, 26 -> 9, 52 -> 11, 92 -> 13 */
    bits = (bits <= 10) ? 7 : (bits <= 30) ? 9 : (bits <= 56) ? 11 : 13;
    bits = (n - same) * bits / 2;
    return bits < 50 ? 0 : bits < 75 ? 1 : 2;
}

/* Name eines anderen Eintrags mit demselben Passwort an d haengen */
static Boolean
FindTwin(word self, const char *pass, char *d)
{
    static TEntry o;
    word    i;
    Boolean found = FALSE;

    if (!*pass) return FALSE;
    for (i = 0; i < sCount && !found; i++) {
        if (i == self) continue;
        GetEntry(i, &o);
        found = SameStr(o.pass, pass);
    }
    if (found) strcat(d, o.title);
    Wipe(&o, sizeof(o));
    return found;
}

/* Steuerzeichen (Notizen aus FreeGEOS haben Zeilenenden) zu Leerzeichen */
static void
CleanEntry(TEntry *e)
{
    byte *s = (byte *) e;
    word  i;

    for (i = 0; i < TITLE_LEN + USER_LEN + PASS_LEN + URL_LEN + NOTE_LEN; i++) {
        if (s[i] && s[i] < ' ') s[i] = ' ';
    }
}

/* Beschriftung und Feld der Karteikarte. Auf niedrigen Bildschirmen steht
 * die Beschriftung links daneben (sTight). act = anklickbares Wort rechts.
 * RUECKGABE: linke Kante des Inhalts; cardR = rechte */
static Boolean sTight;
static sword   cardR;

static sword
CardBox(word item, const char *label, const char *act, sword y)
{
    static Rect q;

    Font(10);
    q.l = view.l + (sTight ? 76 : MARGIN);
    q.r = view.r - MARGIN;
    q.t = y;
    q.b = y + (sTight ? 20 : 24);
    Label(view.l + MARGIN, sTight ? y + 4 : y - 14, label, C_DARK_GRAY);
    Frame(q.l, q.t, q.r, q.b, CL_FACE);
    cardR = q.r - 7;
    if (act) {
        cardR -= TextW(act);
        Label(cardR, MidY(&q, 10), act, C_BLUE);
        cardR -= 6;
        wr[item] = q;
    }
    return q.l + 7;
}

/* Passwort im Klartext: Ziffern blau, Sonderzeichen rot, damit man beim
 * Abschreiben O und 0 oder l und 1 unterscheiden kann */
static void
PaintSecret(const char *s, sword x, sword y)
{
    byte c;

    Font((!sTight && x + 18 * (sword) strlen(s) < cardR) ? 14 : 12);
    if (x + TextW(s) > cardR) Font(10);
    for (; *s; s++) {
        c = (byte) *s;
        if (x + CharW(c) > cardR) break;
        KTextColor((c >= '0' && c <= '9') ? C_BLUE :
                   ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80) ? C_BLACK : C_RED);
        KDrawText(x, y, s, 1);
        x += CharW(c);
    }
}

/* Fusszeile: Hinweis oder verbleibende Zeit der Zwischenablage */
static word    shownSecs;

static word
ClipSecs(void)
{
    if (!sClip[0] || sNow >= sClipEnd) return 0;
    return (word) ((sClipEnd - sNow + TPS - 1) / TPS);
}

static void
PaintFoot(void)
{
    static char t[100];
    sword y = view.b - FOOT_H;

    Box(view.l, y, view.r, view.b, CL_FACE);
    Box(view.l, y, view.r, y + 1, C_DARK_GRAY);
    shownSecs = ClipSecs();
    t[0] = 0;
    if (shownSecs) {
        strcpy(t, sClipUser ? StrKopiertB : StrKopiertP);
        AddNum(t, shownSecs, FALSE);
        strcat(t, " s");
    } else if (sNote) {
        strcpy(t, sNote);
    }
    Font(10);
    FitText(view.l + MARGIN, y + 5, view.r - MARGIN, t, C_BLACK);
}

/***********************************************************************
 *              PaintCard
 ***********************************************************************
 * ZWECK:       Den gewaehlten Eintrag zeichnen, oder einen Hinweis, wenn
 *              nichts gewaehlt ist.
 ***********************************************************************/
static void
PaintCard(void)
{
    static TEntry e;
    static char   t[80];
    static Rect   z;                    /* Schild */
    sword x = view.l + MARGIN, y, k, mid = (view.l + view.r) / 2, step;
    word  n;

    memset(&wr[W_CUSER], 0, 2 * sizeof(Rect));
    Box(view.l, view.t, view.r, view.b - FOOT_H, C_WHITE);
    PaintFoot();
    if (!HasSel()) {
        y = (view.t + view.b) / 2 - 30;
        Font(14);
        Label(mid - TextW(sCount ? StrNix1 : StrLeer1) / 2, y, sCount ? StrNix1 : StrLeer1, C_DARK_GRAY);
        Font(12);
        Label(mid - TextW(sCount ? StrNix2 : StrLeer2) / 2, y + 22, sCount ? StrNix2 : StrLeer2, C_DARK_GRAY);
        return;
    }
    GetEntry(sVis[sSel], &e);
    CleanEntry(&e);
    sTight = (view.b - view.t < 264);
    step = sTight ? 24 : 42;

    /* Kopf: Schild mit dem Zeichen der Art, Name, Art */
    n = KindOf(&e);
    k = sTight ? 30 : 40;
    z.l = x;
    z.t = view.t + (sTight ? 6 : 10);
    z.r = x + k;
    z.b = z.t + k;
    Box(z.l + 2, z.t, z.r - 2, z.b, kindCol[n]);
    Box(z.l, z.t + 2, z.r, z.b - 2, kindCol[n]);
    Font((strlen(StrZeichen[n]) > 2 || sTight) ? 12 : 18);
    Bold((z.l + z.r - TextW(StrZeichen[n])) / 2, MidY(&z, (strlen(StrZeichen[n]) > 2 || sTight) ? 12 : 18),
         StrZeichen[n], C_WHITE);
    Font(18);
    if (x + k + 10 + TextW(e.title) > view.r - MARGIN) Font(14);
    if (x + k + 10 + TextW(e.title) > view.r - MARGIN || sTight) Font(12);
    FitText(x + k + 10, z.t + (sTight ? 0 : 1), view.r - MARGIN, e.title, C_BLACK);
    FitText(x + k + 11, z.t + (sTight ? 0 : 1), view.r - MARGIN + 1, e.title, C_BLACK);
    Font(10);
    Label(x + k + 10, z.b - 13, StrArten[n], C_DARK_GRAY);

    /* Benutzer */
    y = z.b + (sTight ? 8 : 24);
    k = CardBox(W_CUSER, StrBenutzer, e.user[0] ? StrWKopieren : NULL, y);
    Font(12);
    FitText(k, y + (sTight ? 3 : 5), cardR, e.user, C_BLACK);

    /* Passwort, verdeckt als Punkte. Ihre Zahl ist immer gleich, damit
     * niemand die Laenge ablesen kann. */
    y += step;
    k = CardBox(W_CPASS, StrPasswort, e.pass[0] ? (sShow ? StrWVerdecken : StrWZeigen) : NULL, y);
    if (e.pass[0]) {
        if (sShow) PaintSecret(e.pass, k, y + (sTight ? 3 : 4));
        else {
            for (n = 0; n < 10; n++, k += 11) {
                mid = y + (sTight ? 10 : 12);
                Box(k + 1, mid - 3, k + 5, mid + 3, C_BLACK);
                Box(k, mid - 2, k + 6, mid + 2, C_BLACK);
            }
        }
        n = Strength(e.pass);               /* rechts, wie stark es ist */
        Font(10);
        if (!sTight) Label(view.r - MARGIN - TextW(StrStaerke[n]), y - 14, StrStaerke[n],
                           n == 0 ? C_RED : n == 1 ? C_BROWN : C_GREEN);
    }

    /* Adresse und Notiz nur, wenn etwas drinsteht */
    if (e.url[0]) {
        y += step;
        k = CardBox(W_VIEW, StrAdresse, NULL, y);
        Font(12);
        FitText(k, y + (sTight ? 3 : 5), cardR, e.url, C_BLACK);
    }
    y += sTight ? 24 : 30;
    k = view.b - FOOT_H - 17;               /* dort steht das Datum */
    if (e.note[0]) {
        Font(10);
        Label(x, y, StrNotiz, C_DARK_GRAY);
        if (!sTight) y += 14;
        Font(12);
        mid = (k - y - 14) / 15;            /* so viele Zeilen passen */
        if (mid < 1) mid = 1;
        Wrap(e.note, sTight ? view.l + 76 : x, y, view.r - MARGIN - (sTight ? view.l + 76 : x), 15, mid, C_BLACK, TRUE);
    }

    /* Datum, und ob das Passwort mehrfach benutzt wird */
    Font(10);
    if (e.pass[0]) {
        strcpy(t, StrGeaendert);
#ifdef ENGLISH
        AddNum(t, e.year, FALSE);           /* 2027-01-05 */
        strcat(t, "-");
        AddNum(t, e.month, TRUE);
        strcat(t, "-");
        AddNum(t, e.day, TRUE);
#else
        AddNum(t, e.day, FALSE);
        strcat(t, ".");
        AddNum(t, e.month, FALSE);
        strcat(t, ".");
        AddNum(t, e.year, FALSE);
#endif
        Label(x, k, t, C_DARK_GRAY);
        strcpy(t, StrDoppelt);
        if (FindTwin(sVis[sSel], e.pass, t)) FitText(x, k - 14, view.r - MARGIN, t, C_RED);
    }
    Wipe(t, sizeof(t));
    Wipe(&e, sizeof(e));
}

/* Textzeile unter der Tuer */
static word    shownState;

static void
PaintDoorText(void)
{
    const char *s = (sState < ST_SWING) ? StrTuer[sState] : "";

    Box(view.l, view.b - FOOT_H, view.r, view.b, C_WHITE);
    Font(fpt);
    FitText((view.l + view.r - TextW(s)) / 2, view.b - FOOT_H + 2, view.r, s, C_BLACK);
    shownState = sState;
}

/* Wand, Tuer und Textzeile */
static void
PaintDoor(void)
{
    static Rect v;

    v = view;
    v.b -= FOOT_H;
    DoorLayout(&v);
    Box(view.l, view.t, view.r, doorBox.t, C_WHITE);
    Box(view.l, doorBox.t, doorBox.l, doorBox.b, C_WHITE);
    Box(doorBox.r, doorBox.t, view.r, doorBox.b, C_WHITE);
    Box(view.l, doorBox.b, view.r, view.b, C_WHITE);
    DrawDoor();
    PaintDoorText();
}

/***********************************************************************
 *              Aufklappliste
 ***********************************************************************/

static word
PopRows(void)
{
    return (sPop == W_FILTER) ? NUM_KINDS + 1 : NUM_KINDS;
}

static void
PaintPop(void)
{
    const Rect *q = &wr[W_POP];
    sword y = q->t + 2;
    word  i;

    Bevel(q, TRUE, CL_FACE);
    Frame(q->l - 1, q->t - 1, q->r + 1, q->b + 1, C_BLACK);
    Font(fpt);
    for (i = 0; i < PopRows(); i++, y += rh) {
        Box(q->l + 2, y, q->r - 2, y + rh, (i == sPopAt) ? C_BLUE : CL_FACE);
        if (i < NUM_KINDS) {
            Box(q->l + 6, y + rh / 2 - 4, q->l + 13, y + rh / 2 + 3, C_WHITE);
            Box(q->l + 7, y + rh / 2 - 3, q->l + 12, y + rh / 2 + 2, kindCol[i]);
        }
        Label(q->l + 18, y + (rh - fpt - 3) / 2, StrArten[i], (i == sPopAt) ? C_WHITE : C_BLACK);
    }
}

static void
OpenPop(word item)
{
    const Rect *o = &wr[item];
    Rect *q = &wr[W_POP];
    sword h;

    sPop = (byte) item;
    sPopAt = (item == W_FILTER) ? sFilter : sEdit.kind;
    h = PopRows() * rh + 4;
    q->l = o->l;
    q->r = (o->r - o->l < 120) ? o->l + 120 : o->r;
    q->t = o->b;
    if (q->t + h > H - 2) q->t = H - 2 - h;
    q->b = q->t + h;
    Dirt(W_POP);
}

/***********************************************************************
 *              Place
 ***********************************************************************
 * ZWECK:       Alle Rechtecke fuer ein Fenster von w x h Punkten berechnen.
 ***********************************************************************/
#define GAP     6
#define ROW_GAP (H < 250 ? 6 : H < 330 ? 7 : 9)     /* Zeilenabstand auf Tafeln; EGA ist eng */

static void
SetRect(word i, sword l, sword t, sword w, sword h)
{
    wr[i].l = l;
    wr[i].t = t;
    wr[i].r = l + w;
    wr[i].b = t + h;
}

/* Knopf n der Leiste: Beschriftung */
static const char *
BtnText(word n)
{
    switch (n) {
    case W_BOPEN:   return (sState == ST_OPEN) ? StrZu : StrOeffnen;
    case W_BNEW:    return StrNeu;
    case W_BEDIT:   return StrAendern;
    case W_BDEL:    return StrLoeschen;
    case W_BUSER:   return StrKopUser;
    case W_BPASS:   return StrKopPass;
    }
    return sShow ? StrVerdecken : StrZeigen;
}

/* Breite, in die beide moeglichen Beschriftungen passen */
static sword
BtnWidth(word n)
{
    sword a = TextW(BtnText(n)), b = 0;

    if (n == W_BOPEN) b = TextW(sState == ST_OPEN ? StrOeffnen : StrZu);
    if (n == W_BSHOW) b = TextW(sShow ? StrZeigen : StrVerdecken);
    return (a > b) ? a : b;
}

/* Zeile der Tafel: Beschriftung links, Teil i daneben */
static sword
PanelRow(word i, sword y, sword w)
{
    SetRect(i, sCapX, y, w, rh + 6);
    return y + rh + ROW_GAP;
}

static const char *
CaptionOf(word i)
{
    switch (i) {
    case W_OLD:     return (sPanel == PN_LOGIN) ? StrHaupt : StrBisher;
    case W_NEW:     return (sPanel == PN_SETUP) ? StrHaupt : StrNeues;
    case W_REP:     return StrNochmal;
    case W_TITLE:   return StrName;
    case W_KIND:    return StrArt;
    case W_USER:    return StrLBenutzer;
    case W_PASS:    return StrLPasswort;
    case W_URL:     return StrLAdresse;
    case W_NOTE:    return StrLNotiz;
    case W_LEN:     return StrLaenge;
    case W_UP:      return StrMit;
    }
    return NULL;
}

/* Die offene Tafel einteilen */
static void
PlacePanel(void)
{
    const byte *p;
    sword w = (W - 16 < 440) ? W - 16 : 440, y, h, k, cap = 0, e;

    if (!sPanel) return;
    Measure(fpt);
    for (p = panelParts[sPanel]; *p != W_NONE; p++) {       /* laengste Beschriftung */
        if (CaptionOf(*p) && TextW(CaptionOf(*p)) > cap) cap = TextW(CaptionOf(*p));
    }
    panel.l = (W - w) / 2;
    panel.r = panel.l + w;
    sCapX = panel.l + 12 + cap + 8;
    if (sPanel == PN_RESTORE) sCapX = panel.l + 12;
    w = panel.r - 12 - sCapX;
    /* zweimal: erst ab y = 0, um die Hoehe zu erfahren */
    for (panel.t = 0, k = 0; k < 2; k++) {
        y = panel.t + rh + 14;
        for (p = panelParts[sPanel]; *p != W_NONE; p++) {
            switch (*p) {
            case W_KIND:
                y = PanelRow(W_KIND, y, 150);
                break;
            case W_LEN:
                PanelRow(W_LEN, y, 110);
                e = sCapX + 126 + TextW(StrMit);
                h = TextW(StrGross) + 24;
                SetRect(W_UP, e, y, h, rh + 6);
                SetRect(W_DIG, e + h, y, h, rh + 6);
                y = PanelRow(W_SPEC, y, h);
                SetRect(W_SPEC, e + 2 * h, y - rh - ROW_GAP, h, rh + 6);
                break;
            case W_UP: case W_DIG: case W_SPEC: case W_FBAR:
                break;
            case W_GEN:
                y = PanelRow(W_GEN, y, TextW(StrErzeugen) + 24);
                break;
            case W_FILES:
                y += rh + 2;                            /* Zeile "Sicherungen ..." */
                lists[1].rows = (H < 330) ? 7 : 9;
                h = lists[1].rows * rh + 4;
                SetRect(W_FILES, sCapX, y, w - BAR_W - 4, h);
                SetRect(W_FBAR, sCapX + w - BAR_W, y, BAR_W, h);
                y += h + 8;
                break;
            case W_OK:
                sErrY = y;
                if (sPanel == PN_SETUP || sPanel == PN_MASTER) y += 3 * (rh - 1) + 4;
                else if (sPanel == PN_LOGIN) y += 2 * (rh - 1) + 4;
                else y += (H < 330) ? rh - 2 : rh + 4;
                h = TextW(StrAbbruch) + 28;
                SetRect(W_OK, panel.r - 12 - 2 * h - GAP, y, h, rh + 7);
                break;
            case W_CANCEL:
                SetRect(W_CANCEL, panel.r - 12 - h, y, h, rh + 7);
                break;
            default:
                y = PanelRow(*p, y, w);
            }
        }
        panel.b = y + rh + 7 + 10;
        if (!k) panel.t = (H > panel.b) ? (H - panel.b) / 2 : 0;
    }
    if (sPanel == PN_RESTORE) {
        h = TextW(StrHolen) + 28;
        wr[W_OK].l = wr[W_OK].r - h;
    }
}

static void
PlaceAlert(void)
{
    sword w = (W - 24 < 400) ? W - 24 : 400, h, k;

    if (!sAlert) return;
    Measure(fpt);
    sAlertLines = Wrap(sAlertText, 0, 0, w - 28, rh, 8, 0, FALSE);
    h = (sAlertLines + 1) * rh + rh + 7 + 32;
    alertBox.l = (W - w) / 2;
    alertBox.r = alertBox.l + w;
    alertBox.t = (H - h) / 2;
    alertBox.b = alertBox.t + h;
    k = 80;
    h = alertBox.b - rh - 7 - 10;
    if (sAlertAsk) {
        SetRect(W_YES, W / 2 - k - 6, h, k, rh + 7);
        SetRect(W_NO, W / 2 + 6, h, k, rh + 7);
    } else SetRect(W_YES, (W - k) / 2, h, k, rh + 7);
}

static void
Place(word w, word h)
{
    sword x, y, k, lw, sum;
    word  i;

    W = (sword) w;
    H = (sword) h;
    fpt = (H >= 330 && W >= 560) ? 12 : 10;
    rh = (fpt == 12) ? 17 : 13;
    sPop = 0;
    k = rh + 6;

    /* unten die Knoepfe, gleichmaessig verteilt */
    for (btnPt = fpt; ; btnPt = 10) {
        Measure(btnPt);
        for (sum = 0, i = 0; i < NUM_BTN; i++) sum += BtnWidth(W_BUTTONS + i) + 14;
        if (btnPt == 10 || sum + (NUM_BTN + 1) * GAP <= W) break;
    }
    sum = (W - 2 * GAP - sum - (NUM_BTN - 1) * 4 + 700) / NUM_BTN - 100;   /* so viel bleibt je Knopf */
    if (sum < -8) sum = -8;             /* schmal: weniger Rand */
    if (sum > 24) sum = 24;
    y = H - GAP - k;
    for (x = GAP, i = 0; i < NUM_BTN; i++) {
        sword b = BtnWidth(W_BUTTONS + i) + 14 + sum;
        SetRect(W_BUTTONS + i, x, y, b, k);
        x += b + 4;
    }

    /* links Suche, Art und Liste */
    Measure(fpt);
    lw = W * 7L / 25;
    if (lw < 150) lw = 150;
    if (lw > 260) lw = 260;
    x = GAP + TextW(StrSuchen) + 5;
    SetRect(W_FIND, x, GAP, GAP + lw - x, k);
    SetRect(W_FILTER, GAP, GAP + k + 4, lw, k);
    sum = GAP + 2 * (k + 4) + 2;
    lists[0].rows = (y - GAP - sum - 4) / rh;
    SetRect(W_LIST, GAP, sum, lw - BAR_W - 2, y - GAP - sum);
    SetRect(W_BAR, GAP + lw - BAR_W, sum, BAR_W, y - GAP - sum);

    /* rechts die Ansicht mit vertieftem Rahmen */
    x = GAP + lw + GAP;
    SetRect(W_VIEW, x, GAP, W - GAP - x, y - 2 * GAP);
    view = wr[W_VIEW];
    view.l += 2;
    view.t += 2;
    view.r -= 2;
    view.b -= 2;
    Roll(&lists[0], 0);

    PlacePanel();
    PlaceAlert();
    sFull = TRUE;
}

/***********************************************************************
 *              PaintItem
 ***********************************************************************
 * ZWECK:       Teil i des Fensters zeichnen.
 ***********************************************************************/
static void
PaintItem(word i)
{
    Font((i >= W_BUTTONS && i < W_BUTTONS + NUM_BTN) ? btnPt : fpt);
    if (i < NUM_FIELDS) {
        PaintField(i);
        return;
    }
    if (i >= W_BUTTONS && i < W_BUTTONS + NUM_BTN) {
        Button(i, BtnText(i), FALSE);
        return;
    }
    switch (i) {
    case W_FILTER:  Button(i, StrArten[sFilter], TRUE);             break;
    case W_KIND:    Button(i, StrArten[sEdit.kind], TRUE);          break;
    case W_LIST:    PaintList(&lists[0]);                           break;
    case W_BAR:     PaintBar(&lists[0]);                            break;
    case W_FILES:   PaintList(&lists[1]);                           break;
    case W_FBAR:    PaintBar(&lists[1]);                            break;
    case W_VIEW:
        if (sState == ST_OPEN) PaintCard();
        else PaintDoor();
        break;
    case W_FOOT:    if (sState == ST_OPEN) PaintFoot();             break;
    case W_LEN:     Slider();                                       break;
    case W_UP:      Check(i, StrGross, (sGenSets & GEN_UPPER) != 0);        break;
    case W_DIG:     Check(i, StrZiffern, (sGenSets & GEN_DIGIT) != 0);      break;
    case W_SPEC:    Check(i, StrSonder, (sGenSets & GEN_SPECIAL) != 0);     break;
    case W_GEN:     Button(i, StrErzeugen, FALSE);                  break;
    case W_OK:      Button(i, (sPanel == PN_RESTORE) ? StrHolen : StrOK, FALSE);    break;
    case W_CANCEL:  Button(i, StrAbbruch, FALSE);                   break;
    case W_YES:     Button(i, sAlertAsk ? StrJa : StrOK, FALSE);    break;
    case W_NO:      Button(i, StrNein, FALSE);                      break;
    case W_POP:     PaintPop();                                     break;
    }
}

/* Grundplatte einer Tafel mit blauer Kopfzeile */
static void
Plate(const Rect *q, const char *title)
{
    Frame(q->l - 1, q->t - 1, q->r + 1, q->b + 1, C_BLACK);
    Bevel(q, TRUE, CL_FACE);
    Box(q->l + 4, q->t + 4, q->r - 4, q->t + rh + 6, C_BLUE);
    Font(fpt);
    Label((q->l + q->r - TextW(title)) / 2, q->t + 5 + (rh - fpt - 3) / 2, title, C_WHITE);
}

static void
PaintPanel(void)
{
    static const char *const titles[] = {
        "", StrTLogin, StrTEinrichten, StrTMaster, StrTEdit, StrTHolen
    };
    const byte *p;
    const char *s;
    const Rect *q;

    Plate(&panel, (sPanel == PN_EDIT && sEditNum == MAX_ENTRY) ? StrTNeu : titles[sPanel]);
    for (p = panelParts[sPanel]; *p != W_NONE; p++) {
        q = &wr[*p];
        s = CaptionOf(*p);
        Font(fpt);
        if (s) Label(q->l - 8 - TextW(s), MidY(q, fpt), s, C_BLACK);
        PaintItem(*p);
    }
    Font(fpt);
    if (sPanel == PN_RESTORE) Label(sCapX, wr[W_FILES].t - rh - 2, StrWelche, C_BLACK);
    s = sErr;
    if (!s && (sPanel == PN_SETUP || sPanel == PN_MASTER)) s = StrRat;
    if (s) Wrap(s, panel.l + 12, sErrY, panel.r - panel.l - 24, rh - 1, (wr[W_OK].t - sErrY) / (rh - 2), sErr ? C_RED : C_DARK_GRAY, TRUE);
}

static void
PaintAlert(void)
{
    Plate(&alertBox, T("Passwort-Tresor", "Password Vault"));
    Wrap(sAlertText, alertBox.l + 14, alertBox.t + rh + 16, alertBox.r - alertBox.l - 28, rh, 8, C_BLACK, TRUE);
    PaintItem(W_YES);
    if (sAlertAsk) PaintItem(W_NO);
}

/***********************************************************************
 *              PaintWindow
 ***********************************************************************
 * ZWECK:       Alles Vorgemerkte zeichnen, bei sFull das ganze Fenster.
 ***********************************************************************/
static void
PaintWindow(void)
{
    const Rect *v = &wr[W_VIEW];
    word i, top = TopLayer();

    drawPt = 0;
    if (sFull) {
        Box(0, 0, W, v->t, CL_FACE);        /* Grund, ohne die Ansicht */
        Box(0, v->t, v->l, v->b, CL_FACE);
        Box(v->r, v->t, W, v->b, CL_FACE);
        Box(0, v->b, W, H, CL_FACE);
        Box(v->l, v->t, v->r, v->t + 2, C_DARK_GRAY);
        Box(v->l, v->t, v->l + 2, v->b, C_DARK_GRAY);
        Box(v->l + 2, v->b - 2, v->r, v->b, C_WHITE);
        Box(v->r - 2, v->t + 2, v->r, v->b, C_WHITE);
        Font(fpt);
        Label(GAP, MidY(&wr[W_FIND], fpt), StrSuchen, Enabled(W_FIND) ? C_BLACK : C_DARK_GRAY);
        for (i = 0; i < NUM_MAIN; i++) if (LayerOf(i) == 0 && i != W_FOOT) PaintItem(i);
        if (sPanel) PaintPanel();
        if (sAlert) PaintAlert();
        if (sPop) PaintPop();
    } else {
        for (i = 0; i < NUM_ITEMS; i++) {
            /* Was unter einer Tafel liegt, kommt dran, wenn sie zugeht. Nur das
             * aufgeklappte Teil selbst darf sich auch darunter aendern. */
            if (dirt[i] && LayerOf(i) == top && Used(i)) PaintItem(i);
        }
        if (DoorVisible()) {
            if (DoorMoved()) DrawDoorChanges();
            if (shownState != sState) PaintDoorText();
        }
    }
    memset(dirt, 0, sizeof(dirt));
    sFull = sDirt = FALSE;
}
