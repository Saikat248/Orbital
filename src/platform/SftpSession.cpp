#include "SftpSession.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <fcntl.h>
#include <fstream>
#include <memory>
#include <random>
#include <stdexcept>

namespace {
std::string RemoteChild(const std::string& parent, const std::string& name) {
    return parent.ends_with('/') ? parent + name : parent + '/' + name;
}

std::string StagedFilename(const std::string& name) {
    const auto dot = name.find_last_of('.');
    if (dot == std::string::npos) return "molecule";
    auto suffix = name.substr(dot);
    std::ranges::transform(suffix, suffix.begin(), [](unsigned char c) { return std::tolower(c); });
    if (suffix == ".out" || suffix == ".xyz" || suffix == ".cube" || suffix == ".cub" || suffix == ".wfn") {
        return "molecule" + suffix;
    }
    return "molecule";
}

std::filesystem::path CreateDownloadDirectory() {
    const auto root = std::filesystem::temp_directory_path();
    std::random_device random;
    for (int attempt = 0; attempt < 8; ++attempt) {
        const auto candidate = root / ("orbital-sftp-" + std::to_string(random()) + "-" + std::to_string(random()));
        if (!std::filesystem::create_directory(candidate)) continue;
#ifndef _WIN32
        std::error_code error;
        std::filesystem::permissions(candidate, std::filesystem::perms::owner_all, error);
        if (error) {
            std::error_code cleanup;
            std::filesystem::remove(candidate, cleanup);
            throw std::runtime_error("Could not protect the temporary download directory.");
        }
#endif
        return candidate;
    }
    throw std::runtime_error("Could not create a temporary download directory.");
}

int MethodFlag(SftpSession::AuthMethod method) {
    switch (method) {
        case SftpSession::AuthMethod::Key: return SSH_AUTH_METHOD_PUBLICKEY;
        case SftpSession::AuthMethod::Password: return SSH_AUTH_METHOD_PASSWORD;
        case SftpSession::AuthMethod::Interactive: return SSH_AUTH_METHOD_INTERACTIVE;
    }
    return 0;
}

std::string ServerFingerprint(ssh_session ssh) {
    ssh_key rawKey = nullptr;
    if (ssh_get_server_publickey(ssh, &rawKey) != SSH_OK) return {};
    const std::unique_ptr<ssh_key_struct, decltype(&ssh_key_free)> key(rawKey, ssh_key_free);
    unsigned char* hash = nullptr;
    std::size_t length = 0;
    if (ssh_get_publickey_hash(key.get(), SSH_PUBLICKEY_HASH_SHA256, &hash, &length) != SSH_OK) return {};
    const std::unique_ptr<char, decltype(&ssh_string_free_char)> fingerprint(
        ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, hash, length), ssh_string_free_char);
    ssh_clean_pubkey_hash(&hash);
    return fingerprint ? fingerprint.get() : "";
}
}

SftpSession::~SftpSession() {
    Disconnect();
    ClearDownload();
    std::error_code error;
    if (!downloadDirectory.empty()) std::filesystem::remove(downloadDirectory, error);
}

void SftpSession::Disconnect() {
    if (sftp) {
        sftp_free(sftp);
        sftp = nullptr;
    }
    if (ssh) {
        ssh_disconnect(ssh);
        ssh_free(ssh);
        ssh = nullptr;
    }
}

void SftpSession::Fail(const char* action) const {
    const char* detail = ssh_get_error(ssh);
    throw std::runtime_error(std::string(action) + (detail && *detail ? std::string(" — ") + detail : ""));
}

