#pragma once

#include <libssh/libssh.h>
#include <libssh/sftp.h>

#include <filesystem>
#include <stop_token>
#include <string>
#include <vector>

class SftpSession {
public:
    enum class Stage { Connect, VerifyHost, Authenticate, Challenge, Browse };
    enum class AuthMethod { Key, Password, Interactive };

    struct Entry {
        std::string name;
        bool directory;
    };

    struct Prompt {
        std::string text;
        bool echo;
    };

    SftpSession() = default;
    ~SftpSession();
    SftpSession(const SftpSession&) = delete;
    SftpSession& operator=(const SftpSession&) = delete;

    void Connect(const std::string& host, const std::string& user, int port);
    void TrustHost();
    void Authenticate(AuthMethod method, const std::string& secret);
    void AnswerChallenge(const std::vector<std::string>& answers);
    void List(const std::string& path);
    void Download(const std::string& parent, const std::string& name, std::stop_token stop);
    void ClearDownload();

    Stage CurrentStage() const { return stage; }
    const std::string& Fingerprint() const { return fingerprint; }
    const std::string& AuthenticationStatus() const { return authenticationStatus; }
    bool Supports(AuthMethod method) const;
    const std::vector<Prompt>& Prompts() const { return prompts; }
    const std::string& Instructions() const { return instructions; }
    const std::string& Folder() const { return folder; }
    const std::vector<Entry>& Entries() const { return entries; }
    const std::filesystem::path& DownloadedFile() const { return downloadedFile; }
    const std::string& DownloadedName() const { return downloadedName; }

private:
    void Disconnect();
    void PrepareAuthentication();
    void ContinueInteractive();
    void HandleAuthentication(int result);
    void OpenSftp();
    [[noreturn]] void Fail(const char* action) const;

    ssh_session ssh = nullptr;
    sftp_session sftp = nullptr;
    Stage stage = Stage::Connect;
    int authMethods = 0;
    std::string fingerprint, authenticationStatus, instructions, folder;
    std::vector<Prompt> prompts;
    std::vector<Entry> entries;
    std::filesystem::path downloadDirectory, downloadedFile;
    std::string downloadedName;
};
