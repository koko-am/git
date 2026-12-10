#include "Core.h"

#include <algorithm>
#include <cctype>
#include <sstream>

Branch::Branch(const string& name, int commitId) {
    this->name = name;
    this->commitId = commitId;
}

string Branch::getName() const {
    return name;
}

int Branch::getCommitId() const {
    return commitId;
}

void Branch::setCommitId(int commitId) {
    this->commitId = commitId;
}

Commit::Commit(
    int id,
    int parentId,
    int secondParentId,
    const string& message,
    const string& author,
    const string& email,
    const Snapshot& snapshot
) {
    this->id = id;
    this->parentId = parentId;
    this->secondParentId = secondParentId;

    this->message = message;
    this->author = author;
    this->email = email;

    this->timestamp = time(nullptr);

    this->snapshot = snapshot;
}

int Commit::getId() const {
    return id;
}

int Commit::getParentId() const {
    return parentId;
}

int Commit::getSecondParentId() const {
    return secondParentId;
}

string Commit::getMessage() const {
    return message;
}

string Commit::getAuthor() const {
    return author;
}

string Commit::getEmail() const {
    return email;
}

time_t Commit::getTimestamp() const {
    return timestamp;
}

const Snapshot& Commit::getSnapshot() const {
    return snapshot;
}

Directory::Directory(const string& name) {
    this->name = name;
}

string Directory::getName() const {
    return name;
}

bool Directory::isValidName(const string& name) const {
    if (name.empty() || name == "." || name == "..") {
        return false;
    }

    for (char c : name) {
        if (!isalnum(static_cast<unsigned char>(c)) &&
            c != '_' && c != '-' && c != '.') {
            return false;
        }
    }

    return true;
}

bool Directory::createFile(const string& fileName) {
    if (!isValidName(fileName)) {
        return false;
    }

    if (findFile(fileName) != nullptr ||
        findDirectory(fileName) != nullptr) {
        return false;
    }

    files.emplace_back(fileName);
    return true;
}

bool Directory::createDirectory(const string& dirName) {
    if (!isValidName(dirName)) {
        return false;
    }

    if (findFile(dirName) != nullptr ||
        findDirectory(dirName) != nullptr) {
        return false;
    }

    directories.emplace_back(dirName);
    return true;
}

File* Directory::findFile(const string& fileName) {
    for (File& file : files) {
        if (file.getName() == fileName) {
            return &file;
        }
    }

    return nullptr;
}

Directory* Directory::findDirectory(const string& dirName) {
    for (Directory& directory : directories) {
        if (directory.getName() == dirName) {
            return &directory;
        }
    }

    return nullptr;
}

bool Directory::removeFile(const string& fileName) {
    auto it = find_if(
        files.begin(),
        files.end(),
        [&](const File& file) {
            return file.getName() == fileName;
        }
    );

    if (it == files.end()) {
        return false;
    }

    files.erase(it);
    return true;
}

bool Directory::removeDirectory(const string& dirName) {
    auto it = find_if(
        directories.begin(),
        directories.end(),
        [&](const Directory& directory) {
            return directory.getName() == dirName;
        }
    );

    if (it == directories.end()) {
        return false;
    }

    directories.erase(it);
    return true;
}

vector<string> Directory::getFileNames() const {
    vector<string> names;

    for (const File& file : files) {
        names.push_back(file.getName());
    }

    return names;
}

vector<string> Directory::getDirectoryNames() const {
    vector<string> names;

    for (const Directory& directory : directories) {
        names.push_back(directory.getName());
    }

    return names;
}

vector<File>& Directory::getFiles() {
    return files;
}

const vector<File>& Directory::getFiles() const {
    return files;
}

vector<Directory>& Directory::getDirectories() {
    return directories;
}

const vector<Directory>& Directory::getDirectories() const {
    return directories;
}

File::File(const string& name) {
    this->name = name;
}

string File::getName() const {
    return name;
}

void File::write(const string& text) {
    content.clear();
    content.push_back(text);
}

void File::append(const string& text) {
    content.push_back(text);
}

void File::clear() {
    content.clear();
}

vector<string> File::read() const {
    return content;
}

const vector<string>& File::getContent() const {
    return content;
}

FileSystem::FileSystem() : root(""), currentPath("/") {
}

vector<string> FileSystem::splitPath(const string& path) const {
    vector<string> parts;
    string part;
    stringstream ss(path);

    while (getline(ss, part, '/')) {
        if (!part.empty()) {
            parts.push_back(part);
        }
    }

    return parts;
}

