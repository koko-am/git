#include "Repository.h"

#include <algorithm>
#include <cctype>
#include <exception>
#include <limits>
#include <sstream>

namespace {
struct EditHunk {
    size_t start;
    size_t end;
    vector<string> replacement;
};

vector<EditHunk> buildEditHunks(
    const vector<string>& base,
    const vector<string>& changed
) {
    size_t n = base.size();
    size_t m = changed.size();
    if (n != 0 && m > 4000000 / n) return {};
    vector<vector<size_t>> lcs(n + 1, vector<size_t>(m + 1, 0));

    for (size_t i = n; i > 0; --i) {
        for (size_t j = m; j > 0; --j) {
            if (base[i - 1] == changed[j - 1]) {
                lcs[i - 1][j - 1] = lcs[i][j] + 1;
            } else {
                lcs[i - 1][j - 1] = max(lcs[i][j - 1], lcs[i - 1][j]);
            }
        }
    }

    vector<EditHunk> hunks;
    size_t i = 0;
    size_t j = 0;
    bool active = false;
    EditHunk current{0, 0, {}};

    while (i < n || j < m) {
        if (i < n && j < m && base[i] == changed[j]) {
            if (active) {
                hunks.push_back(current);
                active = false;
                current = EditHunk{0, 0, {}};
            }
            ++i;
            ++j;
        } else {
            if (!active) {
                current = EditHunk{i, i, {}};
                active = true;
            }

            if (j < m && (i == n || lcs[i][j + 1] > lcs[i + 1][j])) {
                current.replacement.push_back(changed[j]);
                ++j;
            } else if (i < n) {
                ++i;
                current.end = i;
            } else {
                current.replacement.push_back(changed[j]);
                ++j;
            }
        }
    }

    if (active) hunks.push_back(current);
    return hunks;
}

vector<string> applyHunksToRange(
    const vector<string>& base,
    size_t start,
    size_t end,
    const vector<EditHunk>& hunks,
    size_t first,
    size_t last
) {
    vector<string> output;
    size_t cursor = start;

    for (size_t i = first; i < last; ++i) {
        const EditHunk& h = hunks[i];
        while (cursor < h.start && cursor < end) output.push_back(base[cursor++]);
        output.insert(output.end(), h.replacement.begin(), h.replacement.end());
        cursor = max(cursor, h.end);
    }

    while (cursor < end) output.push_back(base[cursor++]);
    return output;
}

bool mergeLineChanges(
    const vector<string>& base,
    const vector<string>& ours,
    const vector<string>& theirs,
    vector<string>& merged
) {
    if (base.size() != 0 &&
        (ours.size() > 4000000 / base.size() ||
         theirs.size() > 4000000 / base.size())) return false;
    vector<EditHunk> a = buildEditHunks(base, ours);
    vector<EditHunk> b = buildEditHunks(base, theirs);
    size_t ai = 0, bi = 0, cursor = 0;

    while (ai < a.size() || bi < b.size()) {
        size_t nextA = ai < a.size() ? a[ai].start : numeric_limits<size_t>::max();
        size_t nextB = bi < b.size() ? b[bi].start : numeric_limits<size_t>::max();
        size_t start = min(nextA, nextB);

        while (cursor < start) merged.push_back(base[cursor++]);

        size_t end = start;
        size_t aBegin = ai, bBegin = bi;
        bool expanded = true;

        while (expanded) {
            expanded = false;
            while (ai < a.size() &&
                   (a[ai].start < end ||
                    (end == start && a[ai].start == start))) {
                end = max(end, a[ai].end);
                ++ai;
                expanded = true;
            }
            while (bi < b.size() &&
                   (b[bi].start < end ||
                    (end == start && b[bi].start == start))) {
                end = max(end, b[bi].end);
                ++bi;
                expanded = true;
            }
        }

        vector<string> fromA = applyHunksToRange(base, start, end, a, aBegin, ai);
        vector<string> fromB = applyHunksToRange(base, start, end, b, bBegin, bi);

        if (fromA == fromB) {
            merged.insert(merged.end(), fromA.begin(), fromA.end());
        } else if (aBegin == ai) {
            merged.insert(merged.end(), fromB.begin(), fromB.end());
        } else if (bBegin == bi) {
            merged.insert(merged.end(), fromA.begin(), fromA.end());
        } else if (start == end) {
            merged.insert(merged.end(), fromA.begin(), fromA.end());
            merged.insert(merged.end(), fromB.begin(), fromB.end());
        } else {
            return false;
        }

        cursor = max(cursor, end);
    }

    while (cursor < base.size()) merged.push_back(base[cursor++]);
    return true;
}
}

