// O que o Trinity (src/launcher.cpp, updater.cpp e as páginas de lá) faz na tela inicial original: achar as ROMs dos
// três jogos. Aqui não há tela inicial nem atualização pela internet; o resto é só para o programa ligar.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#define XXH_INLINE_ALL
#include "xxHash/xxhash.h"
#include "librecomp/game.hpp"
#include "roms.h"

namespace recompui { class GameOptionsMenu; class LauncherMenu; }
void combined_online_init();

namespace combined_roms {
    namespace {
        const Info infos[GameCount] = {
            { u8"marioparty3.n64.us.1.0", "Mario Party 3", "MarioParty3", 0x39f865d6ec68e629ULL, nullptr, nullptr },
            { u8"marioparty2.n64.us.1.0", "Mario Party 2", "MarioParty2", 0xd2dbfb3b4d7a5e81ULL, "COMBINED_MP2_ROM", "marioparty2.us.z64" },
            { u8"marioparty.n64.us.1.0", "Mario Party", "MarioParty", 0x19f905a0cbc9fe8fULL, "COMBINED_MP1_ROM", "marioparty.us.z64" },
        };
    }

    const Info& info(Game game) { return infos[game]; }

    std::filesystem::path stored_path(Game game) {
        return recomp::get_config_path() / (std::u8string(infos[game].game_id) + u8".z64");
    }

    // Só .z64 (ordem do console): é o que o instalador põe no lugar
    std::vector<uint8_t> read_guest(Game game, std::string* error) {
        const Info& in = infos[game];
        const char* given = in.env != nullptr ? std::getenv(in.env) : nullptr;
        for (const std::filesystem::path& path : { std::filesystem::path(given != nullptr ? given : ""), stored_path(game),
                 std::filesystem::path(in.local_name != nullptr ? in.local_name : "") }) {
            std::ifstream file(path, std::ios::binary);
            if (path.empty() || !file.good()) {
                continue;
            }
            file.seekg(0, std::ios::end);
            std::vector<uint8_t> rom(size_t(file.tellg()));
            file.seekg(0);
            file.read(reinterpret_cast<char*>(rom.data()), std::streamsize(rom.size()));
            if (XXH3_64bits(rom.data(), rom.size()) == in.hash) {
                return rom;
            }
        }
        if (error != nullptr) {
            *error = std::string("ROM do ") + in.display_name + " (EUA, .z64) não encontrada.";
        }
        return {};
    }

    std::vector<uint8_t> read_guest_or_quit(Game game) {
        std::string error;
        std::vector<uint8_t> rom = read_guest(game, &error);
        if (rom.empty()) {
            error_box("Mario Party", error);
            std::_Exit(1);
        }
        return rom;
    }

    void error_box(const std::string& title, const std::string& text) {
        fprintf(stderr, "%s: %s\n", title.c_str(), text.c_str());
        fflush(stderr);
    }
}

namespace updater {
    bool begin(int, char**) { return true; }
    void end() {}
}

void combined_launcher_options(recompui::LauncherMenu*, recompui::GameOptionsMenu*, const recomp::GameEntry&) { combined_online_init(); }
void combined_launcher_version(recompui::LauncherMenu*) {}
void combined_launcher_update() {}

// As páginas de opções da tela inicial; os valores continuam nos .json (ui.cpp)
void combined_create_controls_tab() {}
void combined_create_options_tab() {}
void combined_hide_option_tabs() {}
void combined_create_install_tab() {}
