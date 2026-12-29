// O jogo pela internet do projeto original fica de fora (o menu e a sala dependem da interface trocada): aqui só o que o
// resto do código chama. Compilado como parte do programa, com os cabeçalhos do motor.
#include <cstdio>
#include <cstdlib>
#include <span>
#include "menu.h"
#include "room_overlay.h"
#include "room_pages.h"
#include "recompui/recompui.h"
#include "../launcher_background.h"

namespace mp_netplay_menu {
    void add_option(recompui::GameOptionsMenu*, std::u8string, std::string) {}
    void set_room_codes(RoomCodes) {}
    void set_room_skin(netplay::RoomSkin) {}
    bool game_pages_on() { return false; }
    netplay::RoomPages& game_pages() { fprintf(stderr, "sala de jogo pela internet: não existe aqui\n"); abort(); }
    bool show_room() { return false; }
    bool room_showing() { return false; }
    void hold(bool) {}
    void message(const std::string& title, const std::string& text) { fprintf(stderr, "%s: %s\n", title.c_str(), text.c_str()); }
    void note(const std::string& text) { fprintf(stderr, "%s\n", text.c_str()); }
}

void mp_launcher_background::set(recompui::LauncherMenu*, std::span<const char>) {}
