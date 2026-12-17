#include <algorithm>
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <sstream>
#include <cstdlib>
#include <cstdio>
#include <cctype>
#include <cmath>

using namespace std;

// Reads one line from stdin. Exits cleanly if stdin is closed, so prompts
// that loop until they get valid text can never spin forever on EOF.
string readLine()
{
    string line;
    if (!getline(cin, line))
    {
        cout << "\nInput closed. Exiting.\n";
        exit(0);
    }
    return line;
}

// Returns `text` without leading or trailing spaces, tabs or CR/LF.
string trim(const string &text)
{
    const char *space = " \t\r\n";
    size_t start = text.find_first_not_of(space);
    if (start == string::npos)
        return "";
    size_t end = text.find_last_not_of(space);
    return text.substr(start, end - start + 1);
}

// Reads a non-empty text field that is safe to store in the '|'-separated
// file. Surrounding whitespace is trimmed so "  Asha  " is saved as "Asha".
string readTextField(const string &fieldName)
{
    string value = trim(readLine());
    while (value.empty() || value.find('|') != string::npos)
    {
        cout << fieldName << " must be non-empty and cannot contain '|': ";
        value = trim(readLine());
    }
    return value;
}

// Returns `text` in lower case (ASCII only, which is all the menu needs).
string toLower(string text)
{
    for (char &c : text)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return text;
}

// True only for a clear "y"/"yes" (any case, surrounding spaces ignored), so
// a stray answer such as "yikes" or "  no" never deletes a record.
bool isYes(const string &answer)
{
    string a = toLower(trim(answer));
    return a == "y" || a == "yes";
}

// Parses the whole of `text` as a T, allowing surrounding spaces only.
// "12abc", "1.5" (for an int) and "" are rejected instead of half-read.
template <typename T>
bool parseNumber(const string &text, T &value)
{
    istringstream iss(text);
    T parsed;
    if (!(iss >> parsed))
        return false;
    iss >> ws;
    if (!iss.eof())
        return false;
    value = parsed;
    return true;
}

// Reads a number from stdin, re-prompting until a full line is a valid
// number. Exits cleanly if stdin is closed so the program never spins forever.
template <typename T>
T readNumber(const string &retryPrompt)
{
    T value;
    while (!parseNumber(readLine(), value))
        cout << retryPrompt;
    return value;
}

// Valid ranges, shared by the Add and Update prompts and the file loader so
// the three checks can't drift apart.
const int MIN_AGE = 1;
const int MAX_AGE = 120;
const double MIN_GPA = 0.0;
const double MAX_GPA = 10.0;

bool isValidAge(int age) { return age >= MIN_AGE && age <= MAX_AGE; }
bool isValidGpa(double gpa) { return gpa >= MIN_GPA && gpa <= MAX_GPA; }

// The table shows GPAs with two decimals, so keep typed values to two
// decimals as well; otherwise 8.256 is shown as 8.26 but saved as 8.256.
double roundGpa(double gpa) { return round(gpa * 100.0) / 100.0; }

class Student
{
public:
    int id = 0;
    string name;
    int age = 0;
    string major;
    double gpa = 0.0;

    static bool idExists(const vector<Student> &students, int id)
    {
        for (const auto &other : students)
            if (other.id == id)
                return true;
        return false;
    }

    void input(const vector<Student> &existing)
    {
        cout << "\n--- Enter Student Details ---\n";

        cout << "Enter ID (number): ";
        id = readNumber<int>("Invalid input! Enter numeric ID: ");
        while (true)
        {
            if (id <= 0)
                cout << "ID must be a positive number: ";
            else if (idExists(existing, id))
                cout << "That ID already exists. Enter a different ID: ";
            else
                break;
            id = readNumber<int>("Invalid! Enter a number: ");
        }

        cout << "Enter Name: ";
        name = readTextField("Name");

        cout << "Enter Age (number): ";
        age = readNumber<int>("Invalid! Enter numeric age: ");
        while (!isValidAge(age))
        {
            cout << "Age must be between 1 and 120: ";
            age = readNumber<int>("Invalid! Enter a number: ");
        }

        cout << "Enter Major: ";
        major = readTextField("Major");

        cout << "Enter GPA (number): ";
        gpa = readNumber<double>("Invalid! Enter numeric GPA: ");
        while (!isValidGpa(gpa))
        {
            cout << "GPA must be between 0 and 10: ";
            gpa = readNumber<double>("Invalid! Enter a number: ");
        }
        gpa = roundGpa(gpa);
    }

