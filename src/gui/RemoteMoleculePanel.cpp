#include "RemoteMoleculePanel.h"

#include "MoleculeTabs.h"
#include "extras/IconsFontAwesome6.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/SftpSession.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <exception>
#include <future>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace {
constexpr ImVec4 mutedText{0.59f, 0.66f, 0.75f, 1.0f};
constexpr ImVec4 accent{0.51f, 0.88f, 0.81f, 1.0f};
constexpr ImVec4 folderColor{0.87f, 0.73f, 0.53f, 1.0f};
constexpr ImVec4 outputColor{0.60f, 0.75f, 0.97f, 1.0f};
constexpr ImVec4 errorColor{1.0f, 0.65f, 0.60f, 1.0f};
constexpr ImVec4 activeRow{0.14f, 0.26f, 0.30f, 1.0f};
constexpr ImVec4 hoverRow{0.14f, 0.19f, 0.25f, 1.0f};

struct RemoteConnectionSettings {
    std::string host;
    std::string username;
    int port = 0;

    bool operator==(const RemoteConnectionSettings&) const = default;
};

RemoteConnectionSettings savedConnection;

void ReadConnectionSettingsLine(ImGuiContext*, ImGuiSettingsHandler*, void* entry, const char* line) {
    auto& settings = *static_cast<RemoteConnectionSettings*>(entry);
    const std::string_view text(line);
    if (text.starts_with("Host=")) {
        settings.host = text.substr(5);
    } else if (text.starts_with("Username=")) {
        settings.username = text.substr(9);
    } else if (text.starts_with("Port=")) {
        const char* end = text.data() + text.size();
        int port = 0;
        const auto [ptr, error] = std::from_chars(text.data() + 5, end, port);
        if (ptr == end && error == std::errc{} && port >= 0 && port <= 65535) settings.port = port;
    }
}

void WriteConnectionSettings(ImGuiContext*, ImGuiSettingsHandler*, ImGuiTextBuffer* output) {
    if (savedConnection.host.empty()) return;
    output->appendf("[OrbitalSftp][LastConnection]\nHost=%s\nUsername=%s\nPort=%d\n\n",
                    savedConnection.host.c_str(), savedConnection.username.c_str(), savedConnection.port);
}

bool IconButton(const char* label, const char* tooltip) {
    const float side = ImGui::GetFrameHeight();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{});
    const bool pressed = ImGui::Button(label, {side, side});
    ImGui::PopStyleColor();
    ImGui::SetItemTooltip("%s", tooltip);
    return pressed;
}

