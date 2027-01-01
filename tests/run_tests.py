"""python3 tests/run_tests.py de.com de.map ausgabeordner [en.com en.map]
Prueft den Passwort-Tresor in einem 8086-Emulator:
 * SHA-256, PBKDF2 und ChaCha20 gegen Pythons hashlib und cryptography, in
   beiden Fassungen (8086 und 386); obere Registerhaelften bleiben heil
 * Ablauf: einrichten, Eintraege, Suche, kopieren, verschliessen, oeffnen,
   Hauptpasswort aendern, Sicherung, beschaedigte Datei, volle Platte
 * die Datei liest tools/tresor_lesen.py, das Programm fuer FreeGEOS-Tresore
 * nach dem Verschliessen steht nichts Geheimes mehr im Speicher
 * nach jedem Schritt gleicht das nach und nach gezeichnete Bild dem ganz neuen
Nebenbei: kein Schreiben an falsche Stellen, kein vergessener Block."""
import hashlib, hmac, os, sys
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools')]
from emu import *
from PIL import ImageChops
from tresor_lesen import read_vault
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms
C, M, O = sys.argv[1:4]; os.makedirs(O, exist_ok=True); D = 'DOCUMENT\\'
NONE, LOCKED, GATHER, WORK, SWING, OPEN = range(6)
rnd = random.Random(1)

# ---- Rechenkern
e = Emu(C, M); scratch = e.var['part']
for cpu in (0, 1):
    e.put('cpu386', [cpu]); mu = e.mu
    for n in list(range(0, 130, 7))+[55, 56, 63, 64]:       # SHA-256 ueber ShaBlock
        d = rnd.randbytes(n); m = d+b'\x80'+bytes(-(n+9) % 64)+struct.pack('>Q', 8*n); h = [0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19]
        mu.mem_write(CS*16+scratch, struct.pack('<8I', *h))
        for i in range(0, len(m), 64):
            e.put('shaw', struct.pack('<16I', *struct.unpack_from('>16I', m, i)))
            for r in 'EAX EBX ECX EDX ESI EDI'.split(): mu.reg_write(globals()['UC_X86_REG_'+r], 0xabcd1234)
            e.c('ShaBlock', scratch)
            for r in 'EBX ECX EDX ESI EDI'.split(): assert mu.reg_read(globals()['UC_X86_REG_'+r]) == 0xabcd1234, r
            assert mu.reg_read(UC_X86_REG_EAX)>>16 == 0xabcd
        assert struct.pack('>8I', *struct.unpack('<8I', mu.mem_read(CS*16+scratch, 32))) == hashlib.sha256(d).digest(), (cpu, n)
for _ in range(20):                                         # ChaCha20: Block gegen cryptography
    k, no = rnd.randbytes(32), rnd.randbytes(16); s = b'expand 32-byte k'+k+no; e.mu.mem_write(CS*16+scratch, s); e.c('ChaRounds', scratch)
    x = struct.unpack('<16I', e.mu.mem_read(CS*16+scratch, 64)); out = struct.pack('<16I', *((a+b) & 0xffffffff for a, b in zip(x, struct.unpack('<16I', s))))
    assert out == Cipher(algorithms.ChaCha20(k, no), None).encryptor().update(bytes(64))
e.put('cpu386', [9]); e.put('cpu386', [0]); e.c('CpuTest'); assert e.b('cpu386') == 1
e.put('part', bytes(64)); print('Rechenkern ok (8086 und 386)')

def same(e, what):                                          # teilweise gezeichnet == ganz gezeichnet
    e.tick(); a = e.img.copy(); e.draw(); d = ImageChops.difference(a, e.img).getbbox()
    if d: a.save(O+'/teil.png'); e.img.save(O+'/voll.png'); raise AssertionError((what, d))
def secrets(e, words):                                      # nirgends im Speicher zu finden
    mem = bytes(e.mu.mem_read(0, 0x72000))
    for w in words: assert w not in mem, ('steht noch im Speicher', w, hex(mem.index(w)))
