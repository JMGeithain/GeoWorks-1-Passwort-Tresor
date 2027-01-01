/***********************************************************************
 *
 *  PROJEKT:   Passwort-Tresor fuer GeoWorks 1.*
 *  DATEI:     trablauf.c  -  Ablauf: oeffnen, verschliessen, Liste,
 *                            bearbeiten, kopieren, Maus und Tastatur
 *
 ***********************************************************************/

/* Meldungen und Fragen (sAlert); was nach "Ja" passiert, steht in Answer */
#define TELL         1                  /* nur ein Hinweis mit OK */
#define ASK_LOCK     2                  /* trotz Fehler verschliessen? */
#define ASK_DELETE   3
#define ASK_REPLACE  4                  /* Passwort neu erzeugen? */
#define ASK_RESTORE  5
#define ASK_OLD      6                  /* vorigen Stand benutzen? */

static void    MasterOpen(void);
static void    OpenVault(void);

/* ---------- Helfer ---------- */

/* Der Tresor wird bedient: Die Frist zum Verschliessen beginnt neu */
static void
Touch(void)
{
    sLast = KTicks();
}

/* Meldung oder Frage zeigen */
static void
Alert(byte what, const char *text, const char *more)
{
    strcpy(sAlertText, text);
    strcat(sAlertText, more);
    sAlert = what;
    sAlertAsk = (what != TELL);
    sPop = 0;
    sActive = W_NONE;
    PlaceAlert();
    sFull = TRUE;
}

static void
Tell(const char *text)
{
    Alert(TELL, text, "");
}

/* Hinweis in der Fusszeile */
static void
Note(const char *text)
{
    sNote = text;
    Dirt(W_FOOT);
}

static void
OpenPanel(byte pn, byte focus)
{
    sPanel = pn;
    sFocus = focus;
    sErr = NULL;
    sPop = 0;
    sActive = W_NONE;
    PlacePanel();
    sFull = TRUE;
}

/* Eingaben fuer das Hauptpasswort ueberschreiben */
static void
WipePw(void)
{
    Wipe(sPwOld, sizeof(sPwOld));
    Wipe(sPw, sizeof(sPw));
    Wipe(sPw2, sizeof(sPw2));
    ResetField(W_OLD, FALSE);
    ResetField(W_NEW, FALSE);
    ResetField(W_REP, FALSE);
}

static void
ClosePanel(void)
{
    WipePw();
    Wipe(&sEdit, sizeof(sEdit));
    sPanel = PN_NONE;
    sErr = NULL;
    sPop = 0;
    sActive = W_NONE;
    sFocus = W_FIND;
    sFull = TRUE;
}

/* ---------- Liste ---------- */

/* Steht find (klein geschrieben) irgendwo in s? */
static Boolean
Contains(const char *s, const char *find)
{
    word i;

    for (; *s; s++) {
        for (i = 0; find[i] && Lower(s[i]) == (byte) find[i]; i++) ;
        if (!find[i]) return TRUE;
    }
    return FALSE;
}

/* Liste neu zusammenstellen und Eintrag num waehlen (sonst die erste
 * Zeile). Gesucht wird in allem ausser dem Passwort. */
static void
BuildList(word num)
{
    static TEntry e;
    static char   find[TITLE_LEN];
    word i;

    for (i = 0; i < TITLE_LEN; i++) find[i] = Lower(sFind[i]);
    sNumVis = sSel = 0;
    for (i = 0; i < sCount; i++) {
        GetEntry(i, &e);
        if (sFilter != KIND_ALL && KindOf(&e) != sFilter) continue;
        if (find[0] && !Contains(e.title, find) && !Contains(e.user, find) &&
            !Contains(e.url, find) && !Contains(e.note, find)) continue;
        if (i == num) sSel = sNumVis;
        sVis[sNumVis++] = (byte) i;
    }
    Wipe(&e, sizeof(e));
    sShow = FALSE;
    ShowSel(&lists[0]);
    Dirt(W_BAR);
    Dirt(W_VIEW);
    for (i = 0; i < NUM_BTN; i++) Dirt(W_BUTTONS + i);
}

static void
Search(void)
{
    BuildList(0);
}

/* Zeile der Liste waehlen */
static void
SelectRow(word row)
{
    if (row >= sNumVis || row == sSel) return;
    sSel = row;
    sShow = FALSE;
    sNote = NULL;
    ShowSel(&lists[0]);
    Dirt(W_VIEW);
    Dirt(W_BSHOW);
}

