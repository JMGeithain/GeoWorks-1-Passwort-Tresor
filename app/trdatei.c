/***********************************************************************
 *
 *  PROJEKT:   Passwort-Tresor fuer GeoWorks 1.*
 *  DATEI:     trdatei.c  -  Eintraege im Speicher, Tresordatei, Sicherung
 *
 *  Die Eintraege liegen in Bloecken zu je BLOCK_N Stueck, damit GeoWorks
 *  nicht auf einmal 64 KByte am Stueck finden muss. sOrder[i] sagt, auf
 *  welchem Platz der i-te Eintrag nach dem Alphabet steht.
 *
 ***********************************************************************/

/* ---------- Text zusammensetzen ---------- */

/* Zahl an einen Text anhaengen, two: mindestens zweistellig */
static void
AddNum(char *d, word v, Boolean two)
{
    static char z[6];
    word n = 5;

    z[5] = 0;
    do {
        z[--n] = (char) ('0' + v % 10);
        v /= 10;
    } while (v);
    if (two && n == 4) z[--n] = '0';
    strcat(d, z + n);
}

/* Kleinbuchstabe zu c, auch fuer Umlaute im GEOS-Zeichensatz */
static byte
Lower(byte c)
{
    if (c >= 'A' && c <= 'Z') return c + 32;
    switch (c) {
    case 0x80:  return 0x8a;            /* Ae Oe Ue */
    case 0x85:  return 0x9a;
    case 0x86:  return 0x9f;
    case 0x81:  return 0x8c;            /* A mit Kringel, C mit Haken ... */
    case 0x82:  return 0x8d;
    case 0x83:  return 0x8e;
    case 0x84:  return 0x96;
    }
    return c;
}

/* Kommt a im Alphabet vor b? Gross und klein gelten gleich, Umlaute stehen
 * bei ihrem Grundbuchstaben. */
static Boolean
Before(const char *a, const char *b)
{
    byte x, y;

    for (;; a++, b++) {
        x = Lower(*a);
        y = Lower(*b);
        x = (x == 0x8a) ? 'a' : (x == 0x9a) ? 'o' : (x == 0x9f) ? 'u' : (x == 0xa7) ? 's' : x;
        y = (y == 0x8a) ? 'a' : (y == 0x9a) ? 'o' : (y == 0x9f) ? 'u' : (y == 0xa7) ? 's' : y;
        if (x != y) return x < y;
        if (!x) return FALSE;
    }
}

/* ---------- Eintraege im Speicher ---------- */

/* Eintrag auf Platz slot holen bzw. ablegen */
static void
ReadSlot(word slot, TEntry *e)
{
    word h = sBlocks[slot / BLOCK_N];

    CopyFar((byte __far *) e, MK_FP(KLock(h), slot % BLOCK_N * sizeof(TEntry)), sizeof(TEntry));
    KUnlock(h);
}

static void
WriteSlot(word slot, const TEntry *e)
{
    word h = sBlocks[slot / BLOCK_N];

    CopyFar(MK_FP(KLock(h), slot % BLOCK_N * sizeof(TEntry)), (const byte __far *) e, sizeof(TEntry));
    KUnlock(h);
}

/* Kopie des n-ten Eintrags; der Aufrufer loescht sie mit Wipe */
static void
GetEntry(word n, TEntry *e)
{
    ReadSlot(sOrder[n], e);
}

/* Platz fuer n Eintraege schaffen; FALSE, wenn der Speicher fehlt */
static Boolean
MakeRoom(word n)
{
    word i;

    for (i = 0; i * BLOCK_N < n; i++) {
        if (!sBlocks[i]) sBlocks[i] = KAlloc(BLOCK_N * sizeof(TEntry));
        if (!sBlocks[i]) return FALSE;
    }
    return TRUE;
}

/* n-ten Eintrag entfernen. Der auf dem letzten Platz kommt in die Luecke. */
static void
RemoveEntry(word n)
{
    static TEntry e;
    word slot = sOrder[n], i;

    sCount--;
    for (i = n; i < sCount; i++) sOrder[i] = sOrder[i + 1];
    if (slot != sCount) {
        ReadSlot(sCount, &e);
        WriteSlot(slot, &e);
        for (i = 0; i < sCount; i++) if (sOrder[i] == sCount) sOrder[i] = (byte) slot;
    }
    Wipe(&e, sizeof(e));
    WriteSlot(sCount, &e);
}

