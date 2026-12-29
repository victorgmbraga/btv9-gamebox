// No lugar da interface do RecompFrontend (RmlUi sobre Vulkan): o jogo abre direto, sem menu próprio. As opções continuam
// nos arquivos do projeto original (general.json, graphics.json, sound.json e controls.json na pasta de configuração).
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>

#define SDL_MAIN_HANDLED
#include "recompui/recompui.h"
#include "recompui/config.h"
#include "recompui/program_config.h"
#include "recompui/renderer.h"
#include "config/ui_config_page_controls.h"
#include "composites/ui_assign_players_modal.h"
#include "base/ui_launcher.h"
#include "util/file.h"
#include "recompinput/profiles.h"
#include "librecomp/game.hpp"
#include "ultramodern/ultramodern.hpp"
#include "btv9.h"

namespace {
    std::function<void(recompui::LauncherMenu*)> launcher_update;
    std::list<std::pair<std::string, recomp::config::Config>> configs;
    std::string program_name;
    std::u8string program_id;
}

// O programa original abre a tela inicial e espera o Start Game; aqui o mesmo passo (opção --boot dele) é dado sozinho.
void btv9::boot_game() {
    if (launcher_update) {
        launcher_update(nullptr);
    }
}

// A janela original é para Vulkan (main.cpp cria com SDL_CreateWindow, que o CMake renomeia para esta função).
extern "C" SDL_Window* btv9_create_window(const char* title, int x, int y, int w, int h, Uint32) {
    btv9::set_gl_attributes();
    SDL_ShowCursor(SDL_DISABLE);
    const Uint32 full = btv9::windowed() ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_Window* window = (SDL_CreateWindow)(title, x, y, w, h, SDL_WINDOW_OPENGL | full);
    if (window != nullptr) {
        btv9::set_window(window);
    }
    return window;
}

namespace recompui {
    ConfigPageControls* controls_page = nullptr;
    void ConfigPageControls::force_update() {}
    void AssignPlayersModal::close() {}

    void register_primary_font(const std::string&, const std::string&) {}
    void register_extra_font(const std::string&) {}
    void register_ui_exports() {}
    void register_launcher_init_callback(std::function<void(LauncherMenu*)>) {}
    void register_launcher_update_callback(std::function<void(LauncherMenu*)> callback) { launcher_update = callback; }
    void hide_all_contexts() {}
    void queue_event(const SDL_Event&) {}
    void process_game_started() {}
    void open_quit_game_prompt() { ultramodern::quit(); }
    bool is_context_capturing_input() { return false; }
    bool get_cursor_visible() { return false; }
    void activate_mouse() {}
    void drop_files(const std::list<std::filesystem::path>&) {}
    void message_box(const char* msg) { fprintf(stderr, "[jogo] %s\n", msg); }
    void opening_window_size(int& width, int& height) { btv9::screen_size(width, height); }
    void get_window_size(int& width, int& height) { btv9::screen_size(width, height); }

    GameOptionsMenu* LauncherMenu::init_game_options_menu(std::u8string, std::string, std::string, std::span<const char>,
        GameOptionsMenuLayout) { return nullptr; }
    GameOption* GameOptionsMenu::add_start_game_or_load_rom_option(const std::string&, const std::string&) { return nullptr; }
    GameOption* GameOptionsMenu::add_setup_controls_option(const std::string&) { return nullptr; }
    GameOption* GameOptionsMenu::add_settings_option(const std::string&) { return nullptr; }
    GameOption* GameOptionsMenu::add_mods_option(const std::string&) { return nullptr; }
    GameOption* GameOptionsMenu::add_exit_option(const std::string&) { return nullptr; }

    namespace programconfig {
        void set_program_name(const std::string& name) { program_name = name; }
        void set_program_id(const std::u8string& id) { program_id = id; }
        const std::string& get_program_name() { return program_name; }
        const std::u8string& get_program_id() { return program_id; }
    }

    namespace file {
        // BTV9_DADOS: pasta da ROM guardada, dos saves e das opções
        std::filesystem::path get_app_folder_path() {
            if (const char* dir = getenv("BTV9_DADOS")) {
                return dir;
            }
            const char* home = getenv("HOME");
            return std::filesystem::path{home != nullptr ? home : "."} / ".config" / std::filesystem::path{program_id};
        }
        std::filesystem::path get_program_path() {
            std::error_code ec;
            return std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
        }
        std::filesystem::path get_asset_path(const char* asset) { return get_program_path() / "assets" / asset; }
        std::filesystem::path get_launcher_data_path() { return {}; }
    }

    namespace config {
        recomp::config::Config& create_config_tab(const std::string& name, const std::string& id, bool confirm) {
            configs.emplace_back(id, recomp::config::Config(name, id, confirm));
            return configs.back().second;
        }
        recomp::config::Config& get_config(const std::string& id) {
            for (auto& [config_id, config] : configs) {
                if (config_id == id) {
                    return config;
                }
            }
            throw std::runtime_error("Configuração inexistente: " + id);
        }
        void create_controls_tab(const std::string&) {}
        void create_mods_tab(const std::string&) {}
        void finalize() {
            // Na primeira vez: 4:3, como no console (o desenho além de 4:3 é feito com comandos do RT64), e sem as fotos dos
            // minijogos do Trinity, que pedem a tela copiada de volta para a memória.
            const std::filesystem::path graphics_file = recomp::get_config_path() / (graphics::id + ".json");
            if (!std::filesystem::exists(graphics_file)) {
                std::ofstream(graphics_file) << "{ \"ar_option\": \"Original\", \"room_pictures\": \"Off\" }\n";
            }
            for (auto& [id, config] : configs) {
                config.load_config();
            }
            recompinput::profiles::load_controls_config(recomp::get_config_path() / (controls::id + ".json"));
        }
    }

    // Opções do RT64 sem equivalente aqui
    namespace renderer {
        void trigger_texture_pack_update() {}
        void enable_texture_pack(const recomp::mods::ModContext&, const recomp::mods::ModHandle&) {}
        void disable_texture_pack(const recomp::mods::ModHandle&) {}
        void set_texture_lod(TextureLOD) {}
        void set_texture_filter(TextureFilter) {}
        void set_render_to_ram(bool) {}
        void set_newest_frame_first(bool) {}
        void set_game_speed(uint32_t) {}
        void set_console_grain(float) {}
        RT64::UserConfiguration::Antialiasing RT64MaxMSAA() { return RT64::UserConfiguration::Antialiasing::None; }
    }
}

extern "C" int NFD_Init() { return 1; }
extern "C" void NFD_Quit() {}
