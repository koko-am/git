#include "MiniGitApp.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <iostream>
#include <sstream>

vector<string> MiniGitApp::tokenize(
    const string& command
) const {
    vector<string> tokens;
    string token;
    bool insideQuotes = false;
    char quoteType = '\0';
    int nestedQuoteDepth = 0;
    bool tokenStarted = false;

    for (size_t i = 0; i < command.size(); ++i) {
        const char c = command[i];

        if (insideQuotes && c == '\\' && i + 1 < command.size() &&
            (command[i + 1] == quoteType || command[i + 1] == '\\')) {
            token += command[++i];
            tokenStarted = true;
        }
        else if (c == '"' || c == '\'') {
            if (!insideQuotes) {
                insideQuotes = true;
                quoteType = c;
                tokenStarted = true;
            }
            else if (c == quoteType) {
                if (nestedQuoteDepth > 0) {
                    token += c;
                    --nestedQuoteDepth;
                }
                else if (i > 0 &&
                         isspace(static_cast<unsigned char>(command[i - 1])) &&
                         i + 1 < command.size() &&
                         !isspace(static_cast<unsigned char>(command[i + 1])) &&
                         command[i + 1] != '>' && command[i + 1] != '<') {
                    token += c;
                    ++nestedQuoteDepth;
                }
                else {
                    insideQuotes = false;
                    quoteType = '\0';
                }
            }
            else {
                token += c;
            }
        }
        else if (isspace(static_cast<unsigned char>(c)) && !insideQuotes) {
            if (tokenStarted) {
                tokens.push_back(token);
                token.clear();
                tokenStarted = false;
            }
        }
        else {
            token += c;
            tokenStarted = true;
        }
    }

    if (tokenStarted) {
        tokens.push_back(token);
    }

    return tokens;
}

string MiniGitApp::resolveGitPath(
    const string& path
) const {
    string fullPath;

    if (!path.empty() && path[0] == '/') {
        fullPath = path;
    }
    else {
        fullPath = fileSystem.pwd() + "/" + path;
    }

    vector<string> parts;
    stringstream ss(fullPath);
    string part;

    while (getline(ss, part, '/')) {
        if (part.empty() || part == ".") {
            continue;
        }

        if (part == "..") {
            if (!parts.empty()) {
                parts.pop_back();
            }
        }
        else {
            parts.push_back(part);
        }
    }

    string result;

    for (size_t i = 0; i < parts.size(); i++) {
        if (i > 0) {
            result += "/";
        }

        result += parts[i];
    }

    return result;
}

bool MiniGitApp::executeEcho(
    const string& command
) {
    bool insideQuotes = false;
    char quoteType = '\0';
    int nestedQuoteDepth = 0;
    size_t redirectPosition = string::npos;
    bool appendMode = false;

    for (size_t i = 5; i < command.size(); ++i) {
        const char c = command[i];
        if (insideQuotes && c == '\\' && i + 1 < command.size() &&
            (command[i + 1] == quoteType || command[i + 1] == '\\')) {
            ++i;
            continue;
        }
        if (c == '"' || c == '\'') {
            if (!insideQuotes) {
                insideQuotes = true;
                quoteType = c;
            }
            else if (c == quoteType) {
                if (nestedQuoteDepth > 0) {
                    --nestedQuoteDepth;
                }
                else if (i > 0 &&
                         isspace(static_cast<unsigned char>(command[i - 1])) &&
                         i + 1 < command.size() &&
                         !isspace(static_cast<unsigned char>(command[i + 1])) &&
                         command[i + 1] != '>' && command[i + 1] != '<') {
                    ++nestedQuoteDepth;
                }
                else {
                    insideQuotes = false;
                    quoteType = '\0';
                }
            }
        }
        else if (c == '>' && !insideQuotes) {
            redirectPosition = i;
            appendMode = i + 1 < command.size() && command[i + 1] == '>';
            break;
        }
    }

    auto joinWords = [](const vector<string>& words, size_t start) {
        string value;
        for (size_t i = start; i < words.size(); ++i) {
            if (!value.empty()) value += " ";
            value += words[i];
        }
        return value;
    };

    const string textPart = redirectPosition == string::npos
        ? command.substr(5)
        : command.substr(5, redirectPosition - 5);
    const vector<string> textTokens = tokenize("echo " + trim(textPart));
    const string text = joinWords(textTokens, 1);

    if (redirectPosition == string::npos) {
        printMessage(text);
        return true;
    }

    const size_t pathStart = redirectPosition + (appendMode ? 2 : 1);
    const vector<string> pathTokens = tokenize(trim(command.substr(pathStart)));
    const string path = joinWords(pathTokens, 0);

    if (path.empty()) {
        printError("File path is missing.");
        return true;
    }

    bool success = appendMode
        ? fileSystem.append(path, text)
        : fileSystem.write(path, text);

    if (!success && fileSystem.touch(path)) {
        success = appendMode
            ? fileSystem.append(path, text)
            : fileSystem.write(path, text);
    }

    if (success) {
        printSuccess("File updated successfully.");
    }
    else {
        printError("Unable to write to file.");
    }

    return true;
}