/* ---------- Zwischenablage ---------- */

/***********************************************************************
 *              ClearClip
 ***********************************************************************
 * ZWECK:       Das kopierte Passwort aus der Zwischenablage nehmen.
 * VORGEHEN:    GEOS fuehrt die Zwischenablage als Datei. Ein neuer Eintrag
 *              aus gleich vielen Leerzeichen verdraengt den alten; beim
 *              zweiten Mal kommt er auf dessen frei gewordenen Platz und
 *              ueberschreibt ihn. Hat inzwischen jemand etwas anderes
 *              kopiert, bleibt das unberuehrt.
 ***********************************************************************/
static void
ClearClip(void)
{
    static char now[PASS_LEN];
    word n = strlen(sClip);

    if (!n) return;
    memset(now, 0, sizeof(now));
    KPasteText(now, PASS_LEN - 1);
    if (SameStr(now, sClip)) {
        memset(now, ' ', n);
        KCopyText(now, n);
        KCopyText(now, n);
        Note(StrGeleert);
    }
    Wipe(now, sizeof(now));
    Wipe(sClip, sizeof(sClip));
    Dirt(W_FOOT);
}

/* Benutzer oder Passwort in die Zwischenablage kopieren */
static void
CopyField(Boolean user)
{
    static TEntry e;

    if (!HasSel()) return;
    GetEntry(sVis[sSel], &e);
    if (user ? e.user[0] : e.pass[0]) {
        ClearClip();
        strcpy(sClip, user ? e.user : e.pass);
        KCopyText(sClip, strlen(sClip));
        sClipUser = user;
        sNow = KTicks();
        sClipEnd = sNow + CLIP_TICKS;
        Dirt(W_FOOT);
    }
    Wipe(&e, sizeof(e));
}

/* Passwort zeigen oder verdecken */
static void
ToggleShow(void)
{
    if (!HasSel()) return;
    sShow = !sShow;
    sShowEnd = KTicks() + SHOW_TICKS;
    Dirt(W_VIEW);
    Dirt(W_BSHOW);
}

/* ---------- Tresor oeffnen und verschliessen ---------- */

/* Verschliessen: alles Geheime ueberschreiben, Tafeln zu, Tuer zu. Die
 * Zwischenablage laeuft weiter ab, denn oft wird gerade dann eingefuegt. */
static void
LockVault(void)
{
    ClosePanel();
    sAlert = 0;
    Wipe(sAlertText, sizeof(sAlertText));
    ForgetData();
    Wipe(sFind, sizeof(sFind));
    ResetField(W_FIND, FALSE);
    sFilter = KIND_ALL;
    sNote = NULL;
    sDirty = FALSE;
    sLamps = 0;
    sLeaf = LEAF_ALL;
    if (sState == ST_OPEN) sState = ST_LOCKED;
    BuildList(0);
    sFull = TRUE;
}

/* Verschliessen auf Wunsch. Ist die letzte Aenderung noch nicht auf der
 * Platte, wird das Speichern wiederholt. */
static void
LockByUser(void)
{
    if (sState != ST_OPEN) return;
    if (sDirty) sDirty = !SaveVault();
    if (sDirty) Alert(ASK_LOCK, StrFrageZu, "");
    else LockVault();
}

/* speichern und das Ergebnis melden */
static void
Save(void)
{
    sDirty = !SaveVault();
    if (sDirty) Tell(StrSpeichern);
    else Note(StrGespeichert);
}

/* "Oeffnen": Gibt es schon einen Tresor, dann nach dem Hauptpasswort
 * fragen, sonst einen einrichten. */
static void
OpenVault(void)
{
    static THead h;

    if (sState == ST_NONE) MasterOpen();
    if (sState != ST_LOCKED) return;
    if (!CheckFile(FILE_VAULT, &sHead)) {
        if (CheckFile(FILE_OLD, &h)) Alert(ASK_OLD, StrFrageAlt, "");
        else Tell(StrKaputt);
        return;
    }
    WipePw();
    OpenPanel(PN_LOGIN, W_OLD);
}

/***********************************************************************
 *              Rechnen mit dem Hauptpasswort
 ***********************************************************************
 * StartWork() setzt die Rechnung auf, WorkSome() rechnet bei jedem Tick
 * eine Zehntelsekunde weiter und bewegt dabei Lampen und Handrad, WorkDone-
 * Job() macht mit dem fertigen Schluessel weiter.
 ***********************************************************************/