bool PrimaryAction(const char* label) {
    ImGui::PushStyleColor(ImGuiCol_Button, {0.13f, 0.33f, 0.33f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, {0.17f, 0.42f, 0.41f, 1.0f});
    const bool pressed = ImGui::Button(label, {-1.0f, 0.0f});
    ImGui::PopStyleColor(2);
    return pressed;
}

void DrawNotice(const char* icon, const ImVec4& color, const char* text) {
    ImGui::TextColored(color, "%s", icon);
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    ImGui::EndGroup();
}

void DrawFileGlyph(ImDrawList& draw, const std::string& name, bool directory, bool expanded, const ImVec2& position) {
    const char* icon = ICON_FA_FILE;
    ImVec4 color = mutedText;
    if (directory) {
        icon = expanded ? ICON_FA_FOLDER_OPEN : ICON_FA_FOLDER;
        color = folderColor;
    } else if (name.ends_with(".out") || name.ends_with(".log") || name.ends_with(".txt")) {
        icon = ICON_FA_FILE_LINES;
        color = outputColor;
    } else if (name.ends_with(".xyz") || name.ends_with(".cube") || name.ends_with(".cub") || name.ends_with(".wfn")) {
        icon = ICON_FA_ATOM;
        color = accent;
    }
    draw.AddText(position, ImGui::GetColorU32(color), icon);
}

template <std::size_t Size>
void SetText(std::array<char, Size>& target, const std::string& value) {
    const auto length = std::min(value.size(), Size - 1);
    std::copy_n(value.data(), length, target.data());
    target[length] = '\0';
}

std::string ParentFolder(const std::string& path) {
    const auto slash = path.find_last_of('/');
    return slash == std::string::npos ? "." : slash == 0 ? "/" : path.substr(0, slash);
}

std::string ChildPath(const std::string& parent, const std::string& name) {
    return parent + (parent.ends_with('/') ? "" : "/") + name;
}

class RemotePanel {
public:
    bool IsOpen() const { return visible; }
    void Toggle() { visible = !visible; }

    void RestoreConnectionSettings() {
        SetText(host, savedConnection.host);
        SetText(user, savedConnection.username);
        port = savedConnection.port;
    }

    void Draw() {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8.0f, 6.0f});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6.0f, 6.0f});
        ImGui::PushStyleColor(ImGuiCol_FrameBg, {0.11f, 0.14f, 0.19f, 1.0f});
        DrawContent();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }

    void DrawContent() {
        const float closePosition = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight();
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(accent, "%s", ICON_FA_FOLDER_TREE);
        ImGui::SameLine();
        ImGui::TextUnformatted("Remote files");
        ImGui::SameLine(closePosition);
        if (IconButton(ICON_FA_XMARK "###Hide remote files", "Hide remote files")) visible = false;
        ImGui::Separator();

        const bool busy = pending.valid();
        if (connection) {
            const float actionPosition = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight();
            ImGui::AlignTextToFramePadding();
            const ImVec2 textPosition = ImGui::GetCursorScreenPos();
            const float fontHeight = ImGui::GetTextLineHeight();
            const float textY = textPosition.y + ImGui::GetStyle().FramePadding.y;
            auto* draw = ImGui::GetWindowDrawList();
            draw->AddCircleFilled({textPosition.x + 4.0f, textY + fontHeight * 0.5f},
                                  3.0f, ImGui::GetColorU32(root.empty() || disconnecting ? folderColor : accent));
            const float textEnd = textPosition.x + ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - 6.0f;
            if (textEnd > textPosition.x + 14.0f) {
                const ImVec2 start{textPosition.x + 14.0f, textY};
                ImGui::RenderTextEllipsis(draw, start, {textEnd, start.y + fontHeight},
                                         textEnd, textEnd, connectedHost.c_str(), nullptr, nullptr);
            }
            ImGui::Dummy({std::max(1.0f, textEnd - textPosition.x), ImGui::GetFrameHeight()});
            ImGui::SetItemTooltip("%s", connectedHost.c_str());
            ImGui::SameLine(actionPosition);
            ImGui::BeginDisabled(disconnecting);
            if (IconButton(ICON_FA_RIGHT_FROM_BRACKET "###Disconnect", "Disconnect from the server")) Disconnect();
            ImGui::EndDisabled();
        }
        if (busy) DrawNotice(ICON_FA_CIRCLE_NOTCH, mutedText, disconnecting ? "Disconnecting…" : progress);
        if (!error.empty()) DrawNotice(ICON_FA_TRIANGLE_EXCLAMATION, errorColor, error.c_str());
        if (busy) {
            if (!root.empty()) DrawBrowser(true);
            return;
        }
        using Stage = SftpSession::Stage;
        switch (connection ? connection->CurrentStage() : Stage::Connect) {
            case Stage::Connect: DrawConnection(); break;
            case Stage::VerifyHost: DrawHostKey(); break;
            case Stage::Authenticate: DrawAuthentication(); break;
            case Stage::Challenge: DrawChallenge(); break;
            case Stage::Browse: DrawBrowser(!downloadingFile.empty()); break;
        }
    }

    void Update(MoleculeTabs& tabs, bool canImport) {
        if (pending.valid()) {
            if (pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            try {
                pending.get();
                if (!disconnecting && !connection->Folder().empty() && (root.empty() || folderRequest)) {
                    if (root.empty()) RememberConnection();
                    const auto& canonical = connection->Folder();
                    std::string key = folderRequest.value_or("");
                    const bool useAsRoot = key.empty();
                    if (useAsRoot) key = canonical;
                    folders.insert_or_assign(key, Folder{canonical, connection->Entries()});
                    if (useAsRoot) {
                        root = key;
                        SetText(path, canonical);
                    }
                }
            } catch (const std::exception& exception) {
                if (!disconnecting) error = exception.what();
                downloadingFile.clear();
            }
            folderRequest.reset();
            if (disconnecting) {
                ResetConnection();
                return;
            }
            if (root.empty() && connection->CurrentStage() == SftpSession::Stage::Browse) SetText(path, ".");
            answers.assign(connection->Prompts().size(), {});
        }
        if (canImport && connection && !downloadingFile.empty() && !connection->DownloadedFile().empty()) {
            const auto& name = connection->DownloadedName();
            try {
                if (tabs.Open(connection->DownloadedFile().string(), name)) selectedFile = downloadingFile;
                else error = "Could not open " + name + ". Orbital can visualize XYZ, ORCA output, Q-Chem output, and Gaussian cube files.";
            } catch (const std::exception& exception) {
                error = exception.what();
            }
            connection->ClearDownload();
            downloadingFile.clear();
        }
    }

private:
    void RememberConnection() const {
        const std::string_view username(user.data());
        RemoteConnectionSettings current{host.data(), std::string(username.substr(0, username.find_first_of("\r\n"))), port};
        if (current == savedConnection) return;
        savedConnection = std::move(current);
        ImGui::MarkIniSettingsDirty();
    }

    struct Folder {
        std::string canonical;
        std::vector<SftpSession::Entry> entries;
    };

    struct TreeAction {
        std::string key;
        std::string parent;
        std::string name;
        bool directory;
    };

    template <class Operation>
    void Start(const char* status, Operation operation) {
        error.clear();
        progress = status;
        try {
            pending = std::async(std::launch::async, [session = connection.get(), task = std::move(operation)]() mutable {
                task(*session);
            });
        } catch (const std::exception& exception) {
            error = exception.what();
        }
    }

    void Disconnect() {
        secret.fill(0);
        answers.clear();
        stop.request_stop();
        if (pending.valid()) disconnecting = true;
        else ResetConnection();
    }

    void ResetConnection() {
        connection.reset();
        folders.clear();
        root.clear();
        downloadingFile.clear();
        selectedFile.clear();
        error.clear();
        disconnecting = false;
    }

    void DrawConnection() {
        ImGui::TextUnformatted("Host");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##Host", "Hostname or SSH alias", host.data(), host.size());
        ImGui::TextUnformatted("Username");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##Username", "SSH default", user.data(), user.size());
        ImGui::TextUnformatted("Port");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputInt("##Port", &port, 0);
        ImGui::SetItemTooltip("Port 0 uses your SSH configuration");
        ImGui::Spacing();
        ImGui::BeginDisabled(host[0] == '\0');
        if (PrimaryAction("Connect")) {
            if (!connection) connection = std::make_unique<SftpSession>();
            connectedHost = host.data();
            stop = std::stop_source();
            Start("Connecting…", [server = std::string(host.data()), account = std::string(user.data()),
                                   portNumber = port](SftpSession& session) {
                session.Connect(server, account, portNumber);
            });
        }
        ImGui::EndDisabled();
    }

    void DrawHostKey() {
        ImGui::TextWrapped("Verify this fingerprint with the server administrator before trusting this host.");
        ImGui::TextWrapped("%s", connection->Fingerprint().c_str());
        if (PrimaryAction("Trust and Continue")) {
            Start("Verifying the server…", [](SftpSession& session) { session.TrustHost(); });
        }
    }

    void DrawAuthentication() {
        using Method = SftpSession::AuthMethod;
        const auto& message = connection->AuthenticationStatus();
        if (!message.empty()) ImGui::TextWrapped("%s", message.c_str());
        constexpr std::array methods{Method::Key, Method::Password, Method::Interactive};
        constexpr std::array labels{"SSH key or agent", "Password", "Server prompts / MFA"};
        int selected = authIndex;
        if (!connection->Supports(methods[selected])) {
            const auto first = std::ranges::find_if(methods, [this](Method method) { return connection->Supports(method); });
            if (first == methods.end()) {
                ImGui::TextWrapped("The server did not offer a supported SSH authentication method.");
                return;
            }
            selected = static_cast<int>(first - methods.begin());
        }
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::BeginCombo("##Authentication method", labels[selected])) {
            for (std::size_t i = 0; i < methods.size(); ++i) {
                if (connection->Supports(methods[i]) && ImGui::Selectable(labels[i], static_cast<int>(i) == selected)) {
                    selected = static_cast<int>(i);
                    secret.fill(0);
                }
            }
            ImGui::EndCombo();
        }
        authIndex = selected;
        const auto method = methods[selected];
        bool submitted = false;
        if (method != Method::Interactive) {
            const char* label = method == Method::Key ? "Key passphrase (optional)" : "Password";
            ImGui::TextUnformatted(label);
            ImGui::PushID(label);
            ImGui::SetNextItemWidth(-1.0f);
            submitted = ImGui::InputText("##credential", secret.data(), secret.size(),
                                         ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::PopID();
        }
        if (PrimaryAction("Authenticate") || submitted) {
            Start("Authenticating…", [method, credential = std::string(secret.data())](SftpSession& session) {
                session.Authenticate(method, credential);
            });
            secret.fill(0);
        }
    }

    void DrawChallenge() {
        const auto& instructions = connection->Instructions();
        if (!instructions.empty()) ImGui::TextWrapped("%s", instructions.c_str());
        bool submitted = false;
        const auto& prompts = connection->Prompts();
        for (std::size_t i = 0; i < prompts.size(); ++i) {
            const auto& prompt = prompts[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::TextWrapped("%s", prompt.text.c_str());
            ImGui::SetNextItemWidth(-1.0f);
            ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue;
            if (!prompt.echo) flags |= ImGuiInputTextFlags_Password;
            submitted |= ImGui::InputText("##answer", answers[i].data(), answers[i].size(), flags);
            ImGui::PopID();
        }
        if (PrimaryAction("Continue") || submitted) {
            std::vector<std::string> responses;
            for (auto& answer : answers) {
                responses.emplace_back(answer.data());
                answer.fill(0);
            }
            Start("Authenticating…", [responses = std::move(responses)](SftpSession& session) {
                session.AnswerChallenge(responses);
            });
        }
    }

    void Navigate(std::string folder, std::string key = {}) {
        Start("Reading remote folder…", [folder = std::move(folder)](SftpSession& session) { session.List(folder); });
        if (pending.valid()) folderRequest = std::move(key);
    }

    void DrawTree(const std::string& key, const Folder& folder, std::optional<TreeAction>& action) {
        constexpr auto row = ImGuiTreeNodeFlags_SpanFullWidth | ImGuiTreeNodeFlags_Framed;
        for (const auto& entry : folder.entries) {
            const auto child = ChildPath(key, entry.name);
            const bool selected = !entry.directory && (child == selectedFile || child == downloadingFile);
            const float indent = ImGui::GetCursorScreenPos().x;
            ImGui::AlignTextToFramePadding();
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{});
            ImGui::PushStyleColor(ImGuiCol_Header, selected ? activeRow : ImVec4{});
            auto flags = row;
            if (!entry.directory) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
            const bool expanded = ImGui::TreeNodeEx(child.c_str(), flags, "%s", entry.name.c_str());
            ImGui::PopStyleColor(2);
            const auto min = ImGui::GetItemRectMin();
            const auto max = ImGui::GetItemRectMax();
            const float fontSize = ImGui::GetFontSize();
            const float caretX = indent + 5.0f;
            bool clipped = false;
            if (ImGui::IsItemVisible()) {
                const float y = min.y + (max.y - min.y - fontSize) * 0.5f;
                auto* draw = ImGui::GetWindowDrawList();
                if (selected) {
                    draw->AddRectFilled({min.x + 2.0f, min.y + 4.0f}, {min.x + 4.0f, max.y - 4.0f},
                                        ImGui::GetColorU32(accent), 1.0f);
                }
                if (entry.directory) {
                    draw->AddText(ImGui::GetFont(), fontSize * 0.70f, {caretX, y + fontSize * 0.16f},
                                  ImGui::GetColorU32(mutedText), expanded ? ICON_FA_CHEVRON_DOWN : ICON_FA_CHEVRON_RIGHT);
                }
                const float iconX = caretX + fontSize * 0.86f;
                DrawFileGlyph(*draw, entry.name, entry.directory, expanded, {iconX, y});
                const float nameX = iconX + fontSize + 6.0f;
                const float edge = max.x - 8.0f;
                const char* nameEnd = entry.name.data() + entry.name.size();
                const ImVec2 nameSize = ImGui::CalcTextSize(entry.name.data(), nameEnd);
                clipped = nameSize.x > edge - nameX;
                if (edge > nameX) {
                    ImGui::RenderTextEllipsis(draw, {nameX, y}, {edge, max.y}, edge, edge,
                                             entry.name.data(), nameEnd, &nameSize);
                }
            }

            if (entry.directory) {
                const bool toggled = ImGui::IsItemToggledOpen();
                if (clipped) ImGui::SetItemTooltip("%s", entry.name.c_str());
                if (expanded) {
                    const float start = ImGui::GetCursorScreenPos().y;
                    if (const auto subfolder = folders.find(child); subfolder != folders.end()) {
                        DrawTree(child, subfolder->second, action);
                    } else if (toggled) {
                        action = TreeAction{child, folder.canonical, entry.name, true};
                    } else {
                        ImGui::TextDisabled("%s", folderRequest == child ? "Loading…" : "Folder not loaded");
                    }
                    const float end = ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y;
                    if (end > start) {
                        const float guideX = caretX + fontSize * 0.25f;
                        ImGui::GetWindowDrawList()->AddLine({guideX, start}, {guideX, end},
                            ImGui::GetColorU32(ImGuiCol_Border, 0.65f));
                    }
                    ImGui::TreePop();
                }
            } else {
                if (ImGui::IsItemClicked()) action = TreeAction{child, folder.canonical, entry.name, false};
                if (clipped) ImGui::SetItemTooltip("%s", entry.name.c_str());
            }
        }
    }

    void DrawBrowser(bool busy) {
        ImGui::BeginDisabled(busy);
        ImGui::BeginDisabled(root.empty() || root == "/");
        if (IconButton(ICON_FA_ARROW_TURN_UP "###Up", "Open parent folder")) Navigate(ParentFolder(root));
        ImGui::EndDisabled();
        ImGui::SameLine();
        const float goWidth = ImGui::GetFrameHeight();
        ImGui::SetNextItemWidth(-goWidth - ImGui::GetStyle().ItemSpacing.x);
        const bool submitted = ImGui::InputTextWithHint("##path", "Remote path", path.data(), path.size(),
                                                         ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SetItemTooltip("%s", path.data());
        ImGui::SameLine();
        if ((IconButton(ICON_FA_ARROW_RIGHT "###Go", "Open this path") || submitted) && !pending.valid()) {
            Navigate(path.data());
        }
        ImGui::EndDisabled();

        std::optional<TreeAction> action;
        ImGui::BeginDisabled(busy || pending.valid());
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {6.0f, 4.0f});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {4.0f, 2.0f});
        ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, ImGui::GetFontSize() * 1.12f);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, hoverRow);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, activeRow);
        if (ImGui::BeginChild("Remote file tree")) {
            if (const auto folder = folders.find(root); folder != folders.end()) {
                if (folder->second.entries.empty()) ImGui::TextWrapped("This folder is empty.");
                else DrawTree(root, folder->second, action);
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(3);
        ImGui::EndDisabled();
        if (busy || pending.valid() || !action) return;
        if (action->directory) {
            Navigate(ChildPath(action->parent, action->name), std::move(action->key));
        } else {
            Start("Downloading output…", [parent = std::move(action->parent), name = std::move(action->name),
                                          token = stop.get_token()](SftpSession& session) {
                session.Download(parent, name, token);
            });
            if (pending.valid()) downloadingFile = std::move(action->key);
        }
    }

    bool visible = false;
    bool disconnecting = false;
    std::array<char, 256> host{}, user{};
    std::array<char, 512> secret{};
    std::array<char, 4096> path{};
    std::vector<std::array<char, 512>> answers;
    int port = 0;
    int authIndex = 0;
    const char* progress = "";
    std::string error, connectedHost;
    std::string root, downloadingFile, selectedFile;
    std::unordered_map<std::string, Folder> folders;
    std::optional<std::string> folderRequest;
    std::unique_ptr<SftpSession> connection;
    std::stop_source stop;
    std::future<void> pending;
};