Repository::Repository(FileSystem& fileSystem) {
    this->fileSystem = &fileSystem;
    currentBranch = "";
    detachedHead = -1;
    nextCommitId = 1;
    initialized = false;
    mergeInProgress = false;
    mergeParentId = -1;
    mergeTargetBranch.clear();
    conflictedPaths.clear();
    mergeConflictPaths.clear();
}

bool Repository::init() {
    if (initialized) {
        return false;
    }

    initialized = true;

    currentBranch = "main";
    detachedHead = -1;

    branches.clear();
    commits.clear();
    stagingArea.clear();
    conflictedPaths.clear();
    mergeConflictPaths.clear();
    mergeInProgress = false;
    mergeParentId = -1;
    mergeTargetBranch.clear();
    nextCommitId = 1;
    branches.push_back(Branch("main", -1));

    return true;
}

bool Repository::isInitialized() const {
    return initialized;
}

void Repository::setUsername(const string& username) {
    config.setUsername(username);
}

void Repository::setEmail(const string& email) {
    config.setEmail(email);
}

string Repository::getUsername() const {
    return config.getUsername();
}

string Repository::getEmail() const {
    return config.getEmail();
}

void Repository::createSnapshotRecursive(
    const Directory& directory,
    const string& path,
    Snapshot& snapshot
) const {
    for (const File& file : directory.getFiles()) {
        string filePath = path.empty()
            ? file.getName()
            : path + "/" + file.getName();

        snapshot.addFile(filePath, file.getContent());
    }

    for (const Directory& subDirectory : directory.getDirectories()) {
        string directoryPath = path.empty()
            ? subDirectory.getName()
            : path + "/" + subDirectory.getName();

        createSnapshotRecursive(
            subDirectory,
            directoryPath,
            snapshot
        );
    }
}

Snapshot Repository::createSnapshot() const {
    Snapshot snapshot;

    createSnapshotRecursive(
        fileSystem->getRoot(),
        "",
        snapshot
    );

    return snapshot;
}