#define JOB_LOGIN    0                  /* Tresor oeffnen */
#define JOB_CREATE   1                  /* neuen anlegen */
#define JOB_CHECK    2                  /* Hauptpasswort aendern: bisheriges */
#define JOB_CHANGE   3                  /* ... neues */

static byte    sJob;
static byte    oldKey[KEY_LEN];         /* bis die Aenderung gespeichert ist */
static THead   oldHead;

static void
StartWork(byte job, const char *pw)
{
    sJob = job;
    KdfBegin(pw, strlen(pw), sHead.salt, sHead.rounds);
    sLamps = 0;
    sLeaf = LEAF_ALL;
    if (sState != ST_WORK) sFull = TRUE;
    sState = ST_WORK;
}

/***********************************************************************
 *              Calibrate
 ***********************************************************************
 * ZWECK:       Zahl der Durchgaenge fuer rund zwei Sekunden Rechenzeit auf
 *              diesem Rechner messen.
 * VORGEHEN:    Probelauf verdoppeln, bis er mindestens eine Drittelsekunde
 *              dauert, dann hochrechnen.
 ***********************************************************************/
static dword
Calibrate(void)
{
    dword n = 32, t;

    for (;;) {
        KdfBegin("Probe", 5, sHead.salt, n);
        t = KTicks();
        KdfRun((word) n);
        t = KTicks() - t;
        if (t >= 20 || n >= 32768) break;
        n *= 2;
    }
    KdfWipe();
    n = n * KDF_TICKS / (t ? t : 1);
    return n < KDF_MIN ? KDF_MIN : n > KDF_MAX / 2 ? KDF_MAX / 2 : n;
}

/* neuer Kopf mit frischem Salz, dazu den Schluessel aus sPw berechnen */
static void
NewKey(byte job)
{
    memcpy(sHead.magic, "PWTRESOR", 8);
    sHead.version = 1;
    sHead.method = 1;
    PoolGet(sHead.salt, SALT_LEN);
    sHead.rounds = Calibrate();
    StartWork(job, sPw);
    WipePw();
}

/* Tuer aufschwingen lassen; danach ist der Tresor offen */
static dword   sSwingT;

static void
Swing(void)
{
    sState = ST_SWING;
    sSwingT = KTicks();
}

static void
SwingStep(void)
{
    dword t = KTicks() - sSwingT;

    if (t < SWING_TICKS) {
        sLeaf = LEAF_ALL - (sword) t * LEAF_ALL / SWING_TICKS;
        return;
    }
    sState = ST_OPEN;
    sLeaf = 0;
    sFocus = W_FIND;
    Touch();
    BuildList(0);
    sFull = TRUE;
}

/* Die Rechnung ist fertig */
static void
WorkDoneJob(void)
{
    static byte key[KEY_LEN];
    word result;

    switch (sJob) {
    case JOB_LOGIN:
        KdfEnd(sKey);
        result = LoadVault();
        if (result == LV_OK) {
            Swing();
            return;
        }
        sState = ST_LOCKED;
        sLamps = 0;
        sFull = TRUE;
        if (result == LV_MEMORY) Tell(StrSpeicher);
        else {                              /* gleich noch einmal fragen */
            OpenVault();
            if (sPanel) sErr = StrFalsch;
        }
        return;

    case JOB_CREATE:
        KdfEnd(sKey);
        if (SaveVault()) {
            Swing();
            return;
        }
        ForgetData();
        sState = VaultExists() ? ST_LOCKED : ST_NONE;
        sLamps = 0;
        sFull = TRUE;
        Tell(StrSpeichern);
        return;

    case JOB_CHECK:                         /* sPw ist das neue Passwort */
        KdfEnd(key);
        if (SameBytes(key, sKey, KEY_LEN)) {
            memcpy(oldKey, sKey, KEY_LEN);
            oldHead = sHead;
            NewKey(JOB_CHANGE);
        } else {
            WipePw();
            sState = ST_OPEN;
            MasterOpen();
            sErr = StrAltFalsch;
        }
        Wipe(key, sizeof(key));
        return;

    case JOB_CHANGE:
        KdfEnd(sKey);
        sState = ST_OPEN;
        sFull = TRUE;
        if (SaveVault()) {
            /* Der vorige Stand liesse sich noch mit dem alten oeffnen */
            KDelete(DIR_DOC, FILE_OLD);
            sDirty = FALSE;
            Note(StrGespeichert);
        } else {                            /* alles bleibt, wie es war */
            memcpy(sKey, oldKey, KEY_LEN);
            sHead = oldHead;
            Tell(StrSpeichern);
        }
        Wipe(oldKey, sizeof(oldKey));
        Touch();
    }
}

