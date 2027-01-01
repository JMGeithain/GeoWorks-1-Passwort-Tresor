#!/usr/bin/env python3
"""Packt das assemblierte Programm in eine GEO-Datei fuer GeoWorks 1.*.

python3 tools/pack_geo.py programm.com programm.map hilfeordner iconordner ziel.geo de|en

Als Geruest dient tools/geruest.geo: Kopf, Prozessdaten und Oberflaeche von
Kugeldrache 1.0 (mit dem PC/GEOS 1 SDK gebaut), ohne dessen Code und Bilder.
Dieses Skript tauscht Code, Menues, Hilfe, Symbole und Namen aus und schreibt
die Verschiebetabellen neu. Das Programm kommt als COM-Datei vom Linker wlink:
Code und Daten in einem Segment ab Adresse 0. Es braucht nur Python; das SDK ist nicht noetig.

Aufbau einer GEO-Datei (1.x): Kopf mit Namen und Token, Import- und
Exporttabelle, dann je Ressource Groesse (Wort), Lage (Doppelwort), Laenge der
Verschiebetabelle (Wort) und Flags (Wort), danach die Ressourcen selbst,
auf 16 Bytes aufgefuellt und von ihrer Verschiebetabelle gefolgt."""
import re, struct, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
# ---- Texte der Menues. (Text, unterstrichener Buchstabe, Kurztaste, Nachricht)
# Die Nachrichten stehen in derselben Reihenfolge in geruest.nasm (m_open ...).
CTRL = 0x2000                                   # Strg + Buchstabe
TEXTS = dict(
    de=dict(title='Passwort-Tresor', name=b'tresor  ', token=b'TRSR', help='Hilfe', helpitem='Hilfe zum Passwort-Tresor', info='Info über Passwort-Tresor',
            up='Seite hoch', down='Seite runter', close='Schließen', quit='Verlassen', menus=(
        ('Tresor', (('Öffnen…',0,CTRL+ord('o'),0x0c10),('Verschließen',0,CTRL+ord('l'),0x0c11),('Hauptpasswort ändern…',0,0,0x0c12),
                    ('Sicherungskopie anlegen',0,0,0x0c13),('Sicherung zurückholen…',10,0,0x0c14))),
        ('Eintrag', (('Neu…',0,CTRL+ord('n'),0x0c20),('Ändern…',0,CTRL+ord('e'),0x0c21),('Löschen…',0,CTRL+ord('d'),0x0c22),
                     ('Benutzer kopieren',0,CTRL+ord('b'),0x0c23),('Passwort kopieren',0,CTRL+ord('p'),0x0c24),('Passwort zeigen / verdecken',9,CTRL+ord('z'),0x0c25))),
        ('Bearbeiten', (('Ausschneiden',0,0x9f9a,0x0c26),('Kopieren',0,0xaf98,0x0c27),('Einfügen',0,0x9f98,0x0c28),('Alles markieren',6,0,0x0c29))),
        ('Optionen', (('Nach 1 Minute verschließen',5,0,0x0c2a),('Nach 3 Minuten verschließen',5,0,0x0c2b),('Nach 10 Minuten verschließen',6,0,0x0c2c),
                      ('Nicht von selbst verschließen',0,0,0x0c2d),('Volle Fenstergröße',0,0,0x0c2e))))),
    en=dict(title='Password Vault', name=b'vault   ', token=b'TRSE', help='Help', helpitem='Help for Password Vault', info='About Password Vault',
            up='Page up', down='Page down', close='Close', quit='Exit', menus=(
        ('Vault', (('Open…',0,CTRL+ord('o'),0x0c10),('Lock',0,CTRL+ord('l'),0x0c11),('Change master password…',0,0,0x0c12),
                   ('Create backup',7,0,0x0c13),('Restore backup…',0,0,0x0c14))),
        ('Entry', (('New…',0,CTRL+ord('n'),0x0c20),('Edit…',0,CTRL+ord('e'),0x0c21),('Delete…',0,CTRL+ord('d'),0x0c22),
                   ('Copy user',5,CTRL+ord('b'),0x0c23),('Copy password',5,CTRL+ord('p'),0x0c24),('Show / hide password',0,CTRL+ord('z'),0x0c25))),
        ('Clipboard', (('Cut',2,0x9f9a,0x0c26),('Copy',0,0xaf98,0x0c27),('Paste',0,0x9f98,0x0c28),('Select all',0,0,0x0c29))),
        ('Options', (('Lock after 1 minute',11,0,0x0c2a),('Lock after 3 minutes',11,0,0x0c2b),('Lock after 10 minutes',12,0,0x0c2c),
                     ('Never lock by itself',0,0,0x0c2d),('Full window size',0,0,0x0c2e))))))
