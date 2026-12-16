#pragma once

#include "BuildConfig.h"
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace yowell::core
{

enum class UpdateState
{
    Idle = 0,
    Checking,
    UpToDate,
    Available,
    Downloading,
    ReadyToInstall,
    Error
};

struct ReleaseInfo
{
    juce::String version;
    juce::String downloadUrl;
    juce::String assetName;
    juce::String expectedSha256;
    juce::String releasePageUrl;
    juce::String releaseNotes;
    bool isValid = false;
};

struct UpdateSnapshot
{
    UpdateState state = UpdateState::Idle;
    float downloadProgress = 0.0f;
    ReleaseInfo release;
    juce::String errorMessage;
    bool autoCheckEnabled = true;
};

/**
 * Thread-safe automatic update manager for YO WELL (Windows WinHTTP + BCrypt SHA-256).
 * Runs all network/disk operations exclusively on a background worker thread; never touches audio thread.
 */
class AutoUpdater
{
public:
    static AutoUpdater& instance();

    void checkForUpdatesAsync(bool force = false);
    void downloadAndInstallAsync(bool isStandaloneApp);

    bool isAutoCheckEnabled() const noexcept { return autoCheckEnabled_.load(std::memory_order_acquire); }
    void setAutoCheckEnabled(bool enabled);

    juce::String getReleasePageUrl() const;
    UpdateSnapshot getSnapshot() const;

    int addListener(std::function<void()> cb);
    void removeListener(int listenerId);

    // Pure helpers (unit-tested)
    static int compareVersions(const juce::String& currentVer, const juce::String& remoteTag);
    static ReleaseInfo parseGitHubReleaseJson(const juce::String& jsonText, bool preferX86);
    static juce::String computeFileSha256Hex(const juce::File& file);

private:
    AutoUpdater();
    ~AutoUpdater();

    void loadSettings();
    void saveSettings() const;
    void notifyListeners();
    void setState(UpdateState newState, const juce::String& err = {});
    void joinWorker();

    static bool httpGetToString(const juce::String& url, juce::String& outBody, juce::String& outErr);
    static bool httpDownloadToFile(const juce::String& url,
                                   const juce::File& destFile,
                                   const std::function<void(float)>& onProgress,
                                   juce::String& outErr);

    mutable std::mutex mutex_;
    UpdateSnapshot snapshot_;
    juce::String apiUrl_;
    juce::String repoWebUrl_;

    std::atomic<bool> autoCheckEnabled_{ true };
    std::atomic<bool> workerBusy_{ false };
    std::atomic<bool> checkedThisSession_{ false };
    std::atomic<bool> cancelRequested_{ false };
    std::thread workerThread_;

    struct ListenerEntry
    {
        int id = 0;
        std::function<void()> cb;
    };
    std::vector<ListenerEntry> listeners_;
    int nextListenerId_ = 1;
};

} // namespace yowell::core