static void
WorkSome(void)
{
    dword   start = KTicks();
    Boolean done;

    do {
        done = KdfRun(2);
    } while (!done && KTicks() - start < 5);
    sAngle = (sAngle + 2) % 96;
    sLamps = (word) (kDone / (kAll / NUM_LAMPS + 1)) + 1;
    if (done) WorkDoneJob();
}

/* Beim Einrichten: Mausbewegungen zaehlen, bis genug Zufall beisammen ist.
 * Vorsichtig gerechnet liefert jede mindestens ein Bit. */
static void
GatherMore(word n)
{
    sGather += n;
    if (sLamps != sGather / (GATHER_ALL / NUM_LAMPS)) {
        sLamps = sGather / (GATHER_ALL / NUM_LAMPS);
        sAngle = (sAngle + 1) % 96;
    }
    if (sGather >= GATHER_ALL) NewKey(JOB_CREATE);
}

/* ---------- Hauptpasswort festlegen oder aendern ---------- */

static void
MasterOpen(void)
{
    WipePw();
    if (sState == ST_OPEN) OpenPanel(PN_MASTER, W_OLD);
    else OpenPanel(PN_SETUP, W_NEW);
}

/* OK auf der Tafel: Eingaben pruefen; bei einem Fehler bleibt sie offen */
static void
MasterApply(void)
{
    static char pw[MASTER_LEN];

    sErr = (strlen(sPw) < MASTER_MIN) ? StrKurz : SameStr(sPw, sPw2) ? NULL : StrUngleich;
    sFull = TRUE;
    if (sErr) return;
    strcpy(pw, sPw);
    if (sPanel == PN_SETUP) {
        ClosePanel();
        sState = ST_GATHER;
        sGather = 0;
        sLamps = 0;
    } else {
        StartWork(JOB_CHECK, sPwOld);
        ClosePanel();
    }
    strcpy(sPw, pw);                        /* wird noch gebraucht */
    Wipe(pw, sizeof(pw));
}

/* Hauptpasswort ist eingegeben */
static void
Login(void)
{
    if (!sPwOld[0]) return;
    StartWork(JOB_LOGIN, sPwOld);
    ClosePanel();
}

/* ---------- Eintrag bearbeiten ---------- */

/* Tafel fuellen und zeigen; neu = TRUE legt einen Eintrag an */
static void
EditOpen(Boolean neu)
{
    word i;

    if (sState != ST_OPEN) return;
    Wipe(&sEdit, sizeof(sEdit));
    if (neu) {
        if (sCount >= MAX_ENTRY) {
            Tell(StrVoll);
            return;
        }
        sEditNum = MAX_ENTRY;
        if (sFilter != KIND_ALL) sEdit.kind = sFilter;
    } else {
        if (!HasSel()) return;
        sEditNum = sVis[sSel];
        GetEntry(sEditNum, &sEdit);
        CleanEntry(&sEdit);
        sEdit.kind = KindOf(&sEdit);
    }
    for (i = W_TITLE; i <= W_NOTE; i++) ResetField(i, FALSE);
    OpenPanel(PN_EDIT, W_TITLE);
}

/* Hinter dem Nullbyte sollen keine Reste eines laengeren alten Textes in
 * der Datei landen */
static void
TidyText(char *s, word size)
{
    word n = strlen(s);

    memset(s + n, 0, size - n);
}

/* OK: einsortieren und speichern */
static void
EditApply(void)
{
    static TEntry old;
    static word   d[5];
    word n;

    if (!sEdit.title[0]) {
        sErr = StrNameFehlt;
        sFocus = W_TITLE;
        sFull = TRUE;
        return;
    }
    memset(&old, 0, sizeof(old));
    if (sEditNum != MAX_ENTRY) GetEntry(sEditNum, &old);
    else if (!MakeRoom(sCount + 1)) {
        Tell(StrSpeicher);
        return;
    }
    TidyText(sEdit.title, TITLE_LEN);
    TidyText(sEdit.user, USER_LEN);
    TidyText(sEdit.pass, PASS_LEN);
    TidyText(sEdit.url, URL_LEN);
    TidyText(sEdit.note, NOTE_LEN);
    if (sEditNum == MAX_ENTRY || !SameStr(old.pass, sEdit.pass)) {
        KToday(d);
        sEdit.year = d[0];
        sEdit.month = (byte) d[1];
        sEdit.day = (byte) d[2];
    }
    Wipe(&old, sizeof(old));
    if (sEditNum != MAX_ENTRY) RemoveEntry(sEditNum);
    n = InsertEntry(&sEdit);
    ClosePanel();
    BuildList(n);
    if (!sNumVis || sVis[sSel] != n) {      /* faellt aus Suche oder Art heraus */
        Wipe(sFind, sizeof(sFind));
        ResetField(W_FIND, FALSE);
        sFilter = KIND_ALL;
        BuildList(n);
    }
    Save();
}