    // Prints one table row. Long text is shortened with "..." so it can't
    // push the following columns out of line, and the GPA is formatted in a
    // local stream so cout's own number formatting is left untouched.
    void display() const
    {
        ostringstream gpaText;
        gpaText << fixed << setprecision(2) << gpa;
        cout << left << setw(6) << id
             << setw(20) << fitColumn(name, 19)
             << setw(6) << age
             << setw(15) << fitColumn(major, 14)
             << gpaText.str() << "\n";
    }

    static string fitColumn(const string &text, size_t width)
    {
        if (text.size() <= width)
            return text;
        return text.substr(0, width - 3) + "...";
    }

    string toLine() const
    {
        ostringstream oss;
        oss << id << '|' << name << '|' << age << '|' << major << '|' << gpa;
        return oss.str();
    }

    // Parses one "id|name|age|major|gpa" line; returns false if malformed.
    // Applies the same rules as interactive input, so a hand-edited file
    // can't load records the menu would have refused (e.g. GPA 42, age "2x").
    // A trailing '\r' from files saved on Windows is ignored.
    static bool fromLine(const string &rawLine, Student &s)
    {
        string line = rawLine;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        stringstream ss(line);
        string part;
        vector<string> parts;
        while (getline(ss, part, '|'))
            parts.push_back(part);
        if (parts.size() != 5)
            return false;

        Student parsed;
        parsed.name = trim(parts[1]);
        parsed.major = trim(parts[3]);
        if (!parseNumber(parts[0], parsed.id) || parsed.id <= 0)
            return false;
        if (!parseNumber(parts[2], parsed.age) || !isValidAge(parsed.age))
            return false;
        if (!parseNumber(parts[4], parsed.gpa) || !isValidGpa(parsed.gpa))
            return false;
        if (parsed.name.empty() || parsed.major.empty())
            return false;
        s = parsed;
        return true;
    }
};

class StudentManager
{
    vector<Student> list;
    // The data file and the helper files derived from its name. Keeping them
    // in one place means a different data file only has to be set here.
    string dataFile = "students.txt";

    string tmpFile() const { return dataFile + ".tmp"; }
    string bakFile() const { return dataFile + ".bak"; }
    string recoveredFile() const { return dataFile + ".recovered"; }

    // Returns the position of the student with this ID, or -1 if absent.
    int findIndex(int id) const
    {
        for (int i = 0; i < (int)list.size(); ++i)
            if (list[i].id == id)
                return i;
        return -1;
    }
    static void sortById(vector<const Student *> &students)
    {
        sort(students.begin(), students.end(),
             [](const Student *a, const Student *b) { return a->id < b->id; });
    }

    static void printTableHeader()
    {
        cout << left << setw(6) << "ID"
             << setw(20) << "Name"
             << setw(6) << "Age"
             << setw(15) << "Major"
             << "GPA" << "\n";
        cout << "---------------------------------------------------------------\n";
    }

    // Rewrites students.txt from the in-memory list (one record per line,
    // fields separated by '|': id|name|age|major|gpa).
    // Writes to students.txt.tmp first and then renames it over the real
    // file, so a failed or interrupted write can't leave a half-written file.
    bool saveAllToFile() const
    {
        const string tmpName = tmpFile();
        {
            ofstream out(tmpName, ios::trunc);
            if (!out)
            {
                cout << "Error: cannot open " << tmpName << " for writing.\n";
                return false;
            }
            for (const auto &s : list)
                out << s.toLine() << '\n';
            out.flush();
            if (!out)
            {
                cout << "Error: failed while writing student records.\n";
                remove(tmpName.c_str());
                return false;
            }
        }
        // POSIX rename() replaces the target atomically. On Windows it fails
        // if the target exists, so fall back to removing it and retrying.
        if (rename(tmpName.c_str(), dataFile.c_str()) != 0 &&
            (remove(dataFile.c_str()), rename(tmpName.c_str(), dataFile.c_str()) != 0))
        {
            cout << "Error: cannot replace " << dataFile << " (data kept in " << tmpName << ").\n";
            return false;
        }
        return true;
    }

    // A students.txt.tmp left behind means an earlier save could not replace
    // students.txt (the error message points users to it). The next save
    // truncates that file, so move it aside first instead of losing it.
    void recoverInterruptedSave() const
    {
        error_code ec;
        if (!filesystem::is_regular_file(tmpFile(), ec))
            return;
        if (filesystem::exists(recoveredFile(), ec))
        {
            cout << "Warning: " << tmpFile() << " is left over from an unfinished save and "
                 << recoveredFile() << " already exists; it will be overwritten by the next save.\n";
            return;
        }
        filesystem::rename(tmpFile(), recoveredFile(), ec);
        if (ec)
            cout << "Warning: could not move the leftover " << tmpFile() << " aside: " << ec.message() << "\n";
        else
            cout << "Note: an earlier save did not finish; its data was moved to " << recoveredFile() << ".\n";
    }

public:
    explicit StudentManager(const string &file = "students.txt") : dataFile(file) {}

