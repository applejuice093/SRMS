# SRMS: Student Record Management System

A small C++ console app for keeping student records (ID, name, age, major, GPA).
Records are stored in a plain text file, `students.txt`, in the folder you run it from.

## Features

- Add a student, with validation for numbers (the whole line must be a number),
  ranges (positive ID, age 1-120, GPA 0-10) and duplicate IDs; GPAs are kept
  to two decimals (8.256 is saved as 8.26), matching the table
- List all students in a table sorted by ID, with long names shortened so columns line up,
  followed by the record count and average GPA
- Search by ID, or by name: any text that isn't a number lists every student
  whose name contains it, ignoring case (`asha` finds `Asha Rao`), listed by ID
- Update a student in place (press Enter to keep a field as it is; if nothing
  changes the file is left alone)
- Delete by ID, with a confirmation prompt that only accepts `y` or `yes`
- Saves after every change, and exits cleanly if input is closed
- Tells you when a save fails instead of claiming it worked; if the final save
  on exit fails, the program says so and exits with status 1

## Menu

```
1. Add Student
2. Show All Students
3. Search Student
4. Delete Student
5. Update Student
6. Exit
```

## Build and run

You need a C++17 compiler (g++ or clang++).

```bash
make          # builds ./SRMS
./SRMS        # or: make run
```

Without make: `g++ -std=c++17 -O2 -o SRMS SRMS.cpp`.

### Using a different data file

By default records go to `students.txt` in the current folder. Pass a path to
keep separate lists, for example one per class:

```bash
./SRMS cse_2026.txt          # or: make run ARGS=cse_2026.txt
./SRMS --help                # prints usage
```

The backup, temp and recovered files described below are then named after
that file (`cse_2026.txt.bak` and so on).
On Windows (MinGW) the same command produces `SRMS.exe`.

To start with example data, copy the sample file first:

```bash
cp sample_students.txt students.txt
```

## Data format

Each line of `students.txt` is one record, with fields separated by `|`:

```
id|name|age|major|gpa
1|Aniket Mahto|20|CSE|9.4
```

That's why names and majors can't contain the `|` character.

When the program starts it checks every line with the same rules as the Add
menu. Lines that are malformed, out of range, or repeat an earlier ID are
skipped and listed in a warning, and the original file is copied to
`students.txt.bak` before anything is saved, so you can fix those lines by hand.
Files with Windows (CRLF) line endings load fine.

Saves are written to `students.txt.tmp` and then renamed over `students.txt`,
so an interrupted save doesn't leave a half-written file. If a save could not
finish and `students.txt.tmp` is still there the next time the program starts,
it is moved to `students.txt.recovered` (and you are told) so that data isn't
overwritten. Compare it with `students.txt` and keep whichever is right.

If many lines are skipped while loading, the warning lists the first ten line
numbers and how many more there were.

## Tests

```bash
make test
```

This runs `tests/smoke_test.sh` (needs bash), which drives the menu through stdin
in a temporary folder and checks the saved file. It covers adding, validation,
search by ID and name, sorting, update (including "no changes"), delete
confirmation, failed saves, closed input, leftover temp files, loading bad
or CRLF files, GPA rounding, the average GPA line, and the data file argument.
If a check fails, the script prints the line number of the failing check.

## Project files

- `SRMS.cpp`: the whole program
- `tests/smoke_test.sh`: end-to-end test
- `sample_students.txt`: one example record
- `PROJECT REPORT.pdf`, `Student Record System.pptx`: project write-up and slides
