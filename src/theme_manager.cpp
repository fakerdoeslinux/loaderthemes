#include "theme_manager.hpp"
#include "bootlog.hpp"
#include <whb/sdcard.h>
#include <unordered_set>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <cstdio>
#ifdef __WIIU__
#include <coreinit/filesystem.h>
#include <coreinit/filesystem_fsa.h>
#endif

void ThemeManager::logDiag(const std::string& msg) const {
    bootLogLine("THEME", msg.c_str());
}

static std::string toFsaPath(const std::string& path) {
    std::string p = path;
    size_t colon = p.find(':');
    if (colon != std::string::npos) p = p.substr(colon + 1);
    if (p.empty() || p[0] != '/') p = "/vol/external01/" + p;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    return p;
}

static bool fileExists(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static bool dirExists(const std::string& p) {
    // Stat only: the old opendir() fallback re-opened directories on every
    // failed stat, which is needlessly slow on the .wuhb romfs mount.
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

static std::string toLower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n\"");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n\"");
    return s.substr(a, b - a + 1);
}

static bool isSafeFileName(const std::string& name) {
    if (name.empty() || name == "." || name == "..") return false;
    if (name.find('/') != std::string::npos) return false;
    if (name.find('\\') != std::string::npos) return false;
    if (name.find(':') != std::string::npos) return false;
    return true;
}

bool ThemeManager::init() {
    logDiag("init: WHBMountSdCard begin");
    if (WHBMountSdCard()) {
        const char* mp = WHBGetSdCardMountPath();
        if (mp && mp[0]) {
            m_fsaRoot = toFsaPath(mp);
            m_sdRoot = "fs:" + m_fsaRoot;
            m_sdMounted = true;
            m_whbMounted = true;
        }
    }
    if (!m_sdMounted) {
        // Fallback paths — prefer WUT's explicit fs: devoptab on Aroma.
        if (dirExists("fs:/vol/external01")) {
            m_sdRoot = "fs:/vol/external01";
            m_fsaRoot = "/vol/external01";
            m_sdMounted = true;
        } else if (dirExists("sd:/")) {
            m_sdRoot = "sd:";
            m_fsaRoot = "/vol/external01";
            m_sdMounted = true;
        } else if (dirExists("/run/media/fakerhog/WiiSD")) {
            m_sdRoot = "/run/media/fakerhog/WiiSD";
            m_fsaRoot = "/vol/external01";
            m_sdMounted = true;
        }
    }

    // Locate .wuhb content directory
    if (dirExists("fs:/vol/content/themes")) {
        m_contentRoot = "fs:/vol/content";
    } else if (dirExists("/vol/content/themes")) {
        m_contentRoot = "/vol/content";
    } else if (dirExists("romfs:/themes")) {
        m_contentRoot = "romfs:";
    } else {
        m_contentRoot = "fs:/vol/content";
    }

    if (m_sdMounted) {
        m_themeDir = m_sdRoot + "/apps/usbloader_gx/theme";
        m_cfgPath  = m_sdRoot + "/apps/usbloader_gx/GXGlobal.cfg";
    }

    logDiag("init sdRoot=" + m_sdRoot + " fsaRoot=" + m_fsaRoot +
            " contentRoot=" + m_contentRoot + " themeDir=" + m_themeDir);
    logDiag("init: readActiveTheme begin");
    readActiveTheme();
    logDiag("init: readActiveTheme done active=" + m_activeThemFile);
    logDiag("init: scanInstalled begin");
    scanInstalled();
    logDiag("init: scanInstalled done count=" + std::to_string(m_installed.size()));
    // The catalog was previously only loaded on manual refresh, leaving the
    // Store tab empty at boot. Loading the manifest is one small file.
    logDiag("init: loadCatalog begin");
    loadCatalog();
    logDiag("init: loadCatalog done count=" + std::to_string(m_catalog.size()));
    syncStatusFlags();
    logDiag("init: done");
    return true;
}

void ThemeManager::shutdown() {
    logDiag("shutdown begin");
    if (m_whbMounted) {
        logDiag("WHBUnmountSdCard begin");
        WHBUnmountSdCard();
        m_whbMounted = false;
        logDiag("WHBUnmountSdCard done");
    }
    m_sdMounted = false;
    logDiag("shutdown done");
}

void ThemeManager::refreshAll() {
    readActiveTheme();
    loadCatalog();
    scanInstalled();
    syncStatusFlags();
}

