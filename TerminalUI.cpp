#include "MiniGitApp.h"

#include <iostream>

MiniGitApp::MiniGitApp() : repository(fileSystem) {
}

bool MiniGitApp::readCommand(string& command) {
    const string branch = repository.isInitialized()
        ? repository.getCurrentBranch()
        : string("workspace");
    cout << "\n" << branch << " " << fileSystem.pwd() << " $ ";
    return static_cast<bool>(getline(cin, command));
}

void MiniGitApp::printBanner() const {
    cout << "\n+--------------------------------------------------+\n";
    cout << "|                 M-GIT WORKSPACE                 |\n";
    cout << "|          Lightweight Version Control            |\n";
    cout << "+--------------------------------------------------+\n";
    cout << "  Type 'help' to see commands. Type 'exit' to quit.\n";
}

void MiniGitApp::printHelp() const {
    cout << "\nCOMMANDS\n";
    cout << "----------------------------------------------------\n";
    cout << "Workspace\n";
    cout << "  pwd                         show current path\n";
    cout << "  ls                          list current directory\n";
    cout << "  cd <path>                   change directory\n";
    cout << "  mkdir <name>                create directory\n";
    cout << "  touch <name>                create file\n";
    cout << "  cat <path>                  read file\n";
    cout << "  rm <path>                   remove file/directory\n";
    cout << "  echo \"text\" > <file>       replace file content\n";
    cout << "  echo \"text\" >> <file>      append to file\n\n";
    cout << "Version control\n";
    cout << "  git init                    initialize repository\n";
    cout << "  git config user.name <name> set author name\n";
    cout << "  git config user.email <mail> set author email\n";
    cout << "  git add <path> | .          stage changes\n";
    cout << "  git reset [path]            unstage changes\n";
    cout << "  git commit -m \"message\"    create commit\n";
    cout << "  git status                  inspect workspace state\n";
    cout << "  git log                     show commit history\n";
    cout << "  git branch [name]           list/create branches\n";
    cout << "  git branch -d|-D <name>     delete branch\n";
    cout << "  git checkout <target>       switch branch/commit\n";
    cout << "  git diff [path]             compare working files\n";
    cout << "  git merge <branch>          merge branch\n";
    cout << "----------------------------------------------------\n";
}

void MiniGitApp::printMessage(const string& message) const {
    cout << "  " << message << '\n';
}

void MiniGitApp::printSuccess(const string& message) const {
    cout << "[done] " << message << '\n';
}

void MiniGitApp::printError(const string& error) const {
    cout << "[error] " << error << '\n';
}

void MiniGitApp::printLines(const vector<string>& lines) const {
    if (lines.empty()) {
        cout << "  (no content)\n";
        return;
    }
    for (const string& line : lines) cout << "  " << line << '\n';
}

void MiniGitApp::printDirectory(const vector<string>& entries) const {
    cout << "\n  CONTENTS OF " << fileSystem.pwd() << '\n';
    cout << "  ----------------------------------------------\n";
    if (entries.empty()) {
        cout << "  This directory is empty.\n";
        return;
    }
    for (const string& entry : entries) {
        const bool directory = !entry.empty() && entry.back() == '/';
        cout << (directory ? "  [DIR ] " : "  [FILE] ") << entry << '\n';
    }
    cout << "  ----------------------------------------------\n";
    cout << "  " << entries.size() << " item(s)\n";
}

void MiniGitApp::printStatus(const vector<string>& lines) const {
    cout << "\n  REPOSITORY OVERVIEW\n";
    cout << "  ==============================================\n";
    for (const string& line : lines) {
        if (line.rfind("On branch ", 0) == 0) {
            cout << "  Branch: " << line.substr(10) << '\n';
        } else if (line.rfind("HEAD detached", 0) == 0) {
            cout << "  " << line << '\n';
        } else if (line == "Changes to be committed:") {
            cout << "\n  STAGED\n  --------------------------------------------\n";
        } else if (line == "Changes not staged for commit:") {
            cout << "\n  NOT STAGED\n  --------------------------------------------\n";
        } else if (line == "Working tree clean.") {
            cout << "\n  [clean] No pending changes.\n";
        } else if (line == "  (none)") {
            cout << "    - none\n";
        } else if (line.rfind("  new file:", 0) == 0) {
            cout << "    + " << line.substr(12) << '\n';
        } else if (line.rfind("  modified:", 0) == 0) {
            cout << "    ~ " << line.substr(12) << '\n';
        } else if (line.rfind("  deleted:", 0) == 0) {
            cout << "    - " << line.substr(11) << '\n';
        } else if (line.rfind("  untracked:", 0) == 0) {
            cout << "    ? " << line.substr(12) << '\n';
        } else if (line.rfind("  restored:", 0) == 0) {
            cout << "    ^ " << line.substr(11) << '\n';
        } else if (line == "Unmerged paths:") {
            cout << "\n  CONFLICTS\n";
        } else {
            cout << "  " << line << '\n';
        }
    }
    cout << "  ==============================================\n";
}

void MiniGitApp::printDiff(const vector<string>& lines) const {
    cout << "\n  CHANGE PREVIEW\n";
    cout << "  ----------------------------------------------\n";
    for (const string& line : lines) {
        if (line.rfind("--- a/", 0) == 0) {
            cout << "\n  BEFORE  " << line.substr(6) << '\n';
        } else if (line.rfind("+++ b/", 0) == 0) {
            cout << "  AFTER   " << line.substr(6) << '\n';
        } else if (line.rfind("- ", 0) == 0) {
            cout << "  - " << line.substr(2) << '\n';
        } else if (line.rfind("+ ", 0) == 0) {
            cout << "  + " << line.substr(2) << '\n';
        } else {
            cout << "  " << line << '\n';
        }
    }
    cout << "  ----------------------------------------------\n";
}

using namespace std;

string MiniGitApp::trim(const string& text) const {
    size_t start = text.find_first_not_of(" \t\r\n");

    if (start == string::npos) {
        return "";
    }

    size_t end = text.find_last_not_of(" \t\r\n");

    return text.substr(start, end - start + 1);
}
