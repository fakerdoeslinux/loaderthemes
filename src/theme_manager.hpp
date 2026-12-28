#pragma once
#include <string>
#include <vector>
#include <functional>

struct ThemeEntry {
    std::string title;
    std::string author;
    std::string version;
    std::string themFile;    // e.g. "E darkclarityv2.them"
    std::string imageFolder; // e.g. "Dark Clarity v2"
    std::string previewPath; // full path to preview png
    std::string source;      // web or collection source
    bool isInstalled = false;
    bool isActive = false;
};

class ThemeManager {
public:
    bool init();
    void shutdown();

    const std::string& sdRoot() const { return m_sdRoot; }
    const std::string& contentRoot() const { return m_contentRoot; }
    const std::string& activeThemFile() const { return m_activeThemFile; }
    bool sdMounted() const { return m_sdMounted; }

    void refreshAll();
    const std::vector<ThemeEntry>& catalogThemes() const { return m_catalog; }
    const std::vector<ThemeEntry>& installedThemes() const { return m_installed; }

    // Install from bundled romfs catalog to SD card and optionally activate
    bool installTheme(const ThemeEntry& theme, bool activateAfter,
                      const std::function<void(int done, int total, const std::string& msg)>& progressCb,
                      std::string& outError);

    // Activate an already-installed theme in GXGlobal.cfg
    bool activateTheme(const std::string& themFile, std::string& outError);

private:
    std::string m_sdRoot;
    std::string m_fsaRoot;
    std::string m_contentRoot;
    std::string m_themeDir;
    std::string m_cfgPath;
    std::string m_activeThemFile;
    bool m_sdMounted = false;
    bool m_whbMounted = false;

    std::vector<ThemeEntry> m_catalog;
    std::vector<ThemeEntry> m_installed;

    void logDiag(const std::string& msg) const;
    void loadCatalog();
    void scanInstalled();
    void readActiveTheme();
    void syncStatusFlags();

    bool ensureDirRecursive(const std::string& path, std::string* detail = nullptr) const;
    static bool copyFile(const std::string& src, const std::string& dst);
    static int countFilesInDir(const std::string& dir);
    static bool parseThemHeader(const std::string& path, ThemeEntry& out);
};
