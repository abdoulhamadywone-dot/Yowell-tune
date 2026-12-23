#include "AutoUpdater.h"
#include <juce_events/juce_events.h>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #include <winhttp.h>
    #include <bcrypt.h>
    #include <shellapi.h>
#endif

#include <algorithm>
#include <array>
#include <vector>

#ifndef YOWELL_GITHUB_REPO
    #define YOWELL_GITHUB_REPO "abdoulhamadywone-dot/Yowell-tune"
#endif

namespace yowell::core
{

namespace
{

juce::File getSettingsFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Yo Well Audio/YO WELL/settings.json");
}

std::array<int, 3> parseSemVer(const juce::String& raw)
{
    auto clean = raw.trim();
    if (clean.startsWithIgnoreCase("v"))
        clean = clean.substring(1);

    const int dashIdx = clean.indexOfChar('-');
    if (dashIdx >= 0)
        clean = clean.substring(0, dashIdx);

    juce::StringArray parts;
    parts.addTokens(clean, ".", "");

    std::array<int, 3> nums{ 0, 0, 0 };
    for (int i = 0; i < 3 && i < parts.size(); ++i)
        nums[static_cast<std::size_t>(i)] = parts[i].getIntValue();
    return nums;
}

} // namespace

AutoUpdater& AutoUpdater::instance()
{
    // Never destroyed: a static object would be destroyed while Windows unloads the plug-in, and waiting
    // there for the worker thread blocks the host for ever (Cubase stays in the background and refuses to
    // open again until the computer restarts). The module stays loaded (HostSafe.h), Windows cleans up.
    static AutoUpdater* const inst = new AutoUpdater();
    return *inst;
}

AutoUpdater::AutoUpdater()
{
    apiUrl_ = juce::String("https://api.github.com/repos/") + YOWELL_GITHUB_REPO + "/releases/latest";
    repoWebUrl_ = juce::String("https://github.com/") + YOWELL_GITHUB_REPO + "/releases";
    snapshot_.release.releasePageUrl = repoWebUrl_;
    loadSettings();
}

AutoUpdater::~AutoUpdater()
{
    cancelRequested_.store(true, std::memory_order_release);
    joinWorker();
}

void AutoUpdater::joinWorker()
{
    if (workerThread_.joinable())
        workerThread_.join();
}

void AutoUpdater::loadSettings()
{
    const auto file = getSettingsFile();
    if (!file.existsAsFile())
        return;

    const auto parsed = juce::JSON::parse(file);
    if (auto* obj = parsed.getDynamicObject())
    {
        if (obj->hasProperty("auto_check_updates"))
            autoCheckEnabled_.store(static_cast<bool>(obj->getProperty("auto_check_updates")), std::memory_order_release);

        if (obj->hasProperty("update_api_url"))
        {
            const auto customUrl = obj->getProperty("update_api_url").toString().trim();
            if (customUrl.startsWithIgnoreCase("https://"))
                apiUrl_ = customUrl;
        }
    }

    std::lock_guard<std::mutex> lock(mutex_);
    snapshot_.autoCheckEnabled = autoCheckEnabled_.load(std::memory_order_acquire);
}

void AutoUpdater::saveSettings() const
{
    const auto file = getSettingsFile();
    file.getParentDirectory().createDirectory();

    auto* obj = new juce::DynamicObject();
    obj->setProperty("auto_check_updates", autoCheckEnabled_.load(std::memory_order_acquire));
    obj->setProperty("update_api_url", apiUrl_);

    const juce::var root(obj);
    file.replaceWithText(juce::JSON::toString(root, true));
}

void AutoUpdater::setAutoCheckEnabled(bool enabled)
{
    autoCheckEnabled_.store(enabled, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_.autoCheckEnabled = enabled;
    }
    saveSettings();
    notifyListeners();
}

juce::String AutoUpdater::getReleasePageUrl() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (snapshot_.release.releasePageUrl.isNotEmpty())
        return snapshot_.release.releasePageUrl;
    return repoWebUrl_;
}

