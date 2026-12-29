// O pedaço do núcleo do mupen64plus de que um plugin de vídeo precisa: opções (Config*) e janela (VidExt_*). O plugin acha
// estas funções no próprio executável. Opções: valores padrão do plugin, trocados pelos do arquivo video.cfg da pasta do
// programa (linhas "nome = valor") e, por cima, pelo da pasta de dados.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <string>

#define SDL_MAIN_HANDLED
#include "SDL.h"
#define M64P_CORE_PROTOTYPES 1
#include "m64p_types.h"
#include "m64p_config.h"
#include "m64p_vidext.h"
#include "util/file.h"
#include "btv9.h"

namespace {
    SDL_Window* window = nullptr;
    SDL_GLContext context = nullptr;
    struct Section { std::map<std::string, std::string> values; };
    std::map<std::string, Section> sections;
    std::map<std::string, std::string> overrides;
    std::string shared_path, data_path;

    std::string trim(const std::string& s) {
        const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
        return a == std::string::npos ? "" : s.substr(a, b - a + 1);
    }

    void read_overrides(const std::filesystem::path& path) {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line)) {
            line = line.substr(0, line.find('#'));
            const size_t eq = line.find('=');
            if (eq != std::string::npos) {
                overrides[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
            }
        }
    }

    void load() {
        static bool done = false;
        if (done) {
            return;
        }
        done = true;
        read_overrides(recompui::file::get_program_path() / "video.cfg");
        read_overrides(recompui::file::get_app_folder_path() / "video.cfg");
        int width, height;
        btv9::screen_size(width, height);
        overrides.emplace("ScreenWidth", std::to_string(width));
        overrides.emplace("ScreenHeight", std::to_string(height));
        overrides.emplace("Fullscreen", "1");
        overrides.emplace("VerticalSync", "1");
    }

    std::string* find(m64p_handle handle, const char* name) {
        auto over = overrides.find(name);
        if (over != overrides.end()) {
            return &over->second;
        }
        auto& values = static_cast<Section*>(handle)->values;
        auto it = values.find(name);
        return it == values.end() ? nullptr : &it->second;
    }

    m64p_error set_default(m64p_handle handle, const char* name, const std::string& value) {
        static_cast<Section*>(handle)->values.emplace(name, value);
        return M64ERR_SUCCESS;
    }

    bool as_bool(const std::string& s) { return s == "True" || s == "true" || atoi(s.c_str()) != 0; }
}

// A tela: a do sistema (1280x720 no BTV9). BTV9_JANELA=LxA abre uma janela, para testar no computador.
bool btv9::windowed() { return getenv("BTV9_JANELA") != nullptr; }

void btv9::screen_size(int& width, int& height) {
    static int w = 0, h = 0;
    if (w == 0) {
        const char* size = getenv("BTV9_JANELA");
        SDL_DisplayMode mode{};
        if (size != nullptr && sscanf(size, "%dx%d", &w, &h) == 2) {
        }
        else if (SDL_GetDesktopDisplayMode(0, &mode) == 0) {
            w = mode.w;
            h = mode.h;
        }
        else {
            w = 1280;
            h = 720;
        }
    }
    width = w;
    height = h;
}

void btv9::set_window(SDL_Window* w) { window = w; }

void btv9::set_gl_attributes() {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
}

bool btv9::start_video() {
    if (context == nullptr && window != nullptr) {
        context = SDL_GL_CreateContext(window);
        if (context == nullptr) {
            fprintf(stderr, "[video] sem contexto GLES2: %s\n", SDL_GetError());
        }
    }
    return context != nullptr;
}