string FileSystem::normalizePath(const string& path) const {
    vector<string> parts = splitPath(
        (!path.empty() && path[0] == '/')
            ? path
            : currentPath + "/" + path
    );

    vector<string> normalized;

    for (const string& part : parts) {
        if (part == ".") {
            continue;
        }

        if (part == "..") {
            if (!normalized.empty()) {
                normalized.pop_back();
            }
        } else {
            normalized.push_back(part);
        }
    }

    string result = "/";

    for (size_t i = 0; i < normalized.size(); i++) {
        result += normalized[i];

        if (i + 1 < normalized.size()) {
            result += "/";
        }
    }

    return result;
}

Directory* FileSystem::findDirectory(const string& path) {
    string normalized = normalizePath(path);
    vector<string> parts = splitPath(normalized);

    Directory* current = &root;

    for (const string& part : parts) {
        current = current->findDirectory(part);

        if (current == nullptr) {
            return nullptr;
        }
    }

    return current;
}

const Directory* FileSystem::findDirectory(const string& path) const {
    string normalized = normalizePath(path);
    vector<string> parts = splitPath(normalized);

    const Directory* current = &root;

    for (const string& part : parts) {
        const Directory* next = nullptr;

        for (const Directory& directory : current->getDirectories()) {
            if (directory.getName() == part) {
                next = &directory;
                break;
            }
        }

        if (next == nullptr) {
            return nullptr;
        }

        current = next;
    }

    return current;
}

File* FileSystem::findFile(const string& path) {
    string normalized = normalizePath(path);

    size_t pos = normalized.find_last_of('/');

    string parentPath = normalized.substr(0, pos);
    string fileName = normalized.substr(pos + 1);

    Directory* parent = findDirectory(parentPath);

    if (parent == nullptr) {
        return nullptr;
    }

    return parent->findFile(fileName);
}

const File* FileSystem::findFile(const string& path) const {
    string normalized = normalizePath(path);

    size_t pos = normalized.find_last_of('/');

    string parentPath = normalized.substr(0, pos);
    string fileName = normalized.substr(pos + 1);

    const Directory* parent = findDirectory(parentPath);

    if (parent == nullptr) {
        return nullptr;
    }

    for (const File& file : parent->getFiles()) {
        if (file.getName() == fileName) {
            return &file;
        }
    }

    return nullptr;
}

Directory* FileSystem::getParentDirectory(const string& path) {
    string normalized = normalizePath(path);

    size_t pos = normalized.find_last_of('/');

    if (pos == 0) {
        return &root;
    }

    return findDirectory(normalized.substr(0, pos));
}

string FileSystem::getFileName(const string& path) const {
    string normalized = normalizePath(path);

    size_t pos = normalized.find_last_of('/');

    return normalized.substr(pos + 1);
}

string FileSystem::pwd() const {
    return currentPath;
}

bool FileSystem::cd(const string& path) {
    string target = normalizePath(path);

    if (findDirectory(target) == nullptr) {
        return false;
    }

    currentPath = target;
    return true;
}

bool FileSystem::mkdir(const string& name) {
    string target = normalizePath(name);

    if (target == "/") {
        return false;
    }

    Directory* parent = getParentDirectory(target);

    if (parent == nullptr) {
        return false;
    }

    return parent->createDirectory(getFileName(target));
}

bool FileSystem::touch(const string& name) {
    string target = normalizePath(name);

    if (target == "/") {
        return false;
    }

    Directory* parent = getParentDirectory(target);

    if (parent == nullptr) {
        return false;
    }

    return parent->createFile(getFileName(target));
}

vector<string> FileSystem::ls() const {
    vector<string> result;

    const Directory* current = findDirectory(currentPath);

    if (current == nullptr) {
        return result;
    }

    for (const string& name : current->getDirectoryNames()) {
        result.push_back(name + "/");
    }

    for (const string& name : current->getFileNames()) {
        result.push_back(name);
    }

    sort(result.begin(), result.end());

    return result;
}

vector<string> FileSystem::cat(const string& path) const {
    const File* file = findFile(path);

    if (file == nullptr) {
        return {};
    }

    return file->read();
}

bool FileSystem::write(const string& path, const string& text) {
    File* file = findFile(path);

    if (file == nullptr) {
        return false;
    }

    file->write(text);
    return true;
}

bool FileSystem::append(const string& path, const string& text) {
    File* file = findFile(path);

    if (file == nullptr) {
        return false;
    }

    file->append(text);
    return true;
}

