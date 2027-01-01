/***********************************************************************
 *
 *  PROJEKT:   Passwort-Tresor fuer GeoWorks 1.*
 *  DATEI:     trbild.c  -  die Tresortuer
 *
 *  Das Bild entsteht stueckweise in einem eigenen Speicherblock, ein Byte
 *  je Punkt, und kommt dann mit einem einzigen GrDrawBitmap auf den
 *  Bildschirm. So flackert nichts.
 *
 *      ComposeDoor(l, t, r, b)     dieses Rechteck des Fensters neu malen
 *      DoorScene()                 malt alles; was ausserhalb des Stuecks
 *                                  liegt, schneidet Span() ab
 *
 *  Das Handrad dreht sich, waehrend der Schluessel berechnet wird, und die
 *  Lampen rundherum zeigen, wie weit die Rechnung ist.
 *
 ***********************************************************************/

#define CANVAS_MAX  32000U      /* groesstes Stueck in Bytes */
#define BM_HEAD     6           /* Bitmap-Kopf: Breite, Hoehe, Art */
#define NUM_LAMPS   24
#define LEAF_ALL    40          /* Tuerblatt ganz zu */

static word        sCanvas;             /* Handle: Bitmap-Kopf und Punkte */
static byte __far *cvP;                 /* erster Punkt */
static sword       cvL, cvT, cvR, cvB;  /* Stueck, r/b ausschliesslich */
static word        cvW;                 /* Bytes je Zeile */

static sword   doorX, doorY, doorR;     /* Mitte und Halbmesser der Tuer */
static Rect    doorBox;                 /* der ganze Tresor mit Lampen */
static word    sAngle;                  /* Stellung des Handrads, 0..95 */
static word    sLamps;                  /* so viele Lampen leuchten */
static sword   sLeaf = LEAF_ALL;        /* Breite des Tuerblatts, 0 = offen */
static word    shownAngle, shownLamps;  /* das ist auf dem Bildschirm */
static sword   shownLeaf;

/* ---------- Malen im Speicher ---------- */

/* Punkte l .. r-1 der Zeile y */
static void
Span(sword y, sword l, sword r, byte col)
{
    if (y < cvT || y >= cvB) return;
    if (l < cvL) l = cvL;
    if (r > cvR) r = cvR;
    if (l < r) FillFar(cvP + (word) (y - cvT) * cvW + (word) (l - cvL), col, r - l);
}

static void
Block(sword l, sword t, sword r, sword b, byte col)
{
    if (t < cvT) t = cvT;
    if (b > cvB) b = cvB;
    for (; t < b; t++) Span(t, l, r, col);
}

/* Ganzzahlige Wurzel */
static word
Root(word v)
{
    word r = 0, bit = 0x4000, t;

    while (bit > v) bit >>= 2;
    for (; bit; bit >>= 2) {
        t = r + bit;
        r >>= 1;
        if (v >= t) {
            v -= t;
            r += bit;
        }
    }
    return r;
}

/* Gefuellte Ellipse um x, y; ry hoechstens 250 */
static void
Oval(sword x, sword y, sword rx, sword ry, byte col)
{
    sword i, w;

    if (ry < 1 || y + ry < cvT || y - ry >= cvB || x + rx < cvL || x - rx >= cvR) return;
    for (i = -ry; i <= ry; i++) {
        if (y + i < cvT || y + i >= cvB) continue;
        w = (sword) Root((word) ry * (word) ry + ry - (word) (i * i));
        if (rx != ry) w = (sword) ((dword) (word) w * (word) rx / (word) ry);
        Span(y + i, x - w, x + w + 1, col);
    }
}

/* Abgerundeter Kasten */
static void
Rounded(sword l, sword t, sword r, sword b, sword k, byte col)
{
    sword i, d;

    for (i = 0; i < k; i++) {
        d = k - (sword) Root((word) (k * k - (k - i - 1) * (k - i - 1)));
        Span(t + i, l + d, r - d, col);
        Span(b - 1 - i, l + d, r - d, col);
    }
    Block(l, t + k, r, b - k, col);
}