extern "C" {
EXPORT m64p_error CALL CoreGetAPIVersions(int* config, int* debug, int* vidext, int* extra) {
    if (config) *config = 0x020302;
    if (debug) *debug = 0x020001;
    if (vidext) *vidext = 0x030300;
    if (extra) *extra = 0;
    return M64ERR_SUCCESS;
}

EXPORT m64p_error CALL ConfigOpenSection(const char* name, m64p_handle* handle) {
    load();
    *handle = &sections[name];
    return M64ERR_SUCCESS;
}
EXPORT m64p_error CALL ConfigSaveSection(const char*) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL ConfigSaveFile(void) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL ConfigDeleteSection(const char*) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL ConfigListSections(void*, void (*)(void*, const char*)) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL ConfigSetParameterHelp(m64p_handle, const char*, const char*) { return M64ERR_SUCCESS; }

EXPORT m64p_error CALL ConfigSetParameter(m64p_handle handle, const char* name, m64p_type type, const void* value) {
    std::string text;
    switch (type) {
        case M64TYPE_FLOAT: text = std::to_string(*static_cast<const float*>(value)); break;
        case M64TYPE_STRING: text = static_cast<const char*>(value); break;
        default: text = std::to_string(*static_cast<const int*>(value)); break;
    }
    static_cast<Section*>(handle)->values[name] = text;
    return M64ERR_SUCCESS;
}
EXPORT m64p_error CALL ConfigGetParameter(m64p_handle handle, const char* name, m64p_type type, void* value, int size) {
    std::string* text = find(handle, name);
    if (text == nullptr) {
        return M64ERR_INPUT_NOT_FOUND;
    }
    switch (type) {
        case M64TYPE_FLOAT: *static_cast<float*>(value) = strtof(text->c_str(), nullptr); break;
        case M64TYPE_STRING: snprintf(static_cast<char*>(value), size, "%s", text->c_str()); break;
        case M64TYPE_BOOL: *static_cast<int*>(value) = as_bool(*text); break;
        default: *static_cast<int*>(value) = atoi(text->c_str()); break;
    }
    return M64ERR_SUCCESS;
}
EXPORT m64p_error CALL ConfigSetDefaultInt(m64p_handle h, const char* n, int v, const char*) { return set_default(h, n, std::to_string(v)); }
EXPORT m64p_error CALL ConfigSetDefaultFloat(m64p_handle h, const char* n, float v, const char*) { return set_default(h, n, std::to_string(v)); }
EXPORT m64p_error CALL ConfigSetDefaultBool(m64p_handle h, const char* n, int v, const char*) { return set_default(h, n, v ? "1" : "0"); }
EXPORT m64p_error CALL ConfigSetDefaultString(m64p_handle h, const char* n, const char* v, const char*) { return set_default(h, n, v); }
EXPORT int CALL ConfigGetParamInt(m64p_handle h, const char* n) { std::string* s = find(h, n); return s ? atoi(s->c_str()) : 0; }
EXPORT float CALL ConfigGetParamFloat(m64p_handle h, const char* n) { std::string* s = find(h, n); return s ? strtof(s->c_str(), nullptr) : 0.0f; }
EXPORT int CALL ConfigGetParamBool(m64p_handle h, const char* n) { std::string* s = find(h, n); return s && as_bool(*s); }
EXPORT const char* CALL ConfigGetParamString(m64p_handle h, const char* n) { std::string* s = find(h, n); return s ? s->c_str() : ""; }

EXPORT const char* CALL ConfigGetSharedDataFilepath(const char* name) {
    shared_path = (recompui::file::get_program_path() / name).string();
    return shared_path.c_str();
}
EXPORT const char* CALL ConfigGetUserDataPath(void) {
    data_path = recompui::file::get_app_folder_path().string() + "/";
    return data_path.c_str();
}
EXPORT const char* CALL ConfigGetUserConfigPath(void) { return ConfigGetUserDataPath(); }
EXPORT const char* CALL ConfigGetUserCachePath(void) { return ConfigGetUserDataPath(); }

EXPORT m64p_error CALL VidExt_Init(void) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL VidExt_Quit(void) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL VidExt_ListFullscreenModes(m64p_2d_size* sizes, int* count) {
    if (*count > 0) {
        int w, h;
        btv9::screen_size(w, h);
        sizes[0].uiWidth = w;
        sizes[0].uiHeight = h;
        *count = 1;
    }
    return M64ERR_SUCCESS;
}
EXPORT m64p_error CALL VidExt_SetVideoMode(int, int, int, m64p_video_mode, m64p_video_flags) {
    if (!btv9::start_video() || SDL_GL_MakeCurrent(window, context) != 0) {
        return M64ERR_SYSTEM_FAIL;
    }
    // Sem espera pela TV (BTV9_NOVSYNC=1) só para medir
    SDL_GL_SetSwapInterval(getenv("BTV9_NOVSYNC") != nullptr ? 0 : 1);
    return M64ERR_SUCCESS;
}
EXPORT m64p_error CALL VidExt_SetCaption(const char*) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL VidExt_ToggleFullScreen(void) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL VidExt_ResizeWindow(int, int) { return M64ERR_SUCCESS; }
EXPORT m64p_function CALL VidExt_GL_GetProcAddress(const char* name) {
    return reinterpret_cast<m64p_function>(SDL_GL_GetProcAddress(name));
}
EXPORT m64p_error CALL VidExt_GL_SetAttribute(m64p_GLattr, int) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL VidExt_GL_GetAttribute(m64p_GLattr, int* value) { *value = 0; return M64ERR_SUCCESS; }
EXPORT uint32_t CALL VidExt_GL_GetDefaultFramebuffer(void) { return 0; }
EXPORT m64p_error CALL VidExt_GL_SwapBuffers(void) {
    btv9::before_swap();
    SDL_GL_SwapWindow(window);
    return M64ERR_SUCCESS;
}
}
