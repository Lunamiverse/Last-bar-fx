#!/usr/bin/env bash
# Genera voces de prueba sin internet (espeak-ng + sox): masculina/femenina, lenta/rapida, con ruido.
# Cada archivo = 4 frases separadas por silencios; el archivo .txt guarda donde termina cada frase.
set -euo pipefail
OUT="${1:-voices}"; mkdir -p "$OUT"; TMP=$(mktemp -d)
LINES=("yo sigo subiendo desde abajo sin parar" "la noche me llama y no me canso" "todo lo que tengo lo gane con trabajo" "y esta es la ultima palabra del verso")
make () { # nombre voz velocidad tono pausa(s) ruido(0/1)
  local name=$1 voice=$2 speed=$3 pitch=$4 gap=$5 noise=$6 parts=() t=0 ends=()
  for i in "${!LINES[@]}"; do
    espeak-ng -v "$voice" -s "$speed" -p "$pitch" -w "$TMP/p$i.wav" "${LINES[$i]}"
    sox "$TMP/p$i.wav" -r 48000 -c 2 "$TMP/q$i.wav" silence 1 0.02 0.5% reverse silence 1 0.02 0.5% reverse
    d=$(soxi -D "$TMP/q$i.wav"); t=$(python3 -c "print($t+$d)"); ends+=("$t")
    sox -n -r 48000 -c 2 "$TMP/g$i.wav" trim 0 "$gap"; t=$(python3 -c "print($t+$gap)")
    parts+=("$TMP/q$i.wav" "$TMP/g$i.wav")
  done
  sox "${parts[@]}" "$TMP/$name.wav" norm -3
  if [ "$noise" = 1 ]; then
    sox -n -r 48000 -c 2 "$TMP/n.wav" synth "$(soxi -D "$TMP/$name.wav")" pinknoise vol 0.012
    sox -m "$TMP/$name.wav" "$TMP/n.wav" "$OUT/$name.wav"
  else cp "$TMP/$name.wav" "$OUT/$name.wav"; fi
  printf "%s\n" "${ends[@]}" > "$OUT/$name.txt"
}
make masc_grave_lento   es        140 25 1.2 0
make masc_agudo_rapido  es        230 60 0.6 0
make fem_melodica       es+f3     150 70 1.0 0
make fem_rapida         es+f2     240 65 0.6 0
make masc_ruido         es        180 40 0.9 1
make susurro_suave      es+whisper 160 50 1.0 0
rm -rf "$TMP"; ls "$OUT"

# Casos dificiles, como grabaciones reales: ruido de fondo, reverb de habitacion, volumen bajo y todo junto
V="$OUT"; T2=$(mktemp -d)
d=$(soxi -D "$V/fem_melodica.wav"); sox -n -r 48000 -c 2 "$T2/n.wav" synth "$d" pinknoise vol 0.04
sox -m "$V/fem_melodica.wav" "$T2/n.wav" "$V/ruido_fuerte.wav"; cp "$V/fem_melodica.txt" "$V/ruido_fuerte.txt"
sox "$V/masc_grave_lento.wav" "$V/reverb_sala.wav" reverb 60 50 80 100 0 0 trim 0 "$(soxi -D "$V/masc_grave_lento.wav")"; cp "$V/masc_grave_lento.txt" "$V/reverb_sala.txt"
sox "$V/masc_agudo_rapido.wav" "$V/bajo_volumen.wav" vol -21 dB; cp "$V/masc_agudo_rapido.txt" "$V/bajo_volumen.txt"
d=$(soxi -D "$V/fem_rapida.wav"); sox "$V/fem_rapida.wav" "$T2/t.wav" reverb 40 50 60 100 0 0 vol -14 dB trim 0 "$d"
sox -n -r 48000 -c 2 "$T2/n2.wav" synth "$d" pinknoise vol 0.012; sox -m "$T2/t.wav" "$T2/n2.wav" "$V/casera.wav"; cp "$V/fem_rapida.txt" "$V/casera.txt"
rm -rf "$T2"; ls "$OUT"
