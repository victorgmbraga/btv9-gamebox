#pragma once
#include <cstdint>
#include <string>
struct SDL_Window;

namespace btv9 {
    void boot_game();                      // ui.cpp: começa o jogo quando a ROM está guardada
    void set_gl_attributes();              // m64p_core.cpp
    void set_window(SDL_Window* window);
    void screen_size(int& width, int& height);
    bool windowed();
    bool start_video();                    // cria o contexto GLES no fio que desenha
    void before_swap();                    // video.cpp: medições e fotos, logo antes de cada troca de quadro
    void photo_as(const std::string& name);  // guarda o próximo quadro com esse nome
    void test_tick(uint8_t* rdram);        // teste.cpp: a cada atualização da TV
}