    const string &dataFileName() const { return dataFile; }

    // Loads students.txt. Lines that are malformed or repeat an earlier ID
    // are skipped with a warning; because the next save rewrites the file,
    // the original is first copied to students.txt.bak so nothing is lost.
    void loadFromFile()
    {
        recoverInterruptedSave();
        list.clear();
        ifstream in(dataFile);
        if (!in)
        {
            return;
        }
        string line;
        vector<int> skipped;
        int lineNo = 0;
        while (getline(in, line))
        {
            ++lineNo;
            if (trim(line).empty())
                continue;
            Student s;
            if (Student::fromLine(line, s) && findIndex(s.id) == -1)
                list.push_back(s);
            else
                skipped.push_back(lineNo);
        }
        in.close();

        if (!skipped.empty())
        {
            cout << "Warning: skipped " << skipped.size()
                 << " invalid or duplicate line(s) in " << dataFile << " (line numbers:";
            // A badly damaged file could have thousands of bad lines; listing
            // the first few is enough to find them in the .bak copy.
            const size_t maxListed = 10;
            for (size_t i = 0; i < skipped.size() && i < maxListed; ++i)
                cout << ' ' << skipped[i];
            if (skipped.size() > maxListed)
                cout << " ... and " << (skipped.size() - maxListed) << " more";
            cout << ").\n";
            ifstream src(dataFile, ios::binary);
            ofstream bak(bakFile(), ios::binary | ios::trunc);
            if (src && bak && (bak << src.rdbuf()))
                cout << "The original file was copied to " << bakFile() << ".\n";
            else
                cout << "Warning: could not create " << bakFile() << ".\n";
        }
    }

    void addStudent()
    {
        Student s;
        s.input(list);

        list.push_back(s);
        // Rewrite the whole file rather than appending: appending to a file
        // whose last line has no newline glues two records together.
        if (saveAllToFile())
            cout << "Student added and saved to file.\n";
        else
            cout << "Student added in memory only; it will be saved again on exit.\n";
    }

    void showAll() const
    {
        if (list.empty())
        {
            cout << "No records available.\n";
            return;
        }
        // Records are kept in the order they were added; show them by ID so
        // a long list is easy to scan. The file order is left unchanged.
        vector<const Student *> sorted;
        for (const auto &s : list)
            sorted.push_back(&s);
        sortById(sorted);

        cout << "\n--- Student Records ---\n";
        printTableHeader();
        for (const Student *s : sorted)
            s->display();
        double total = 0.0;
        for (const auto &s : list)
            total += s.gpa;
        ostringstream average;
        average << fixed << setprecision(2) << total / list.size();
        cout << list.size() << " record(s). Average GPA: " << average.str() << "\n";
    }

    // Searches by ID when the input is a number, otherwise by name: a
    // case-insensitive "contains" match, so "asha" finds "Asha Rao".
    void searchStudent() const
    {
        cout << "Enter ID or name to search: ";
        string query = trim(readLine());
        while (query.empty())
        {
            cout << "Enter an ID or part of a name: ";
            query = trim(readLine());
        }

        int id = 0;
        if (parseNumber(query, id))
        {
            int idx = findIndex(id);
            if (idx == -1)
            {
                cout << "Student not found.\n";
                return;
            }
            cout << "\n--- Student Found ---\n";
            printTableHeader();
            list[idx].display();
            return;
        }

        string needle = toLower(query);
        vector<const Student *> matches;
        for (const auto &s : list)
            if (toLower(s.name).find(needle) != string::npos)
                matches.push_back(&s);
        if (matches.empty())
        {
            cout << "Student not found.\n";
            return;
        }
        // Same order as Show All, so results are easy to compare.
        sortById(matches);
        cout << "\n--- " << matches.size() << " student(s) matching \"" << query << "\" ---\n";
        printTableHeader();
        for (const Student *s : matches)
            s->display();
    }

    void deleteStudent()
    {
        cout << "Enter ID to delete: ";
        int id = readNumber<int>("Invalid! Enter numeric ID: ");

        int idx = findIndex(id);
        if (idx == -1)
        {
            cout << "Student not found.\n";
            return;
        }
        cout << "Are you sure you want to delete student '" << list[idx].name << "' (y/n)? ";
        string ans;
        getline(cin, ans);
        if (!isYes(ans))
        {
            cout << "Delete cancelled.\n";
            return;
        }

        list.erase(list.begin() + idx);
        if (saveAllToFile())
            cout << "Student deleted and file updated.\n";
        else
            cout << "Student deleted in memory only; it will be saved again on exit.\n";
    }