/* Dicke Linie aus kleinen Kaesten, Breite 2 * k + 1 */
static void
Bar(sword x1, sword y1, sword x2, sword y2, sword k, byte col)
{
    sword dx = x2 - x1, dy = y2 - y1, n = dx < 0 ? -dx : dx, m = dy < 0 ? -dy : dy, i, x, y;

    if (m > n) n = m;
    if (!n) n = 1;
    for (i = 0; i <= n; i++) {
        x = x1 + (sword) ((sdword) dx * i / n);
        y = y1 + (sword) ((sdword) dy * i / n);
        Block(x - k, y - k, x + k + 1, y + k + 1, col);
    }
}

/* ---------- Winkel: der Kreis hat 96 Schritte ---------- */

/* Sinus des ersten Viertels, mal 127 */
static const byte sineTab[25] = {
    0, 8, 17, 25, 33, 41, 49, 56, 64, 71, 77, 84, 90,
    95, 101, 106, 110, 114, 117, 120, 123, 125, 126, 127, 127
};

static sword
SinMul(sword r, word a)
{
    sword s = 1;

    a %= 96;
    if (a >= 48) {
        a -= 48;
        s = -1;
    }
    return s * (r * (sword) sineTab[a <= 24 ? a : 48 - a] / 127);
}
#define CosMul(r, a)    SinMul(r, (a) + 24)

/* ---------- der Tresor ---------- */

/* Aus dem Rechteck der Ansicht ausrechnen, wie gross die Tuer wird */
static void
DoorLayout(const Rect *v)
{
    sword w = v->r - v->l, h = v->b - v->t;

    doorX = v->l + w / 2;
    doorY = v->t + h / 2 - 1;
    doorR = ((h < w) ? h : w) / 2 - 34;
    if (doorR > 150) doorR = 150;
    if (doorR < 30) doorR = 30;
    doorBox.l = doorX - doorR - 28;
    doorBox.r = doorX + doorR + 28;
    doorBox.t = doorY - doorR - 22;
    doorBox.b = doorY + doorR + 30;
}

/* x-Abstand v auf dem schraeg stehenden Tuerblatt */
#define NARROW(v)   ((sword) ((v) * sLeaf / LEAF_ALL))

static void
DoorScene(void)
{
    sword R = doorR, x, r, ring, w, px, py;
    word  i, a;

    Block(cvL, cvT, cvR, cvB, C_WHITE);                         /* Wand */
    for (i = 0; i < 2; i++) {                                   /* Fuesse */
        x = doorX + (i ? R - 2 : -R - 18);
        Block(x, doorBox.b - 10, x + 20, doorBox.b, C_BLACK);
    }
    Rounded(doorBox.l, doorBox.t, doorBox.r, doorBox.b - 8, 10, C_BLACK);
    Rounded(doorBox.l + 2, doorBox.t + 2, doorBox.r - 2, doorBox.b - 10, 9, C_DARK_GRAY);
    for (i = 0; i < NUM_LAMPS; i++) {                           /* Lampen */
        a = i * 96 / NUM_LAMPS;
        Oval(doorX + SinMul(R + 13, a), doorY - CosMul(R + 13, a), 3, 3,
             (i < sLamps) ? C_LIGHT_GREEN : C_BLACK);
    }
    Oval(doorX, doorY, R + 4, R + 4, C_BLACK);                  /* Oeffnung */

    if (sLeaf < LEAF_ALL) {         /* innen: Faecher mit goldenen Barren */
        r = R - 2;
        for (i = 0; i < 3; i++) {
            py = doorY - R / 3 + (sword) i * (R / 2);
            w = (sword) Root((word) (r * r - (py - doorY) * (py - doorY)));
            Block(doorX - w, py, doorX + w, py + 4, C_BROWN);
            for (x = doorX - R / 2; x < doorX + R / 2 - 8; x += R / 4 + 1) {
                Block(x, py - R / 10 - 2, x + R / 5, py, C_YELLOW);
                Block(x, py - 2, x + R / 5, py, C_BROWN);
            }
        }
    }
    if (sLeaf < 2) return;

    /* Tuerblatt, links angeschlagen */
    x = doorX - R + NARROW(R);
    Oval(x, doorY, NARROW(R), R, C_LIGHT_GRAY);
    Oval(x + NARROW(1), doorY + 1, NARROW(R - 3), R - 3, C_DARK_GRAY);      /* Kante */
    Oval(x, doorY, NARROW(R - 3), R - 3, C_LIGHT_GRAY);
    for (i = 0; i < 12; i++) {                                  /* Nieten */
        a = i * 8 + 4;
        Oval(x + NARROW(SinMul(R - 11, a)), doorY - CosMul(R - 11, a), 2, 2, C_DARK_GRAY);
    }
    /* Handrad */
    r = R * 5 / 9;
    ring = R * 10 / 27;
    Oval(x, doorY, NARROW(r + 8), r + 8, C_WHITE);
    Oval(x, doorY, NARROW(ring + 2) + 1, ring + 2, C_BLACK);
    Oval(x, doorY, NARROW(ring - 2), ring - 2, C_WHITE);
    for (i = 0; i < 5; i++) {
        a = sAngle + i * 96 / 5;
        px = x + NARROW(SinMul(r, a));
        py = doorY - CosMul(r, a);
        Bar(x, doorY, px, py, 1, C_BLACK);
        Oval(px, py, NARROW(5) + 1, 6, C_BLACK);
        Oval(px, py, NARROW(4) + 1, 5, C_YELLOW);
    }
    Oval(x, doorY, NARROW(11), 11, C_BLACK);
    Oval(x, doorY, NARROW(5), 5, C_YELLOW);
    /* Scharniere */
    Block(doorX - R - 9, doorY - R / 3 - 9, doorX - R + 5, doorY - R / 3 + 9, C_BLACK);
    Block(doorX - R - 9, doorY + R / 3 - 9, doorX - R + 5, doorY + R / 3 + 9, C_BLACK);
}