/* Eintrag nach dem Alphabet einsortieren (Platz muss da sein); liefert
 * seine Nummer */
static word
InsertEntry(const TEntry *e)
{
    static TEntry o;
    word n = sCount, i;

    while (n) {
        GetEntry(n - 1, &o);
        if (!Before(e->title, o.title)) break;
        n--;
    }
    Wipe(&o, sizeof(o));
    for (i = sCount; i > n; i--) sOrder[i] = sOrder[i - 1];
    sOrder[n] = (byte) sCount;
    WriteSlot(sCount, e);
    sCount++;
    return n;
}

/* Klartext und Schluessel ueberschreiben und freigeben */
static void
ForgetData(void)
{
    word i;

    for (i = 0; i < NUM_BLOCKS; i++) {
        if (!sBlocks[i]) continue;
        FillFar(MK_FP(KLock(sBlocks[i]), 0), 0, BLOCK_N * sizeof(TEntry));
        KUnlock(sBlocks[i]);
        KFree(sBlocks[i]);
        sBlocks[i] = 0;
    }
    sCount = 0;
    Wipe(sKey, sizeof(sKey));
    Wipe(&sEdit, sizeof(sEdit));
}

/* ---------- Dateien ---------- */

static byte    ioBuf[1024];             /* zum Kopieren; nie Klartext */

static Boolean
FileThere(const char *name)
{
    word f = KOpen(DIR_DOC, name, FALSE);

    if (!f) return FALSE;
    KClose(f);
    return TRUE;
}

/* Datei in DOCUMENT kopieren. Eine unvollstaendige Kopie wird geloescht. */
static Boolean
CopyFile(const char *from, const char *to)
{
    word    f, g, n;
    dword   left;
    Boolean ok = FALSE;

    f = KOpen(DIR_DOC, from, FALSE);
    if (!f) return FALSE;
    left = KSize(f);
    g = KOpen(DIR_DOC, to, TRUE);
    if (g) {
        for (ok = TRUE; ok && left; left -= n) {
            n = (left > sizeof(ioBuf)) ? sizeof(ioBuf) : (word) left;
            ok = KRead(f, ioBuf, n) == n && KWrite(g, ioBuf, n);
        }
        if (!KClose(g)) ok = FALSE;
        if (!ok) KDelete(DIR_DOC, to);
    }
    KClose(f);
    return ok;
}

/* Kopf lesen und auf Unsinn pruefen (f ist offen und steht am Anfang).
 * Danach ist sicher: size passt zur Dateilaenge und in den Speicher. */
static Boolean
ReadHead(word f, THead *h)
{
    static const char magic[] = "PWTRESOR";

    return KRead(f, h, sizeof(THead)) == sizeof(THead) &&
           SameBytes((byte *) h->magic, (const byte *) magic, 8) &&
           h->version == 1 && h->method == 1 &&
           h->rounds >= KDF_MIN && h->rounds <= KDF_MAX &&
           h->size >= VAULT_SIZE(0) && h->size <= VAULT_SIZE(MAX_ENTRY) &&
           (h->size - VAULT_SIZE(0)) % sizeof(TEntry) == 0;
}

/* Kopf der Datei name nach h lesen; FALSE: keine heile Tresordatei */
static Boolean
CheckFile(const char *name, THead *h)
{
    word    f = KOpen(DIR_DOC, name, FALSE);
    dword   len;
    Boolean ok;

    if (!f) return FALSE;
    len = KSize(f);
    ok = ReadHead(f, h) && len == (dword) sizeof(THead) + h->size + HASH_LEN;
    KClose(f);
    return ok;
}

/***********************************************************************
 *              InstallNew
 ***********************************************************************
 * ZWECK:       TRESOR.NEU zur gueltigen Tresordatei machen; die bisherige
 *              wird zu TRESOR.BAK.
 * VORGEHEN:    Kopiert wird, nicht umbenannt: GeoWorks 1 hat dafuer keinen
 *              belegten Kernelaufruf. Die Reihenfolge sorgt dafuer, dass
 *              immer mindestens eine ganze Datei da ist; faellt der Strom
 *              beim letzten Kopieren aus, hilft VaultExists() mit
 *              TRESOR.NEU.
 * RUECKGABE:   FALSE = ging nicht, der bisherige Stand gilt weiter
 ***********************************************************************/
