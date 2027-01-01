/***********************************************************************
 *
 *  PROJEKT:   Passwort-Tresor fuer GeoWorks 1.*
 *  DATEI:     trtexte.h  -  alle Texte, deutsch und englisch
 *
 *  T(deutsch, englisch): Mit -dENGLISH uebersetzt entsteht VAULT.GEO.
 *  Umlaute im GEOS-Zeichensatz als Oktalzahl: \212 = ae, \232 = oe,
 *  \237 = ue, \200 \205 \206 = Ae Oe Ue, \247 = ss, \311 = drei Punkte.
 *  Die Texte der Menues stehen in tools/pack_geo.py, die des Info-Dialogs
 *  in geruest.nasm, die Hilfe in tools/help_de.txt und help_en.txt.
 *
 ***********************************************************************/

#ifdef ENGLISH
#define T(d, e)     e
#else
#define T(d, e)     d
#endif

/* Arten von Eintraegen: Name und Zeichen auf dem Schild */
static const char *const StrArten[NUM_KINDS + 1] = {
    T("Internet", "Internet"), "E-Mail", T("Bank", "Bank"), "Computer",
    T("WLAN", "Wi-Fi"), T("Karte / PIN", "Card / PIN"), T("Sonstiges", "Other"),
    T("Alle", "All")
};
static const char *const StrZeichen[NUM_KINDS] = { "W", "@", "B", "PC", "WL", "PIN", "\245" };

/* Knopfleiste */
static const char StrOeffnen[]   = T("\205ffnen\311", "Open\311");
static const char StrZu[]        = T("Verschlie\247en", "Lock");
static const char StrNeu[]       = T("Neu\311", "New\311");
static const char StrAendern[]   = T("\200ndern\311", "Edit\311");
static const char StrLoeschen[]  = T("L\232schen\311", "Delete\311");
static const char StrKopUser[]   = T("Benutzer kopieren", "Copy user");
static const char StrKopPass[]   = T("Passwort kopieren", "Copy password");
static const char StrZeigen[]    = T("Zeigen", "Show");
static const char StrVerdecken[] = T("Verdecken", "Hide");

/* Hauptfenster */
static const char StrSuchen[]    = T("Suchen:", "Find:");
static const char StrBenutzer[]  = T("Benutzer", "User");
static const char StrPasswort[]  = T("Passwort", "Password");
static const char StrAdresse[]   = T("Adresse", "Address");
static const char StrNotiz[]     = T("Notiz", "Note");
static const char StrGeaendert[] = T("Passwort vom ", "Password from ");
static const char StrWZeigen[]   = T("zeigen", "show");
static const char StrWVerdecken[] = T("verdecken", "hide");
static const char StrWKopieren[] = T("kopieren", "copy");
static const char *const StrStaerke[3] = {
    T("schwach", "weak"), T("mittel", "fair"), T("stark", "strong")
};
static const char StrDoppelt[]   = T("Dasselbe Passwort steht auch bei: ", "Same password also used for: ");
/* unter der Tresortuer, Reihenfolge wie ST_... */
static const char *const StrTuer[] = {
    T("Noch kein Tresor. Zum Einrichten auf die T\237r klicken.", "No vault yet. Click the door to set one up."),
    T("Verschlossen. Zum \205ffnen auf die T\237r klicken.", "Locked. Click the door to open it."),
    T("Bitte die Maus \237ber der T\237r hin und her bewegen\311", "Please move the mouse around over the door\311"),
    T("Einen Moment, das Schloss arbeitet\311", "One moment, the lock is working\311"),
    ""
};
static const char StrLeer1[]     = T("Der Tresor ist noch leer.", "The vault is still empty.");
static const char StrLeer2[]     = T("Mit \343Neu\322 den ersten Eintrag anlegen.", "Add your first entry with \322New\323.");
static const char StrNix1[]      = T("Kein passender Eintrag.", "No matching entry.");
static const char StrNix2[]      = T("Suchfeld leeren oder andere Art w\212hlen.", "Clear the search or choose another type.");
/* Fusszeile */
static const char StrKopiertP[]  = T("Passwort kopiert. Zwischenablage wird geleert in ", "Password copied. Clipboard will be cleared in ");
static const char StrKopiertB[]  = T("Benutzer kopiert. Zwischenablage wird geleert in ", "User copied. Clipboard will be cleared in ");
static const char StrGeleert[]   = T("Zwischenablage geleert.", "Clipboard cleared.");
static const char StrGespeichert[] = T("Gespeichert.", "Saved.");
static const char *const StrWirdZu[3] = {
    T("Verschlie\247t sich nach 1 Minute Pause.", "Locks after 1 minute without use."),
    T("Verschlie\247t sich nach 3 Minuten Pause.", "Locks after 3 minutes without use."),
    T("Verschlie\247t sich nach 10 Minuten Pause.", "Locks after 10 minutes without use.")
};
static const char StrNieZu[]     = T("Verschlie\247t sich nicht mehr von selbst.", "No longer locks by itself.");

