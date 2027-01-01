/***********************************************************************
 *
 *  PROJEKT:   Passwort-Tresor fuer GeoWorks 1.*
 *  DATEI:     trkrypto.c  -  Verschluesselung und Zufall
 *
 *  Nichts Selbsterfundenes, sondern die veroeffentlichten Verfahren, und
 *  zwar genau so wie im Passwort-Tresor fuer FreeGEOS:
 *    SHA-256        Pruefsumme                         (FIPS 180-4)
 *    HMAC-SHA-256   Pruefsumme mit Schluessel          (RFC 2104)
 *    PBKDF2         Schluessel aus dem Hauptpasswort   (RFC 8018)
 *    ChaCha20       Verschluesselung                   (RFC 8439)
 *  Die innersten Schleifen stehen in Assembler in sha.inc.
 *
 *  Alle Puffer sind statisch. Sie liegen damit in der Code-Ressource, und
 *  die ist fest (HF_FIXED): GEOS lagert sie nie auf die Platte aus.
 *
 ***********************************************************************/

#define HASH_LEN     32                     /* Laenge von SHA-256 */
#define KEY_LEN      32                     /* Schluessel von ChaCha20 */
#define NONCE_LEN    12
#define SALT_LEN     16

/* aus sha.inc */
extern dword shaW[64];
extern byte  cpu386;
void __cdecl CpuTest(void);
void __cdecl ShaBlock(dword *h);
void __cdecl SwapCopy(void *d, const void *s, word n);
void __cdecl ChaRounds(dword *x);

/* Speicher loeschen. Ueber volatile, damit der Compiler das Loeschen nicht
 * wegkuerzt, wenn der Puffer danach nicht mehr gelesen wird. */
static void
Wipe(void *p, word n)
{
    volatile byte *b = (volatile byte *) p;

    while (n--) *b++ = 0;
}

/* Vergleich in immer gleicher Zeit, egal wo der erste Unterschied liegt */
static Boolean
SameBytes(const byte *a, const byte *b, word n)
{
    byte diff = 0;

    while (n--) diff |= *a++ ^ *b++;
    return diff == 0;
}

/* ---------- SHA-256 ---------- */

typedef struct {
    dword h[8];                             /* Zwischenstand */
    dword total;                            /* Zahl der Bytes bisher */
    byte  buf[64];                          /* angefangener Block */
} TSha;

static const dword shaInit[8] = {
    0x6a09e667UL, 0xbb67ae85UL, 0x3c6ef372UL, 0xa54ff53aUL,
    0x510e527fUL, 0x9b05688cUL, 0x1f83d9abUL, 0x5be0cd19UL
};

static void
ShaStart(TSha *s)
{
    memcpy(s->h, shaInit, sizeof(shaInit));
    s->total = 0;
}

/* n Bytes anhaengen */
static void
ShaAdd(TSha *s, const void *data, word n)
{
    const byte *p = (const byte *) data;
    word        have = (word) s->total & 63, part;

    s->total += n;
    while (n) {
        part = 64 - have;
        if (part > n) part = n;
        memcpy(s->buf + have, p, part);
        p += part;
        n -= part;
        have += part;
        if (have == 64) {
            SwapCopy(shaW, s->buf, 16);
            ShaBlock(s->h);
            have = 0;
        }
    }
}

/* Auffuellen und Ergebnis (HASH_LEN Bytes) liefern */
static void
ShaEnd(TSha *s, byte *out)
{
    word have = (word) s->total & 63;

    s->buf[have++] = 0x80;
    if (have > 56) {
        memset(s->buf + have, 0, 64 - have);
        SwapCopy(shaW, s->buf, 16);
        ShaBlock(s->h);
        have = 0;
    }
    memset(s->buf + have, 0, 64 - have);
    SwapCopy(shaW, s->buf, 16);
    shaW[14] = s->total >> 29;
    shaW[15] = s->total << 3;
    ShaBlock(s->h);
    SwapCopy(out, s->h, 8);
    Wipe(s, sizeof(*s));
}

/* ---------- HMAC ---------- */

typedef struct {
    TSha in, out;                           /* innere und aeussere Summe */
} THmac;

