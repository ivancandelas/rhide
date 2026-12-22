# The messages are translated, with their accented letters
. ./lib.sh
if ! command -v msgfmt > /dev/null; then echo "no msgfmt, skipped"; exit 0; fi
for l in es de fr pl; do
  [ -s "$bin/locale/$l/LC_MESSAGES/rhide.mo" ] || fail "no translation $l"
done
lang=$(locale -a | grep -m1 '^es_.*\.utf8$')
if [ -z "$lang" ]; then echo "no Spanish locale, skipped"; exit 0; fi
start "" "$lang"
see 'Compilar  *Depuración  *Proyecto|Compilar Depuración' > /dev/null
see "Traducido por" > /dev/null    # the first time About is shown
key Enter M-p
see 'Crear compile_commands' > /dev/null