void ThemeManager::readActiveTheme() {
    m_activeThemFile.clear();
    if (!m_sdMounted || !fileExists(m_cfgPath)) return;

    // Plain C stdio instead of std::ifstream: iostream setup on the Wii U
    // fatfs devoptab paths was a prime suspect for the startup stall.
    FILE* f = fopen(m_cfgPath.c_str(), "r");
    if (!f) return;
    char buf[1024];
    while (fgets(buf, sizeof(buf), f)) {
        std::string line(buf);
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;
        std::string key = trim(line.substr(0, pos));
        if (key == "theme") {
            std::string val = trim(line.substr(pos + 1));
            auto slash = val.find_last_of("/\\");
            m_activeThemFile = (slash != std::string::npos) ? val.substr(slash + 1) : val;
            break;
        }
    }
    fclose(f);
}

void ThemeManager::loadCatalog() {
    m_catalog.clear();
    std::string manifest = m_contentRoot + "/themes/manifest.tsv";
    FILE* mf = fopen(manifest.c_str(), "r");
    if (!mf) return;

    char buf[2048];
    while (fgets(buf, sizeof(buf), mf)) {
        std::string line(buf);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '\t')) {
            cols.push_back(item);
        }
        if (cols.size() < 5) continue;
        ThemeEntry t;
        t.title       = cols[0];
        t.author      = cols[1];
        t.version     = cols[2];
        t.themFile    = cols[3];
        t.imageFolder = cols[4];
        if (cols.size() >= 6 && !cols[5].empty()) {
            if (cols[5].rfind("previews/", 0) == 0) {
                t.previewPath = m_contentRoot + "/" + cols[5];
            } else {
                t.previewPath = m_contentRoot + "/themes/" + cols[5];
            }
        }
        t.source = (cols.size() >= 7 && !cols[6].empty()) ? cols[6] : "Avery's Drive";
        m_catalog.push_back(t);
    }
    fclose(mf);
}

bool ThemeManager::parseThemHeader(const std::string& path, ThemeEntry& out) {
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return false;
    char buf[1024];
    int linesRead = 0;
    while (linesRead < 40 && fgets(buf, sizeof(buf), f)) {
        std::string line(buf);
        linesRead++;
        auto extract = [&](const char* prefix, std::string& dst) {
            auto p = line.find(prefix);
            if (p != std::string::npos) {
                std::string rest = line.substr(p + std::string(prefix).size());
                auto nl = rest.find("\\n");
                if (nl != std::string::npos) rest = rest.substr(0, nl);
                auto q = rest.find('"');
                if (q != std::string::npos) rest = rest.substr(0, q);
                dst = trim(rest);
            }
        };
        extract("Theme-Title:", out.title);
        extract("Image-Folder:", out.imageFolder);
        if (out.author.empty()) extract("Last-Themer:", out.author);
        if (out.author.empty()) extract("Theme-Team:", out.author);
        extract("Theme-Version:", out.version);
    }
    fclose(f);
    return true;
}

void ThemeManager::scanInstalled() {
    m_installed.clear();
    if (!m_sdMounted || !dirExists(m_themeDir)) return;

    DIR* d = opendir(m_themeDir.c_str());
    if (!d) return;

    // List the bundled previews directory ONCE. The old code stat()ed the
    // .wuhb romfs mount per theme (and per install-status check), which is
    // the slow path that made startup feel hung on real hardware.
    std::unordered_set<std::string> fastPreviews;
    {
        std::string prevDir = m_contentRoot + "/previews";
        DIR* pd = opendir(prevDir.c_str());
        if (pd) {
            struct dirent* pe;
            while ((pe = readdir(pd)) != nullptr) {
                std::string pn = pe->d_name;
                auto dot = pn.find_last_of('.');
                if (dot != std::string::npos) fastPreviews.insert(pn.substr(0, dot));
            }
            closedir(pd);
        }
        logDiag("scanInstalled: previews dir listed count=" + std::to_string(fastPreviews.size()));
    }

    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        std::string name = ent->d_name;
        if (name.size() < 6) continue;
        if (toLower(name.substr(name.size() - 5)) != ".them") continue;

        ThemeEntry t;
        t.themFile = name;
        t.title = name.substr(0, name.size() - 5);
        t.author = "Local SD Theme";
        t.version = "1.0";
        parseThemHeader(m_themeDir + "/" + name, t);
        if (t.imageFolder.empty()) {
            t.imageFolder = name.substr(0, name.size() - 5);
        }
        std::string folderPath = m_themeDir + "/" + t.imageFolder;
        // Prefer fast 480x270 JPEG preview from content if available (59.9 FPS)
        std::string stem = name.substr(0, name.size() - 5);
        std::string safeStem = stem;
        for (char& ch : safeStem) {
            if (!std::isalnum((unsigned char)ch) && ch != '.' && ch != '_' && ch != '-') ch = '_';
        }
        std::string fastPrev = m_contentRoot + "/previews/" + safeStem + ".jpg";
        if (fastPreviews.count(safeStem)) {
            t.previewPath = fastPrev;
        } else if (dirExists(folderPath)) {
            const char* cands[] = {
                "wbackground.png", "background.png", "bg.png",
                "theme_preview.png", "theme_preview_480p.png",
                "wsettings_background.png", "settings_background.png", "bg_browser.png"
            };
            for (const char* cand : cands) {
                if (fileExists(folderPath + "/" + cand)) {
                    t.previewPath = folderPath + "/" + cand;
                    break;
                }
            }
        }
        t.isInstalled = true;
        m_installed.push_back(t);
        logDiag("scanInstalled: parsed " + name);
    }
    closedir(d);

    std::sort(m_installed.begin(), m_installed.end(), [](const ThemeEntry& a, const ThemeEntry& b) {
        return toLower(a.title) < toLower(b.title);
    });
}