static Boolean
InstallNew(void)
{
    static THead h;

    /* eine beschaedigte Datei soll die letzte gute nicht verdraengen */
    if (CheckFile(FILE_VAULT, &h) && !CopyFile(FILE_VAULT, FILE_OLD)) return FALSE;
    if (!CopyFile(FILE_NEW, FILE_VAULT)) {
        CopyFile(FILE_OLD, FILE_VAULT);
        return FALSE;
    }
    KDelete(DIR_DOC, FILE_NEW);
    return TRUE;
}

/* Gibt es eine Tresordatei? Nach einem Stromausfall beim Speichern wird hier
 * aufgeraeumt. */
static Boolean
VaultExists(void)
{
    static THead h;

    if (CheckFile(FILE_NEW, &h) && !CheckFile(FILE_VAULT, &h)) {
        if (CopyFile(FILE_NEW, FILE_VAULT)) KDelete(DIR_DOC, FILE_NEW);
    }
    if (!FileThere(FILE_VAULT) && CheckFile(FILE_OLD, &h)) CopyFile(FILE_OLD, FILE_VAULT);
    return FileThere(FILE_VAULT);
}

/* Aus sKey die beiden Arbeitsschluessel ableiten: einen zum Verschluesseln
 * und einen fuer die Pruefsumme. */
static byte    encKey[KEY_LEN], macKey[KEY_LEN];
static byte    sum[HASH_LEN], seal[HASH_LEN];
static THmac   fileMac;
static union {                          /* ein Stueck der Datei */
    TEntry e;
    struct {
        byte seed[32];                  /* Startwert fuer den Zufall */
        word count;                     /* Zahl der Eintraege */
        byte spare[30];
    } v;
} part;

static void
WorkKeys(void)
{
    Hmac(sKey, KEY_LEN, "Tresor Inhalt", 13, encKey);
    Hmac(sKey, KEY_LEN, "Tresor Siegel", 13, macKey);
    HmacStart(&fileMac, macKey, KEY_LEN);
    HmacAdd(&fileMac, &sHead, sizeof(sHead));
    ChaStart(encKey, sHead.nonce);
}

static void
WorkDone(void)
{
    ChaEnd();
    Wipe(encKey, sizeof(encKey));
    Wipe(macKey, sizeof(macKey));
    Wipe(&fileMac, sizeof(fileMac));
    Wipe(&part, sizeof(part));
}

/***********************************************************************
 *              LoadVault
 ***********************************************************************
 * ZWECK:       Tresordatei mit sKey entschluesseln. sHead ist gelesen.
 * RUECKGABE:   LV_...
 * VORGEHEN:    Die Datei wird stueckweise gelesen, in das Siegel (HMAC)
 *              eingerechnet und entschluesselt. Erst wenn am Ende das Siegel
 *              stimmt, gilt der Inhalt; sonst wird alles wieder geloescht.
 *              Ein falsches Passwort ergibt ein falsches Siegel, genauso wie
 *              jede Veraenderung an der Datei.
 ***********************************************************************/
#define LV_OK        0
#define LV_WRONG     1                  /* Passwort falsch oder Datei */
#define LV_MEMORY    2

static word
LoadVault(void)
{
    static THead h;
    word    n = (sHead.size - VAULT_SIZE(0)) / sizeof(TEntry), f, i, k, count = 0;
    Boolean ok = FALSE;

    if (!MakeRoom(n)) {
        ForgetData();
        return LV_MEMORY;
    }
    f = KOpen(DIR_DOC, FILE_VAULT, FALSE);
    if (f) {
        ok = ReadHead(f, &h) && SameBytes((byte *) &h, (byte *) &sHead, sizeof(h));
        WorkKeys();
        for (i = 0; ok && i <= n; i++) {        /* 0 = Vorspann, dann Eintraege */
            k = i ? sizeof(TEntry) : VAULT_SIZE(0);
            ok = KRead(f, &part, k) == k;
            HmacAdd(&fileMac, &part, k);
            ChaAdd((byte *) &part, k);
            if (i) WriteSlot(i - 1, &part.e);
            else {
                count = part.v.count;
                memcpy(sum, part.v.seed, 32);
            }
        }
        if (ok) ok = KRead(f, seal, HASH_LEN) == HASH_LEN;
        KClose(f);
        if (ok) {
            PoolMix(sum, 32);
            HmacEnd(&fileMac, sum);
            ok = SameBytes(sum, seal, HASH_LEN) && count == n;
        }
        WorkDone();
        Wipe(sum, sizeof(sum));
    }
    if (!ok) {
        ForgetData();
        return LV_WRONG;
    }
    /* Die Datei ist schon sortiert, unter FreeGEOS aber nach dessen Regeln;
     * hier wird nach unseren einsortiert. */
    for (sCount = 0, i = 0; i < n; i++) {
        ReadSlot(i, &part.e);
        InsertEntry(&part.e);           /* kommt wieder auf Platz i */
    }
    Wipe(&part, sizeof(part));
    return LV_OK;
}