void MiniGitApp::executeGit(
    const vector<string>& tokens
) {
    if (tokens.size() < 2) {
        printError("Git command is missing.");
        return;
    }

    string command = tokens[1];


    if (command == "init") {
        if (repository.init()) {
            printMessage(
                "Initialized empty Git repository."
            );
        }
        else {
            printError("Repository already initialized.");
        }

        return;
    }

 
    if (command == "config") {
        if (tokens.size() < 4) {
            printError(
                "Usage: git config user.name <name>"
            );
            printError(
                "Usage: git config user.email <email>"
            );
            return;
        }

        string value = tokens[3];
        for (size_t i = 4; i < tokens.size(); ++i) {
            value += " " + tokens[i];
        }

        if (tokens[2] == "user.name") {
            repository.setUsername(value);
            printSuccess("Username configured.");
        }
        else if (tokens[2] == "user.email") {
            repository.setEmail(value);
            printSuccess("Email configured.");
        }
        else {
            printError("Unknown config option.");
        }

        return;
    }


    if (!repository.isInitialized()) {
        printError("Repository not initialized.");
        return;
    }

  
    if (command == "add") {
        if (tokens.size() != 3) {
            printError("Usage: git add <path>");
            return;
        }

        if (tokens[2] == ".") {
            repository.addAll(resolveGitPath("."));

            printSuccess("Changes staged.");
        }
        else {
            string path = resolveGitPath(tokens[2]);

            if (repository.add(path)) {
                printSuccess("Changes staged.");
            }
            else {
                printError("Unable to stage this path.");
            }
        }

        return;
    }

 
    if (command == "reset") {
        if (tokens.size() > 3) {
            printError("Usage: git reset [path]");
            return;
        }
        if (tokens.size() < 3) {
            repository.resetAll();

            printSuccess("Staging area cleared.");
            return;
        }

        string path = resolveGitPath(tokens[2]);

        if (repository.reset(path)) {
            printSuccess("File unstaged.");
        }
        else {
            printError("File is not staged.");
        }

        return;
    }

  
    if (command == "commit") {
        if (tokens.size() < 4 || tokens[2] != "-m") {
            printError(
                "Usage: git commit -m \"message\""
            );
            return;
        }

        string message = tokens[3];

        for (size_t i = 4; i < tokens.size(); i++) {
            message += " " + tokens[i];
        }

        if (repository.commit(message)) {
            printSuccess("Commit created successfully.");
        }
        else {
            printError(
                "Commit failed. Check config, message and staging area."
            );
        }

        return;
    }


    if (command == "status") {
        if (tokens.size() != 2) {
            printError("Usage: git status");
            return;
        }
        printStatus(repository.status());
        return;
    }


    if (command == "log") {
        if (tokens.size() != 2) {
            printError("Usage: git log");
            return;
        }
        vector<Commit> commits = repository.log();

        if (commits.empty()) {
            printMessage("No commits yet.");
            return;
        }

        for (const Commit& commit : commits) {
            cout << "\n  +------------------------------------------------+\n";
            cout << "  | REVISION #" << commit.getId() << "\n";
            cout << "  +------------------------------------------------+\n";
            if (commit.getSecondParentId() != -1) {
                cout << "  | parents: " << commit.getParentId() << ", "
                     << commit.getSecondParentId() << '\n';
            }
            cout << "  | author: " << commit.getAuthor() << " <"
                 << commit.getEmail() << ">\n";
            time_t timestamp = commit.getTimestamp();
            string date = ctime(&timestamp);
            if (!date.empty() && date.back() == '\n') date.pop_back();
            cout << "  | date:   " << date << '\n';
            cout << "  |\n  | " << commit.getMessage() << '\n';
            cout << "  +------------------------------------------------+\n";
        }

        return;
    }


    if (command == "branch") {
        if (tokens.size() == 2) {
            const vector<string> branches = repository.getBranchNames();
            const string current = repository.getCurrentBranch();
            for (const string& branch : branches) {
                printMessage((branch == current ? "* " : "  ") + branch);
            }
            return;
        }

        if (tokens.size() == 3 && tokens[2] != "-d" && tokens[2] != "-D") {
            if (repository.createBranch(tokens[2])) {
                printSuccess("Branch created.");
            }
            else {
                printError("Unable to create branch.");
            }
            return;
        }

        if (tokens.size() == 4 &&
            (tokens[2] == "-d" || tokens[2] == "-D")) {
            const bool force = tokens[2] == "-D";
            if (repository.deleteBranch(tokens[3], force)) {
                printSuccess("Branch deleted.");
            }
            else {
                const vector<string> branches = repository.getBranchNames();
                if (find(branches.begin(), branches.end(), tokens[3]) == branches.end()) {
                    printError("Branch not found.");
                }
                else if (tokens[3] == repository.getCurrentBranch()) {
                    printError("Cannot delete the current branch.");
                }
                else if (tokens[3] == "main") {
                    printError("Cannot delete the protected main branch.");
                }
                else if (!force) {
                    printError("Branch is not fully merged. Use -D to force deletion.");
                }
                else {
                    printError("Unable to delete branch.");
                }
            }
            return;
        }

        printError("Usage: git branch [name] | git branch -d <name> | git branch -D <name>");
        return;
    }

    if (command == "checkout") {
        if (tokens.size() != 3) {
            printError("Usage: git checkout <branch|commitId>");
            return;
        }

        string msg;
        if (repository.checkout(tokens[2], msg)) {
            printMessage(msg);
        }
        else {
            printError(msg);
        }

        return;
    }

    if (command == "diff") {
        if (tokens.size() > 3) {
            printError("Usage: git diff [path]");
            return;
        }

        if (tokens.size() == 3) {
            printDiff(repository.diff(resolveGitPath(tokens[2])));
        } else {
            printDiff(repository.diff());
        }
        return;
    }

    
    if (command == "merge") {
        if (tokens.size() != 3) {
            printError("Usage: git merge <branch>");
            return;
        }

        string msg;
        if (repository.merge(tokens[2], msg)) {
            printMessage(msg);
        }
        else {
            printError(msg);
        }

        return;
    }

    printError("Unknown Git command.");
}

