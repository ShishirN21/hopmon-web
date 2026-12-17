#include "save.h"
#include <cstdio>
#include <cstdlib>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

int LoadSavedMaxLevel() {
    int lvl = EM_ASM_INT({
        try {
            var v = window.localStorage.getItem('hopmon_max_level');
            return v !== null ? (parseInt(v, 10) || 0) : 0;
        } catch (e) {
            return 0;
        }
    });
    if (lvl < 0 || lvl > 44) lvl = 0;
    return lvl;
}

void SaveMaxLevel(int maxSelLevel) {
    if (maxSelLevel < 0) maxSelLevel = 0;
    if (maxSelLevel > 44) maxSelLevel = 44;
    EM_ASM({
        try {
            window.localStorage.setItem('hopmon_max_level', String($0));
        } catch (e) {}
    }, maxSelLevel);
}
#else
#include <sys/stat.h>

static std::string GetSavePath() {
    const char* home = std::getenv("HOME");
    if (!home) return "hopmon_save.txt";
    std::string dir = std::string(home) + "/Library/Application Support/Hopmon";
    mkdir((std::string(home) + "/Library/Application Support").c_str(), 0755);
    mkdir(dir.c_str(), 0755);
    return dir + "/save.txt";
}

int LoadSavedMaxLevel() {
    std::string path = GetSavePath();
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return 0;
    int lvl = 0;
    if (std::fscanf(f, "%d", &lvl) != 1) lvl = 0;
    std::fclose(f);
    if (lvl < 0 || lvl > 44) lvl = 0;
    return lvl;
}

void SaveMaxLevel(int maxSelLevel) {
    if (maxSelLevel < 0) maxSelLevel = 0;
    if (maxSelLevel > 44) maxSelLevel = 44;
    std::string path = GetSavePath();
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return;
    std::fprintf(f, "%d\n", maxSelLevel);
    std::fclose(f);
}
#endif