int Repository::findBranchIndex(const string& name) const {
    for (size_t i = 0; i < branches.size(); i++) {
        if (branches[i].getName() == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const Commit* Repository::findCommitById(int id) const {
    for (const Commit& c : commits) {
        if (c.getId() == id) {
            return &c;
        }
    }
    return nullptr;
}

int Repository::getHeadCommitId() const {
    if (!initialized) {
        return -1;
    }

    if (detachedHead != -1) {
        return detachedHead;
    }

    int idx = findBranchIndex(currentBranch);
    if (idx == -1) {
        return -1;
    }

    return branches[idx].getCommitId();
}

const Commit* Repository::getHeadCommit() const {
    int id = getHeadCommitId();
    if (id == -1) {
        return nullptr;
    }
    return findCommitById(id);
}

string Repository::normalizeFilePath(const string& path) const {
    string result = path;

    while (result.rfind("./", 0) == 0) {
        result.erase(0, 2);
    }

    while (!result.empty() && result[0] == '/') {
        result.erase(0, 1);
    }

    return result;
}

bool Repository::add(const string& path) {
    if (!initialized) return false;
    string filePath = normalizeFilePath(path);
    if (filePath.empty() || filePath == ".") return false;

    Snapshot working = createSnapshot();
    for (size_t i = 0; i < conflictedPaths.size(); ++i) {
        if (conflictedPaths[i] == filePath) {
            if (working.hasFile(filePath)) stagingArea.addFile(filePath, working.getFile(filePath));
            else stagingArea.addDeletion(filePath);
            conflictedPaths.erase(conflictedPaths.begin() + static_cast<long>(i));
            return true;
        }
    }

    if (working.hasFile(filePath)) {
        stagingArea.addFile(filePath, working.getFile(filePath));
        return true;
    }

    const Directory* dir = &fileSystem->getRoot();
    stringstream ss(filePath);
    string part;
    while (getline(ss, part, '/')) {
        if (part.empty()) continue;
        const Directory* next = nullptr;
        for (const Directory& child : dir->getDirectories()) {
            if (child.getName() == part) { next = &child; break; }
        }
        dir = next;
        if (!dir) break;
    }

    if (dir) {
        bool any = stageDirectoryContents(*dir, filePath, filePath);
        const Commit* head = getHeadCommit();
        if (head) {
            for (const FileEntry& item : head->getSnapshot().getFiles()) {
                if (item.path.rfind(filePath + "/", 0) == 0 && !working.hasFile(item.path)) {
                    stagingArea.addDeletion(item.path);
                    any = true;
                }
            }
        }
        for (size_t i = 0; i < conflictedPaths.size();) {
            string cp = conflictedPaths[i];
            if (cp == filePath || cp.rfind(filePath + "/", 0) == 0) {
                if (working.hasFile(cp)) stagingArea.addFile(cp, working.getFile(cp));
                else stagingArea.addDeletion(cp);
                conflictedPaths.erase(conflictedPaths.begin() + static_cast<long>(i));
                any = true;
            } else ++i;
        }
        return any;
    }

    const Commit* head = getHeadCommit();
    bool any = false;
    if (head) {
        for (const FileEntry& item : head->getSnapshot().getFiles()) {
            if (item.path == filePath || item.path.rfind(filePath + "/", 0) == 0) {
                stagingArea.addDeletion(item.path);
                any = true;
            }
        }
    }
    for (size_t i = 0; i < conflictedPaths.size();) {
        if (conflictedPaths[i] == filePath || conflictedPaths[i].rfind(filePath + "/", 0) == 0) {
            stagingArea.addDeletion(conflictedPaths[i]);
            conflictedPaths.erase(conflictedPaths.begin() + static_cast<long>(i));
            any = true;
        } else ++i;
    }
    return any;
}

bool Repository::stageDirectoryContents(
    const Directory& directory,
    const string& currentPath,
    const string& targetPath
) {
    bool stagedAny = false;
    for (const File& file : directory.getFiles()) {
        string filePath = currentPath.empty() ? file.getName() : currentPath + "/" + file.getName();
        stagingArea.addFile(filePath, file.getContent());
        stagedAny = true;
    }
    for (const Directory& child : directory.getDirectories()) {
        string childPath = currentPath.empty() ? child.getName() : currentPath + "/" + child.getName();
        if (targetPath.empty() || childPath == targetPath || childPath.rfind(targetPath + "/", 0) == 0) {
            if (stageDirectoryContents(child, childPath, targetPath)) stagedAny = true;
        }
    }
    return stagedAny;
}

bool Repository::hasWorkingTreeChanges() const {
    Snapshot workingSnapshot = createSnapshot();
    const Commit* head = getHeadCommit();
    Snapshot headSnapshot = head != nullptr ? head->getSnapshot() : Snapshot();

    if (workingSnapshot.getFileCount() != headSnapshot.getFileCount()) return true;
    for (const FileEntry& file : workingSnapshot.getFiles()) {
        if (!headSnapshot.hasFile(file.path) || headSnapshot.getFile(file.path) != file.content) return true;
    }
    return false;
}

void Repository::addAll(const string& path) {
    if (!initialized) return;
    if (!path.empty()) { add(path); return; }

    Snapshot working = createSnapshot();
    for (const FileEntry& item : working.getFiles()) stagingArea.addFile(item.path, item.content);

    const Commit* head = getHeadCommit();
    if (head) {
        for (const FileEntry& item : head->getSnapshot().getFiles()) {
            if (!working.hasFile(item.path)) stagingArea.addDeletion(item.path);
        }
    }
    for (const string& cp : conflictedPaths) {
        if (working.hasFile(cp)) stagingArea.addFile(cp, working.getFile(cp));
        else stagingArea.addDeletion(cp);
    }
    conflictedPaths.clear();
    mergeConflictPaths.clear();
}

bool Repository::reset(const string& path) {
    if (!initialized) {
        return false;
    }

    string filePath = normalizeFilePath(path);

    if (!stagingArea.isStaged(filePath) && !stagingArea.isDeletionStaged(filePath)) {
        return false;
    }

    stagingArea.resetFile(filePath);
    if (mergeInProgress &&
        find(mergeConflictPaths.begin(), mergeConflictPaths.end(), filePath) != mergeConflictPaths.end() &&
        find(conflictedPaths.begin(), conflictedPaths.end(), filePath) == conflictedPaths.end()) {
        conflictedPaths.push_back(filePath);
    }
    return true;
}

void Repository::resetAll() {
    stagingArea.clear();
    if (mergeInProgress) {
        conflictedPaths = mergeConflictPaths;
    }
}

bool Repository::commit(const string& message) {
    if (!initialized || stagingArea.isEmpty() || message.empty() ||
        !config.isConfigured() || !conflictedPaths.empty()) return false;

    int parentId = getHeadCommitId();
    int secondParentId = mergeInProgress ? mergeParentId : -1;
    Snapshot snapshot;
    const Commit* parent = getHeadCommit();
    if (parent) snapshot = parent->getSnapshot();

    for (const FileEntry& item : stagingArea.getStagedFiles()) snapshot.addFile(item.path, item.content);
    for (const string& path : stagingArea.getStagedDeletions()) snapshot.removeFile(path);

    if (!mergeInProgress) {
        bool changed = parent == nullptr
            ? !snapshot.isEmpty()
            : snapshot.getFileCount() != parent->getSnapshot().getFileCount();

        if (!changed && parent != nullptr) {
            for (const FileEntry& item : snapshot.getFiles()) {
                if (!parent->getSnapshot().hasFile(item.path) ||
                    parent->getSnapshot().getFile(item.path) != item.content) {
                    changed = true;
                    break;
                }
            }
        }

        if (!changed) return false;
    }

    int id = nextCommitId++;
    commits.push_back(Commit(id, parentId, secondParentId, message,
        config.getUsername(), config.getEmail(), snapshot));

    if (detachedHead != -1) detachedHead = id;
    else {
        int idx = findBranchIndex(currentBranch);
        if (idx != -1) branches[idx].setCommitId(id);
    }

    stagingArea.clear();
    mergeInProgress = false;
    mergeParentId = -1;
    mergeTargetBranch.clear();
    conflictedPaths.clear();
    mergeConflictPaths.clear();
    return true;
}

vector<string> Repository::status() const {
    vector<string> out;
    if (!initialized) { out.push_back("Repository not initialized."); return out; }

    out.push_back(detachedHead != -1
        ? "HEAD detached at commit " + to_string(detachedHead)
        : "On branch " + currentBranch);
    if (mergeInProgress) out.push_back("Merge in progress: " + mergeTargetBranch);

    if (!conflictedPaths.empty()) {
        out.push_back("Unmerged paths:");
        for (const string& path : conflictedPaths) out.push_back("  both modified: " + path);
    }

    Snapshot working = createSnapshot();
    const Commit* head = getHeadCommit();
    Snapshot base = head ? head->getSnapshot() : Snapshot();

    bool staged = false;
    out.push_back("Changes to be committed:");
    for (const FileEntry& item : stagingArea.getStagedFiles()) {
        if (base.hasFile(item.path) && base.getFile(item.path) == item.content) continue;
        staged = true;
        out.push_back(string("  ") + (base.hasFile(item.path) ? "modified: " : "new file: ") + item.path);
    }
    for (const string& path : stagingArea.getStagedDeletions()) {
        if (!base.hasFile(path)) continue;
        staged = true;
        out.push_back("  deleted: " + path);
    }
    if (!staged) out.push_back("  (none)");

    bool unstaged = false;
    out.push_back("Changes not staged for commit:");
    for (const FileEntry& item : working.getFiles()) {
        if (find(conflictedPaths.begin(), conflictedPaths.end(), item.path) != conflictedPaths.end()) continue;
        if (stagingArea.isStaged(item.path)) {
            if (stagingArea.getFile(item.path) != item.content) {
                out.push_back("  modified: " + item.path);
                unstaged = true;
            }
        } else if (stagingArea.isDeletionStaged(item.path)) {
            out.push_back("  restored: " + item.path);
            unstaged = true;
        } else if (!base.hasFile(item.path)) {
            out.push_back("  untracked: " + item.path);
            unstaged = true;
        } else if (base.getFile(item.path) != item.content) {
            out.push_back("  modified: " + item.path);
            unstaged = true;
        }
    }
    for (const FileEntry& item : stagingArea.getStagedFiles()) {
        if (!working.hasFile(item.path)) {
            out.push_back("  deleted: " + item.path);
            unstaged = true;
        }
    }
    for (const FileEntry& item : base.getFiles()) {
        if (!working.hasFile(item.path) && !stagingArea.isDeletionStaged(item.path) &&
            !stagingArea.isStaged(item.path) &&
            find(conflictedPaths.begin(), conflictedPaths.end(), item.path) == conflictedPaths.end()) {
            out.push_back("  deleted: " + item.path);
            unstaged = true;
        }
    }
    if (!unstaged) out.push_back("  (none)");
    if (stagingArea.isEmpty() && conflictedPaths.empty() && !unstaged) out.push_back("Working tree clean.");
    return out;
}

vector<Commit> Repository::log() const {
    vector<Commit> result;
    vector<int> pending;
    vector<int> visited;
    const int headId = getHeadCommitId();

    if (headId == -1) {
        return result;
    }

    pending.push_back(headId);

    while (!pending.empty()) {
        const int id = pending.back();
        pending.pop_back();

        if (find(visited.begin(), visited.end(), id) != visited.end()) {
            continue;
        }
        visited.push_back(id);

        const Commit* commit = findCommitById(id);
        if (commit == nullptr) {
            continue;
        }

        result.push_back(*commit);

        if (commit->getSecondParentId() != -1) {
            pending.push_back(commit->getSecondParentId());
        }
        if (commit->getParentId() != -1) {
            pending.push_back(commit->getParentId());
        }
    }

    return result;
}

bool Repository::createBranch(const string& name) {
    if (!initialized || name.empty() || name == "." || name == ".." ||
        name.front() == '-' || name.front() == '/' || name.back() == '/' ||
        name.back() == '.' || name.find("..") != string::npos ||
        name.find("@{") != string::npos || name.find(".lock") != string::npos) {
        return false;
    }

    bool numericOnly = true;
    for (char c : name) {
        if (!isdigit(static_cast<unsigned char>(c))) numericOnly = false;
        if (isspace(static_cast<unsigned char>(c)) ||
            c == '~' || c == '^' || c == ':' || c == '?' ||
            c == '*' || c == '[' || c == ']' || c == '\\') {
            return false;
        }
    }
    if (numericOnly) return false;

    if (findBranchIndex(name) != -1) {
        return false;
    }

    branches.push_back(Branch(name, getHeadCommitId()));

    return true;
}

bool Repository::deleteBranch(const string& name, bool force) {
    if (!initialized || name == "main" || name == currentBranch) {
        return false;
    }

    int idx = findBranchIndex(name);
    if (idx == -1) {
        return false;
    }

    const int branchHead = branches[static_cast<size_t>(idx)].getCommitId();
    const int currentHead = getHeadCommitId();
    if (!force && branchHead != -1 &&
        !isAncestor(branchHead, currentHead)) {
        return false;
    }

    branches.erase(branches.begin() + idx);
    return true;
}

vector<string> Repository::getBranchNames() const {
    vector<string> result;

    for (const Branch& b : branches) {
        result.push_back(b.getName());
    }

    return result;
}

void Repository::restoreSnapshotToFileSystem(const Snapshot& snapshot) {
    string previousPath = fileSystem->pwd();
    vector<string> existingDirectories;

    auto collectDirectories = [&](const auto& self,
                                  const Directory& directory,
                                  const string& parentPath) -> void {
        for (const Directory& child : directory.getDirectories()) {
            const string childPath = parentPath.empty()
                ? child.getName()
                : parentPath + "/" + child.getName();
            existingDirectories.push_back(childPath);
            self(self, child, childPath);
        }
    };

    collectDirectories(collectDirectories, fileSystem->getRoot(), "");
    fileSystem->clearWorkingTree();

    for (const string& directoryPath : existingDirectories) {
        bool conflictsWithTrackedFile = snapshot.hasFile(directoryPath);
        if (!conflictsWithTrackedFile) {
            for (const FileEntry& entry : snapshot.getFiles()) {
                if (directoryPath.rfind(entry.path + "/", 0) == 0) {
                    conflictsWithTrackedFile = true;
                    break;
                }
            }
        }
        if (!conflictsWithTrackedFile) {
            fileSystem->mkdir("/" + directoryPath);
        }
    }

    for (const FileEntry& entry : snapshot.getFiles()) {
        vector<string> parts;
        stringstream ss(entry.path);
        string part;
        while (getline(ss, part, '/')) {
            if (!part.empty()) {
                parts.push_back(part);
            }
        }

        string currentDir = "";
        for (size_t i = 0; i + 1 < parts.size(); i++) {
            currentDir += "/" + parts[i];
            fileSystem->mkdir(currentDir);
        }

        string fullFilePath = "/" + entry.path;
        fileSystem->touch(fullFilePath);
        if (!entry.content.empty()) {
            fileSystem->write(fullFilePath, entry.content[0]);
            for (size_t i = 1; i < entry.content.size(); i++) {
                fileSystem->append(fullFilePath, entry.content[i]);
            }
        }
    }

    fileSystem->cd(previousPath);
}

bool Repository::checkout(const string& target, string& outputMessage) {
    if (!initialized) {
        outputMessage = "Repository not initialized.";
        return false;
    }

    if (mergeInProgress || !conflictedPaths.empty()) {
        outputMessage = "Cannot checkout while a merge is in progress. Resolve conflicts and commit first.";
        return false;
    }

    if (!stagingArea.isEmpty()) {
        outputMessage = "Cannot checkout with staged changes. Commit or reset them first.";
        return false;
    }
    if (hasWorkingTreeChanges()) {
        outputMessage = "Cannot checkout because the working tree has uncommitted changes.";
        return false;
    }
    int branchIdx = findBranchIndex(target);
    if (branchIdx != -1) {
        currentBranch = target;
        detachedHead = -1;
        int commitId = branches[branchIdx].getCommitId();
        if (commitId != -1) {
            const Commit* commit = findCommitById(commitId);
            if (commit != nullptr) {
                restoreSnapshotToFileSystem(commit->getSnapshot());
            }
        } else {
            restoreSnapshotToFileSystem(Snapshot());
        }
        outputMessage = "Switched to branch '" + target + "'.";
        return true;
    }


    bool isNumeric = !target.empty();
    for (char c : target) {
        if (!isdigit(static_cast<unsigned char>(c))) {
            isNumeric = false;
            break;
        }
    }

    if (isNumeric) {
        try {
            size_t parsed = 0;
            long long value = stoll(target, &parsed);
            if (parsed == target.size() && value >= 0 &&
                value <= numeric_limits<int>::max()) {
                int commitId = static_cast<int>(value);
                const Commit* commit = findCommitById(commitId);
                if (commit != nullptr) {
                    detachedHead = commitId;
                    restoreSnapshotToFileSystem(commit->getSnapshot());
                    outputMessage = "Note: switching to commit " + to_string(commitId) + " (detached HEAD).";
                    return true;
                }
            }
        } catch (const exception&) {
        }
    }

    outputMessage = "Branch or commit '" + target + "' not found.";
    return false;
}

vector<string> Repository::diff(const string& requestedPath) const {
    vector<string> result;
    if (!initialized) {
        result.push_back("Repository not initialized.");
        return result;
    }

    string filter = normalizeFilePath(requestedPath);
    Snapshot working = createSnapshot();
    const Commit* head = getHeadCommit();
    Snapshot headSnapshot = head ? head->getSnapshot() : Snapshot();

    vector<string> paths;
    for (const FileEntry& item : working.getFiles()) {
        if (filter.empty() || item.path == filter) paths.push_back(item.path);
    }
    for (const FileEntry& item : headSnapshot.getFiles()) {
        if ((filter.empty() || item.path == filter) &&
            find(paths.begin(), paths.end(), item.path) == paths.end()) paths.push_back(item.path);
    }
    for (const FileEntry& item : stagingArea.getStagedFiles()) {
        if ((filter.empty() || item.path == filter) &&
            find(paths.begin(), paths.end(), item.path) == paths.end()) paths.push_back(item.path);
    }

    for (const string& path : paths) {
        if (stagingArea.isDeletionStaged(path)) continue;

        bool baselineExists = false;
        vector<string> baseline;
        if (stagingArea.isStaged(path)) {
            baseline = stagingArea.getFile(path);
            baselineExists = true;
        } else if (headSnapshot.hasFile(path)) {
            baseline = headSnapshot.getFile(path);
            baselineExists = true;
        }

        bool workingExists = working.hasFile(path);
        vector<string> current = workingExists ? working.getFile(path) : vector<string>();

        if (!baselineExists && !stagingArea.isStaged(path)) continue;
        if (baselineExists && workingExists && baseline == current) continue;

        result.push_back("--- a/" + path);
        result.push_back("+++ b/" + path);

        size_t count = max(baseline.size(), current.size());
        for (size_t i = 0; i < count; ++i) {
            if (i < baseline.size() && i < current.size()) {
                if (baseline[i] != current[i]) {
                    result.push_back("- " + baseline[i]);
                    result.push_back("+ " + current[i]);
                }
            } else if (i < baseline.size()) {
                result.push_back("- " + baseline[i]);
            } else {
                result.push_back("+ " + current[i]);
            }
        }
    }

    if (result.empty()) result.push_back("No unstaged differences.");
    return result;
}

bool Repository::isAncestor(int ancestorId, int descendantId) const {
    if (ancestorId == -1 || descendantId == -1) {
        return false;
    }
    vector<int> stack;
    stack.push_back(descendantId);
    while (!stack.empty()) {
        int curr = stack.back();
        stack.pop_back();
        if (curr == ancestorId) {
            return true;
        }
        const Commit* c = findCommitById(curr);
        if (c != nullptr) {
            if (c->getParentId() != -1) {
                stack.push_back(c->getParentId());
            }
            if (c->getSecondParentId() != -1) {
                stack.push_back(c->getSecondParentId());
            }
        }
    }
    return false;
}

int Repository::findCommonAncestor(int firstId, int secondId) const {
    if (firstId == -1 || secondId == -1) return -1;

    vector<pair<int, int>> first;
    vector<pair<int, int>> queue;
    queue.push_back({firstId, 0});
    for (size_t i = 0; i < queue.size(); ++i) {
        int id = queue[i].first, distance = queue[i].second;
        bool seen = false;
        for (const auto& entry : first) if (entry.first == id) { seen = true; break; }
        if (seen) continue;
        first.push_back({id, distance});
        const Commit* c = findCommitById(id);
        if (c) {
            if (c->getParentId() != -1) queue.push_back({c->getParentId(), distance + 1});
            if (c->getSecondParentId() != -1) queue.push_back({c->getSecondParentId(), distance + 1});
        }
    }

    int best = -1, bestDistance = numeric_limits<int>::max();
    queue.clear();
    queue.push_back({secondId, 0});
    vector<pair<int, int>> seenSecond;
    for (size_t i = 0; i < queue.size(); ++i) {
        int id = queue[i].first, distance = queue[i].second;
        bool seen = false;
        for (const auto& entry : seenSecond) if (entry.first == id) { seen = true; break; }
        if (seen) continue;
        seenSecond.push_back({id, distance});
        for (const auto& entry : first) {
            if (entry.first == id && entry.second + distance < bestDistance) {
                best = id;
                bestDistance = entry.second + distance;
            }
        }
        const Commit* c = findCommitById(id);
        if (c) {
            if (c->getParentId() != -1) queue.push_back({c->getParentId(), distance + 1});
            if (c->getSecondParentId() != -1) queue.push_back({c->getSecondParentId(), distance + 1});
        }
    }
    return best;
}

bool Repository::merge(const string& branchName, string& outputMessage) {
    if (!initialized) { outputMessage = "Repository not initialized."; return false; }
    if (detachedHead != -1) { outputMessage = "Cannot merge while in detached HEAD state."; return false; }
    if (mergeInProgress) { outputMessage = "A merge is already in progress. Resolve conflicts and commit first."; return false; }
    if (!stagingArea.isEmpty()) { outputMessage = "Cannot merge with staged changes."; return false; }
    if (hasWorkingTreeChanges()) { outputMessage = "Cannot merge because the working tree has uncommitted changes."; return false; }

    int targetIndex = findBranchIndex(branchName);
    if (targetIndex == -1) { outputMessage = "Branch '" + branchName + "' not found."; return false; }
    if (branchName == currentBranch) { outputMessage = "Cannot merge a branch into itself."; return false; }

    int currentId = getHeadCommitId();
    int targetId = branches[targetIndex].getCommitId();
    if (targetId == -1) {
        outputMessage = "Cannot merge a branch with no commits.";
        return false;
    }
    if (targetId == currentId) { outputMessage = "Already up to date."; return true; }
    if (currentId != -1 && isAncestor(targetId, currentId)) { outputMessage = "Already up to date."; return true; }

    if (currentId == -1 || isAncestor(currentId, targetId)) {
        int currentIndex = findBranchIndex(currentBranch);
        if (currentIndex == -1) { outputMessage = "Current branch not found."; return false; }
        const Commit* target = findCommitById(targetId);
        if (!target) { outputMessage = "Target commit not found."; return false; }
        branches[currentIndex].setCommitId(targetId);
        restoreSnapshotToFileSystem(target->getSnapshot());
        outputMessage = "Fast-forward merge with '" + branchName + "' completed.";
        return true;
    }

    if (!config.isConfigured()) { outputMessage = "Configure user.name and user.email before merging."; return false; }

    const Commit* currentCommit = findCommitById(currentId);
    const Commit* targetCommit = findCommitById(targetId);
    if (!currentCommit || !targetCommit) { outputMessage = "Unable to locate merge commits."; return false; }

    int baseId = findCommonAncestor(currentId, targetId);
    const Commit* baseCommit = baseId == -1 ? nullptr : findCommitById(baseId);
    Snapshot base = baseCommit ? baseCommit->getSnapshot() : Snapshot();
    Snapshot current = currentCommit->getSnapshot();
    Snapshot target = targetCommit->getSnapshot();

    vector<string> paths;
    for (const FileEntry& e : base.getFiles()) paths.push_back(e.path);
    for (const FileEntry& e : current.getFiles())
        if (find(paths.begin(), paths.end(), e.path) == paths.end()) paths.push_back(e.path);
    for (const FileEntry& e : target.getFiles())
        if (find(paths.begin(), paths.end(), e.path) == paths.end()) paths.push_back(e.path);

    Snapshot merged;
    vector<string> conflicts;
    for (const string& path : paths) {
        bool b = base.hasFile(path), c = current.hasFile(path), t = target.hasFile(path);
        vector<string> bc = b ? base.getFile(path) : vector<string>();
        vector<string> cc = c ? current.getFile(path) : vector<string>();
        vector<string> tc = t ? target.getFile(path) : vector<string>();

        if (c && t && cc == tc) {
            merged.addFile(path, cc);
        } else if (b && c && t && cc == bc) {
            merged.addFile(path, tc);
        } else if (b && c && t && tc == bc) {
            merged.addFile(path, cc);
        } else if (!c && !t) {
            continue;
        } else if (b && c && !t && cc == bc) {
            continue;
        } else if (b && !c && t && tc == bc) {
            continue;
        } else if (!b && c && !t) {
            merged.addFile(path, cc);
        } else if (!b && !c && t) {
            merged.addFile(path, tc);
        } else if (b && c && t) {
            vector<string> lineMerged;
            if (mergeLineChanges(bc, cc, tc, lineMerged)) {
                merged.addFile(path, lineMerged);
            } else {
                conflicts.push_back(path);
                vector<string> markers;
                markers.push_back("<<<<<<< " + currentBranch);
                markers.insert(markers.end(), cc.begin(), cc.end());
                markers.push_back("=======");
                markers.insert(markers.end(), tc.begin(), tc.end());
                markers.push_back(">>>>>>> " + branchName);
                merged.addFile(path, markers);
            }
        } else {
            conflicts.push_back(path);
            vector<string> markers;
            markers.push_back("<<<<<<< " + currentBranch);
            markers.insert(markers.end(), cc.begin(), cc.end());
            markers.push_back("=======");
            markers.insert(markers.end(), tc.begin(), tc.end());
            markers.push_back(">>>>>>> " + branchName);
            merged.addFile(path, markers);
        }
    }

    if (conflicts.empty()) {
        int id = nextCommitId++;
        commits.push_back(Commit(id, currentId, targetId,
            "Merge branch '" + branchName + "' into " + currentBranch,
            config.getUsername(), config.getEmail(), merged));
        int currentIndex = findBranchIndex(currentBranch);
        branches[currentIndex].setCommitId(id);
        restoreSnapshotToFileSystem(merged);
        outputMessage = "Merge branch '" + branchName + "' into '" + currentBranch + "' completed.";
        return true;
    }

    mergeInProgress = true;
    mergeParentId = targetId;
    mergeTargetBranch = branchName;
    conflictedPaths = conflicts;
    mergeConflictPaths = conflicts;

    // Stage the cleanly merged files automatically; conflicted paths remain unresolved.
    for (const FileEntry& entry : merged.getFiles()) {
        if (find(conflicts.begin(), conflicts.end(), entry.path) != conflicts.end()) continue;
        if (!current.hasFile(entry.path) || current.getFile(entry.path) != entry.content) {
            stagingArea.addFile(entry.path, entry.content);
        }
    }
    for (const FileEntry& entry : current.getFiles()) {
        if (!merged.hasFile(entry.path) &&
            find(conflicts.begin(), conflicts.end(), entry.path) == conflicts.end()) {
            stagingArea.addDeletion(entry.path);
        }
    }

    restoreSnapshotToFileSystem(merged);
    outputMessage = "Merge has conflicts. Resolve each conflicted file, then use git add and git commit.";
    return true;
}

string Repository::getCurrentBranch() const {
    if (detachedHead != -1) {
        return "HEAD detached";
    }

    return currentBranch;
}

int Repository::getHeadId() const {
    return getHeadCommitId();
}

const StagingArea& Repository::getStagingArea() const {
    return stagingArea;
}

const vector<Commit>& Repository::getCommits() const {
    return commits;
}

const vector<Branch>& Repository::getBranches() const {
    return branches;
}
