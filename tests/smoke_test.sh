#!/usr/bin/env bash
# End-to-end smoke test: drives the menu through stdin in a temp directory.
set -euo pipefail
# Most checks are bare grep/[ ] commands; say which one stopped the test.
trap 'echo "smoke test FAILED at line $LINENO" >&2' ERR
BIN="$(cd "$(dirname "$0")/.." && pwd)/SRMS"
WORK="$(mktemp -d)"; trap 'rm -rf "$WORK"' EXIT
cd "$WORK"

# Fails if PATTERN appears in FILE. A bare `! grep -q ...` line never stops
# the script: bash's `set -e` ignores commands negated with `!`.
refute_grep() {
  if grep -q "$1" "$2"; then
    echo "unexpected match for '$1' in $2" >&2
    exit 1
  fi
}

# Add two students, try a duplicate ID, search, delete one, exit.
printf '1\n101\nAsha Rao\n20\nCS\n8.7\n1\n102\nRavi|K\nRavi K\n21\nEE\n11\n7.9\n1\n101\n103\nMeera\n19\nME\n9.1\n3\n102\n4\n101\ny\n6\n' \
  | "$BIN" > out.txt

grep -q "Student Found" out.txt
grep -q "cannot contain '|'" out.txt
grep -q "GPA must be between 0 and 10" out.txt
grep -q "That ID already exists" out.txt
[ "$(wc -l < students.txt)" -eq 2 ] || { echo "expected 2 records"; cat students.txt; exit 1; }
refute_grep '^101|' students.txt
grep -q '^102|Ravi K|21|EE|7.9' students.txt

# Closing stdin must not hang.
timeout 5 "$BIN" < /dev/null > /dev/null

# --- Input edge cases ---------------------------------------------------
rm -f students.txt

# EOF in the middle of adding a student exits instead of looping forever.
printf '1\n55\n' | timeout 5 "$BIN" > /dev/null

# Trailing junk is rejected, non-positive IDs too, and text is trimmed.
printf '1\n12abc\n0\n12\n   \n  Asha Rao  \n20x\n20\n CS \n9.5\n2x\n6\n' | "$BIN" > out.txt
grep -q "Invalid input! Enter numeric ID" out.txt
grep -q "ID must be a positive number" out.txt
grep -q "Invalid! Enter numeric age" out.txt
grep -q "Invalid choice!" out.txt
grep -qx '12|Asha Rao|20|CS|9.5' students.txt

# Update keeps blank fields and validates new ones.
printf '5\n12\n\n150\n21\n\n8.25\n6\n' | "$BIN" > out.txt
grep -q "Age must be a number between 1 and 120" out.txt
grep -qx '12|Asha Rao|21|CS|8.25' students.txt

# --- Loading files -----------------------------------------------------
# CRLF endings load; bad and duplicate lines are skipped and backed up.
printf '1|A|20|CS|9.4\r\n2|B|2x|CS|9\n1|Dup|20|CS|8\n3|C|20|CS|42\n' > students.txt
printf '6\n' | "$BIN" > out.txt
grep -q "skipped 3 invalid or duplicate line(s)" out.txt
grep -q '^2|B|2x|CS|9' students.txt.bak
[ "$(cat students.txt)" = '1|A|20|CS|9.4' ] || { echo "unexpected students.txt"; cat students.txt; exit 1; }
rm -f students.txt.bak

# Adding to a file without a trailing newline must not merge two lines.
printf '1|A|20|CS|9.4' > students.txt
(printf '1\n2\nB\n20\nCS\n8\n'; sleep 1) | "$BIN" > /dev/null &
sleep 0.5
grep -qx '2|B|20|CS|8' students.txt || { echo "record merged after add"; cat students.txt; exit 1; }
wait
[ ! -e students.txt.tmp ] || { echo "temp file left behind"; exit 1; }

# Long names are shortened in the table so columns stay aligned.
printf '7|Bartholomew Alexander Fitzgerald|20|CS|9\n' > students.txt
printf '2\n6\n' | "$BIN" > out.txt
grep -q '^7     Bartholomew Alex\.\.\. 20' out.txt

# --- Save failures ------------------------------------------------------
# A directory named students.txt.tmp makes every save fail; delete must say
# so instead of claiming the file was updated.
printf '1|A|20|CS|9.4\n2|B|21|EE|8\n' > students.txt
mkdir students.txt.tmp
status=0
printf '4\n1\ny\n6\n' | "$BIN" > out.txt || status=$?
grep -q "Student deleted in memory only" out.txt
refute_grep "Student deleted and file updated" out.txt
# ...and exiting must not claim it saved, and must report failure.
grep -q "Could not save; recent changes are NOT in students.txt" out.txt
refute_grep "Saved and exiting" out.txt
[ "$status" -eq 1 ] || { echo "expected exit status 1, got $status"; exit 1; }
grep -q '^1|A|' students.txt
rmdir students.txt.tmp

# --- Delete confirmation -------------------------------------------------
# Only y/yes (any case, spaces ignored) confirms; "yikes" must not delete.
printf '1|A|20|CS|9.4\n2|B|21|EE|8\n' > students.txt
printf '4\n1\nyikes\n4\n2\n  YES \n6\n' | "$BIN" > out.txt
grep -q "Delete cancelled" out.txt
[ "$(cat students.txt)" = '1|A|20|CS|9.4' ] || { echo "unexpected delete result"; cat students.txt; exit 1; }

# --- Update without changes -------------------------------------------------
# Skipping every prompt reports "No changes made." and leaves the file alone.
printf '1|A|20|CS|9.4\n' > students.txt
printf '5\n1\n\n\n\n\n6\n' | "$BIN" > out.txt
grep -q "No changes made" out.txt
refute_grep "Student updated" out.txt
[ "$(cat students.txt)" = '1|A|20|CS|9.4' ] || { echo "unexpected update result"; cat students.txt; exit 1; }

