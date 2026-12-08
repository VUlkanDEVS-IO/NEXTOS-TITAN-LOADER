#!/bin/sh
# One-click, read-only field diagnostics for NEXTOS Titan on R36S.
set -eu
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
OUT="$HERE/nextos-r36s-diagnostic.txt"
TMP="$OUT.tmp"
rm -f "$TMP"
if ! sh "$HERE/diagnose-r36s.sh" "$TMP"; then
  {
    echo
    echo "Field diagnostic wrapper: underlying probe returned non-zero."
  } >> "$TMP"
fi
{
  echo
  echo "== FIELD TEST WRAPPER =="
  echo "Collected from the actual device by the EmulationStation Ports entry."
  echo "This report is diagnostic only; it does not start ART or Clash Royale."
} >> "$TMP"
mv "$TMP" "$OUT"
printf '\nNEXTOS TITAN: diagnostico concluido.\n'
printf 'Relatorio salvo em: %s\n' "$OUT"
if command -v dialog >/dev/null 2>&1; then
  dialog --title "NEXTOS TITAN - R36S" --msgbox "Diagnostico concluido.\n\nArquivo salvo em:\n$OUT\n\nCopie o arquivo e envie nesta conversa para analisarmos o R36S." 12 68
else
  echo "Copie esse arquivo do cartao SD e envie nesta conversa."
  sleep 6
fi
exit 0