MASTER = 'Apfel Brücke-Zelt 42'
def setup(e, pw=MASTER):
    assert e.b('state') == NONE; e.hit('VIEW'); assert e.b('panel') == 2
    e.type('kurz'); e.key(ENTER); e.tick(); assert e.b('panel') == 2 and e.w('err'); same(e, 'zu kurz')
    for _ in range(4): e.key(BACK)
    e.type(pw); e.key(TAB); e.type(pw[:-1]); e.key(ENTER); assert e.b('panel') == 2 and e.w('err'); same(e, 'ungleich')
    e.type(pw[-1]); e.key(ENTER); assert e.b('state') == GATHER; same(e, 'Zufall sammeln')
    for i in range(400):
        if e.b('state') != GATHER: break
        e.move(rnd.randrange(600), rnd.randrange(400))
        if i == 100: same(e, 'Lampen')
    assert i >= 239; e.until(OPEN)
def login(e, pw, ok=True):
    e.menu('open'); assert e.b('panel') == 1; e.type(pw); e.key(ENTER); assert e.b('state') == WORK; e.until(OPEN, LOCKED); assert (e.b('state') == OPEN) == ok
def new(e, title, user='', pw='', url='', note='', kind=0):
    e.menu('new'); assert e.b('panel') == 4; e.type(title); e.key(TAB)
    for _ in range(kind): e.key(RIGHT)
    for t in (user, pw, url, note): e.key(TAB); e.type(t)
    e.key(ENTER); assert e.b('panel') == 0, e.w('err')

# ---- Ablauf
e = Emu(C, M); same(e, 'Start'); e.shot(O+'/01-start.png'); e.hit('VIEW'); e.shot(O+'/02-einrichten.png'); e.key(ESC); setup(e); same(e, 'leer'); e.shot(O+'/03-leer.png')
assert len(e.files[D+'TRESOR.DAT']) == 44+64+32; rounds, L = read_vault(e.files[D+'TRESOR.DAT'], MASTER); assert L == [] and rounds >= 1000; print('eingerichtet,', rounds, 'Durchgaenge')
data = [('Router', 'admin', 'tk!Wm7=qRz&48dPf', '192.168.0.1', 'Steht im Flur. Nach einem Stromausfall zwei Minuten warten.', 4), ('Bibliothek', 'jm', 'geheim123', 'www.bibliothek.de', '', 0),
        ('Übungsraum', 'chor', 'x', '', 'Schlüssel bei Ute', 6), ('Computerclub', 'j.moeller', 'geheim123', '', '', 3), ('ärzte', '', '', '', '', 6), ('Bank', '4711', 'Zz9!'*11, '', 'n'*119, 2)]