static void
HmacStart(THmac *m, const byte *key, word keyLen)
{
    static byte k[64];
    word i;

    memset(k, 0, sizeof(k));
    if (keyLen > 64) {                      /* lange Schluessel verkuerzen */
        ShaStart(&m->in);
        ShaAdd(&m->in, key, keyLen);
        ShaEnd(&m->in, k);
    } else {
        memcpy(k, key, keyLen);
    }
    for (i = 0; i < 64; i++) k[i] ^= 0x36;
    ShaStart(&m->in);
    ShaAdd(&m->in, k, 64);
    for (i = 0; i < 64; i++) k[i] ^= 0x36 ^ 0x5c;
    ShaStart(&m->out);
    ShaAdd(&m->out, k, 64);
    Wipe(k, sizeof(k));
}

static void
HmacAdd(THmac *m, const void *data, word n)
{
    ShaAdd(&m->in, data, n);
}

static void
HmacEnd(THmac *m, byte *out)
{
    static byte h[HASH_LEN];

    ShaEnd(&m->in, h);
    ShaAdd(&m->out, h, HASH_LEN);
    ShaEnd(&m->out, out);
    Wipe(h, sizeof(h));
}

/* alles in einem Aufruf */
static void
Hmac(const byte *key, word keyLen, const void *data, word n, byte *out)
{
    static THmac m;

    HmacStart(&m, key, keyLen);
    HmacAdd(&m, data, n);
    HmacEnd(&m, out);
}

/***********************************************************************
 *              PBKDF2
 ***********************************************************************
 * ZWECK:       Aus dem Hauptpasswort den Schluessel berechnen. Die vielen
 *              Durchgaenge machen jedes Probieren eines Passworts teuer.
 * VORGEHEN:    KdfBegin() legt los, KdfRun() rechnet ein paar Durchgaenge
 *              weiter, am Ende liefert KdfEnd() den Schluessel. Dazwischen
 *              kann sich die Tresortuer bewegen. Die ersten Bloecke der
 *              beiden HMAC-Summen haengen nur vom Passwort ab; sie werden
 *              einmal berechnet und aufgehoben, jeder Durchgang braucht
 *              dann nur zwei Bloecke statt vier.
 ***********************************************************************/
static dword   kIn[8], kOut[8], kU[8], kSum[8];
static dword   kDone, kAll;             /* Durchgaenge: fertig, insgesamt */

static void
KdfBegin(const char *pw, word pwLen, const byte *salt, dword rounds)
{
    static THmac m;
    static byte  one[4] = { 0, 0, 0, 1 };   /* Nummer des Ausgabeblocks */
    static byte  first[HASH_LEN];

    HmacStart(&m, (const byte *) pw, pwLen);
    memcpy(kIn, m.in.h, sizeof(kIn));
    memcpy(kOut, m.out.h, sizeof(kOut));
    HmacAdd(&m, salt, SALT_LEN);
    HmacAdd(&m, one, 4);
    HmacEnd(&m, first);
    SwapCopy(kU, first, 8);
    memcpy(kSum, kU, sizeof(kSum));
    Wipe(first, sizeof(first));
    kDone = 1;
    kAll = rounds;
}

/* kU ist die ganze Nachricht (32 Byte nach dem 64-Byte-Schluesselblock);
 * start = aufgehobener Stand danach. Ergebnis wieder in kU. */
static void
KdfHalf(const dword *start)
{
    memcpy(shaW, kU, sizeof(kU));
    shaW[8] = 0x80000000UL;
    memset(shaW + 9, 0, 6 * 4);
    shaW[15] = (64 + 32) * 8;
    memcpy(kU, start, sizeof(kU));
    ShaBlock(kU);
}

/* bis zu n Durchgaenge weiter. RUECKGABE: TRUE = fertig */
static Boolean
KdfRun(word n)
{
    word *s, *u, i;

    while (n-- && kDone < kAll) {
        KdfHalf(kIn);
        KdfHalf(kOut);
        s = (word *) kSum;
        u = (word *) kU;
        for (i = 16; i; i--) *s++ ^= *u++;
        kDone++;
    }
    return kDone >= kAll;
}