/* Das Rechteck l..b des Fensters neu malen, in so vielen Streifen wie noetig */
static void
ComposeDoor(sword l, sword t, sword r, sword b)
{
    word seg, rows;
    word __far *head;

    l &= ~1;
    r = (r + 1) & ~1;
    if (l >= r || t >= b) return;
    seg = KLock(sCanvas);
    head = MK_FP(seg, 0);
    cvP = MK_FP(seg, BM_HEAD);
    cvL = l;
    cvR = r;
    cvW = r - l;
    rows = CANVAS_MAX / cvW;
    for (; t < b; t = cvB) {
        cvT = t;
        cvB = ((word) (b - t) > rows) ? t + (sword) rows : b;
        DoorScene();
        head[0] = cvW;
        head[1] = cvB - cvT;
        head[2] = 0x0100;               /* ungepackt, 4 Bit je Punkt */
        PackNibbles(cvP, cvW / 2 * (word) (cvB - cvT));
        KDrawBitmap(l, t, seg);
    }
    KUnlock(sCanvas);
}

/* Den ganzen Tresor zeichnen */
static void
DrawDoor(void)
{
    ComposeDoor(doorBox.l, doorBox.t, doorBox.r, doorBox.b);
    shownAngle = sAngle;
    shownLamps = sLamps;
    shownLeaf = sLeaf;
}

static Boolean
DoorMoved(void)
{
    return shownAngle != sAngle || shownLamps != sLamps || shownLeaf != sLeaf;
}

/* Nur zeichnen, was sich an der Tuer bewegt hat */
static void
DrawDoorChanges(void)
{
    sword x, y, r;
    word  i, a, lo, hi;

    if (shownLeaf != sLeaf) {
        r = doorR + 10;
        ComposeDoor(doorX - r, doorY - r, doorX + r + 1, doorY + r + 1);
    } else if (shownAngle != sAngle) {
        r = doorR * 5 / 9 + 9;
        ComposeDoor(doorX - r, doorY - r, doorX + r + 1, doorY + r + 1);
    }
    if (shownLamps != sLamps) {
        lo = (shownLamps < sLamps) ? shownLamps : sLamps;
        hi = (shownLamps < sLamps) ? sLamps : shownLamps;
        for (i = lo; i < hi && i < NUM_LAMPS; i++) {
            a = i * 96 / NUM_LAMPS;
            x = doorX + SinMul(doorR + 13, a);
            y = doorY - CosMul(doorR + 13, a);
            ComposeDoor(x - 4, y - 4, x + 5, y + 5);
        }
    }
    shownAngle = sAngle;
    shownLamps = sLamps;
    shownLeaf = sLeaf;
}