# Update with a failing save says the change is only in memory.
printf '1|A|20|CS|9.4\n' > students.txt
mkdir students.txt.tmp
printf '5\n1\nAsha\n\n\n\n6\n' | "$BIN" > out.txt || true
grep -q "Student updated in memory only" out.txt
rmdir students.txt.tmp

# --- Search by name ---------------------------------------------------------
# Non-numeric input searches names, case-insensitively and by substring.
printf '1|Asha Rao|20|CS|9.4\n2|Ravi K|21|EE|8\n3|Rashmi|19|ME|7\n' > students.txt
printf '3\nRA\n3\n\nzzz\n3\n2\n6\n' | "$BIN" > out.txt
grep -q '3 student(s) matching "RA"' out.txt
grep -q "Enter an ID or part of a name" out.txt
grep -q "Student not found" out.txt
grep -q "Student Found" out.txt
grep -q '^2     Ravi K' out.txt

# --- Show All ordering --------------------------------------------------------
# The table is sorted by ID even when the file is not; the file keeps its order.
printf '30|C|20|CS|9\n4|A|20|CS|9\n12|B|20|CS|9\n' > students.txt
printf '2\n6\n' | "$BIN" > out.txt
[ "$(grep -E '^(4|12|30) ' out.txt | cut -d' ' -f1 | tr '\n' ' ')" = '4 12 30 ' ] \
  || { echo "table not sorted by ID"; cat out.txt; exit 1; }
[ "$(cut -d'|' -f1 students.txt | tr '\n' ' ')" = '30 4 12 ' ] || { echo "file order changed"; exit 1; }

# --- Leftover temp file -------------------------------------------------------
# A students.txt.tmp from an unfinished save is moved aside, not overwritten.
printf '1|A|20|CS|9.4\n' > students.txt
printf '9|Kept|20|CS|9\n' > students.txt.tmp
printf '6\n' | "$BIN" > out.txt
grep -q "moved to students.txt.recovered" out.txt
grep -qx '9|Kept|20|CS|9' students.txt.recovered
[ ! -e students.txt.tmp ] || { echo "temp file left behind"; exit 1; }
rm -f students.txt.recovered

# Only the first 10 skipped line numbers are listed.
: > students.txt
for i in $(seq 1 12); do echo "bad line $i" >> students.txt; done
printf '6\n' | "$BIN" > out.txt
grep -q "skipped 12 invalid or duplicate line(s) in students.txt (line numbers: 1 2 3 4 5 6 7 8 9 10 ... and 2 more)" out.txt
rm -f students.txt.bak

# --- GPA rounding --------------------------------------------------------------
# Typed GPAs are kept to two decimals, matching what the table shows.
rm -f students.txt
printf '1\n5\nAsha\n20\nCS\n8.256\n6\n' | "$BIN" > /dev/null
grep -qx '5|Asha|20|CS|8.26' students.txt || { echo "GPA not rounded on add"; cat students.txt; exit 1; }
printf '5\n5\n\n\n\n7.333\n6\n' | "$BIN" > /dev/null
grep -qx '5|Asha|20|CS|7.33' students.txt || { echo "GPA not rounded on update"; cat students.txt; exit 1; }
# A loaded GPA with more decimals is left alone when the prompt is skipped.
printf '5|Asha|20|CS|7.125\n' > students.txt
printf '5\n5\n\n\n\n\n6\n' | "$BIN" > out.txt
grep -q "No changes made" out.txt

# --- Name search ordering --------------------------------------------------------
# Name matches are listed by ID, like Show All, not in file order.
printf '9|Rashmi|19|ME|7\n2|Asha Rao|20|CS|9.4\n5|Ravi K|21|EE|8\n' > students.txt
printf '3\nra\n6\n' | "$BIN" > out.txt
[ "$(grep -E '^(2|5|9) ' out.txt | cut -d' ' -f1 | tr '\n' ' ')" = '2 5 9 ' ] \
  || { echo "name search not sorted by ID"; cat out.txt; exit 1; }

# --- Average GPA ------------------------------------------------------------------
printf '1|A|20|CS|9\n2|B|20|CS|8\n3|C|20|CS|7.5\n' > students.txt
printf '2\n6\n' | "$BIN" > out.txt
grep -q '3 record(s). Average GPA: 8.17' out.txt || { echo "average GPA missing"; cat out.txt; exit 1; }

# --- Data file argument --------------------------------------------------------------
# A path argument is used instead of students.txt, with its own .tmp/.bak files.
rm -f students.txt
printf '1\n3\nMeera\n19\nME\n9.1\n6\n' | "$BIN" cse.txt > /dev/null
grep -qx '3|Meera|19|ME|9.1' cse.txt || { echo "data file argument ignored"; exit 1; }
[ ! -e students.txt ] || { echo "students.txt written despite argument"; exit 1; }
printf 'junk\n' >> cse.txt
printf '6\n' | "$BIN" cse.txt > out.txt
grep -q "line(s) in cse.txt" out.txt
[ -e cse.txt.bak ] || { echo "backup not named after the data file"; exit 1; }
# Extra arguments print usage and exit with status 2.
status=0
"$BIN" a.txt b.txt < /dev/null > /dev/null 2> err.txt || status=$?
[ "$status" -eq 2 ] && grep -q "Usage:" err.txt || { echo "expected usage error"; exit 1; }

# --help prints usage without touching any data file.
rm -f students.txt
"$BIN" --help < /dev/null > out.txt
grep -q "Usage:" out.txt
[ ! -e students.txt ] && [ ! -e ./--help ] || { echo "--help created a file"; exit 1; }

echo "smoke test passed"
