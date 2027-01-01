"""Laesst den Passwort-Tresor in einem 8086-Emulator (unicorn) laufen und
zeichnet die GEOS-Aufrufe nach. Nach dem Muster aus Dame und LED-Maschine.
Nachgebildet sind Speicherbloecke (mit Sperrzaehler und Schutzrand), Dateien
in Ordnern, Zwischenablage, Uhr und Zeichnen. Ein Ersatz fuer einen Lauf in
GeoWorks ist das nicht."""
import random, re, struct, time
from unicorn import *
from unicorn.x86_const import *
from PIL import Image, ImageDraw, ImageFont
CS, DS, SS, HEAP = 0x1000, 0x3000, 0x2000, 0x3800
PAL = [(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),
       (85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
R = {n: globals()['UC_X86_REG_'+n.upper()] for n in ('ax','bx','cx','dx','si','di','bp','sp','ds','es','cs','ss','eflags')}
VARS = 'state count key pwold pw pw2 numvis sel edit clip panel alert wr head find cpu386 blocks dirty show err pool lockmin pop filter part focus shaw order'.split()
ITEMS = 'FIND OLD NEW REP TITLE USER PASS URL NOTE FILTER LIST BAR VIEW BOPEN BNEW BEDIT BDEL BUSER BPASS BSHOW CUSER CPASS FOOT KIND LEN UP DIG SPEC GEN FILES FBAR OK CANCEL YES NO POP'.split()
W = {n: i for i, n in enumerate(ITEMS)}
BACK, TAB, ENTER, ESC, UP, DOWN, RIGHT, LEFT, HOME, END, DEL = 0xff08, 0xff09, 0xff0d, 0xff1b, 0xff90, 0xff91, 0xff92, 0xff93, 0xff94, 0xff95, 0xff9a
MENU = dict(open=0xc10, lock=0xc11, master=0xc12, backup=0xc13, restore=0xc14, new=0xc20, edit=0xc21, delete=0xc22, user=0xc23, pas=0xc24, show=0xc25,
            cut=0xc26, copy=0xc27, paste=0xc28, all=0xc29, t1=0xc2a, t3=0xc2b, t10=0xc2c, t0=0xc2d)
s16 = lambda v: v-65536 if v > 32767 else v
GUARD = b'\xc5'*64
class Emu:
    def __init__(self, com, mapf, vw=630, vh=420, files=None, clip=None, date=(2027,1,1), cpu=None):
        self.vw, self.vh = vw, vh; txt = open(mapf).read()
        self.sym = {m[2]: int(m[1],16) for m in re.finditer(r'^0000:([0-9a-f]{4})[*+ ]\s+(\S+)', txt, re.M)}
        self.size = int(re.search(r'Memory size:\s+([0-9a-f]+)', txt)[1], 16); code = open(com,'rb').read(); assert CS*16+self.size < SS*16
        def words(mark):
            p = code.index(mark)+len(mark); k = struct.unpack_from('<H', code, p)[0]; return struct.unpack_from('<%dH'%(2*k), code, p+2)
        t = words(b'GEOMETHO'); self.proc = dict(zip(t[::2], t[1::2])); t = words(b'G1VISCLS'); self.vis = dict(zip(t[:len(t)//2], t[len(t)//2:]))
        self.var = dict(zip(VARS, struct.unpack_from('<%dH'%len(VARS), code, self.sym['_testTab'])))
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_16); mu.mem_map(0, 0x100000); mu.mem_write(0, b'\xcb'*0x240); mu.mem_write(CS*16, code)
        self.files = {} if files is None else files; self.clip = clip; self.clips = []; self.date = date; self.low = 0xff00
        self.fh = {}; self.nfh = 5; self.cwd = ['']; self.wild = []; self.skip = 1000; self.t0 = time.time(); self.posted = self.slept = 0; self.nofile = self.full = False
        self.blk = {}; self.lock = {}; self.heap = HEAP; self.nh = 0x300; self.maxblk = 99; self.freed = []; self.fonts = {}; self.area = self.text = 0; self.pt = 0; self.texts = []
        self.newimg(); self.rnd = random.Random(7)
        mu.hook_add(UC_HOOK_INSN, lambda uc,p,s,v,u: None, None, 1, 0, UC_X86_INS_OUT); mu.hook_add(UC_HOOK_INSN, lambda uc,p,s,u: self.rnd.randrange(256), None, 1, 0, UC_X86_INS_IN)
        mu.hook_add(UC_HOOK_INTR, self.dos); mu.hook_add(UC_HOOK_CODE, self.kernel, begin=0, end=0x23f)
        dat = CS*16+int(re.search(r'^CONST2\s.*?([0-9a-f]{4}):([0-9a-f]{4})', txt, re.M)[1],16)*16
        bad = lambda uc,acc,a,n,v,u: self.wild.append((hex(uc.reg_read(UC_X86_REG_IP)), hex(a)))
        for a, b in ((0x240, dat-1), (CS*16+self.size, SS*16-1), (SS*16, SS*16+0xA000), (DS*16+0x300, HEAP*16-1)): mu.hook_add(UC_HOOK_MEM_WRITE, bad, begin=a, end=b)
        self.draw()
        if cpu is not None: self.put('cpu386', bytes([cpu]))
    def newimg(self): self.img = Image.new('RGB',(self.vw,self.vh),(255,0,255)); self.d = ImageDraw.Draw(self.img); self.d.fontmode = '1'
    def g(self, r): return self.mu.reg_read(R[r])
    def s(self, r, v): self.mu.reg_write(R[r], v)
    def cf(self, v): self.s('eflags', self.g('eflags') & ~1 | bool(v))
    def rd(self, n, k, o=0): return bytes(self.mu.mem_read(CS*16+self.var[n]+o, k))
    def put(self, n, data, o=0): self.mu.mem_write(CS*16+self.var[n]+o, bytes(data))
    def b(self, n): return self.rd(n,1)[0]
    def w(self, n): return struct.unpack('<H', self.rd(n,2))[0]
    def str(self, n, o=0, k=240): return self.rd(n,k,o).split(b'\0')[0].decode('mac_roman')
    def zstr(self, seg, off): return bytes(self.mu.mem_read(seg*16+off,60)).split(b'\0')[0].decode('latin1').upper()
    def ticks(self): return int((time.time()-self.t0)*60)+self.skip
    def rect(self, item): return struct.unpack('<4h', self.rd('wr', 8, 8*W[item]))
    def dos(self, uc, no, u):
        assert no == 0x21, hex(no); ah = self.g('ax')>>8
        if ah == 0x2f: self.s('bx', 0x80); self.s('es', 0x70)
        elif ah == 0x1a: self.dta = self.g('ds')*16+self.g('dx')
        elif ah in (0x4e, 0x4f):
            if ah == 0x4e: assert self.zstr(self.g('ds'), self.g('dx')) == 'DOCUMENT\\*.TRS' and self.cwd[-1] == ''; self.find = sorted(f[9:] for f in self.files if f.startswith('DOCUMENT\\') and f.endswith('.TRS'))
            if self.find: uc.mem_write(self.dta+0x1e, self.find.pop(0).encode()+b'\0'); self.cf(0)
            else: self.cf(1)
        elif ah == 0x2a: self.s('cx', self.date[0]); self.s('dx', self.date[1]<<8|self.date[2])
        elif ah == 0x2c: self.s('cx', 0x0f2a); self.s('dx', self.rnd.randrange(0x3c63))
        else: raise AssertionError(hex(ah))
    def kernel(self, uc, n, size, ud):
        g = self.g; H = g('bx')
        if n == 0 and g('ax') in (0x24, 0x43) and g('cx') == 0x6050: h = 0x7200 if g('ax') == 0x24 else 0x7300; self.s('ax', h); self.s('bx', h); self.cf(0)
        elif n == 0:
            z = g('ax'); assert g('cx') == 0x8000, 'muss HAF_ZERO_INIT sein und nicht auslagerbar'
            if len(self.blk) >= self.maxblk: self.cf(1); self.s('bx', 0)
            else:
                a = next((q for q, k in self.freed if k == z), None)
                if a is None: a = self.heap+4; self.heap = a+(z+15)//16+4; assert self.heap < 0x7000, 'Testspeicher voll'
                else: self.freed.remove((a, z))
                uc.mem_write(a*16-64, GUARD+bytes(z)+b'\xc5'*(-z%16)+GUARD); self.blk[self.nh] = (a, z); self.lock[self.nh] = 0; self.s('bx', self.nh); self.nh += 1; self.cf(0)
        elif n == 2: a, z = self.blk.pop(H); assert not self.lock.pop(H); assert not any(uc.mem_read(a*16, z)), 'Block nicht geloescht'; self.freed.append((a, z))
        elif n == 5: self.lock[H] += 1; self.s('ax', self.blk[H][0]); self.s('bx', H)
        elif n == 6:
            if H not in (0x7200, 0x7300): self.lock[H] -= 1; assert self.lock[H] >= 0
        elif n in (24, 4, 146): self.cf(0)
        elif n == 25: self.s('ax', 0x20); self.cf(0)
        elif n == 28: a = g('ds')*16; uc.mem_write(a+0x20, b'\x32\0'); uc.mem_write(a+0x30, struct.pack('<H', g('cx')+2)); self.cf(0)
        elif n == 411:
            a = g('cx')*16
            if a == 0x72000: p, = struct.unpack('<H', uc.mem_read(a+0x20, 2)); k, = struct.unpack('<H', uc.mem_read(a+p-2, 2)); self.pend = bytes(uc.mem_read(a+p, k-2))
            self.s('ax', 7)
        elif n == 135: self.s('bx', 1)
        elif n == 127: assert g('bp') == 0; self.clip = self.pend; self.clips.append(self.clip)
        elif n == 128: self.s('bx', 1); self.s('ax', 9 if self.clip is not None else 0)
        elif n == 129: self.s('ax', 7)
        elif n == 130: pass
        elif n == 390: a = 0x72000; uc.mem_write(a+0x10, b'\x20\0'); uc.mem_write(a+0x20, b'\x32\0'); uc.mem_write(a+0x30, struct.pack('<H', len(self.clip)+2)+self.clip); self.s('ax', 0x7200); self.s('bp', 0x55)
        elif n == 391: assert g('bp') == 0x55
        elif n == 399: self.s('bx', 0x33)
        elif n == 398: pass
        elif n == 73: self.cwd.append(self.cwd[-1])
        elif n == 74: self.cwd.pop(); assert self.cwd
        elif n == 76: assert g('ax') == 0; self.cwd[-1] = ''; self.cf(0)
        elif n == 51: self.cwd[-1] = self.zstr(g('ds'), g('dx'))+'\\'; assert self.cwd[-1] in ('DOCUMENT\\', 'STATE\\'); self.cf(0)
        elif n in (52, 53):
            f = self.cwd[-1]+self.zstr(g('ds'), g('dx'))
            if n == 53 and not self.nofile: self.files[f] = b'' if g('ax')>>8 == 0 else self.files.get(f, b'')    # AH = 1 kuerzt nicht (in GeoWorks 1.28 gesehen)
            if f not in self.files or n == 53 and self.nofile: self.cf(1); self.s('ax', 2)
            else: self.nfh += 1; self.fh[self.nfh] = [f, 0]; self.s('ax', self.nfh); self.cf(0)
        elif n == 54: del self.fh[H]; self.cf(0)
        elif n == 56: self.cf(self.files.pop(self.cwd[-1]+self.zstr(g('ds'), g('dx')), None) is None)
        elif n == 60:
            f = self.fh[H]; f[1] = (len(self.files[f[0]]) if g('ax') & 255 == 2 else 0)+(g('cx')<<16 | g('dx')); self.s('dx', f[1]>>16); self.s('ax', f[1]&0xffff); self.cf(0)
        elif n == 58: f = self.fh[H]; k = g('cx'); d = self.files[f[0]][f[1]:f[1]+k]; f[1] += len(d); uc.mem_write(g('ds')*16+g('dx'), d); self.s('cx', len(d)); self.cf(len(d) < k)
        elif n == 59:
            f = self.fh[H]; d = bytes(uc.mem_read(g('ds')*16+g('dx'), g('cx')))
            if self.full and sum(map(len, self.files.values()))+len(d) > self.full: self.s('cx', 0); self.cf(1)
            else: q = self.files[f[0]]; self.files[f[0]] = q[:f[1]]+d+q[f[1]+len(d):]; f[1] += len(d); self.cf(0)
        elif n == 150: self.s('bx', 0x100+H)
        elif n == 149: self.s('bx', 0x99)
        elif n == 169:
            if g('ax') == 0x2063: self.s('bp', 0x55)
            elif g('ax') == 0x0c30: self.posted += 1
        elif n == 184: self.slept += g('ax'); self.skip += g('ax')
        elif n == 186: t = self.ticks(); self.s('ax', t & 0xffff); self.s('bx', t>>16)
        elif n == 440: self.s('ax',0); self.s('bx',0); self.s('cx',self.vw-1); self.s('dx',self.vh-1)
        elif n == 355: self.area = g('ax'); assert self.area < 16
        elif n == 359: self.text = g('ax'); assert self.text < 16
        elif n == 366: self.pt = g('dx'); assert self.pt in (10,12,14,18)
        elif n == 336:
            assert g('di') == 0x55; x0,y0,x1,y1 = map(s16,(g('ax'),g('bx'),g('cx'),g('dx'))); assert x1 >= x0 and y1 >= y0, (x0,y0,x1,y1); self.d.rectangle([x0,y0,x1,y1], fill=PAL[self.area])
        elif n == 330:
            assert g('di') == 0x55; raw = bytes(uc.mem_read(g('ds')*16+g('si'), g('cx'))); assert raw and min(raw) >= 32, raw; x = s16(g('ax')); y = s16(g('bx')); self.texts.append(raw.decode('mac_roman'))
            f = self.fonts.setdefault(self.pt, ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', round(self.pt*.85))); x0 = x
            for ch, c in zip(raw.decode('mac_roman'), raw):
                k = self.mu.mem_read(CS*16+self.sym['_bw%d'%self.pt]+c-32,1)[0]; gl = Image.new('1', (40, 30)); ImageDraw.Draw(gl).text((1,1), ch, fill=1, font=f); b = gl.getbbox()
                if b: q = gl.crop((b[0],0,b[2],30)); q = q.resize((max(1,min(k-1, q.width)),30)) if q.width > k-1 else q; self.img.paste(PAL[self.text], (x, y), q.convert('L'))
                x += k
            assert x0 >= 0 and x <= self.vw+2 or self.vw < 540, (raw, x0, x)
        elif n == 326:
            assert g('di') == 0x55; p = g('ds')*16+g('si'); w, h = struct.unpack('<HH', uc.mem_read(p,4)); assert bytes(uc.mem_read(p+4,2)) == b'\0\1' and w%2 == 0 and 0 < w*h <= 32000, (w,h)
            px = bytes(uc.mem_read(p+6, w//2*h)); q = bytearray(w*h); q[::2] = bytes(v>>4 for v in px); q[1::2] = bytes(v&15 for v in px)
            im = Image.frombytes('P', (w,h), bytes(q)); im.putpalette(sum(PAL,())); self.img.paste(im.convert('RGB'), (s16(g('ax')), s16(g('bx'))))
        elif n in (211, 212, 310, 362, 446, 447, 489): pass
        else: raise AssertionError('Kernelaufruf %d' % n)
        if n in (355,359,366,362,336,330,326):          # was nicht versprochen ist, geht verloren
            for r in ('ax','bx','cx','dx','si','es'): self.s(r, 0xdead)
    def check(self, what):
        assert not self.wild, (what, self.wild[:5]); assert not any(self.lock.values()), (what, 'noch gesperrt', self.lock); assert not self.fh, (what, 'Datei offen', self.fh); assert len(self.cwd) == 1, what
        for a, z in self.blk.values(): assert bytes(self.mu.mem_read(a*16-64, 64)) == GUARD and bytes(self.mu.mem_read((a+(z+15)//16)*16, 64)) == GUARD, (what, 'ueber den Rand')
    def run(self, off, **regs):
        mu = self.mu; sp = 0xff00
        for r, v in (('cs',CS),('ss',SS),('ds',DS),('es',DS),('sp',sp),('eflags',2)): self.s(r, v)
        mu.mem_write(SS*16+sp, struct.pack('<HH', 0xfff8, CS))
        for r, v in regs.items(): self.s(r, v & 0xffff)
        mu.emu_start(CS*16+off, CS*16+0xfff8); assert self.g('sp') == sp+4, hex(off); self.check(hex(off))
    def c(self, name, *a):
        sp = 0xff00; mu = self.mu
        for v in reversed(a): sp -= 2; mu.mem_write(SS*16+sp, struct.pack('<H', v & 0xffff))
        sp -= 2; mu.mem_write(SS*16+sp, struct.pack('<H', 0xfff8))
        for r, v in (('ds',CS),('es',CS),('ss',SS),('sp',sp),('cs',CS),('eflags',2)): self.s(r, v)
        mu.emu_start(CS*16+self.sym['_'+name], CS*16+0xfff8); assert self.g('sp') == sp+2, name; return self.g('ax')
    def draw(self): self.newimg(); self.run(self.vis[0x2071], bp=0x55)
    def tick(self, n=1):
        for _ in range(n): self.run(self.proc[0x0c30])
    def wait(self, secs): self.skip += int(secs*60); self.tick()
    def until(self, *states, limit=4000):
        while self.b('state') not in states: self.tick(); limit -= 1; assert limit, self.b('state')
    def key(self, k, shift=False, ctrl=False): self.run(self.vis[0x7b], cx=ord(k.encode('mac_roman')) if isinstance(k, str) else k, dx=4 | (0x400 if shift else 0) | (0x1000 if ctrl else 0)); return self.g('ax')
    def type(self, s):
        for ch in s: self.key(ch)
    def move(self, x, y, held=0): self.run(self.vis[0x7a], cx=x, dx=y, bp=0x8000 if held else 0)
    def click(self, x, y): self.run(self.vis[0xc3], cx=x, dx=y); self.run(self.vis[0xc4], cx=x, dx=y)
    def hit(self, item, dx=None, dy=None): l,t,r,b = self.rect(item); self.click(l+dx if dx is not None else (l+r)//2, t+dy if dy is not None else (t+b)//2); self.skip += 60; self.tick()
    def menu(self, name): self.run(self.vis[MENU[name]]); self.tick()
    def shot(self, path): self.tick(); self.img.save(path)
