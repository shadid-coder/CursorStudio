#!/bin/sh
# Runs every verification that is possible without Windows and refreshes docs/reports/*.txt.
cd "$(dirname "$0")/.."
mkdir -p docs/reports
rc=0
sh scripts/run_tests.sh        > docs/reports/unit_tests.txt     2>&1; r=$?; echo "exit=$r" >> docs/reports/unit_tests.txt;     [ $r -ne 0 ] && rc=1
python3 scripts/audit_privacy.py > docs/reports/privacy_audit.txt 2>&1; r=$?; echo "exit=$r" >> docs/reports/privacy_audit.txt; [ $r -ne 0 ] && rc=1
python3 scripts/static_check.py  > docs/reports/static_check.txt  2>&1; r=$?; echo "exit=$r" >> docs/reports/static_check.txt;  [ $r -ne 0 ] && rc=1
sh scripts/typecheck_win.sh    > docs/reports/typecheck_win.txt  2>&1; r=$?; echo "exit=$r" >> docs/reports/typecheck_win.txt;  [ $r -ne 0 ] && rc=1
if pkg-config --exists x11 xext cairo 2>/dev/null; then
  (sh scripts/build_linux_nocmake.sh && ./build-lx/private-cursor-studio --selftest) > docs/reports/linux_selftest.txt 2>&1; r=$?; echo "exit=$r" >> docs/reports/linux_selftest.txt; [ $r -ne 0 ] && rc=1
else echo "skipped: X11/Cairo dev packages not installed" > docs/reports/linux_selftest.txt; fi
for f in unit_tests privacy_audit static_check typecheck_win linux_selftest; do printf '%-14s ' $f; tail -2 docs/reports/$f.txt | tr '\n' ' '; echo; done
[ $rc -eq 0 ] && echo "ALL VERIFICATION STEPS PASSED" || echo "SOME STEPS FAILED"
exit $rc
