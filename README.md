# Passwort-Tresor für GeoWorks 1.*

[English below](#password-vault-for-geoworks-1)

Verwahrt Zugangsdaten verschlüsselt hinter einem Hauptpasswort. Native 8086-Anwendung für
GeoWorks 1.* (Ensemble 1.2 / GeoWorks 1.28), entstanden aus dem
[Passwort-Tresor für FreeGEOS](https://github.com/JMGeithain/freegeos-passwort-tresor).

| Die Tür schwingt auf | Ein Eintrag |
|---|---|
| ![Tür](docs/offen.png) | ![Eintrag](docs/eintrag.png) |

Fertige Programme: `TRESOR.GEO` (deutsch) und `VAULT.GEO` (englisch). Eines davon nach
`GEOWORKS\WORLD` kopieren und öffnen. Beide benutzen dieselbe Tresordatei. Bedienung:
[liesmich.txt](liesmich.txt) oder das Hilfe-Menü.

**Wer das Hauptpasswort vergisst, kommt nicht mehr an seine Einträge.**

## Funktionen

- bis zu 200 Einträge mit Name, Art, Benutzer, Passwort, Adresse und Notiz
- Suche beim Tippen, Auswahl nach Art, Passwörter erzeugen (8 bis 40 Zeichen)
- Hinweis, wenn dasselbe Passwort noch woanders benutzt wird
- Die Zwischenablage wird nach 30 Sekunden überschrieben, ein gezeigtes Passwort wieder verdeckt
- verschließt sich nach 3 Minuten Pause (Menü *Optionen*: 1, 3, 10 oder nie), auch als Symbol
- Sicherungskopien anlegen und zurückholen

## Dateien

| Datei in `GEOWORKS\DOCUMENT` | Inhalt |
|---|---|
| `TRESOR.DAT` | der Tresor |
| `TRESOR.BAK` | Stand vor dem letzten Speichern |
| `270101A.TRS` | Sicherungskopie vom 1.1.2027 |

Das Format ist dasselbe wie unter FreeGEOS. Eine dort angelegte Sicherung (`*.TRS`) nach
`GEOWORKS\DOCUMENT` kopieren, GeoWorks neu starten und *Sicherung zurückholen* wählen; umgekehrt
geht es genauso. Auf dem PC öffnet `tools/tresor_lesen.py` die Datei.

## Sicherheit

- Schlüssel: PBKDF2-HMAC-SHA-256 mit Salz, auf rund 2 Sekunden abgestimmt, mindestens 1.000 Durchgänge
- Inhalt: ChaCha20, bei jedem Speichern mit neuer Nonce, versiegelt mit HMAC-SHA-256
- Klartext und Schlüssel stehen nur in Speicher, den GEOS nicht auslagert, und werden beim
  Verschließen überschrieben. Die Textfelder zeichnet das Programm selbst, denn Textobjekte von
  GEOS können auf die Platte geraten.

Die Grenzen:

- Ein heutiger PC probiert Passwörter viel schneller durch, als GeoWorks den Schlüssel berechnet.
  **Ein langes Hauptpasswort ist darum wichtig**, am besten fünf oder mehr zufällige Wörter.
- GeoWorks führt die Zwischenablage als Datei. Der Tresor überschreibt den Text dort; Reste kann er
  nicht ganz ausschließen.
- Gegen Programme, die Tasten oder Bildschirm mitlesen, hilft er nicht. Niemand hat ihn unabhängig geprüft.
- Auf einem 8086 dauert das Öffnen Minuten. Ab dem 386 rechnet das Programm mit 32-Bit-Registern.

## Quelltext

| Datei | Inhalt |
|---|---|
| `app/tresor.c` | Konstanten, Typen, Zustand, Eingaben – **hier anfangen** |
| `app/trtexte.h` | alle Texte, deutsch und englisch nebeneinander |
| `app/trkrypto.c`, `app/sha.inc` | Verschlüsselung, Zufall; Rechenkern in Assembler |
| `app/trdatei.c` | Einträge im Speicher, Tresordatei, Sicherung |
| `app/trbild.c` | die Tresortür |
| `app/trfenster.c` | Knöpfe, Textfelder, Listen, Tafeln, Karteikarte |
| `app/trablauf.c` | öffnen, verschließen, bearbeiten, kopieren |
| `app/geruest.nasm`, `app/geos.h` | Verbindung zu GEOS: Nachrichten, Kernelaufrufe, Info-Dialog |
| `app/g1clip.inc` | Text in die Zwischenablage (MIT-Lizenz) |
| `tools/pack_geo.py` | baut die GEO-Dateien: Programm, Menüs, Hilfe, Symbole |
| `tools/geruest.geo` | Oberflächen-Gerüst aus Kugeldrache 1.0 (ohne Code) |

Fund für andere Programme: `FileCreate` (Kernel 53) kürzt eine vorhandene Datei nur mit `AH = 0`. Mit
`AH = 1` bleibt hinten ein Rest stehen, wenn die neue kürzer ist.

## Bauen und testen

Gebraucht werden `nasm`, `python3` und Open Watcom (`wcc`, `wlink`).

```sh
sh build.sh                    # TRESOR.GEO und VAULT.GEO
sh tests/test.sh               # Emulator-Test (unicorn, pillow, cryptography)
sh tools/make_release.sh 1.0   # ZIP für ein Release nach out/
```

## Stand

Geprüft in GeoWorks 1.28 unter DOSBox 0.74 mit VGA 640 x 480, SVGA 800 x 600 und EGA 640 x 350:
einrichten, öffnen, Einträge, Zwischenablage mit dem Notizblock, Symbolgröße, Sicherung im
FreeGEOS-Format, Hilfe, Info, verlassen; die englische Fassung mit VGA. Im Emulator-Test stimmen
SHA-256 und ChaCha20 mit Python überein, und nach dem Verschließen ist nichts Geheimes mehr im
Speicher. Noch nicht geprüft: Basebox mit `BB72_64.GEO` und ein echter alter Rechner.

---

# Password Vault for GeoWorks 1.*

Keeps your passwords encrypted behind one master password. Native 8086 application for GeoWorks 1.*
(Ensemble 1.2 / GeoWorks 1.28), based on
[Passwort-Tresor for FreeGEOS](https://github.com/JMGeithain/freegeos-passwort-tresor).

![Password Vault](docs/english.png)

Copy `VAULT.GEO` to `GEOWORKS\WORLD` and open it. Usage: [readme.txt](readme.txt) or the Help menu.
**If you forget the master password, your entries are lost.**

- up to 200 entries, search as you type, password generator
- the clipboard is overwritten after 30 seconds; the vault locks after 3 minutes without use
- PBKDF2-HMAC-SHA-256, ChaCha20 and HMAC-SHA-256; same file format as the FreeGEOS version
- use a long master password, ideally five or more random words; the program has not been reviewed independently

## Lizenz / License

Apache-Lizenz 2.0, Copyright 2026–2027 Johannes Möller, Syhra.
Programmiert mit Hilfe von KI (Muse, ChatGPT und Claude).