RemotePanel& Panel() {
    static RemotePanel panel;
    return panel;
}
}

void RegisterRemoteMoleculeSettings() {
    if (ImGui::FindSettingsHandler("OrbitalSftp")) return;
    ImGuiSettingsHandler handler;
    handler.TypeName = "OrbitalSftp";
    handler.TypeHash = ImHashStr(handler.TypeName);
    handler.ReadInitFn = [](ImGuiContext*, ImGuiSettingsHandler*) { savedConnection = {}; };
    handler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler*, const char* name) -> void* {
        return std::string_view(name) == "LastConnection" ? &savedConnection : nullptr;
    };
    handler.ReadLineFn = ReadConnectionSettingsLine;
    handler.ApplyAllFn = [](ImGuiContext*, ImGuiSettingsHandler*) { Panel().RestoreConnectionSettings(); };
    handler.WriteAllFn = WriteConnectionSettings;
    ImGui::AddSettingsHandler(&handler);
}

bool IsRemoteMoleculePanelOpen() {
    return Panel().IsOpen();
}

void ToggleRemoteMoleculePanel() {
    Panel().Toggle();
}

void UpdateRemoteMoleculePanel(MoleculeTabs& tabs, bool canImport) {
    Panel().Update(tabs, canImport);
}

void DrawRemoteMoleculePanel() {
    Panel().Draw();
}