UpdateSnapshot AutoUpdater::getSnapshot() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_;
}

int AutoUpdater::addListener(std::function<void()> cb)
{
    std::lock_guard<std::mutex> lock(mutex_);
    const int id = nextListenerId_++;
    listeners_.push_back({ id, std::move(cb) });
    return id;
}

void AutoUpdater::removeListener(int listenerId)
{
    std::lock_guard<std::mutex> lock(mutex_);
    listeners_.erase(
        std::remove_if(listeners_.begin(), listeners_.end(),
                       [listenerId](const ListenerEntry& e) { return e.id == listenerId; }),
        listeners_.end());
}

void AutoUpdater::notifyListeners()
{
    std::vector<ListenerEntry> copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        copy = listeners_;
    }
    for (const auto& entry : copy)
    {
        if (entry.cb)
            entry.cb();
    }
}

void AutoUpdater::setState(UpdateState newState, const juce::String& err)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_.state = newState;
        snapshot_.errorMessage = err;
        snapshot_.autoCheckEnabled = autoCheckEnabled_.load(std::memory_order_acquire);
    }
    notifyListeners();
}

int AutoUpdater::compareVersions(const juce::String& currentVer, const juce::String& remoteTag)
{
    const auto a = parseSemVer(currentVer);
    const auto b = parseSemVer(remoteTag);
    for (std::size_t i = 0; i < 3; ++i)
    {
        if (b[i] > a[i]) return 1;
        if (b[i] < a[i]) return -1;
    }
    return 0;
}

ReleaseInfo AutoUpdater::parseGitHubReleaseJson(const juce::String& jsonText, bool preferX86)
{
    ReleaseInfo info;
    const auto parsed = juce::JSON::parse(jsonText);
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return info;

    if (static_cast<bool>(root->getProperty("draft")) || static_cast<bool>(root->getProperty("prerelease")))
        return info;

    auto tag = root->getProperty("tag_name").toString().trim();
    if (tag.startsWithIgnoreCase("v"))
        tag = tag.substring(1);

    info.version = tag;
    info.releasePageUrl = root->getProperty("html_url").toString().trim();
    info.releaseNotes = root->getProperty("body").toString().trim();

    if (const auto* assetsArr = root->getProperty("assets").getArray())
    {
        const juce::String archToken = preferX86 ? "x86" : "x64";
        juce::String fallbackUrl;
        juce::String fallbackName;
        juce::String fallbackSha;

        for (const auto& item : *assetsArr)
        {
            auto* asset = item.getDynamicObject();
            if (asset == nullptr)
                continue;

            const auto name = asset->getProperty("name").toString().trim();
            const auto url  = asset->getProperty("browser_download_url").toString().trim();
            if (!name.endsWithIgnoreCase(".exe") || url.isEmpty())
                continue;

            juce::String sha;
            const auto digest = asset->getProperty("digest").toString().trim();
            if (digest.startsWithIgnoreCase("sha256:"))
                sha = digest.substring(7).trim().toLowerCase();

            if (name.containsIgnoreCase(archToken))
            {
                info.assetName = name;
                info.downloadUrl = url;
                info.expectedSha256 = sha;
                break;
            }

            if (fallbackUrl.isEmpty())
            {
                fallbackName = name;
                fallbackUrl = url;
                fallbackSha = sha;
            }
        }

        if (info.downloadUrl.isEmpty() && fallbackUrl.isNotEmpty())
        {
            info.assetName = fallbackName;
            info.downloadUrl = fallbackUrl;
            info.expectedSha256 = fallbackSha;
        }
    }

    info.isValid = info.version.isNotEmpty() && (info.downloadUrl.isNotEmpty() || info.releasePageUrl.isNotEmpty());
    return info;
}

