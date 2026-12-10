#pragma once
#include "Repository.h"

class MiniGitApp {
private:
    FileSystem fileSystem;
    Repository repository;

    vector<string> tokenize(const string& command) const;
    string trim(const string& text) const;
    string resolveGitPath(const string& path) const;

    bool executeEcho(const string& command);
    void executeGit(const vector<string>& tokens);
    bool executeCommand(const string& command);

    bool readCommand(string& command);
    void printBanner() const;
    void printHelp() const;
    void printMessage(const string& message) const;
    void printSuccess(const string& message) const;
    void printError(const string& message) const;
    void printLines(const vector<string>& lines) const;
    void printDirectory(const vector<string>& entries) const;
    void printStatus(const vector<string>& statusLines) const;
    void printDiff(const vector<string>& diffLines) const;

public:
    MiniGitApp();
    void run();
};