    // Edits an existing record. Pressing Enter at a prompt keeps the current
    // value; anything typed goes through the same validation as Add.
    void updateStudent()
    {
        cout << "Enter ID to update: ";
        int id = readNumber<int>("Invalid! Enter numeric ID: ");

        int idx = findIndex(id);
        if (idx == -1)
        {
            cout << "Student not found.\n";
            return;
        }
        Student updated = list[idx];
        cout << "Press Enter to keep the current value.\n";

        string text;
        cout << "Name [" << updated.name << "]: ";
        while (!(text = trim(readLine())).empty() && text.find('|') != string::npos)
            cout << "Name cannot contain '|': ";
        if (!text.empty())
            updated.name = text;

        cout << "Age [" << updated.age << "]: ";
        while (!(text = trim(readLine())).empty() &&
               (!parseNumber(text, updated.age) || !isValidAge(updated.age)))
        {
            updated.age = list[idx].age;
            cout << "Age must be a number between 1 and 120: ";
        }

        cout << "Major [" << updated.major << "]: ";
        while (!(text = trim(readLine())).empty() && text.find('|') != string::npos)
            cout << "Major cannot contain '|': ";
        if (!text.empty())
            updated.major = text;

        cout << "GPA [" << updated.gpa << "]: ";
        while (!(text = trim(readLine())).empty() &&
               (!parseNumber(text, updated.gpa) || !isValidGpa(updated.gpa)))
        {
            updated.gpa = list[idx].gpa;
            cout << "GPA must be a number between 0 and 10: ";
        }
        // Only round a newly typed GPA, so skipping the prompt never counts
        // as a change for a value loaded from the file.
        if (!text.empty())
            updated.gpa = roundGpa(updated.gpa);

        // Comparing the saved form avoids rewriting the file (and a confusing
        // "updated" message) when every prompt was skipped.
        if (updated.toLine() == list[idx].toLine())
        {
            cout << "No changes made.\n";
            return;
        }

        list[idx] = updated;
        if (saveAllToFile())
            cout << "Student updated and file saved.\n";
        else
            cout << "Student updated in memory only; it will be saved again on exit.\n";
    }

    // Returns false (after saveAllToFile printed why) if the final save failed.
    bool saveOnExit() const
    {
        return saveAllToFile();
    }
};

int main(int argc, char *argv[])
{
    // An optional argument picks the data file, e.g. ./SRMS cse_2026.txt, so
    // separate classes can be kept in separate files.
    if (argc == 2 && (string(argv[1]) == "-h" || string(argv[1]) == "--help"))
    {
        cout << "Usage: " << argv[0] << " [data-file]\n"
             << "Interactive student record system. Records are kept in data-file\n"
             << "(default: students.txt) as id|name|age|major|gpa lines.\n";
        return 0;
    }
    if (argc > 2 || (argc == 2 && string(argv[1]).empty()))
    {
        cerr << "Usage: " << argv[0] << " [data-file]   (default: students.txt)\n";
        return 2;
    }
    StudentManager M(argc == 2 ? argv[1] : "students.txt");
    M.loadFromFile();

    while (true)
    {
        cout << "\n======= STUDENT RECORD SYSTEM =======\n";
        cout << "1. Add Student\n";
        cout << "2. Show All Students\n";
        cout << "3. Search Student\n";
        cout << "4. Delete Student\n";
        cout << "5. Update Student\n";
        cout << "6. Exit\n";
        cout << "Choose option: ";

        string choice;
        if (!getline(cin, choice))
        {
            if (!M.saveOnExit())
            {
                cout << "\nInput closed. Could not save; recent changes are NOT in " << M.dataFileName() << ".\n";
                return 1;
            }
            cout << "\nInput closed. Saved and exiting.\n";
            return 0;
        }
        int ch = 0;
        if (!parseNumber(choice, ch))
        {
            cout << "Invalid choice!\n";
            continue;
        }

        switch (ch)
        {
        case 1:
            M.addStudent();
            break;
        case 2:
            M.showAll();
            break;
        case 3:
            M.searchStudent();
            break;
        case 4:
            M.deleteStudent();
            break;
        case 5:
            M.updateStudent();
            break;
        case 6:
            if (!M.saveOnExit())
            {
                cout << "Could not save; recent changes are NOT in " << M.dataFileName() << ".\n";
                return 1;
            }
            cout << "Saved and exiting.\n";
            return 0;
        default:
            cout << "Invalid choice!\n";
        }
    }
    return 0;
}
