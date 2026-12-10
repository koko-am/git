#pragma once
#include <string>
#include <vector>
#include <ctime>
#include <iostream>

using namespace std;
class File {
private:
    string name;
    vector<string> content;

public:
    File(const string& name);

    string getName() const;

    void write(const string& text);
    void append(const string& text);
    void clear();

    vector<string> read() const;
    const vector<string>& getContent() const;
};

class Directory {
private:
    string name;

    vector<File> files;
    vector<Directory> directories;

    bool isValidName(const string& name) const;

public:
    Directory(const string& name);

    string getName() const;

    bool createFile(const string& fileName);
    bool createDirectory(const string& dirName);

    File* findFile(const string& fileName);
    Directory* findDirectory(const string& dirName);

    bool removeFile(const string& fileName);
    bool removeDirectory(const string& dirName);

    vector<string> getFileNames() const;
    vector<string> getDirectoryNames() const;

    vector<File>& getFiles();
    const vector<File>& getFiles() const;

    vector<Directory>& getDirectories();
    const vector<Directory>& getDirectories() const;
};

class FileSystem {
private:
    Directory root;
    string currentPath;

    vector<string> splitPath(const string& path) const;
    string normalizePath(const string& path) const;

    Directory* findDirectory(const string& path);
    const Directory* findDirectory(const string& path) const;

    File* findFile(const string& path);
    const File* findFile(const string& path) const;

    Directory* getParentDirectory(const string& path);
    string getFileName(const string& path) const;

public:
    FileSystem();

    string pwd() const;

    bool cd(const string& path);
    bool mkdir(const string& name);
    bool touch(const string& name);

    vector<string> ls() const;

    vector<string> cat(const string& path) const;

    bool write(const string& path, const string& text);
    bool append(const string& path, const string& text);

    bool rm(const string& path);

    void clearWorkingTree();

    Directory& getRoot();
    const Directory& getRoot() const;
};

struct FileEntry {
    string path;
    vector<string> content;
};

class Snapshot {
private:
    vector<FileEntry> files;

    int findIndex(const string& path) const;

public:
    Snapshot();

    void addFile(const string& path, const vector<string>& content);
    void removeFile(const string& path);

    bool hasFile(const string& path) const;
    vector<string> getFile(const string& path) const;

    const vector<FileEntry>& getFiles() const;

    void clear();
    bool isEmpty() const;
    int getFileCount() const;
};

class StagingArea {
private:
    vector<FileEntry> stagedFiles;
    vector<string> stagedDeletions;

    int findFileIndex(const string& path) const;

public:
    StagingArea();

    void addFile(const string& path, const vector<string>& content);
    void removeFile(const string& path);

    void addDeletion(const string& path);

    bool isStaged(const string& path) const;
    bool isDeletionStaged(const string& path) const;

    vector<string> getFile(const string& path) const;

    const vector<FileEntry>& getStagedFiles() const;
    const vector<string>& getStagedDeletions() const;

    void resetFile(const string& path);

    void clear();

    bool isEmpty() const;

    int getStagedCount() const;
};

class UserConfig {
private:
    string username;
    string email;

public:
    UserConfig();

    void setUsername(const string& username);
    void setEmail(const string& email);

    string getUsername() const;
    string getEmail() const;

    bool isConfigured() const;
};

class Commit {
private:
    int id;
    int parentId;
    int secondParentId;

    string message;
    string author;
    string email;

    time_t timestamp;

    Snapshot snapshot;

public:
    Commit(
        int id = -1,
        int parentId = -1,
        int secondParentId = -1,
        const string& message = "",
        const string& author = "",
        const string& email = "",
        const Snapshot& snapshot = Snapshot()
    );

    int getId() const;
    int getParentId() const;
    int getSecondParentId() const;

    string getMessage() const;
    string getAuthor() const;
    string getEmail() const;

    time_t getTimestamp() const;

    const Snapshot& getSnapshot() const;
};

class Branch {
private:
    string name;
    int commitId;

public:
    Branch(const string& name = "", int commitId = -1);

    string getName() const;
    int getCommitId() const;

    void setCommitId(int commitId);
};
