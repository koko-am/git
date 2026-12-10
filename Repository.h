#pragma once
#include "Core.h"

class Repository {
private:
    FileSystem* fileSystem;

    UserConfig config;
    StagingArea stagingArea;

    vector<Commit> commits;
    vector<Branch> branches;

    string currentBranch;
    int detachedHead;
    int nextCommitId;

    bool initialized;
    bool mergeInProgress;
    int mergeParentId;
    string mergeTargetBranch;
    vector<string> conflictedPaths;
    vector<string> mergeConflictPaths;

    void createSnapshotRecursive(
        const Directory& directory,
        const string& path,
        Snapshot& snapshot
    ) const;

    Snapshot createSnapshot() const;

    int getHeadCommitId() const;
    const Commit* getHeadCommit() const;
    const Commit* findCommitById(int id) const;

    int findBranchIndex(const string& name) const;
    string normalizeFilePath(const string& path) const;

    void restoreSnapshotToFileSystem(const Snapshot& snapshot);
    bool stageDirectoryContents(
        const Directory& directory,
        const string& currentPath,
        const string& targetPath
    );
    bool hasWorkingTreeChanges() const;
    int findCommonAncestor(int commitId1, int commitId2) const;
    bool isAncestor(int ancestorId, int descendantId) const;

public:
    Repository(FileSystem& fileSystem);

    bool init();
    bool isInitialized() const;

    void setUsername(const string& username);
    void setEmail(const string& email);

    string getUsername() const;
    string getEmail() const;

    bool add(const string& path);
    void addAll(const string& path = "");

    bool reset(const string& path);
    void resetAll();

    bool commit(const string& message);

    vector<string> status() const;
    vector<Commit> log() const;

    bool createBranch(const string& name);
    bool deleteBranch(const string& name, bool force = false);
    vector<string> getBranchNames() const;

    bool checkout(const string& target, string& outputMessage);
    vector<string> diff(const string& path = "") const;
    bool merge(const string& branchName, string& outputMessage);

    string getCurrentBranch() const;
    int getHeadId() const;

    const StagingArea& getStagingArea() const;

    const vector<Commit>& getCommits() const;
    const vector<Branch>& getBranches() const;
};
