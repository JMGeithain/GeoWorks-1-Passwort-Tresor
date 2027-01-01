#!/bin/sh
# Passwort-Tresor bauen -> TRESOR.GEO (deutsch) und VAULT.GEO (englisch)
#
#   sh build.sh          Programm, Hilfe, Menues
#   sh build.sh alles    dazu das Programmsymbol neu zeichnen (pillow)
#
# Gebraucht werden nasm, python3 und Open Watcom (wcc, wlink). Der Ordner von
# Watcom steht in WATCOM; ohne Angabe wird im SDK pcgeos-1-sdk-v2 (SDK, sonst
# ~/pcgeos-1-sdk-v2) und im Suchpfad nachgesehen.
set -eu
cd "$(dirname "$0")"; mkdir -p out
if [ -z "${WATCOM:-}" ]; then
    w=$(command -v wcc || true)
    [ -n "$w" ] || w=$(find "${SDK:-$HOME/pcgeos-1-sdk-v2}" -path '*/binl64/wcc' 2>/dev/null | head -n 1)
    [ -n "$w" ] || { echo 'Open Watcom fehlt: WATCOM=/pfad sh build.sh'; exit 1; }
    WATCOM=$(dirname "$(dirname "$w")")
fi
export WATCOM; PATH="$WATCOM/binl64:$PATH"; export PATH
if [ "${1:-}" = alles ]; then python3 tools/make_icon.py; fi
python3 tools/build_icon.py icon/icon_tresor.pcx out/icon >/dev/null

# $1 Sprache, $2 Schalter, $3 Ziel
build() {
    nasm $2 -f obj -I app/ app/geruest.nasm -o out/geruest.obj
    # -ms -zu: ein Datensegment, der Stapel liegt woanders; -s: keine Stapelpruefung
    wcc -zq -ms -0 -s -os -zl -zu -wx -zls $2 ${CDEFS:-} app/tresor.c -fo=out/tresor.obj
    wlink @app/tresor.lnk
    GA_LANG=$1 python3 tools/gen_helptext.py 8a 8e out
    python3 tools/pack_geo.py out/tresor.com out/tresor.map out out/icon "$3" "$1"
}
if [ -n "${TESTDIR:-}" ]; then          # fuer tests/test.sh
    build en -dENGLISH "$TESTDIR/VAULT.GEO";  cp out/tresor.com "$TESTDIR/en.com"; cp out/tresor.map "$TESTDIR/en.map"
    build de -dGERMAN "$TESTDIR/TRESOR.GEO"; cp out/tresor.com "$TESTDIR/de.com"; cp out/tresor.map "$TESTDIR/de.map"
else
    build en -dENGLISH VAULT.GEO
    build de -dGERMAN TRESOR.GEO
fi