void SftpSession::Connect(const std::string& host, const std::string& user, int port) {
    Disconnect();
    stage = Stage::Connect;
    if (host.empty() || host.front() == '-' || host.find_first_not_of(
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.:%") != std::string::npos) {
        throw std::runtime_error("Enter a hostname, IP address, or SSH host alias.");
    }
    if (port < 0 || port > 65535) throw std::runtime_error("Enter a port from 1 to 65535, or use 0 for SSH settings.");
    ssh = ssh_new();
    if (!ssh) throw std::runtime_error("Could not create an SSH session.");
    const auto portNumber = static_cast<unsigned int>(port);
    const long timeoutSeconds = 15;
    if (ssh_options_set(ssh, SSH_OPTIONS_HOST, host.c_str()) != SSH_OK ||
        (!user.empty() && ssh_options_set(ssh, SSH_OPTIONS_USER, user.c_str()) != SSH_OK) ||
        (port != 0 && ssh_options_set(ssh, SSH_OPTIONS_PORT, &portNumber) != SSH_OK) ||
        ssh_options_set(ssh, SSH_OPTIONS_TIMEOUT, &timeoutSeconds) != SSH_OK ||
        ssh_options_parse_config(ssh, nullptr) != SSH_OK) {
        Fail("Could not configure SSH");
    }
    if (ssh_connect(ssh) != SSH_OK) Fail("Could not connect");
    switch (ssh_session_is_known_server(ssh)) {
        case SSH_KNOWN_HOSTS_OK:
            PrepareAuthentication();
            break;
        case SSH_KNOWN_HOSTS_UNKNOWN:
        case SSH_KNOWN_HOSTS_NOT_FOUND:
            fingerprint = ServerFingerprint(ssh);
            if (fingerprint.empty()) Fail("Could not read the server's host key");
            stage = Stage::VerifyHost;
            break;
        case SSH_KNOWN_HOSTS_CHANGED:
        case SSH_KNOWN_HOSTS_OTHER:
            Disconnect();
            throw std::runtime_error("The server's SSH host key differs from the saved key. Verify it with the server administrator.");
        default:
            Fail("Could not verify the server's host key");
    }
}

void SftpSession::TrustHost() {
    if (ssh_session_update_known_hosts(ssh) != SSH_OK) Fail("Could not save the server's host key");
    PrepareAuthentication();
}

void SftpSession::PrepareAuthentication() {
    stage = Stage::Authenticate;
    HandleAuthentication(ssh_userauth_none(ssh, nullptr));
}

bool SftpSession::Supports(AuthMethod method) const {
    return authMethods > 0 && (authMethods & MethodFlag(method)) != 0;
}

void SftpSession::Authenticate(AuthMethod method, const std::string& secret) {
    authenticationStatus.clear();
    switch (method) {
        case AuthMethod::Key:
            HandleAuthentication(ssh_userauth_publickey_auto(ssh, nullptr, secret.c_str()));
            break;
        case AuthMethod::Password:
            HandleAuthentication(ssh_userauth_password(ssh, nullptr, secret.c_str()));
            break;
        case AuthMethod::Interactive:
            ContinueInteractive();
            break;
    }
}

void SftpSession::ContinueInteractive() {
    const int result = ssh_userauth_kbdint(ssh, nullptr, nullptr);
    if (result != SSH_AUTH_INFO) {
        HandleAuthentication(result);
        return;
    }

    const char* text = ssh_userauth_kbdint_getinstruction(ssh);
    instructions = text ? text : "";
    prompts.clear();
    const int count = ssh_userauth_kbdint_getnprompts(ssh);
    if (count < 0) Fail("Could not read the authentication prompts");
    for (int i = 0; i < count; ++i) {
        char echo = 0;
        const char* prompt = ssh_userauth_kbdint_getprompt(ssh, static_cast<unsigned int>(i), &echo);
        if (!prompt) Fail("Could not read an authentication prompt");
        prompts.push_back({prompt, echo != 0});
    }
    stage = Stage::Challenge;
}

void SftpSession::AnswerChallenge(const std::vector<std::string>& answers) {
    for (std::size_t i = 0; i < answers.size(); ++i) {
        if (ssh_userauth_kbdint_setanswer(ssh, static_cast<unsigned int>(i), answers[i].c_str()) != SSH_OK) {
            Fail("Could not submit an authentication response");
        }
    }
    ContinueInteractive();
}

void SftpSession::HandleAuthentication(int result) {
    if (result == SSH_AUTH_SUCCESS) {
        OpenSftp();
        return;
    }
    const bool firstAttempt = authMethods == 0;
    stage = Stage::Authenticate;
    authMethods = ssh_userauth_list(ssh, nullptr);
    if (result == SSH_AUTH_ERROR) Fail("SSH authentication failed");
    if (result == SSH_AUTH_PARTIAL) {
        authenticationStatus = "The server requires another authentication step.";
    } else if (!firstAttempt) {
        authenticationStatus = "The server declined those credentials.";
    }
}

void SftpSession::OpenSftp() {
    std::unique_ptr<sftp_session_struct, decltype(&sftp_free)> ready(sftp_new(ssh), sftp_free);
    if (!ready || sftp_init(ready.get()) != SSH_OK) {
        stage = Stage::Connect;
        Fail("Could not start SFTP");
    }
    sftp = ready.release();
    stage = Stage::Browse;
    List(".");
}

void SftpSession::List(const std::string& path) {
    const std::unique_ptr<char, decltype(&ssh_string_free_char)> canonical(
        sftp_canonicalize_path(sftp, path.c_str()), ssh_string_free_char);
    if (!canonical) Fail("Could not resolve the remote folder");
    const std::unique_ptr<sftp_dir_struct, decltype(&sftp_closedir)> directory(
        sftp_opendir(sftp, canonical.get()), sftp_closedir);
    if (!directory) Fail("Could not open the remote folder");
    std::vector<Entry> listing;
    while (const std::unique_ptr<sftp_attributes_struct, decltype(&sftp_attributes_free)> attributes{
        sftp_readdir(sftp, directory.get()), sftp_attributes_free}) {
        if (!attributes->name) continue;
        std::string name = attributes->name;
        if (name == "." || name == ".." || name.empty() || name.find('/') != std::string::npos) continue;
        auto type = attributes->type;
        if (type == SSH_FILEXFER_TYPE_SYMLINK) {
            const std::unique_ptr<sftp_attributes_struct, decltype(&sftp_attributes_free)> target(
                sftp_stat(sftp, RemoteChild(canonical.get(), name).c_str()), sftp_attributes_free);
            if (target) type = target->type;
        }
        if (type == SSH_FILEXFER_TYPE_DIRECTORY) listing.push_back({std::move(name), true});
        else if (type == SSH_FILEXFER_TYPE_REGULAR) listing.push_back({std::move(name), false});
    }
    if (!sftp_dir_eof(directory.get())) Fail("Could not read the remote folder");
    std::ranges::sort(listing, [](const Entry& a, const Entry& b) {
        return a.directory != b.directory ? a.directory : a.name < b.name;
    });
    folder = canonical.get();
    entries = std::move(listing);
}

void SftpSession::Download(const std::string& parent, const std::string& name, std::stop_token stop) {
    const std::unique_ptr<sftp_file_struct, decltype(&sftp_close)> remote(
        sftp_open(sftp, RemoteChild(parent, name).c_str(), O_RDONLY, 0), sftp_close);
    if (!remote) Fail("Could not open the remote file");
    if (downloadDirectory.empty()) downloadDirectory = CreateDownloadDirectory();
    // Preserve recognized extensions for the parser and keep remote names out of local paths.
    const auto localPath = downloadDirectory / StagedFilename(name);
    std::ofstream local(localPath, std::ios::binary | std::ios::trunc);
    if (!local) throw std::runtime_error("Could not create the local copy.");
    try {
        std::array<char, 32768> buffer;
        while (!stop.stop_requested()) {
            const auto count = sftp_read(remote.get(), buffer.data(), buffer.size());
            if (count == 0) break;
            if (count < 0) Fail("Could not finish downloading the remote file");
            if (!local.write(buffer.data(), count)) throw std::runtime_error("Could not write the local copy.");
        }
        if (stop.stop_requested()) throw std::runtime_error("Download cancelled.");
        local.close();
        if (!local) throw std::runtime_error("Could not finish writing the local copy.");
    } catch (...) {
        local.close();
        std::error_code error;
        std::filesystem::remove(localPath, error);
        throw;
    }
    downloadedFile = localPath;
    downloadedName = name;
}

void SftpSession::ClearDownload() {
    if (downloadedFile.empty()) return;
    std::error_code error;
    std::filesystem::remove(downloadedFile, error);
    if (!error) downloadedFile.clear();
}