static void
KdfWipe(void)
{
    Wipe(kIn, sizeof(kIn));
    Wipe(kOut, sizeof(kOut));
    Wipe(kU, sizeof(kU));
    Wipe(kSum, sizeof(kSum));
    Wipe(shaW, sizeof(shaW));
    kDone = kAll = 0;
}

static void
KdfEnd(byte *out)
{
    SwapCopy(out, kSum, 8);
    KdfWipe();
}

/***********************************************************************
 *              ChaCha20
 ***********************************************************************
 * ZWECK:       Ver- oder entschluesseln (beides ist dasselbe: XOR mit dem
 *              Schluesselstrom), direkt im Puffer.
 * VORGEHEN:    ChaStart() setzt Schluessel und Nonce, ChaAdd() bearbeitet
 *              das naechste Stueck. Jedes Stueck ausser dem letzten muss
 *              durch 64 teilbar sein; Kopf (64) und Eintraege (320) sind es.
 *              Der Blockzaehler beginnt wie in RFC 8439 bei 1.
 ***********************************************************************/
static dword   chaS[16], chaX[16];

static void
ChaStart(const byte *key, const byte *nonce)
{
    chaS[0] = 0x61707865UL;
    chaS[1] = 0x3320646eUL;
    chaS[2] = 0x79622d32UL;
    chaS[3] = 0x6b206574UL;
    memcpy(&chaS[4], key, KEY_LEN);
    chaS[12] = 1;
    memcpy(&chaS[13], nonce, NONCE_LEN);
}

static void
ChaAdd(byte *data, word n)
{
    byte *k;
    word  i;

    while (n) {
        memcpy(chaX, chaS, sizeof(chaX));
        ChaRounds(chaX);
        for (i = 0; i < 16; i++) chaX[i] += chaS[i];
        k = (byte *) chaX;
        for (i = 64; i && n; i--, n--) *data++ ^= *k++;
        chaS[12]++;
    }
}

static void
ChaEnd(void)
{
    Wipe(chaS, sizeof(chaS));
    Wipe(chaX, sizeof(chaX));
}

/* ---------- Zufall ---------- */

/* GEOS hat keinen Zufallsgenerator fuer solche Zwecke. Der Tresor sammelt
 * darum selbst: Jede Mausbewegung und jeder Tastendruck wird mit dem Stand
 * des Zeitgeberbausteins (1,19 MHz) in diesen Vorrat eingerechnet. */
static byte    sPool[HASH_LEN];

/* Daten in den Vorrat einruehren */
static void
PoolMix(const void *data, word n)
{
    static TSha s;

    ShaStart(&s);
    ShaAdd(&s, sPool, sizeof(sPool));
    ShaAdd(&s, data, n);
    ShaEnd(&s, sPool);
}

/* n zufaellige Bytes (hoechstens HASH_LEN) entnehmen. Danach wird der
 * Vorrat weitergedreht, aus ihm laesst sich also nicht zurueckrechnen,
 * was schon entnommen wurde. */
static void
PoolGet(byte *out, word n)
{
    static byte h[HASH_LEN];

    Hmac(sPool, sizeof(sPool), "Ausgabe", 7, h);
    memcpy(out, h, n);
    Hmac(sPool, sizeof(sPool), "Weiter", 6, h);
    memcpy(sPool, h, sizeof(sPool));
    Wipe(h, sizeof(h));
}

/* gleichverteilte Zahl 0 .. n-1 (n hoechstens 256); Werte am oberen Rand,
 * die einzelne Zahlen bevorzugen wuerden, werden verworfen */
static word
PoolNumber(word n)
{
    static byte b;

    do {
        PoolGet(&b, 1);
    } while (b >= 256 / n * n);
    return b % n;
}

/* Den genauen Zeitpunkt eines Ereignisses (Maus, Taste) einrechnen;
 * a, b = zusaetzliche Werte, z. B. die Mausposition */
static void
MixEvent(word a, word b)
{
    static struct { dword ticks; word pit, a, b; } ev;

    ev.ticks = KTicks();
    ev.pit = KPit();
    ev.a = a;
    ev.b = b;
    PoolMix(&ev, sizeof(ev));
}