void AutoUpdater::checkForUpdatesAsync(bool force)
{
    if (!force && !autoCheckEnabled_.load(std::memory_order_acquire))
        return;

    if (!force && checkedThisSession_.load(std::memory_order_acquire))
        return;

    bool expected = false;
    if (!workerBusy_.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
        return;

    checkedThisSession_.store(true, std::memory_order_release);
    joinWorker();

    setState(UpdateState::Checking);
    const juce::String url = apiUrl_;

    workerThread_ = std::thread([this, url]()
    {
        juce::String body;
        juce::String err;
        if (!httpGetToString(url, body, err))
        {
            workerBusy_.store(false, std::memory_order_release);
            // GitHub returns HTTP 404 when no release has been published yet -> treat as up-to-date
            if (err == "HTTP 404")
                setState(UpdateState::UpToDate);
            else
                setState(UpdateState::Error, err);
            return;
        }

        const auto parsed = parseGitHubReleaseJson(body, core::kIsX86);
        if (!parsed.isValid)
        {
            workerBusy_.store(false, std::memory_order_release);
            setState(UpdateState::UpToDate);
            return;
        }

        const int cmp = compareVersions(YOWELL_VERSION_STR, parsed.version);
        {
            std::lock_guard<std::mutex> lock(mutex_);
            snapshot_.release = parsed;
            snapshot_.downloadProgress = 0.0f;
            snapshot_.state = (cmp > 0) ? UpdateState::Available : UpdateState::UpToDate;
            snapshot_.errorMessage = {};
        }
        workerBusy_.store(false, std::memory_order_release);
        notifyListeners();
    });
}

void AutoUpdater::downloadAndInstallAsync(bool isStandaloneApp)
{
    ReleaseInfo rel;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        rel = snapshot_.release;
    }

    if (rel.downloadUrl.isEmpty())
    {
        if (rel.releasePageUrl.isNotEmpty())
            juce::URL(rel.releasePageUrl).launchInDefaultBrowser();
        return;
    }

    bool expected = false;
    if (!workerBusy_.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
        return;

    joinWorker();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot_.downloadProgress = 0.0f;
        snapshot_.state = UpdateState::Downloading;
        snapshot_.errorMessage = {};
    }
    notifyListeners();

    workerThread_ = std::thread([this, rel, isStandaloneApp]()
    {
        const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                 .getChildFile("YoWellUpdate");
        tempDir.createDirectory();

        const juce::String fileName = rel.assetName.isNotEmpty()
            ? rel.assetName
            : ("YoWell_Setup_" + rel.version + ".exe");
        const auto destFile = tempDir.getChildFile(fileName);

        juce::String err;
        const bool ok = httpDownloadToFile(
            rel.downloadUrl,
            destFile,
            [this](float progress)
            {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    snapshot_.downloadProgress = progress;
                }
                notifyListeners();
            },
            err);

        if (cancelRequested_.load(std::memory_order_acquire))
        {
            destFile.deleteFile();
            workerBusy_.store(false, std::memory_order_release);
            return;
        }

        if (!ok || !destFile.existsAsFile() || destFile.getSize() < 262144)
        {
            destFile.deleteFile();
            workerBusy_.store(false, std::memory_order_release);
            setState(UpdateState::Error, err.isNotEmpty() ? err : "Download failed");
            return;
        }

        // Verify MZ PE header
        {
            juce::FileInputStream fis(destFile);
            char magic[2]{};
            if (!fis.openedOk() || fis.read(magic, 2) != 2 || magic[0] != 'M' || magic[1] != 'Z')
            {
                destFile.deleteFile();
                workerBusy_.store(false, std::memory_order_release);
                setState(UpdateState::Error, "Invalid installer executable");
                return;
            }
        }

        // Verify SHA-256 if GitHub Release digest is provided
        if (rel.expectedSha256.isNotEmpty())
        {
            const auto actual = computeFileSha256Hex(destFile);
            if (!actual.equalsIgnoreCase(rel.expectedSha256))
            {
                destFile.deleteFile();
                workerBusy_.store(false, std::memory_order_release);
                setState(UpdateState::Error, "SHA-256 verification failed");
                return;
            }
        }

        workerBusy_.store(false, std::memory_order_release);
        setState(UpdateState::ReadyToInstall);

#ifdef _WIN32
        const std::wstring exePath = destFile.getFullPathName().toWideCharPointer();
        const std::wstring params = isStandaloneApp
            ? L"/SILENT /SP- /CLOSEAPPLICATIONS /RESTARTAPPLICATIONS"
            : L"/CLOSEAPPLICATIONS";

        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.lpVerb = L"open";
        sei.lpFile = exePath.c_str();
        sei.lpParameters = params.c_str();
        sei.nShow = SW_SHOWNORMAL;

        if (ShellExecuteExW(&sei) && isStandaloneApp)
        {
            juce::MessageManager::callAsync([]()
            {
                if (auto* app = juce::JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
        }
#else
        juce::ignoreUnused(isStandaloneApp);
#endif
    });
}

juce::String AutoUpdater::computeFileSha256Hex(const juce::File& file)
{
#ifdef _WIN32
    if (!file.existsAsFile())
        return {};

    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    DWORD hashObjSize = 0;
    DWORD dataSize = 0;
    DWORD hashLen = 0;

    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
        return {};

    if (BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&hashObjSize), sizeof(DWORD), &dataSize, 0) != 0 ||
        BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLen), sizeof(DWORD), &dataSize, 0) != 0)
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return {};
    }

    std::vector<UCHAR> hashObj(hashObjSize);
    std::vector<UCHAR> hashBytes(hashLen);
    if (BCryptCreateHash(hAlg, &hHash, hashObj.data(), hashObjSize, nullptr, 0, 0) != 0)
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return {};
    }

    juce::FileInputStream fis(file);
    if (!fis.openedOk())
    {
        BCryptDestroyHash(hHash);
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return {};
    }

    std::array<char, 65536> buf{};
    while (true)
    {
        const int n = fis.read(buf.data(), static_cast<int>(buf.size()));
        if (n <= 0)
            break;
        BCryptHashData(hHash, reinterpret_cast<PUCHAR>(buf.data()), static_cast<ULONG>(n), 0);
    }

    const NTSTATUS finStatus = BCryptFinishHash(hHash, hashBytes.data(), hashLen, 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    if (finStatus != 0)
        return {};

    juce::String hex;
    hex.preallocateBytes(static_cast<std::size_t>(hashLen) * 2 + 1);
    for (UCHAR b : hashBytes)
        hex += juce::String::toHexString(static_cast<int>(b)).paddedLeft('0', 2);
    return hex.toLowerCase();
#else
    juce::ignoreUnused(file);
    return {};
#endif
}

