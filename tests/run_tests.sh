#!/usr/bin/env bash
# Host-Tests fuer das Statusdisplay: baut die Firmware fuer den PC (g++ mit AddressSanitizer und
# UndefinedBehaviorSanitizer) gegen die Attrappen in mock/ und laesst alle Testreihen laufen.
# Voraussetzung: Linux oder WSL mit g++ (C++17), git, timeout.  Aufruf:  bash tests/run_tests.sh [test18 ...]
set -u
cd "$(dirname "$0")"
mkdir -p libs logs
[ -d libs/ArduinoJson ]  || git -c advice.detachedHead=false clone -q --depth 1 --branch v7.4.2 https://github.com/bblanchon/ArduinoJson.git libs/ArduinoJson
[ -d libs/pubsubclient ] || git -c advice.detachedHead=false clone -q --depth 1 --branch v2.8 https://github.com/knolleary/pubsubclient.git libs/pubsubclient
ALL="test_asan:build_asan test3:build3 test4:build4 test5:build5 test6:build6 test8:build8 test9:build9 test10:build10
     test11:build11 test12:build12 test14:build14 test15:build15 test16:build16 test17:build17 test18:build18
     test19:build19 test20:build20 test21:build21 test22:build22 test23:build23 test24:build24 test25:build25 test26:build26 test27:build27 test28:build28 test29:build29 test30:build30 test31:build31 test32:build32 test33:build33"
fail=0
for e in $ALL; do
  t=${e%%:*}; b=${e##*:}
  if [ $# -gt 0 ] && [[ " $* " != *" $t "* ]]; then continue; fi
  if ! bash build/$b.sh > logs/$t.build.log 2>&1; then echo "BAUFEHLER $t  (logs/$t.build.log)"; fail=1; continue; fi
  if timeout 600 ./$t > logs/$t.log 2>&1; then echo "ok         $t  $(grep -h 'ALLES OK\|^FEHLER: [0-9]' logs/$t.log | tail -1)"
  else echo "FEHLER     $t  (logs/$t.log)"; grep -h '^FEHLER' logs/$t.log | head -5; fail=1; fi
done
[ $fail = 0 ] && echo "Alle Tests bestanden." || echo "Es gibt Fehler."
exit $fail
