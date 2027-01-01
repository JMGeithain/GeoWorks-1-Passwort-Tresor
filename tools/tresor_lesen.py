#!/usr/bin/env python3
"""Oeffnet eine Tresordatei (TRESOR.DAT, *.TRS) auf dem PC, falls GEOS
einmal nicht laeuft. Fragt nach dem Hauptpasswort und gibt alle Eintraege
IM KLARTEXT aus.

    pip install cryptography
    python3 tresor_lesen.py TRESOR.DAT
"""
import getpass, hashlib, hmac, struct, sys
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms

KINDS = ['Internet', 'E-Mail', 'Bank', 'Computer', 'WLAN', 'Karte / PIN', 'Sonstiges']


def read_vault(data, password):
    """liefert (Durchgaenge, [Eintrag, ...]); ValueError bei falschem Passwort"""
    magic, version, method, rounds, salt, nonce, size = struct.unpack('<8sBBI16s12sH', data[:44])
    if magic != b'PWTRESOR' or version != 1 or method != 1 or len(data) != 44 + size + 32:
        raise ValueError('keine Tresordatei')
    # GEOS benutzt fuer Zeichen bis 0xD8 den Mac-Zeichensatz
    key = hashlib.pbkdf2_hmac('sha256', password.encode('mac_roman'), salt, rounds)
    enc = hmac.new(key, b'Tresor Inhalt', 'sha256').digest()
    mac = hmac.new(key, b'Tresor Siegel', 'sha256').digest()
    if not hmac.compare_digest(hmac.new(mac, data[:-32], 'sha256').digest(), data[-32:]):
        raise ValueError('Hauptpasswort falsch oder Datei beschaedigt')
    plain = Cipher(algorithms.ChaCha20(enc, b'\1\0\0\0' + nonce), None).decryptor().update(data[44:-32])
    out = []
    for i in range(struct.unpack_from('<H', plain, 32)[0]):
        f = struct.unpack_from('<32s48s48s56s120sBBHBB', plain, 64 + 320 * i)
        t = [x.split(b'\0')[0].decode('mac_roman') for x in f[:5]]
        out.append(dict(name=t[0], benutzer=t[1], passwort=t[2], adresse=t[3], notiz=t[4],
                        art=KINDS[min(f[5], 6)], datum='%d.%d.%d' % (f[9], f[8], f[7]), roh=plain[64 + 320 * i:384 + 320 * i]))
    return rounds, out


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    try:
        rounds, entries = read_vault(open(sys.argv[1], 'rb').read(), getpass.getpass('Hauptpasswort: '))
    except (ValueError, struct.error) as e:
        sys.exit(str(e))
    for e in entries:
        print('%(name)s (%(art)s, %(datum)s)\n  Benutzer: %(benutzer)s\n  Passwort: %(passwort)s\n'
              '  Adresse:  %(adresse)s\n  Notiz:    %(notiz)s\n' % e)
    print(len(entries), 'Eintraege,', rounds, 'Durchgaenge')