void ThemeManager::syncStatusFlags() {
    // Match against the already-scanned installed list instead of stat()ing
    // the SD card once per catalog entry.
    std::unordered_set<std::string> installedLow;
    for (auto& ins : m_installed) installedLow.insert(toLower(ins.themFile));
    for (auto& c : m_catalog) {
        c.isInstalled = installedLow.count(toLower(c.themFile)) > 0;
        c.isActive = (!m_activeThemFile.empty() && toLower(c.themFile) == toLower(m_activeThemFile));
    }
    for (auto& ins : m_installed) {
        ins.isInstalled = true;
        ins.isActive = (!m_activeThemFile.empty() && toLower(ins.themFile) == toLower(m_activeThemFile));
    }
}

#ifdef __WIIU__
static bool fsaDirExists(FSAClientHandle client, const std::string& path) {
    FSAStat st;
    if (FSAGetStat(client, path.c_str(), &st) == FS_ERROR_OK &&
        ((st.flags & FS_STAT_DIRECTORY) || (st.flags == 0 && st.size == 0))) {
        // Mount roots like /vol/external01 report no flags and size 0.
        return true;
    }
    FSADirectoryHandle dh = 0;
    if (FSAOpenDir(client, path.c_str(), &dh) == FS_ERROR_OK) {
        FSACloseDir(client, dh);
        return true;
    }
    return false;
}
#endif

bool ThemeManager::ensureDirRecursive(const std::string& path, std::string* detail) const {
    if (path.empty()) {
        if (detail) *detail = "empty path";
        return false;
    }
    if (dirExists(path)) return true;

#ifdef __WIIU__
    // Cafe OS FSA owns the SD mount. Walking from "/" with mkdir() tries to
    // create the virtual "/vol" node, which FSA rejects and aborts the whole
    // recursive create before reaching the theme image folder.
    static FSAClientHandle client = 0;
    if (client <= 0) {
        FSAInit();
        client = FSAAddClient(nullptr);
    }
    if (client <= 0) {
        if (detail) *detail = "FSAAddClient failed";
        return false;
    }

    const std::string target = toFsaPath(path);
    const std::string root = m_fsaRoot.empty() ? std::string("/vol/external01") : m_fsaRoot;
    if (target.size() <= root.size() ||
        target.compare(0, root.size(), root) != 0 ||
        target[root.size()] != '/') {
        if (detail) *detail = "path outside SD mount root: " + target;
        return false;
    }
    if (!fsaDirExists(client, root)) {
        if (detail) *detail = "SD mount missing: " + root;
        return false;
    }

    for (size_t i = root.size() + 1; i <= target.size(); ++i) {
        if (i != target.size() && target[i] != '/') continue;
        const std::string part = target.substr(0, i);
        if (fsaDirExists(client, part)) continue;

        FSError status = FSAMakeDir(client, part.c_str(), (FSMode)0x777);
        if (status < 0 && status != FS_ERROR_ALREADY_EXISTS) {
            if (detail) *detail = std::string("FSAMakeDir ") + part + ": " + FSAGetStatusStr(status);
            return false;
        }
        if (!fsaDirExists(client, part)) {
            if (detail) *detail = std::string("directory missing after FSAMakeDir: ") + part;
            return false;
        }
    }
    return true;
#else
    std::string cur;
    cur.reserve(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        cur += path[i];
        const bool isSlash = (path[i] == '/');
        const bool isLast = (i + 1 == path.size());
        if (!isSlash && !isLast) continue;
        if (cur.empty()) continue;

        if (cur == "sd:/" || cur == "fs:/" || cur == "fs:/vol/" || cur == "/") continue;
        if (cur.back() == '/' && (cur == "sd:/" || cur == "fs:/vol/external01/")) continue;

        std::string part = cur;
        if (part.size() > 1 && part.back() == '/') part.pop_back();
        if (part.empty() || part == "sd:" || part == "fs:" ||
            part == "fs:/vol" || part == "fs:/vol/external01") continue;

        if (!dirExists(part)) {
            errno = 0;
            if (mkdir(part.c_str(), 0777) != 0 && errno != EEXIST && !dirExists(part)) {
                if (detail) *detail = std::string("mkdir ") + part + ": " + strerror(errno);
                return false;
            }
        }
    }
    return dirExists(path);
#endif
}