/***********************************************************************
 *              Generate
 ***********************************************************************
 * ZWECK:       Zufaelliges Passwort in das Feld schreiben.
 * VORGEHEN:    Verwechselbare Zeichen (I l 1 O 0) kommen nicht vor.
 *              Gewaehlt wird gleichverteilt aus allen angekreuzten Zeichen.
 *              Fehlt eine angekreuzte Art, wird das ganze Passwort neu
 *              gewuerfelt; so bleibt jede gueltige Folge gleich
 *              wahrscheinlich.
 ***********************************************************************/
static void
Generate(void)
{
    static const char low[]  = "abcdefghijkmnopqrstuvwxyz";
    static const char up[]   = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    static const char dig[]  = "23456789";
    static const char spec[] = "!#$%&*+-=?@_:;.,";
    static char all[80];
    word i, n, got;
    char c;

    strcpy(all, low);
    if (sGenSets & GEN_UPPER) strcat(all, up);
    if (sGenSets & GEN_DIGIT) strcat(all, dig);
    if (sGenSets & GEN_SPECIAL) strcat(all, spec);
    n = strlen(all);
    Wipe(sEdit.pass, PASS_LEN);
    do {
        got = 0;
        for (i = 0; i < sGenLen; i++) {
            c = all[PoolNumber(n)];
            sEdit.pass[i] = c;
            if (c >= 'A' && c <= 'Z') got |= GEN_UPPER;
            else if (c >= '0' && c <= '9') got |= GEN_DIGIT;
            else if (c < 'a' || c > 'z') got |= GEN_SPECIAL;
        }
    } while ((got & sGenSets) != sGenSets);
    ResetField(W_PASS, FALSE);
    Dirt(W_PASS);
}

static void
AskDelete(void)
{
    static TEntry e;

    if (!HasSel()) return;
    GetEntry(sVis[sSel], &e);
    CleanEntry(&e);
    Alert(ASK_DELETE, StrFrageLoeschen, e.title);
    Wipe(&e, sizeof(e));
}

/* ---------- Sicherung ---------- */

static void
Backup(void)
{
    static char name[14];

    if (sState != ST_OPEN && sState != ST_LOCKED) return;
    if (sDirty) sDirty = !SaveVault();
    if (!sDirty && CopyBackup(name)) Alert(TELL, StrGesichert, name);
    else Tell(StrNichtGesichert);
}

/* Liste der Dateien *.TRS zeigen, die neueste (nach dem Namen) zuerst */
static void
RestoreOpen(void)
{
    word i, k;

    if (sState != ST_OPEN && sState != ST_LOCKED && sState != ST_NONE) return;
    for (sFileN = 0; sFileN < MAX_FILES && KFind(sFileN); sFileN++) {
        for (i = 0; i < 12 && dirEntry[DIR_NAME + i]; i++) ;
        dirEntry[DIR_NAME + i] = 0;
        for (k = sFileN; k && Before(sFiles[k - 1], dirEntry + DIR_NAME); k--) strcpy(sFiles[k], sFiles[k - 1]);
        strcpy(sFiles[k], dirEntry + DIR_NAME);
    }
    if (!sFileN) {
        Tell(StrKeineDa);
        return;
    }
    sFileSel = lists[1].top = 0;
    OpenPanel(PN_RESTORE, W_FILES);
}

/* Ist die gewaehlte Datei eine Sicherung? Dann fragen, sonst holen wir
 * nichts. Gibt es noch keinen Tresor, ist auch nichts zu fragen. */
static void
RestoreGo(void)
{
    Boolean ok = CopyFile(sFiles[sFileSel], FILE_NEW) && InstallNew();

    if (!ok) KDelete(DIR_DOC, FILE_NEW);
    LockVault();
    sState = VaultExists() ? ST_LOCKED : ST_NONE;
    if (ok) OpenVault();
    else Tell(StrNichtGeholt);
}