SAME = 0x4000                                   # Verweis im selben Block

def load(path):
    d = Path(path).read_bytes(); n, imp, exp = struct.unpack_from('<3H', d, 0xd0); p = 0x120+14*imp+4*exp; head = d[:p]
    sz = struct.unpack_from('<%dH'%n, d, p); p += 2*n
    of = struct.unpack_from('<%dI'%n, d, p); p += 4*n
    rl = struct.unpack_from('<%dH'%n, d, p); p += 2*n
    fl = struct.unpack_from('<%dH'%n, d, p)
    return head, [[d[of[i]:of[i]+sz[i]], d[of[i]+(sz[i]+15&~15):of[i]+(sz[i]+15&~15)+rl[i]], fl[i]] for i in range(n)]
def save(path, head, res):
    n = len(res); head = bytearray(head); struct.pack_into('<H', head, 0xd0, n); struct.pack_into('<H', head, 0x118, n)
    pos = len(head)+10*n; body = b''; of = []
    for data, rel, _ in res:
        of.append(pos+len(body)); body += data+b'\0'*(-len(data)%16)+rel
    t = struct.pack('<%dH'%n, *(len(r[0]) for r in res))+struct.pack('<%dI'%n, *of)+struct.pack('<%dH'%n, *(len(r[1]) for r in res))+struct.pack('<%dH'%n, *(r[2] for r in res))
    Path(path).write_bytes(bytes(head)+t+body)