bool FileSystem::rm(const string& path) {
    string target = normalizePath(path);

    if (target == "/") {
        return false;
    }

    Directory* parent = getParentDirectory(target);

    if (parent == nullptr) {
        return false;
    }

    string name = getFileName(target);

    if (parent->removeFile(name)) {
        return true;
    }

    if (!parent->removeDirectory(name)) {
        return false;
    }

    if (currentPath == target ||
        (currentPath.size() > target.size() &&
         currentPath.compare(0, target.size(), target) == 0 &&
         currentPath[target.size()] == '/')) {
        currentPath = "/";
    }

    return true;
}

void FileSystem::clearWorkingTree() {
    root.getFiles().clear();
    root.getDirectories().clear();
    currentPath = "/";
}

Directory& FileSystem::getRoot() {
    return root;
}

const Directory& FileSystem::getRoot() const {
    return root;
}

Snapshot::Snapshot() {
}

int Snapshot::findIndex(const string& path) const {
    for (size_t i = 0; i < files.size(); i++) {
        if (files[i].path == path) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void Snapshot::addFile(
    const string& path,
    const vector<string>& content
) {
    int idx = findIndex(path);
    if (idx != -1) {
        files[idx].content = content;
    } else {
        FileEntry entry;
        entry.path = path;
        entry.content = content;
        files.push_back(entry);
    }
}

void Snapshot::removeFile(const string& path) {
    int idx = findIndex(path);
    if (idx != -1) {
        files.erase(files.begin() + idx);
    }
}

bool Snapshot::hasFile(const string& path) const {
    return findIndex(path) != -1;
}

vector<string> Snapshot::getFile(const string& path) const {
    int idx = findIndex(path);
    if (idx == -1) {
        return {};
    }
    return files[idx].content;
}

const vector<FileEntry>& Snapshot::getFiles() const {
    return files;
}

void Snapshot::clear() {
    files.clear();
}

bool Snapshot::isEmpty() const {
    return files.empty();
}

int Snapshot::getFileCount() const {
    return static_cast<int>(files.size());
}

StagingArea::StagingArea() {
}

int StagingArea::findFileIndex(const string& path) const {
    for (size_t i = 0; i < stagedFiles.size(); i++) {
        if (stagedFiles[i].path == path) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void StagingArea::addFile(
    const string& path,
    const vector<string>& content
) {
    int idx = findFileIndex(path);
    if (idx != -1) {
        stagedFiles[idx].content = content;
    } else {
        FileEntry entry;
        entry.path = path;
        entry.content = content;
        stagedFiles.push_back(entry);
    }

    stagedDeletions.erase(
        remove(
            stagedDeletions.begin(),
            stagedDeletions.end(),
            path
        ),
        stagedDeletions.end()
    );
}

void StagingArea::removeFile(const string& path) {
    int idx = findFileIndex(path);
    if (idx != -1) {
        stagedFiles.erase(stagedFiles.begin() + idx);
    }
}

void StagingArea::addDeletion(const string& path) {
    removeFile(path);

    if (!isDeletionStaged(path)) {
        stagedDeletions.push_back(path);
    }
}

bool StagingArea::isStaged(const string& path) const {
    return findFileIndex(path) != -1;
}

bool StagingArea::isDeletionStaged(const string& path) const {
    return find(stagedDeletions.begin(), stagedDeletions.end(), path) != stagedDeletions.end();
}

vector<string> StagingArea::getFile(const string& path) const {
    int idx = findFileIndex(path);
    if (idx == -1) {
        return {};
    }
    return stagedFiles[idx].content;
}

const vector<FileEntry>& StagingArea::getStagedFiles() const {
    return stagedFiles;
}

const vector<string>& StagingArea::getStagedDeletions() const {
    return stagedDeletions;
}

void StagingArea::resetFile(const string& path) {
    removeFile(path);

    stagedDeletions.erase(
        remove(
            stagedDeletions.begin(),
            stagedDeletions.end(),
            path
        ),
        stagedDeletions.end()
    );
}

void StagingArea::clear() {
    stagedFiles.clear();
    stagedDeletions.clear();
}

bool StagingArea::isEmpty() const {
    return stagedFiles.empty() && stagedDeletions.empty();
}

int StagingArea::getStagedCount() const {
    return static_cast<int>(
        stagedFiles.size() + stagedDeletions.size()
    );
}

UserConfig::UserConfig() {
    username = "";
    email = "";
}

void UserConfig::setUsername(const string& username) {
    this->username = username;
}

void UserConfig::setEmail(const string& email) {
    this->email = email;
}

string UserConfig::getUsername() const {
    return username;
}

string UserConfig::getEmail() const {
    return email;
}

bool UserConfig::isConfigured() const {
    return !username.empty() && !email.empty();
}