/* Tafeln */
static const char StrTLogin[]    = T("Tresor \232ffnen", "Open the vault");
static const char StrTEinrichten[] = T("Tresor einrichten", "Set up the vault");
static const char StrTMaster[]   = T("Hauptpasswort \212ndern", "Change master password");
static const char StrTNeu[]      = T("Neuer Eintrag", "New entry");
static const char StrTEdit[]     = T("Eintrag \212ndern", "Edit entry");
static const char StrTHolen[]    = T("Sicherung zur\237ckholen", "Restore a backup");
static const char StrHaupt[]     = T("Hauptpasswort:", "Master password:");
static const char StrBisher[]    = T("Bisher:", "Current:");
static const char StrNeues[]     = T("Neu:", "New:");
static const char StrNochmal[]   = T("Noch einmal:", "Repeat:");
static const char StrRat[]       = T("Mindestens 10 Zeichen, am besten f\237nf zuf\212llige W\232rter. Wer es vergisst, kommt nicht mehr an seine Eintr\212ge.",
                                     "At least 10 characters, ideally five random words. If you forget it, your entries are lost.");
static const char StrName[]      = T("Name:", "Name:");
static const char StrArt[]       = T("Art:", "Type:");
static const char StrLBenutzer[] = T("Benutzer:", "User:");
static const char StrLPasswort[] = T("Passwort:", "Password:");
static const char StrLAdresse[]  = T("Adresse:", "Address:");
static const char StrLNotiz[]    = T("Notiz:", "Note:");
static const char StrLaenge[]    = T("L\212nge:", "Length:");
static const char StrMit[]       = T("Mit:", "With:");
static const char StrGross[]     = "ABC";
static const char StrZiffern[]   = "123";
static const char StrSonder[]    = "!?#";
static const char StrErzeugen[]  = T("Passwort erzeugen", "Generate password");
static const char StrOK[]        = "OK";
static const char StrAbbruch[]   = T("Abbrechen", "Cancel");
static const char StrHolen[]     = T("Zur\237ckholen", "Restore");
static const char StrJa[]        = T("Ja", "Yes");
static const char StrNein[]      = T("Nein", "No");
static const char StrWelche[]    = T("Sicherungen im Ordner DOCUMENT:", "Backups in the folder DOCUMENT:");
static const char StrKeineDa[]   = T("Im Ordner DOCUMENT liegt keine Sicherung (*.TRS).", "There is no backup (*.TRS) in the folder DOCUMENT.");

/* Meldungen */
static const char StrFalsch[]    = T("Das Hauptpasswort stimmt nicht, oder die Datei ist besch\212digt.", "Wrong master password, or the file is damaged.");
static const char StrAltFalsch[] = T("Das bisherige Hauptpasswort stimmt nicht.", "The current master password is wrong.");
static const char StrKurz[]      = T("Das Hauptpasswort muss mindestens 10 Zeichen haben.", "The master password needs at least 10 characters.");
static const char StrUngleich[]  = T("Die beiden Eingaben stimmen nicht \237berein.", "The two entries do not match.");
static const char StrKaputt[]    = T("Die Tresordatei DOCUMENT\\TRESOR.DAT ist besch\212digt.", "The vault file DOCUMENT\\TRESOR.DAT is damaged.");
static const char StrFrageAlt[]  = T("Die Tresordatei DOCUMENT\\TRESOR.DAT ist besch\212digt. Stattdessen den vorigen Stand (TRESOR.BAK) benutzen?",
                                     "The vault file DOCUMENT\\TRESOR.DAT is damaged. Use the previous state (TRESOR.BAK) instead?");
static const char StrSpeichern[] = T("Der Tresor konnte nicht gespeichert werden. Bitte freien Platz und Schreibschutz pr\237fen. Beim Verschlie\247en wird es noch einmal versucht.",
                                     "The vault could not be saved. Please check free space and write protection. Locking will try again.");
static const char StrFrageZu[]   = T("Der Tresor konnte nicht gespeichert werden. Trotzdem verschlie\247en? Die letzten \200nderungen gehen dann verloren.",
                                     "The vault could not be saved. Lock it anyway? The latest changes will be lost.");
static const char StrSpeicher[]  = T("Es ist nicht genug Arbeitsspeicher frei. Bitte andere Programme schlie\247en.", "Not enough memory. Please close other programs.");
static const char StrVoll[]      = T("Mehr als 200 Eintr\212ge passen nicht in den Tresor.", "The vault cannot hold more than 200 entries.");
static const char StrNameFehlt[] = T("Bitte einen Namen eintragen.", "Please enter a name.");
static const char StrFrageLoeschen[] = T("Diesen Eintrag l\232schen? Das l\212sst sich nicht r\237ckg\212ngig machen: ", "Delete this entry? This cannot be undone: ");
static const char StrFrageErsetzen[] = T("Das eingetragene Passwort durch ein neu erzeugtes ersetzen?", "Replace the password with a newly generated one?");
static const char StrGesichert[] = T("Sicherungskopie im Ordner DOCUMENT angelegt: ", "Backup created in the folder DOCUMENT: ");
static const char StrNichtGesichert[] = T("Die Sicherungskopie konnte nicht angelegt werden.", "The backup could not be created.");
static const char StrFrageHolen[] = T("Den jetzigen Tresor durch diese Sicherung ersetzen? Der jetzige Stand bleibt als TRESOR.BAK erhalten. Zum \205ffnen gilt das Hauptpasswort der Sicherung.",
                                      "Replace the present vault with this backup? The present state is kept as TRESOR.BAK. The master password of the backup will apply.");
static const char StrKeineSicherung[] = T("Diese Datei ist keine Sicherung des Passwort-Tresors.", "This file is not a backup of the vault.");
static const char StrNichtGeholt[] = T("Die Sicherung konnte nicht zur\237ckgeholt werden.", "The backup could not be restored.");