for t, u, p, a, n, k in data: new(e, t, u, p, a, n, k); same(e, t)
rounds, L = read_vault(e.files[D+'TRESOR.DAT'], MASTER); assert [x['name'] for x in L] == ['ärzte', 'Bank', 'Bibliothek', 'Computerclub', 'Router', 'Übungsraum'], [x['name'] for x in L]
for t, u, p, a, n, k in data: x = next(x for x in L if x['name'] == t); assert (x['benutzer'], x['passwort'], x['adresse'], x['notiz'], x['datum']) == (u, p[:47], a, n, '1.1.2027'), x
assert all(not any(x['roh'][31:32]) for x in L); assert e.files[D+'TRESOR.BAK'] and D+'TRESOR.NEU' not in e.files
e.type('flur'); e.tick(); assert e.w('numvis') == 1; same(e, 'Suche'); e.shot(O+'/04-eintrag.png'); e.key(ESC); assert e.w('numvis') == 6
e.type('GEHEIM'); assert e.w('numvis') == 0; same(e, 'nichts'); e.key(ESC); e.type('übung'); assert e.w('numvis') == 1; e.key(ESC)
for _ in range(2): e.key(DOWN)
assert e.w('sel') == 2; e.menu('show'); assert e.b('show'); same(e, 'zeigen'); e.shot(O+'/05-gezeigt.png'); assert any('Computerclub' in t for t in e.texts)
e.wait(31); assert not e.b('show'); same(e, 'wieder verdeckt')
e.hit('FILTER'); e.shot(O+'/06-arten.png'); l,t,r,b = e.rect('POP'); e.move(l+30, t+40); same(e, 'Aufklappliste'); e.click(l+30, t+2+17*3+5); assert e.b('filter') == 3 and e.w('numvis') == 1; same(e, 'Filter'); e.hit('FILTER'); e.key(UP); e.key(UP); e.key(UP); e.key(UP); e.key(ENTER); assert e.b('filter') == 7
# Zwischenablage
e.key(DOWN); e.menu('pas'); assert e.clip == b'Zz9!'*11, e.clip; p = e.clip; e.wait(10); e.shot(O+'/07-kopiert.png'); assert e.clip == p; same(e, 'Countdown'); e.wait(21); assert e.clip == b' '*len(p) and e.clips[-2:] == [b' '*len(p)]*2, e.clip; same(e, 'geleert')
e.menu('user'); e.clip = b'etwas anderes'; e.wait(31); assert e.clip == b'etwas anderes'
# Bearbeiten, Erzeugen, Textfeld
e.type('router'); e.key(ENTER); assert e.b('panel') == 4; e.shot(O+'/08-aendern.png'); e.key(END); e.type(' 2'); e.key(LEFT, shift=True); e.key(LEFT, shift=True); e.menu('cut'); assert e.clip == b' 2'; e.menu('paste'); assert e.str('edit') == 'Router 2'; same(e, 'Textfeld')
e.hit('GEN'); assert e.b('alert') == 4; same(e, 'Frage'); e.shot(O+'/09-frage.png'); e.hit('YES'); pw = e.str('edit', 80); assert len(pw) == 16 and not set(pw) & set('Il1O0') and pw != 'tk!Wm7=qRz&48dPf'; same(e, 'erzeugt')
l,t,r,b = e.rect('LEN'); e.click(r-27, (t+b)//2); e.hit('SPEC'); e.hit('GEN'); e.key('j'); pw = e.str('edit', 80); assert len(pw) == 40 and pw.isalnum(), pw; same(e, '40 Zeichen'); e.hit('OK'); assert e.w('count') == 6
x = read_vault(e.files[D+'TRESOR.DAT'], MASTER)[1]; assert next(y for y in x if y['name'] == 'Router 2')['passwort'] == pw; assert e.str('find') == 'router'; e.key(ESC)
# Loeschen
e.key(DOWN); n = e.w('numvis'); e.menu('delete'); same(e, 'Loeschen?'); e.key('n'); assert e.w('count') == n; e.hit('BDEL'); e.hit('YES'); assert e.w('count') == n-1; same(e, 'geloescht')
# Verschliessen: nichts bleibt
e.menu('lock'); assert e.b('state') == LOCKED and not any(e.rd('key', 32)) and len(e.blk) == 1; same(e, 'verschlossen'); e.shot(O+'/10-zu.png')
words = [w.encode('mac_roman') for w in (pw, 'geheim123', MASTER, 'Stromausfall', 'j.moeller', 'Computerclub')]; secrets(e, words)
login(e, 'falsch falsch', False); assert e.b('panel') == 1 and e.w('err'); same(e, 'falsches Passwort'); e.shot(O+'/11-falsch.png'); e.key(ESC); login(e, MASTER); assert e.w('count') == 5
# von selbst
e.menu('edit'); e.wait(170); assert e.b('state') == OPEN; e.wait(15); assert e.b('state') == LOCKED and e.b('panel') == 0; secrets(e, words); same(e, 'von selbst zu'); e.menu('t0'); login(e, MASTER); e.wait(2000); assert e.b('state') == OPEN; e.menu('t10'); assert e.files['STATE\\TRESOR.SAV'] == b'TR\x0a\0'
# Sicherung, Hauptpasswort aendern
e.menu('backup'); assert e.b('alert') == 1; same(e, 'Sicherung'); e.key(ENTER); assert e.files[D+'270101A.TRS'] == e.files[D+'TRESOR.DAT']; e.menu('backup'); e.key(ENTER); assert D+'270101B.TRS' in e.files
NEU = 'neues langes Wort'; e.menu('master'); e.shot(O+'/12-hauptpasswort.png'); e.type('stimmt nicht'); e.key(TAB); e.type(NEU); e.key(TAB); e.type(NEU); e.key(ENTER); e.until(OPEN); assert e.b('panel') == 3 and e.w('err'); same(e, 'altes falsch')
e.type(MASTER); e.key(TAB); e.type(NEU); e.key(TAB); e.type(NEU); e.key(ENTER); e.until(OPEN); assert e.b('panel') == 0; assert len(read_vault(e.files[D+'TRESOR.DAT'], NEU)[1]) == 5 and D+'TRESOR.BAK' not in e.files; same(e, 'geaendert')
new(e, 'Nur neu', pw='abc'); e.menu('restore'); assert e.b('panel') == 5; same(e, 'Sicherungen'); e.shot(O+'/13-sicherungen.png'); e.key(DOWN); e.key(ENTER); assert e.b('alert') == 5; e.key('j'); assert e.b('state') == LOCKED and e.b('panel') == 1; e.type(MASTER); e.key(ENTER); e.until(OPEN); assert e.w('count') == 5
assert len(read_vault(e.files[D+'TRESOR.BAK'], NEU)[1]) == 6
# Platte voll
before = e.files[D+'TRESOR.DAT']; e.full = sum(map(len, e.files.values()))+500; new(e, 'passt nicht', pw='q'); assert e.b('alert') == 1 and e.b('dirty') and e.files[D+'TRESOR.DAT'] == before and D+'TRESOR.NEU' not in e.files; same(e, 'voll'); e.key(ENTER); e.menu('lock'); assert e.b('alert') == 2; e.key(ESC); e.full = False; e.menu('lock'); assert e.b('state') == LOCKED and len(read_vault(e.files[D+'TRESOR.DAT'], MASTER)[1]) == 6
# beschaedigt
good = e.files[D+'TRESOR.DAT']; bad = bytearray(good); bad[300] ^= 1; e.files[D+'TRESOR.DAT'] = bytes(bad); login(e, MASTER, False); e.key(ESC); e.files[D+'TRESOR.DAT'] = good[:200]; e.menu('open'); assert e.b('alert') == 6; same(e, 'kaputt'); e.key('j'); assert e.b('panel') == 1; e.type(MASTER); e.key(ENTER); e.until(OPEN); assert e.w('count') == 5
# Ende: leert die Zwischenablage und den Speicher, der Tick hoert auf
e.key(DOWN); e.menu('pas'); k = e.clip; assert k.strip(); e.run(e.proc[5]); assert e.clip == b' '*len(k); secrets(e, words+[NEU.encode()]); assert not any(e.rd('pool', 32)); p = e.posted; e.tick(); assert e.posted == p; print('Ablauf ok, Stapel bis', hex(0xff00-e.low))
# Stromausfall beim Umkopieren: TRESOR.NEU ist ganz, TRESOR.DAT nicht
f = {D+'TRESOR.NEU': good, D+'TRESOR.DAT': good[:100]}; e = Emu(C, M, files=f); assert e.b('state') == LOCKED and f == {D+'TRESOR.DAT': good}

# ---- voller Tresor mit 200 Eintraegen, wie ihn FreeGEOS schreibt (andere Reihenfolge, Zeilenende in der Notiz)
def write(pw, names, rounds=1000):
    salt, no = rnd.randbytes(16), rnd.randbytes(12); plain = rnd.randbytes(32)+struct.pack('<H', len(names))+bytes(30)
    for i, n in enumerate(names): plain += struct.pack('<32s48s48s56s120sBBHBB10x', n.encode('mac_roman'), b'u%d' % i, b'pw%d' % i, b'', b'erste Zeile\rzweite', i % 7, 0, 2026, 12, 31)
    key = hashlib.pbkdf2_hmac('sha256', pw.encode('mac_roman'), salt, rounds); enc, mac = (hmac.new(key, t, 'sha256').digest() for t in (b'Tresor Inhalt', b'Tresor Siegel'))
    d = struct.pack('<8sBBI16s12sH', b'PWTRESOR', 1, 1, rounds, salt, no, len(plain))+Cipher(algorithms.ChaCha20(enc, b'\1\0\0\0'+no), None).encryptor().update(plain); return d+hmac.new(mac, d, 'sha256').digest()
names = ['Eintrag %03d' % i for i in range(200)]; rnd.shuffle(names); f = {D+'FREEGEOS.TRS': write(MASTER, names)}
e = Emu(C, M, files=f); e.menu('restore'); e.key(ENTER); assert e.b('state') == LOCKED and e.b('panel') == 1, e.b('state'); e.type(MASTER); e.key(ENTER); e.until(OPEN); assert e.w('count') == 200 and len(e.blk) == 9; same(e, '200'); e.shot(O+'/14-voll.png')
e.menu('new'); assert e.b('alert') == 1; e.key(ENTER); e.key(0xff97); e.key(0xff97); same(e, 'blaettern'); l,t,r,b = e.rect('BAR'); e.run(e.vis[0xc3], cx=l+5, dx=b-6); e.wait(1); e.wait(1); e.run(e.vis[0xc4], cx=l+5, dx=b-6); same(e, 'Rollbalken')
for _ in range(3): e.menu('delete'); e.key(ENTER)
e.menu('lock'); x = read_vault(f[D+'TRESOR.DAT'], MASTER)[1]; assert len(x) == 197 and [y['name'] for y in x] == sorted(y['name'] for y in x) and all(y['notiz'] == 'erste Zeile\rzweite' for y in x); print('200 Eintraege ok')
e = Emu(C, M, files=f, cpu=0); login(e, MASTER); assert e.w('count') == 197; e.menu('lock'); e.maxblk = 4; login(e, MASTER, False); assert e.b('alert') == 1 and len(e.blk) == 1; same(e, 'Speicher knapp'); print('8086-Weg und knapper Speicher ok')

# ---- andere Fenstergroessen: nichts ueberlappt, alles passt
def sizes(C, M, tag):
    for vw, vh in ((610, 226), (620, 268), (600, 300), (780, 520), (1060, 540), (1430, 740)):
        e = Emu(C, M, vw=vw, vh=vh, files={D+'TRESOR.DAT': write(MASTER, ['Router', 'Bibliothek Groitzsch Zweigstelle', 'Bank', 'E-Mail privat'])}); e.shot('%s/%s-%dx%d-zu.png' % (O, tag, vw, vh)); same(e, 'zu'); login(e, MASTER); e.menu('show'); same(e, 'auf'); e.shot('%s/%s-%dx%d-auf.png' % (O, tag, vw, vh))
        for m, pn in (('edit', 4), ('master', 3)):
            e.menu(m); assert e.b('panel') == pn; same(e, m); e.shot('%s/%s-%dx%d-%s.png' % (O, tag, vw, vh, m)); items = [n for n in ITEMS if n in ('TITLE KIND USER PASS URL NOTE LEN UP DIG SPEC GEN OK CANCEL' if pn == 4 else 'OLD NEW REP OK CANCEL').split()]; rs = [e.rect(n) for n in items]
            for i, a in enumerate(rs):
                assert 0 <= a[0] < a[2] <= vw and 0 <= a[1] < a[3] <= vh, (vw, vh, items[i], a)
                for j in range(i): b = rs[j]; assert a[2] <= b[0] or b[2] <= a[0] or a[3] <= b[1] or b[3] <= a[1], (items[i], items[j])
            e.key(ESC)
        rs = [e.rect(n) for n in ITEMS[13:20]]; assert all(a[2] <= b[0] for a, b in zip(rs, rs[1:])) and rs[-1][2] <= vw, (vw, rs)
sizes(C, M, 'de')
if len(sys.argv) > 5: sizes(sys.argv[4], sys.argv[5], 'en')
print('Fenstergroessen ok'); print('ALLES OK')