bool ThemeManager::copyFile(const std::string& src, const std::string& dst) {
    FILE* in = fopen(src.c_str(), "rb");
    if (!in) return false;

    FILE* out = fopen(dst.c_str(), "wb");
    if (!out) {
        fclose(in);
        return false;
    }

    char buf[65536];
    bool ok = true;
    while (true) {
        size_t n = fread(buf, 1, sizeof(buf), in);
        if (n > 0) {
            if (fwrite(buf, 1, n, out) != n) {
                ok = false;
                break;
            }
        }
        if (n < sizeof(buf)) {
            if (ferror(in)) ok = false;
            break;
        }
    }

    if (ferror(in)) ok = false;
    if (fclose(out) != 0) ok = false;
    fclose(in);

    if (!ok) {
        std::remove(dst.c_str());
        return false;
    }
    return true;
}

int ThemeManager::countFilesInDir(const std::string& dir) {
    DIR* d = opendir(dir.c_str());
    if (!d) return 0;
    int count = 0;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        std::string n = ent->d_name;
        if (n == "." || n == "..") continue;
        std::string full = dir + "/" + n;
        if (fileExists(full)) count++;
    }
    closedir(d);
    return count;
}

bool ThemeManager::installTheme(const ThemeEntry& theme, bool activateAfter,
                                const std::function<void(int, int, const std::string&)>& progressCb,
                                std::string& outError) {
    if (!m_sdMounted) {
        outError = "SD card is not mounted.";
        return false;
    }
    if (!isSafeFileName(theme.themFile) || !isSafeFileName(theme.imageFolder)) {
        outError = "Theme entry has an unsafe file/folder name.";
        return false;
    }

    std::string dirDetail;
    if (!ensureDirRecursive(m_themeDir, &dirDetail)) {
        outError = "Failed to create theme directory (" + dirDetail + ").";
        logDiag("install " + theme.themFile + ": " + outError);
        return false;
    }

    const std::string srcThem = m_contentRoot + "/themes/" + theme.themFile;
    const std::string dstThem = m_themeDir + "/" + theme.themFile;
    const std::string srcDir  = m_contentRoot + "/themes/" + theme.imageFolder;
    const std::string dstDir  = m_themeDir + "/" + theme.imageFolder;

    if (!fileExists(srcThem)) {
        outError = "Bundled theme file is missing: " + theme.themFile;
        return false;
    }

    const bool hasImageDir = dirExists(srcDir);
    if (hasImageDir) {
        // Create the image folder before copying anything so a failure cannot
        // leave an orphan .them file on the SD card.
        dirDetail.clear();
        if (!ensureDirRecursive(dstDir, &dirDetail)) {
            outError = "Failed to create theme image folder (" + dirDetail + "): " + theme.imageFolder;
            logDiag("install " + theme.themFile + ": " + outError);
            return false;
        }
    }

    int total = 1 + countFilesInDir(srcDir);
    int done = 0;

    if (progressCb) progressCb(done, total, "Copying " + theme.themFile + "...");
    if (!copyFile(srcThem, dstThem)) {
        outError = "Failed to copy " + theme.themFile;
        logDiag("install " + theme.themFile + ": " + outError);
        return false;
    }
    done++;
    if (progressCb) progressCb(done, total, "Copied " + theme.themFile);

    if (hasImageDir) {
        DIR* d = opendir(srcDir.c_str());
        if (!d) {
            outError = "Failed to open bundled theme folder: " + theme.imageFolder;
            return false;
        }
        struct dirent* ent;
        while ((ent = readdir(d)) != nullptr) {
            std::string n = ent->d_name;
            if (n == "." || n == "..") continue;
            if (!isSafeFileName(n)) continue;
            std::string s = srcDir + "/" + n;
            std::string dt = dstDir + "/" + n;
            if (!fileExists(s)) continue; // skip subdirs/symlinks
            if (!copyFile(s, dt)) {
                closedir(d);
                outError = "Failed to copy " + n;
                return false;
            }
            done++;
            if (progressCb && (done % 4 == 0 || done == total)) {
                progressCb(done, total, "Installing " + theme.title + " (" + std::to_string(done) + "/" + std::to_string(total) + ")");
            }
        }
        closedir(d);
    }

    if (activateAfter) {
        if (!activateTheme(theme.themFile, outError)) {
            return false;
        }
    } else {
        readActiveTheme();
        scanInstalled();
        syncStatusFlags();
    }
    return true;
}

