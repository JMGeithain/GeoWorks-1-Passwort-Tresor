#!/bin/sh
# Paket fuer ein GitHub-Release: sh tools/make_release.sh 1.0
# -> out/Passwort-Tresor-GeoWorks1-1.0.zip mit beiden GEO-Dateien, LIESMICH.TXT,
#    README.TXT und LICENSE.TXT (DOS-Zeilenenden) und out/SHA256SUMS.txt
# Verpackt werden die GEO-Dateien, die im Ordner liegen; vorher also build.sh.
set -eu
cd "$(dirname "$0")/.."; mkdir -p out
python3 - "$1" <<'PY'
import hashlib, sys, zipfile
from pathlib import Path
v = sys.argv[1]; out = Path('out')/('Passwort-Tresor-GeoWorks1-%s.zip' % v); geo = [Path('TRESOR.GEO'), Path('VAULT.GEO')]
for f in ('liesmich.txt', 'readme.txt'): assert ('Version '+v) in Path(f).read_text(), f+' nennt eine andere Version'
for g in geo: assert ('Version '+v).encode() in g.read_bytes(), '%s ist eine andere Version' % g
dos = lambda f: Path(f).read_bytes().replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for name, data in [(g.name, g.read_bytes()) for g in geo]+[('LIESMICH.TXT', dos('liesmich.txt')), ('README.TXT', dos('readme.txt')), ('LICENSE.TXT', dos('LICENSE'))]:
        z.writestr(zipfile.ZipInfo(name, (2027, 1, 1, 12, 0, 0)), data, zipfile.ZIP_DEFLATED)
sums = ''.join('%s  %s\n' % (hashlib.sha256(p.read_bytes()).hexdigest(), p.name) for p in geo+[out])
Path('out/SHA256SUMS.txt').write_text(sums); print(sums, end='')
PY