#ifdef _WIN32
namespace
{

struct WinHttpGuard
{
    HINTERNET handle = nullptr;
    ~WinHttpGuard() { if (handle != nullptr) WinHttpCloseHandle(handle); }
};

bool openWinHttpRequest(const juce::String& urlStr,
                        WinHttpGuard& session,
                        WinHttpGuard& connect,
                        WinHttpGuard& request,
                        juce::String& outErr)
{
    const std::wstring wUrl = urlStr.toWideCharPointer();
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    uc.dwSchemeLength = static_cast<DWORD>(-1);
    uc.dwHostNameLength = static_cast<DWORD>(-1);
    uc.dwUrlPathLength = static_cast<DWORD>(-1);
    uc.dwExtraInfoLength = static_cast<DWORD>(-1);

    if (!WinHttpCrackUrl(wUrl.c_str(), 0, 0, &uc))
    {
        outErr = "Invalid URL";
        return false;
    }

    const std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
    std::wstring path(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.dwExtraInfoLength > 0)
        path.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    if (path.empty())
        path = L"/";

    session.handle = WinHttpOpen(L"YoWellVocalStudio/1.0",
                                 WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                 WINHTTP_NO_PROXY_NAME,
                                 WINHTTP_NO_PROXY_BYPASS,
                                 0);
    if (session.handle == nullptr)
    {
        outErr = "WinHttpOpen failed";
        return false;
    }

    WinHttpSetTimeouts(session.handle, 5000, 8000, 10000, 30000);

    connect.handle = WinHttpConnect(session.handle, host.c_str(), uc.nPort, 0);
    if (connect.handle == nullptr)
    {
        outErr = "Connection failed";
        return false;
    }

    const DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    request.handle = WinHttpOpenRequest(connect.handle,
                                        L"GET",
                                        path.c_str(),
                                        nullptr,
                                        WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES,
                                        flags);
    if (request.handle == nullptr)
    {
        outErr = "WinHttpOpenRequest failed";
        return false;
    }

    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(request.handle, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    const wchar_t* headers = L"Accept: application/vnd.github+json\r\nUser-Agent: YoWellVocalStudio/1.0\r\n";
    if (!WinHttpSendRequest(request.handle, headers, static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.handle, nullptr))
    {
        outErr = "Network request failed";
        return false;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(request.handle,
                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX,
                        &statusCode,
                        &statusSize,
                        WINHTTP_NO_HEADER_INDEX);
    if (statusCode < 200 || statusCode >= 300)
    {
        outErr = "HTTP " + juce::String(static_cast<int>(statusCode));
        return false;
    }
    return true;
}

} // namespace
#endif

bool AutoUpdater::httpGetToString(const juce::String& url, juce::String& outBody, juce::String& outErr)
{
#ifdef _WIN32
    WinHttpGuard session, connect, request;
    if (!openWinHttpRequest(url, session, connect, request, outErr))
        return false;

    juce::MemoryBlock mem;
    std::array<char, 8192> buf{};
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(request.handle, &avail) && avail > 0)
    {
        DWORD toRead = (std::min)(avail, static_cast<DWORD>(buf.size()));
        DWORD readBytes = 0;
        if (!WinHttpReadData(request.handle, buf.data(), toRead, &readBytes) || readBytes == 0)
            break;
        mem.append(buf.data(), readBytes);
        if (mem.getSize() > 2 * 1024 * 1024)
            break;
    }
    outBody = mem.toString();
    return outBody.isNotEmpty();
#else
    juce::ignoreUnused(url, outBody);
    outErr = "Unsupported platform";
    return false;
#endif
}

bool AutoUpdater::httpDownloadToFile(const juce::String& url,
                                     const juce::File& destFile,
                                     const std::function<void(float)>& onProgress,
                                     juce::String& outErr)
{
#ifdef _WIN32
    WinHttpGuard session, connect, request;
    if (!openWinHttpRequest(url, session, connect, request, outErr))
        return false;

    ULONGLONG totalBytes = 0;
    wchar_t lenBuf[32]{};
    DWORD lenBufSize = sizeof(lenBuf);
    if (WinHttpQueryHeaders(request.handle,
                            WINHTTP_QUERY_CONTENT_LENGTH,
                            WINHTTP_HEADER_NAME_BY_INDEX,
                            lenBuf,
                            &lenBufSize,
                            WINHTTP_NO_HEADER_INDEX))
    {
        totalBytes = _wcstoui64(lenBuf, nullptr, 10);
    }

    destFile.deleteFile();
    juce::FileOutputStream fos(destFile);
    if (!fos.openedOk())
    {
        outErr = "Cannot write temporary installer";
        return false;
    }

    std::array<char, 32768> buf{};
    ULONGLONG downloaded = 0;
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(request.handle, &avail) && avail > 0)
    {
        DWORD toRead = (std::min)(avail, static_cast<DWORD>(buf.size()));
        DWORD readBytes = 0;
        if (!WinHttpReadData(request.handle, buf.data(), toRead, &readBytes) || readBytes == 0)
            break;
        fos.write(buf.data(), readBytes);
        downloaded += readBytes;
        if (onProgress && totalBytes > 0)
            onProgress(static_cast<float>(static_cast<double>(downloaded) / static_cast<double>(totalBytes)));
    }
    fos.flush();
    return downloaded > 0;
#else
    juce::ignoreUnused(url, destFile, onProgress);
    outErr = "Unsupported platform";
    return false;
#endif
}

} // namespace yowell::core