static void
RestoreApply(void)
{
    static THead h;

    if (!CheckFile(sFiles[sFileSel], &h)) {
        sErr = StrKeineSicherung;
        sFull = TRUE;
    } else if (sState == ST_NONE) RestoreGo();
    else Alert(ASK_RESTORE, StrFrageHolen, "");
}

/* ---------- Antworten ---------- */

/* Meldung beantwortet; yes = OK oder Ja */
static void
Answer(Boolean yes)
{
    byte what = sAlert;

    sAlert = 0;
    sAlertAsk = FALSE;
    Wipe(sAlertText, sizeof(sAlertText));
    sActive = W_NONE;
    sFull = TRUE;
    if (!yes) return;
    switch (what) {
    case ASK_LOCK:
        LockVault();
        break;
    case ASK_DELETE:
        if (!HasSel()) return;
        RemoveEntry(sVis[sSel]);
        what = sSel;
        BuildList(0);
        if (sNumVis) SelectRow(what < sNumVis ? what : sNumVis - 1);
        Save();
        break;
    case ASK_REPLACE:
        Generate();
        break;
    case ASK_RESTORE:
        RestoreGo();
        break;
    case ASK_OLD:                           /* die beschaedigte aufheben */
        CopyFile(FILE_VAULT, "TRESOR.DEF");
        if (CopyFile(FILE_OLD, FILE_VAULT)) OpenVault();
        else Tell(StrKaputt);
        break;
    }
}

/* ---------- Uhr ---------- */

/***********************************************************************
 *              Timeouts
 ***********************************************************************
 * ZWECK:       Zwischenablage leeren, Passwort wieder verdecken, nach einer
 *              Pause verschliessen. Auch offene Tafeln und Fragen halten das
 *              nicht auf.
 ***********************************************************************/
static void
Timeouts(void)
{
    dword now = KTicks();

    sNow = now;
    if (sClip[0]) {
        if (now >= sClipEnd) ClearClip();
        else if (ClipSecs() != shownSecs) Dirt(W_FOOT);
    }
    if (sShow && now >= sShowEnd) {
        sShow = FALSE;
        Dirt(W_VIEW);
        Dirt(W_BSHOW);
    }
    if (sState == ST_OPEN && sLockMin && now - sLast > (dword) sLockMin * 60 * TPS) {
        if (sDirty) sDirty = !SaveVault();
        if (sDirty) Touch();                /* in einer Weile noch einmal */
        else LockVault();
    }
}

/***********************************************************************
 *              Press
 ***********************************************************************
 * ZWECK:       Teil i wurde angeklickt (Knoepfe: losgelassen) oder mit der
 *              Tastatur ausgeloest.
 ***********************************************************************/
static void
PanelOk(void)
{
    switch (sPanel) {
    case PN_LOGIN:      Login();            break;
    case PN_SETUP:
    case PN_MASTER:     MasterApply();      break;
    case PN_EDIT:       EditApply();        break;
    case PN_RESTORE:    RestoreApply();     break;
    }
}

static void
Press(word i)
{
    if (!Enabled(i)) return;
    Dirt(i);
    switch (i) {
    case W_BOPEN:
        if (sState == ST_OPEN) LockByUser();
        else OpenVault();
        break;
    case W_BNEW:    EditOpen(TRUE);                             break;
    case W_BEDIT:   EditOpen(FALSE);                            break;
    case W_BDEL:    AskDelete();                                break;
    case W_BUSER:
    case W_CUSER:   CopyField(TRUE);                            break;
    case W_BPASS:   CopyField(FALSE);                           break;
    case W_BSHOW:
    case W_CPASS:   ToggleShow();                               break;
    case W_VIEW:    if (sState != ST_OPEN) OpenVault();         break;
    case W_FILTER:
    case W_KIND:    OpenPop(i);                                 break;
    case W_UP:      sGenSets ^= GEN_UPPER;                      break;
    case W_DIG:     sGenSets ^= GEN_DIGIT;                      break;
    case W_SPEC:    sGenSets ^= GEN_SPECIAL;                    break;
    case W_GEN:
        if (sEdit.pass[0]) Alert(ASK_REPLACE, StrFrageErsetzen, "");
        else Generate();
        break;
    case W_OK:      PanelOk();                                  break;
    case W_CANCEL:  ClosePanel();                               break;
    case W_YES:     Answer(TRUE);                               break;
    case W_NO:      Answer(FALSE);                              break;
    }
}

