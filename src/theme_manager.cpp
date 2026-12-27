#include "theme_manager.hpp"
#include <whb/sdcard.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cstdio>

static bool fileExists(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static bool dirExists(const std::string& p) {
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

bool ThemeManager::init() {
    if (WHBMountSdCard()) {
        const char* mp = WHBGetSdCardMountPath();
        if (mp && mp[0]) {
            m_sdRoot = mp;
            m_sdMounted = true;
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
    if (m_sdMounted) {
        WHBUnmountSdCard();
        m_sdMounted = false;
    }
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
    if (path.empty() || dirExists(path)) return true;
    std::string cur;
    for (size_t i = 0; i < path.size(); ++i) {
        cur += path[i];
        if (path[i] == '/' && i > 0) {
            if (cur == "sd:/" || cur == "fs:/" || cur == "fs:/vol/") continue;
            if (!dirExists(cur)) {
                mkdir(cur.c_str(), 0777);
            }
        }
    }
    if (!dirExists(path)) {
        return mkdir(path.c_str(), 0777) == 0 || dirExists(path);
    }
    return true;
}

bool ThemeManager::copyFile(const std::string& src, const std::string& dst) {
    FILE* in = fopen(src.c_str(), "rb");
    if (!in) return false;
    FILE* out = fopen(dst.c_str(), "wb");
    if (!out) {
        fclose(in);
        return false;
    }
    char buf[16384];
    size_t n;
    bool ok = true;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            ok = false;
            break;
        }
    }
    fclose(in);
    fclose(out);
    return ok;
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

    ensureDirRecursive(m_themeDir);
    std::string srcThem = m_contentRoot + "/themes/" + theme.themFile;
    std::string dstThem = m_themeDir + "/" + theme.themFile;

    std::string srcDir = m_contentRoot + "/themes/" + theme.imageFolder;
    std::string dstDir = m_themeDir + "/" + theme.imageFolder;

    int total = 1 + countFilesInDir(srcDir);
    int done = 0;

    if (progressCb) progressCb(done, total, "Copying " + theme.themFile + "...");
    if (!copyFile(srcThem, dstThem)) {
        outError = "Failed to copy " + theme.themFile;
        return false;
    }
    done++;

    if (dirExists(srcDir)) {
        ensureDirRecursive(dstDir);
        DIR* d = opendir(srcDir.c_str());
        if (d) {
            struct dirent* ent;
            while ((ent = readdir(d)) != nullptr) {
                std::string n = ent->d_name;
                if (n == "." || n == "..") continue;
                std::string s = srcDir + "/" + n;
                std::string dt = dstDir + "/" + n;
                if (fileExists(s)) {
                    copyFile(s, dt);
                    done++;
                    if (progressCb && (done % 5 == 0 || done == total)) {
                        progressCb(done, total, "Installing " + theme.title + " (" + std::to_string(done) + "/" + std::to_string(total) + ")");
                    }
                }
            }
            closedir(d);
        }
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

    ensureDirRecursive(m_sdRoot + "/apps/usbloader_gx");

    std::vector<std::string> lines;
    bool foundTheme = false;
    bool foundThemePath = false;

    if (fileExists(m_cfgPath)) {
        std::ifstream in(m_cfgPath);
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

    std::ofstream out(m_cfgPath, std::ios::trunc);
    if (!out.is_open()) {
        outError = "Could not write GXGlobal.cfg";
        return false;
    }
    for (const auto& l : lines) {
        out << l << "\n";
    }
    out.close();

    refreshAll();
    return true;
}