def chunks(b):
    """Objektblock -> (Kopf, {Nummer: [Flags, Daten]}); Chunk 0x20 = Flags"""
    n = struct.unpack_from('<H', b, 10)[0]; c = {}
    for i in range(n):
        p = struct.unpack_from('<H', b, 0x20+2*i)[0]
        c[0x20+2*i] = None if p == 0 else b'' if p == 0xffff else b[p:p+struct.unpack_from('<H', b, p-2)[0]-2]
    fl = c.pop(0x20); return b[:0x20], {k: None if v is None else [fl[(k-0x20)//2], v] for k, v in c.items()}
def block(head, c):
    """Chunktabelle und Chunks neu schreiben (je Chunk Laengenwort, auf 4 Bytes)"""
    n = len(c)+1; fl = bytes([0]+[c[k][0] if c[k] else 0 for k in sorted(c)])
    out = bytearray(head+b'\0'*(2*n)); out += b'\0'*(-len(out)%4 and 4-len(out)%4)
    def put(k, v):
        if v == b'': struct.pack_into('<H', out, k, 0xffff); return
        while len(out)%4: out.append(0)
        struct.pack_into('<H', out, k, len(out)+2); out.extend(struct.pack('<H', len(v)+2)+v)
    put(0x20, fl)
    for k in sorted(c):
        if c[k]: put(k, c[k][1])
    while len(out)%4: out.append(0)
    struct.pack_into('<H', out, 8, len(out)); struct.pack_into('<H', out, 10, n)
    out += b'\0'*(-len(out)%16); struct.pack_into('<H', out, 0x14, len(out)); return bytes(out)
def text(s): return s.encode('mac_roman')
def mon(s, m=0xff): return struct.pack('<HHBB', 1, 0, 0, m)+text(s)+b'\0'

def main(binf, mapf, helpd, icond, out, lang):
    L = TEXTS[lang]; TITLE, NAME, TOKEN = L['title'], L['name'], L['token']; LONG = TITLE.encode('mac_roman')
    # ---- Programm: COM-Datei, dahinter Nullen fuer die Variablen (_BSS)
    size = int(re.search(r'Memory size:\s+([0-9a-f]+)', Path(mapf).read_text())[1], 16)
    code = Path(binf).read_bytes(); assert len(code) <= size; code = code.ljust(size, b'\0')
    def words(mark, n):                         # Tabelle nach einer Kennung: Anzahl, je n Worte
        assert code.count(mark) == 1, mark; p = code.index(mark)+len(mark); k = struct.unpack_from('<H', code, p)[0]
        return [struct.unpack_from('<%dH'%n, code, p+2+2*n*i) for i in range(k)]
    rels = sorted(words(b'GEORELOC', 2)); mets = words(b'GEOMETHO', 2); nm = len(mets)
    head, res = load(HERE/'geruest.geo')
    # ---- Kopf: Langname, Token, Name
    head = bytearray(head); head[0x20:0x44] = LONG.ljust(0x24, b'\0'); head[0x14:0x18] = head[0x100:0x104] = TOKEN; head[0xf4:0xfc] = NAME
    # ---- Code und seine Aufrufe von Kernel (Art 0) und Bibliotheken (Art 14h)
    assert len(code) < 0xfff0, 'Programm zu gross: %d'%len(code)
    for r, _ in rels: assert code[r-1] == 0x9a, hex(r)
    res[2][1] = b''.join(struct.pack('<BBH', 0, 0, r) if lib == 0xffff else struct.pack('<BBH', 0x14, lib, r) for r, lib in rels)
    # ---- Methodentabellen des Prozesses (0x46) und des Vis-Objekts (0x100)
    dg = bytearray(res[1][0]); assert dg[0x46] == nm
    assert list(struct.unpack_from('<%dH'%nm, dg, 0x52)) == [m for m, _ in mets], 'Methoden passen nicht zum Geruest'
    for i, (_, h) in enumerate(mets): struct.pack_into('<H', dg, 0x52+2*nm+4*i, h)
    # Vis-Objekt: Anzahl bei 0x106, ab 0x112 die Nachrichten, dann je ein
    # Fernzeiger; seine Segmentworte stehen in der Verschiebetabelle (22h)
    vis = words(b'G1VISCLS', 1); vn = len(vis); p = code.index(b'G1VISCLS')+10
    t = struct.unpack_from('<%dH'%(2*vn), code, p); dg = dg[:0x112]
    struct.pack_into('<H', dg, 0x106, vn); dg += struct.pack('<%dH'%vn, *t[:vn])
    rel = [res[1][1][i:i+4] for i in range(0, len(res[1][1]), 4)]; rel = [r for r in rel if struct.unpack('<H', r[2:])[0] < 0x112]
    for h in t[vn:]: dg += struct.pack('<HH', h, 2); rel.append(struct.pack('<BBH', 0x22, 0, len(dg)-2))
    res[2][0] = code
    dg += b'\0'*(-len(dg)%16); struct.pack_into('<H', dg, 0x14, len(dg)); res[1][1] = b''.join(rel)
    res[1][0] = bytes(dg)
    # ---- Oberflaeche
    hd, c = chunks(res[3][0])
    assert block(hd, c) == res[3][0], 'Geruest laesst sich nicht unveraendert zurueckschreiben'
    def w(k, off, v): b = bytearray(c[k][1]); struct.pack_into('<H', b, off, v); c[k][1] = bytes(b)
    c[0x26][1] = mon(TITLE)
    for n, k in dict(txt=0x86, crun=0x88, cel=0x8a, prun=0x8c, pel=0x8e).items(): c[k][1] = (Path(helpd)/('help_%s.bin'%n)).read_bytes()
    for k, t in ((0x78,L['help']),(0x7e,L['helpitem']),(0xa2,L['info']),(0xc4,L['quit'])): c[k][1] = mon(t, 0)
    for k, t, m in ((0x96,L['up'],0xff),(0x9a,L['down'],0xff),(0x9e,L['close'],0xfe),(0xae,L['info'],0xff)): c[k][1] = mon(t, m)
    def search(k): b = bytearray(c[k][1]); b[26] |= 4; c[k][1] = bytes(b)      # hier nach Kurztasten suchen (GA_KBD_SEARCH_PATH)
    # Knopfleiste weglassen: das Hilfe-Menue zeigt gleich auf die Gruppe des
    # Info-Dialogs. Verweis auf den Nachbarn: +12, Kind: +16, Text: +20,
    # Hinweise: +24, Kurztaste eines Punktes: +22, Nachricht: +32.
    assert struct.unpack_from('<HH', c[0x76][1], 12) == (0x74, SAME)
    w(0x76, 12, 0xaa)
    # Alle Punkte der alten Menues weg. Neue Chunks kommen auf freie Plaetze,
    # danach ans Ende der Tabelle.
    item, menu, hint = bytes(c[0x4a][1]), bytes(c[0x44][1]), bytes(c[0x48][1])
    for k in list(range(0x32, 0x44, 2))+[0x30]+list(range(0x4a, 0x76, 2)): c[k] = None
    # Ohne den Groessenhinweis oeffnet GeoWorks das Fenster fast bildschirmgross
    w(0x24, 0x18, 0); c[0xbe] = None
    free = [k for k in sorted(c) if c[k] is None and k > 0x22]
    def new(flags, data):
        if not free: n = max(c)+2; c[n] = c[n+2] = None; free.extend((n, n+2))  # immer zu zweit, damit die Tabelle gerade bleibt
        k = free.pop(0); c[k] = [flags, data]; return k
    def chain(parent, last, items):             # Menuepunkte anlegen; last = was hinter dem letzten kommt
        ks = [new(7, item) for _ in items]; w(parent, 16, ks[0])
        for i, (k, (t, m, key, msg)) in enumerate(zip(ks, items)):
            w(k, 12, ks[i+1] if i < len(ks)-1 else last); w(k, 20, new(2, mon(t, m)) if t else 0); w(k, 22, key); w(k, 32, msg)
    M = L['menus']
    # Menue 1 (0x2a) und das letzte (0x44) gibt es schon; hinter den Punkten von
    # Menue 1 folgen wie bisher Info (0xa0) und Verlassen
    c[0x2c][1] = mon(M[0][0], 0); chain(0x2a, 0xa0, M[0][1])
    c[0x46][1] = mon(M[3][0], 0); chain(0x44, 0x45, M[3][1])
    prev = 0x2a
    for t, items in M[1:3]:
        k = new(3, menu); w(k, 20, new(2, mon(t, 0))); w(k, 24, new(2, hint)); chain(k, k+1, items); w(prev, 12, k); prev = k
    w(prev, 12, 0x44)
    # Strg+X, C, V, A: Ein Menuepunkt hat nur eine Kurztaste, und Strg mit einem
    # Buchstaben kommt beim Fenster nie an. Darum stehen dieselben Befehle noch
    # einmal in einem Dialog, den niemand oeffnet (Kopie des Info-Dialogs).
    hid = new(3, c[0xac][1]); w(hid, 12, 0xab); w(hid, 20, 0); w(hid, 24, 0); w(0xac, 12, hid)
    chain(hid, hid+1, [('', 0, CTRL+ord(ch), 0x0c26+i) for i, ch in enumerate('xcva')])
    for k in [0x24, 0x2a, 0xaa, hid]+[k for k in c if c[k] and c[k][1][:4] == menu[:4] and k not in (0x76, 0x7c, 0x90, 0xb4, 0xc0, 0xaa)]: search(k)
    # Info-Dialog etwas hoeher, fuer eine Zeile mehr
    b = bytearray(c[0xb2][1]); p = b.index(struct.pack('<2H', 300, 262)); assert b[p:p+8] == struct.pack('<4H', 300, 262, 300, 262)
    b[p:p+8] = struct.pack('<4H', 300, 278, 300, 278); c[0xb2][1] = bytes(b)
    res[3][0] = block(hd, c)
    hd, c = chunks(res[4][0]); app = bytearray(c[0x24][1]); app[30:34] = TOKEN; c[0x24][1] = bytes(app); c[0x26][1] = mon(TITLE); res[4][0] = block(hd, c)
    for r in range(5, 11):                      # Programmsymbole
        hd, c = chunks(res[r][0]); c[0x22][1] = (Path(icond)/('mon_%d.bin'%r)).read_bytes(); res[r][0] = block(hd, c)
    save(out, head, res[:12]); print('%s: %d Bytes, Code %d'%(out, Path(out).stat().st_size, len(code)))
if __name__ == '__main__': main(*sys.argv[1:])
