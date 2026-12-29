// Piloto de teste (BTV9_ROTEIRO=arquivo): joga sozinho por um controle virtual da SDL e leva o jogo a qualquer minijogo
// pelo mecanismo do próprio projeto (patches/survey.c). Sem a variável, não faz nada. Um comando por linha:
//   espera S                   segundos (de 60 quadros da TV; com rb apertado, o jogo anda até 5x)
//   aperta B                   um toque (a b x y back start lb rb cima baixo esquerda direita)
//   segura B 0|1               prende ou solta
//   eixo X Y                   analógico esquerdo, de -1 a 1
//   ate END VALOR B S          toca B a cada meio segundo até a palavra da memória ter o valor (END 0: a cena; até FFFF, só a metade de baixo), no máximo S segundos
//   escreve END VALOR          palavra de 32 bits
//   cena N EVENTO GRUPOS S     a próxima cena do jogo passa a ser N, com quatro jogadores do computador; toca A até entrar
//   fotos NOME N S             N fotos, uma a cada S segundos, tocando A entre elas
//   repete / fim               volta ao começo do arquivo / fecha o jogo
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "SDL.h"
#include "btv9.h"

namespace {
    constexpr uint32_t SCENE = 0x800CE200;  // a cena em que o Mario Party 3 está (omovl)
    const char* const names[] = { "a", "b", "x", "y", "back", "guide", "start", "ls", "rs", "lb", "rb", "cima", "baixo", "esquerda", "direita" };
    std::vector<std::string> lines;
    size_t line = 0;
    int left = 0, taps = 0, photo_left = 0, photo_gap = 0, tick = 0;
    uint32_t warps = 0;
    SDL_Joystick* pad = nullptr;
    uint32_t* survey = nullptr;

    uint32_t& word(uint8_t* rdram, uint32_t at) { return *reinterpret_cast<uint32_t*>(rdram + (at & 0x1FFFFFFC)); }

    void button(const std::string& name, bool down) {
        for (int i = 0; i < int(sizeof names / sizeof *names); i++) {
            if (name == names[i]) {
                SDL_JoystickSetVirtualButton(pad, i, down);
            }
        }
    }

    // Um toque a cada meio segundo, de um décimo
    void tap(const std::string& name) {
        const int at = taps++ % 30;
        if (at == 0 || at == 6) {
            button(name, at == 0);
        }
    }

    bool start() {
        const char* path = getenv("BTV9_ROTEIRO");
        if (path == nullptr) {
            return false;
        }
        std::ifstream file(path);
        for (std::string text; std::getline(file, text);) {
            if (!text.empty() && text[0] != '#') {
                lines.push_back(text);
            }
        }
        const int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
        pad = index >= 0 ? SDL_JoystickOpen(index) : nullptr;
        if (pad == nullptr) {
            fprintf(stderr, "[teste] sem controle virtual: %s\n", SDL_GetError());
        }
        return pad != nullptr;
    }
}

void btv9::test_tick(uint8_t* rdram) {
    static const bool on = start();
    if (!on || line >= lines.size()) {
        return;
    }
    static uint32_t scene = ~0u;
    tick++;
    if (word(rdram, SCENE) != scene) {
        scene = word(rdram, SCENE);
        fprintf(stderr, "[teste] %d s: cena 0x%02X\n", tick / 60, scene);
    }
    if (survey == nullptr) {
        for (uint32_t at = 0x800000; at < 0x1000000 && survey == nullptr; at += 4) {
            if (word(rdram, at) == 0x4D505254 && word(rdram, at + 4) == 0x53525659) {
                survey = &word(rdram, at);
            }
        }
    }

    std::istringstream in(lines[line]);
    std::string command, name;
    in >> command;
    const bool first = left == 0;
    const auto number = [&] { std::string text; in >> text; return uint32_t(strtoul(text.c_str(), nullptr, 16)); };
    const auto next = [&] { line++; left = 0; taps = 0; };
    const auto wait = [&](double seconds) {
        if (first) {
            left = std::max(1, int(seconds * 60));
        }
        return --left == 0;
    };
    double seconds = 0;
    if (command == "espera") {
        in >> seconds;
        if (wait(seconds)) next();
    } else if (command == "aperta") {
        in >> name;
        if (first) button(name, true);
        if (wait(0.1)) { button(name, false); next(); }
    } else if (command == "segura") {
        int down;
        in >> name >> down;
        button(name, down != 0);
        next();
    } else if (command == "eixo") {
        double x, y;
        in >> x >> y;
        SDL_JoystickSetVirtualAxis(pad, SDL_CONTROLLER_AXIS_LEFTX, Sint16(x * 32767));
        SDL_JoystickSetVirtualAxis(pad, SDL_CONTROLLER_AXIS_LEFTY, Sint16(-y * 32767));
        next();
    } else if (command == "ate") {
        const uint32_t at = number(), value = number();
        in >> name >> seconds;
        const uint32_t now = word(rdram, at != 0 ? at : SCENE);
        const bool there = (value <= 0xFFFF ? now & 0xFFFF : now) == value, over = wait(seconds);
        if (there || over) {
            button(name, false);
            fprintf(stderr, "[teste] %d s: %s%s\n", tick / 60, lines[line].c_str(), there ? "" : ": NÃO CHEGOU");
            next();
        } else {
            tap(name);
        }
    } else if (command == "escreve") {
        const uint32_t at = number();
        word(rdram, at) = number();
        next();
    } else if (command == "cena" && survey != nullptr) {
        const uint32_t overlay = number(), event = number(), groups = number();
        in >> seconds;
        if (first) {
            warps = survey[7];
            survey[3] = ~0u;
            survey[4] = overlay;
            survey[5] = event;
            survey[6] = event == 0 ? 0x14 : 0;  // os do próprio MP3 só começam com 0x14
            survey[10] = groups;
            survey[11] = 0x8000000F;
            survey[2] = 1;
        }
        const bool over = wait(seconds);
        if (survey[7] != warps || over) {
            button("a", false);
            fprintf(stderr, "[teste] %d s: %s%s\n", tick / 60, lines[line].c_str(), survey[7] != warps ? "" : ": NÃO ENTROU");
            next();
        } else {
            tap("a");
        }
    } else if (command == "fotos") {
        in >> name >> photo_left >> seconds;
        photo_gap = std::max(1, int(seconds * 60));
        if (wait(photo_left * seconds)) {
            button("a", false);
            btv9::photo_as(name + "-" + std::to_string(photo_left));
            next();
        } else {
            tap("a");
            if (left % photo_gap == 0) {
                btv9::photo_as(name + "-" + std::to_string(photo_left - left / photo_gap));
            }
        }
    } else if (command == "repete") {
        line = 0;
    } else if (command == "fim") {
        SDL_Event quit{};
        quit.type = SDL_QUIT;
        SDL_PushEvent(&quit);
        line = lines.size();
    } else {
        fprintf(stderr, "[teste] comando desconhecido: %s\n", lines[line].c_str());
        next();
    }
}