/* Aufklappliste: Zeile nehmen (take) oder nur schliessen */
static void
ClosePop(Boolean take)
{
    byte who = sPop;

    sPop = 0;
    sFull = TRUE;
    if (!take) return;
    if (who == W_KIND) sEdit.kind = (byte) sPopAt;
    else {
        sFilter = (byte) sPopAt;
        BuildList(0);
    }
}

/* ---------- Maus ---------- */

/* Teil der obersten Ebene an der Stelle x, y, W_NONE = keiner */
static word
ItemAt(sword x, sword y)
{
    word i, top = TopLayer();

    for (i = NUM_ITEMS; i--; ) {
        if (x >= wr[i].l && x < wr[i].r && y >= wr[i].t && y < wr[i].b &&
            LayerOf(i) == top && Used(i)) return i;
    }
    return W_NONE;
}

/* Diese Teile wirken erst beim Loslassen, wie bei GEOS ueblich */
static Boolean
IsButton(word i)
{
    return (i >= W_BUTTONS && i < W_BUTTONS + NUM_BTN) || i == W_GEN ||
           (i >= W_OK && i <= W_NO);
}

static void
SetFocus(word i)
{
    Dirt(sFocus);
    sFocus = (byte) i;
    Dirt(i);
}

/* Regler fuer die Laenge auf die Stelle x ziehen */
static void
SlideTo(sword x)
{
    const Rect *q = &wr[W_LEN];
    sword span = q->r - q->l - NUM_W - KNOB;

    x -= q->l + KNOB / 2;
    if (x < 0) x = 0;
    if (x > span) x = span;
    sGenLen = (byte) (LEN_MIN + (x * (LEN_MAX - LEN_MIN) + span / 2) / span);
    Dirt(W_LEN);
}

static void
ClickAt(sword x, sword y)
{
    word i = ItemAt(x, y), row;

    CountClick(x, y);
    if (sPop) {
        if (i == W_POP) {
            row = (y - wr[W_POP].t - 2) / rh;
            sPopAt = (row < PopRows()) ? row : PopRows() - 1;
        }
        ClosePop(i == W_POP);
        return;
    }
    if (i == W_NONE || !Enabled(i)) return;
    if (sPanel && !sAlert && i != W_FBAR) SetFocus(i);
    if (i < NUM_FIELDS) {
        sActive = (byte) i;
        TextDown(x);
    } else if (IsButton(i)) {
        sActive = (byte) i;
        Dirt(i);
    } else if (i == W_LEN) {
        sActive = (byte) i;
        SlideTo(x);
    } else if (i == W_BAR || i == W_FBAR) {
        sActive = (byte) i;
        BarDown(&lists[i == W_FBAR], y);
    } else if (i == W_LIST || i == W_FILES) {
        row = (y - wr[i].t - 2) / rh + lists[i == W_FILES].top;
        if (i == W_LIST) {
            if (row >= sNumVis) return;
            SelectRow(row);
            if (sClickN == 2) EditOpen(FALSE);
        } else if (row < sFileN) {
            sFileSel = row;
            Dirt(W_FILES);
            if (sClickN == 2) RestoreApply();
        }
    } else Press(i);
}

static void
DragTo(sword x, sword y, word held)
{
    word row;

    if (sPop) {                             /* Balken folgt der Maus */
        if (ItemAt(x, y) != W_POP) return;
        row = (y - wr[W_POP].t - 2) / rh;
        if (row < PopRows() && row != sPopAt) {
            sPopAt = row;
            Dirt(W_POP);
        }
        return;
    }
    if (sActive == W_NONE) return;
    if (!held) {                            /* ausserhalb losgelassen */
        Dirt(sActive);
        sActive = W_NONE;
    } else if (sActive == W_LEN) SlideTo(x);
    else if (sActive == W_BAR || sActive == W_FBAR) BarDrag(y);
    else if (sActive < NUM_FIELDS) TextDrag(x);
}

static void
ReleaseAt(sword x, sword y)
{
    word i = sActive;

    if (i == W_NONE) return;
    sActive = W_NONE;
    Dirt(i);
    if (IsButton(i) && ItemAt(x, y) == i) Press(i);
}

/* ---------- Tastatur ---------- */