bool ThemeManager::activateTheme(const std::string& themFile, std::string& outError) {
    if (!m_sdMounted) {
        outError = "SD card is not mounted.";
        return false;
    }
    if (!isSafeFileName(themFile)) {
        outError = "Invalid theme file name.";
        return false;
    }

    const std::string cfgDir = m_sdRoot + "/apps/usbloader_gx";
    std::string dirDetail;
    if (!ensureDirRecursive(cfgDir, &dirDetail)) {
        outError = "Failed to create USB Loader GX config folder (" + dirDetail + ").";
        logDiag("activate " + themFile + ": " + outError);
        return false;
    }

    std::vector<std::string> lines;
    bool foundTheme = false;
    bool foundThemePath = false;

    if (fileExists(m_cfgPath)) {
        std::ifstream in(m_cfgPath);
        if (!in.is_open()) {
            outError = "Could not read existing GXGlobal.cfg";
            return false;
        }
        std::string line;
        while (std::getline(in, line)) {
            // Strip trailing \r if any
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto pos = line.find('=');
            if (pos != std::string::npos) {
                std::string key = trim(line.substr(0, pos));
                if (key == "theme") {
                    lines.push_back("theme = sd:/apps/usbloader_gx/theme/" + themFile);
                    foundTheme = true;
                    continue;
                } else if (key == "theme_path") {
                    lines.push_back("theme_path = sd:/apps/usbloader_gx/theme/");
                    foundThemePath = true;
                    continue;
                }
            }
            lines.push_back(line);
        }
    }

    if (!foundThemePath) {
        lines.push_back("theme_path = sd:/apps/usbloader_gx/theme/");
    }
    if (!foundTheme) {
        lines.push_back("theme = sd:/apps/usbloader_gx/theme/" + themFile);
    }

    // Write atomically to avoid truncating/corrupting GXGlobal.cfg on failure.
    const std::string tmpPath = m_cfgPath + ".tmp";
    {
        std::ofstream out(tmpPath, std::ios::trunc | std::ios::binary);
        if (!out.is_open()) {
            outError = "Could not write GXGlobal.cfg";
            return false;
        }
        for (const auto& l : lines) {
            out << l << "\n";
            if (!out.good()) {
                out.close();
                std::remove(tmpPath.c_str());
                outError = "Failed while writing GXGlobal.cfg";
                return false;
            }
        }
        out.flush();
        if (!out.good()) {
            out.close();
            std::remove(tmpPath.c_str());
            outError = "Failed to flush GXGlobal.cfg";
            return false;
        }
        out.close();
    }

    if (std::rename(tmpPath.c_str(), m_cfgPath.c_str()) != 0) {
        // Some SD filesystems refuse rename over an existing file; retry after remove.
        std::remove(m_cfgPath.c_str());
        if (std::rename(tmpPath.c_str(), m_cfgPath.c_str()) != 0) {
            std::remove(tmpPath.c_str());
            outError = "Failed to replace GXGlobal.cfg";
            return false;
        }
    }

    readActiveTheme();
    scanInstalled();
    syncStatusFlags();
    return true;
}