/***********************************************************************
 *              SaveVault
 ***********************************************************************
 * ZWECK:       Tresor verschluesselt speichern.
 * RUECKGABE:   TRUE = gespeichert
 * VORGEHEN:    Zuerst entsteht TRESOR.NEU. Erst wenn sie vollstaendig auf
 *              der Platte ist, kommt sie an die Stelle der bisherigen
 *              (InstallNew). Nonce und Startwert sind jedesmal neu.
 *              Verschluesselt wird in part, nie im Speicher der Eintraege.
 ***********************************************************************/
static Boolean
SaveVault(void)
{
    word    f, i, k;
    Boolean ok;

    MixEvent(sCount, 1);
    PoolGet(sHead.nonce, sizeof(sHead.nonce));
    sHead.size = VAULT_SIZE(sCount);
    f = KOpen(DIR_DOC, FILE_NEW, TRUE);
    if (!f) return FALSE;
    WorkKeys();
    ok = KWrite(f, &sHead, sizeof(sHead));
    for (i = 0; ok && i <= sCount; i++) {
        if (i) {
            k = sizeof(TEntry);
            GetEntry(i - 1, &part.e);
        } else {
            k = VAULT_SIZE(0);
            memset(&part, 0, sizeof(part));
            PoolGet(part.v.seed, 32);
            part.v.count = sCount;
        }
        ChaAdd((byte *) &part, k);
        HmacAdd(&fileMac, &part, k);
        ok = KWrite(f, &part, k);
    }
    HmacEnd(&fileMac, seal);
    if (ok) ok = KWrite(f, seal, HASH_LEN);
    WorkDone();
    if (!KClose(f)) ok = FALSE;
    if (ok) ok = InstallNew();
    if (!ok) KDelete(DIR_DOC, FILE_NEW);
    return ok;
}

/* ---------- Sicherung ---------- */

/* Tresordatei kopieren, Name aus dem Datum: 270101A.TRS. Bei mehreren am
 * Tag zaehlt der Buchstabe weiter. Der Name steht danach in name. */
static Boolean
CopyBackup(char *name)
{
    static word d[5];
    byte c;

    KToday(d);
    for (c = 'A'; c <= 'Z'; c++) {
        name[0] = 0;
        AddNum(name, d[0] % 100, TRUE);
        AddNum(name, d[1], TRUE);
        AddNum(name, d[2], TRUE);
        name[6] = c;
        strcpy(name + 7, ".TRS");
        if (!FileThere(name)) return CopyFile(FILE_VAULT, name);
    }
    return FALSE;
}

/* ---------- Einstellung: Minuten bis zum Verschliessen ---------- */

static struct {
    word magic, minutes;
} setup;
#define SETUP_MAGIC     0x5254          /* "TR" */

static void
LoadSetup(void)
{
    word f = KOpen(DIR_STATE, FILE_SETUP, FALSE);

    if (!f) return;
    if (KRead(f, &setup, sizeof(setup)) == sizeof(setup) && setup.magic == SETUP_MAGIC &&
        setup.minutes <= 10) sLockMin = setup.minutes;
    KClose(f);
}

static void
SaveSetup(void)
{
    word f = KOpen(DIR_STATE, FILE_SETUP, TRUE);

    if (!f) return;
    setup.magic = SETUP_MAGIC;
    setup.minutes = sLockMin;
    KWrite(f, &setup, sizeof(setup));
    KClose(f);
}
