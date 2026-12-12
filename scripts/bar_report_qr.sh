#!/usr/bin/env bash
# The "Something wrong?" QR for a bar panel's setup card: scanning it opens
# an email (or, with --sms, a text) to us with the panel's name filled in.
# The same message as the bar device page's button, when a build sets
# report_email (firmware/web/app.js), for staff who never open that page.
#
# Usage: scripts/bar_report_qr.sh <panel name> [--sms <number>] [out dir]
#   scripts/bar_report_qr.sh gameday-aba970            -> gameday-aba970-report.svg/.png
#   scripts/bar_report_qr.sh gameday-aba970 --sms +15555550100
# The panel name is on the device page (Device, Name) and in the router's
# client list. Needs qrencode (apt install qrencode).
# The email mode needs BAR_REPORT_EMAIL, the support address.
set -euo pipefail

name=${1:?panel name, like gameday-aba970}
shift
sms=""
if [ "${1:-}" = --sms ]; then
  sms=${2:?phone number after --sms}
  shift 2
fi
out=${1:-.}

enc() { jq -rn --arg s "$1" '$s|@uri'; }
if [ -n "$sms" ]; then
  url="sms:$sms?body=$(enc "Bar panel $name: ")"
else
  email=${BAR_REPORT_EMAIL:?set BAR_REPORT_EMAIL to the support address}
  url="mailto:$email?subject=$(enc "Bar panel $name")&body=$(enc "Panel: $name
What's wrong:
")"
fi
mkdir -p "$out"
qrencode -t SVG -m 2 -o "$out/$name-report.svg" "$url"
qrencode -t PNG -m 2 -s 12 -o "$out/$name-report.png" "$url"
echo "$url"
echo "wrote $out/$name-report.svg and .png"
