#include "theme_manager.hpp"
#include <whb/sdcard.h>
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

static bool fileExists(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static bool dirExists(const std::string& p) {
    struct stat st;
    if (stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
        return true;
    }
    DIR* d = opendir(p.c_str());
    if (d) {
        closedir(d);
        return true;
    }
    return false;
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
    if (WHBMountSdCard()) {
        const char* mp = WHBGetSdCardMountPath();
        if (mp && mp[0]) {
            m_sdRoot = mp;
            while (m_sdRoot.size() > 1 && m_sdRoot.back() == '/') m_sdRoot.pop_back();
            m_sdMounted = true;
            m_whbMounted = true;
        }
    }
    if (!m_sdMounted) {
        // Fallback paths
        if (dirExists("sd:/")) {
            m_sdRoot = "sd:";
            m_sdMounted = true;
        } else if (dirExists("fs:/vol/external01")) {
            m_sdRoot = "fs:/vol/external01";
            m_sdMounted = true;
        } else if (dirExists("/run/media/fakerhog/WiiSD")) {
            m_sdRoot = "/run/media/fakerhog/WiiSD";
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

    refreshAll();
    return true;
}

void ThemeManager::shutdown() {
    if (m_whbMounted) {
        WHBUnmountSdCard();
        m_whbMounted = false;
    }
    m_sdMounted = false;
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

    std::ifstream in(m_cfgPath);
    std::string line;
    while (std::getline(in, line)) {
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
}

void ThemeManager::loadCatalog() {
    m_catalog.clear();
    std::string manifest = m_contentRoot + "/themes/manifest.tsv";
    std::ifstream in(manifest);
    if (!in.is_open()) return;

    std::string line;
    while (std::getline(in, line)) {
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
            t.previewPath = m_contentRoot + "/themes/" + cols[5];
        }
        t.source = (cols.size() >= 7 && !cols[6].empty()) ? cols[6] : "Avery's Drive";
        m_catalog.push_back(t);
    }
}

bool ThemeManager::parseThemHeader(const std::string& path, ThemeEntry& out) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    std::string line;
    int linesRead = 0;
    while (std::getline(in, line) && linesRead < 40) {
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
    return true;
}

void ThemeManager::scanInstalled() {
    m_installed.clear();
    if (!m_sdMounted || !dirExists(m_themeDir)) return;

    DIR* d = opendir(m_themeDir.c_str());
    if (!d) return;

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
        if (dirExists(folderPath)) {
            if (fileExists(folderPath + "/wbackground.png")) {
                t.previewPath = folderPath + "/wbackground.png";
            } else if (fileExists(folderPath + "/background.png")) {
                t.previewPath = folderPath + "/background.png";
            }
        }
        t.isInstalled = true;
        m_installed.push_back(t);
    }
    closedir(d);

    std::sort(m_installed.begin(), m_installed.end(), [](const ThemeEntry& a, const ThemeEntry& b) {
        return toLower(a.title) < toLower(b.title);
    });
}

void ThemeManager::syncStatusFlags() {
    for (auto& c : m_catalog) {
        c.isInstalled = fileExists(m_themeDir + "/" + c.themFile);
        c.isActive = (!m_activeThemFile.empty() && toLower(c.themFile) == toLower(m_activeThemFile));
    }
    for (auto& ins : m_installed) {
        ins.isInstalled = true;
        ins.isActive = (!m_activeThemFile.empty() && toLower(ins.themFile) == toLower(m_activeThemFile));
    }
}

bool ThemeManager::ensureDirRecursive(const std::string& path) {
    if (path.empty()) return false;
    if (dirExists(path)) return true;

    std::string cur;
    cur.reserve(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        cur += path[i];
        const bool isSlash = (path[i] == '/');
        const bool isLast = (i + 1 == path.size());
        if (!isSlash && !isLast) continue;
        if (cur.empty()) continue;

        // Skip root-like prefixes.
        if (cur == "sd:/" || cur == "fs:/" || cur == "fs:/vol/" || cur == "/") continue;
        if (cur.back() == '/' && (cur == "sd:/" || cur == "fs:/vol/external01/")) continue;

        std::string part = cur;
        if (part.size() > 1 && part.back() == '/') part.pop_back();
        if (part.empty() || part == "sd:" || part == "fs:" || part == "fs:/vol" || part == "fs:/vol/external01") continue;

        if (!dirExists(part)) {
            errno = 0;
            if (mkdir(part.c_str(), 0777) != 0) {
                if (errno != EEXIST && !dirExists(part)) {
                    // Retry with 0755 in case devoptab rejects 0777 bits
                    errno = 0;
                    if (mkdir(part.c_str(), 0755) != 0 && errno != EEXIST && !dirExists(part)) {
                        return false;
                    }
                }
            }
        }
    }
    return dirExists(path);
}

bool ThemeManager::copyFile(const std::string& src, const std::string& dst) {
    FILE* in = fopen(src.c_str(), "rb");
    if (!in) return false;

    // Write to a temp file then rename to avoid leaving a truncated theme file on failure.
    std::string tmp = dst + ".tmp";
    FILE* out = fopen(tmp.c_str(), "wb");
    if (!out) {
        fclose(in);
        return false;
    }

    char buf[16384];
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
    // Flush stdio buffers and check close result to catch SD write errors.
    if (fflush(out) != 0) ok = false;
    if (fclose(out) != 0) ok = false;
    fclose(in);

    if (!ok) {
        std::remove(tmp.c_str());
        return false;
    }

    std::remove(dst.c_str()); // allow rename on targets that don't overwrite
    if (std::rename(tmp.c_str(), dst.c_str()) != 0) {
        // Fallback: try non-atomic copy already done? no, so fail cleanly.
        std::remove(tmp.c_str());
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

    if (!ensureDirRecursive(m_themeDir)) {
        outError = "Failed to create theme directory on SD card.";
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

    int total = 1 + countFilesInDir(srcDir);
    int done = 0;

    if (progressCb) progressCb(done, total, "Copying " + theme.themFile + "...");
    if (!copyFile(srcThem, dstThem)) {
        outError = "Failed to copy " + theme.themFile;
        return false;
    }
    done++;
    if (progressCb) progressCb(done, total, "Copied " + theme.themFile);

    if (dirExists(srcDir)) {
        if (!ensureDirRecursive(dstDir)) {
            int errNo = errno;
            outError = "Failed to create theme folder (" + std::string(strerror(errNo)) + "): " + theme.imageFolder;
            return false;
        }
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
            if (progressCb && (done % 5 == 0 || done == total)) {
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
        refreshAll();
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
    if (!ensureDirRecursive(cfgDir)) {
        outError = "Failed to create USB Loader GX config folder.";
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

    refreshAll();
    return true;
}