/* Mit der Tabulatortaste zum naechsten Teil der Tafel */
static void
NextPart(Boolean back)
{
    const byte *p = panelParts[sPanel];
    word n, at = 0;

    for (n = 0; p[n] != W_NONE && p[n] != W_FBAR; n++) if (p[n] == sFocus) at = n;
    at = back ? (at ? at - 1 : n - 1) : (at + 1) % n;
    SetFocus(p[at]);
    if (sFocus < NUM_FIELDS) ResetField(sFocus, !fields[sFocus].secret);
}

static word
PanelKey(word key, word again)
{
    sword by = 0;

    switch (key) {
    case KEY_ESC:   ClosePanel();                               return 1;
    case KEY_TAB:   NextPart((again & KF_SHIFT) != 0);          return 1;
    case KEY_ENTER:
        if (again & KF_AGAIN) return 1;
        if (sFocus == W_CANCEL || sFocus == W_GEN) Press(sFocus);
        else PanelOk();
        return 1;
    case KEY_UP: case KEY_LEFT:     by = -1;                    break;
    case KEY_DOWN: case KEY_RIGHT:  by = 1;                     break;
    }
    if (sFocus == W_FILES) {
        if (key == KEY_PGUP) by = -(sword) lists[1].rows;
        if (key == KEY_PGDN) by = lists[1].rows;
        if (!by) return 0;
        by += sFileSel;
        sFileSel = (by < 0) ? 0 : (by >= (sword) sFileN) ? sFileN - 1 : by;
        ShowSel(&lists[1]);
        return 1;
    }
    if (sFocus < NUM_FIELDS) {
        if (key != KEY_UP && key != KEY_DOWN) return TextKey(key, again);
    } else if (sFocus == W_LEN && (key == KEY_LEFT || key == KEY_RIGHT)) {
        if (sGenLen + by >= LEN_MIN && sGenLen + by <= LEN_MAX) sGenLen += (sbyte) by;
        Dirt(W_LEN);
        return 1;
    } else if (sFocus == W_KIND && (key == KEY_LEFT || key == KEY_RIGHT)) {
        sEdit.kind = (byte) ((sEdit.kind + NUM_KINDS + by) % NUM_KINDS);
        Dirt(W_KIND);
        return 1;
    } else if (key == ' ') {
        if (!(again & KF_AGAIN) && sFocus != W_LEN) Press(sFocus);
        return 1;
    }
    if (!by) return 0;
    NextPart(by < 0);                       /* Pfeile: voriges, naechstes Teil */
    return 1;
}

static word
HandleKey(word key, word again)
{
    sword by = 0;

    if (sPop) {
        switch (key) {
        case KEY_UP:    sPopAt = (sPopAt ? sPopAt : PopRows()) - 1;     break;
        case KEY_DOWN:  sPopAt = (sPopAt + 1) % PopRows();              break;
        case KEY_ENTER: case ' ':
            ClosePop(TRUE);
            return 1;
        default:
            ClosePop(FALSE);
            return 1;
        }
        Dirt(W_POP);
        return 1;
    }
    if (sAlert) {
        if (again & KF_AGAIN) return 1;
        if (key == KEY_ENTER || (sAlertAsk && (key == 'j' || key == 'J' || key == 'y' || key == 'Y'))) Answer(TRUE);
        else if (key == KEY_ESC || (sAlertAsk && (key == 'n' || key == 'N'))) Answer(FALSE);
        return 1;
    }
    if (sPanel) return PanelKey(key, again);
    if (sState != ST_OPEN) {
        if (key != KEY_ENTER || (again & KF_AGAIN)) return 0;
        OpenVault();
        return 1;
    }
    switch (key) {
    case KEY_ENTER:
        if (!(again & KF_AGAIN)) EditOpen(FALSE);
        return 1;
    case KEY_ESC:                           /* Suche aufheben */
        if (!sFind[0]) return 0;
        Wipe(sFind, sizeof(sFind));
        ResetField(W_FIND, FALSE);
        FieldChanged();
        return 1;
    case KEY_UP:    by = -1;                            break;
    case KEY_DOWN:  by = 1;                             break;
    case KEY_PGUP:  by = -(sword) lists[0].rows;        break;
    case KEY_PGDN:  by = lists[0].rows;                 break;
    default:        return TextKey(key, again);
    }
    if (!sNumVis) return 1;
    by += sSel;
    SelectRow((by < 0) ? 0 : (by >= (sword) sNumVis) ? sNumVis - 1 : by);
    return 1;
}