bool MiniGitApp::executeCommand(
    const string& command
) {
    string cleanedCommand = trim(command);

    if (cleanedCommand.empty()) {
        return true;
    }

    char activeQuote = '\0';
    int nestedQuoteDepth = 0;
    for (size_t i = 0; i < cleanedCommand.size(); ++i) {
        const char c = cleanedCommand[i];
        if (activeQuote != '\0' && c == '\\' && i + 1 < cleanedCommand.size() &&
            (cleanedCommand[i + 1] == activeQuote || cleanedCommand[i + 1] == '\\')) {
            ++i;
        }
        else if (activeQuote == '\0' && (c == '"' || c == '\'')) {
            activeQuote = c;
        }
        else if (activeQuote == c) {
            if (nestedQuoteDepth > 0) {
                --nestedQuoteDepth;
            }
            else if (i > 0 &&
                     isspace(static_cast<unsigned char>(cleanedCommand[i - 1])) &&
                     i + 1 < cleanedCommand.size() &&
                     !isspace(static_cast<unsigned char>(cleanedCommand[i + 1])) &&
                     cleanedCommand[i + 1] != '>' && cleanedCommand[i + 1] != '<') {
                ++nestedQuoteDepth;
            }
            else {
                activeQuote = '\0';
            }
        }
    }
    if (activeQuote != '\0') {
        printError("Unterminated quoted string.");
        return true;
    }

    if (cleanedCommand == "exit") {
        printMessage("Session closed.");
        return false;
    }

    if (cleanedCommand == "help") {
        printHelp();
        return true;
    }

    if (cleanedCommand.rfind("echo ", 0) == 0) {
        return executeEcho(cleanedCommand);
    }

    vector<string> tokens = tokenize(cleanedCommand);

    if (tokens.empty()) {
        return true;
    }

    string first = tokens[0];

    if (first == "git") {
        executeGit(tokens);
        return true;
    }


    if (first == "pwd") {
        printMessage(fileSystem.pwd());
        return true;
    }

    
    if (first == "ls") {
        printDirectory(fileSystem.ls());
        return true;
    }


    if (first == "cd") {
        if (tokens.size() < 2) {
            printError("Usage: cd <path>");
            return true;
        }

        if (fileSystem.cd(tokens[1])) {
            printMessage(fileSystem.pwd());
        }
        else {
            printError("Directory not found.");
        }

        return true;
    }


    if (first == "mkdir") {
        if (tokens.size() < 2) {
            printError("Usage: mkdir <name>");
            return true;
        }

        if (fileSystem.mkdir(tokens[1])) {
            printSuccess("Directory created.");
        }
        else {
            printError("Unable to create directory.");
        }

        return true;
    }


    if (first == "touch") {
        if (tokens.size() < 2) {
            printError("Usage: touch <name>");
            return true;
        }

        if (fileSystem.touch(tokens[1])) {
            printSuccess("File created.");
        }
        else {
            printError("Unable to create file.");
        }

        return true;
    }


    if (first == "cat") {
        if (tokens.size() < 2) {
            printError("Usage: cat <path>");
            return true;
        }

        printLines(fileSystem.cat(tokens[1]));
        return true;
    }


    if (first == "rm") {
        if (tokens.size() < 2) {
            printError("Usage: rm <path>");
            return true;
        }

        if (fileSystem.rm(tokens[1])) {
            printSuccess("Removed successfully.");
        }
        else {
            printError("Unable to remove path.");
        }

        return true;
    }

    printError("Unknown command.");

    return true;
}

void MiniGitApp::run() {
    printBanner();

    string command;

    while (readCommand(command)) {
        if (!executeCommand(command)) {
            break;
        }
    }
}
