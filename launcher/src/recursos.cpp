#include "recursos.h"
#include "base.h"

#include <cstdlib>
#include <cstring>

// O montador copia o arquivo para dentro do executável; o caminho é relativo a launcher/ (ver Makefile).
// Os rótulos são globais e ocultos: o ARM64 perde o deslocamento de um rótulo local buscado pela tabela GOT.
#define ROTULO(nome) ".globl " nome "\n.hidden " nome "\n" nome ":\n"
#define EMBUTE(simbolo, arquivo) \
	__asm__(".section .rodata\n.balign 8\n" ROTULO(#simbolo "_ini") ".incbin \"recursos/" arquivo "\"\n" ROTULO(#simbolo "_fim") ".previous\n"); \
	extern "C" __attribute__((visibility("hidden"))) const unsigned char simbolo##_ini[], simbolo##_fim[];

EMBUTE(r_medium, "Figtree-Medium.ttf")
EMBUTE(r_semibold, "Figtree-SemiBold.ttf")
EMBUTE(r_moldura, "frame.png")
EMBUTE(r_botao, "button.png")
EMBUTE(r_botao_foco, "button_filled.png")
EMBUTE(r_sombra, "scroll_gradient.png")
EMBUTE(r_seta, "arrow.svg")
EMBUTE(r_bolinha, "slider_knob.svg")
EMBUTE(r_cima, "controle/dpad_up.svg")
EMBUTE(r_baixo, "controle/dpad_down.svg")
EMBUTE(r_esquerda, "controle/dpad_left.svg")
EMBUTE(r_direita, "controle/dpad_right.svg")
EMBUTE(r_start, "controle/button_start.svg")
EMBUTE(r_select, "controle/button_select.svg")
EMBUTE(r_a, "controle/buttons_east.svg")
EMBUTE(r_b, "controle/buttons_south.svg")
EMBUTE(r_x, "controle/buttons_north.svg")
EMBUTE(r_y, "controle/buttons_west.svg")
EMBUTE(r_lb, "controle/button_l.svg")
EMBUTE(r_rb, "controle/button_r.svg")

#define ITEM(simbolo, nome) { nome, { simbolo##_ini, (size_t)(simbolo##_fim - simbolo##_ini) } }

const Recurso& recurso(const char* nome)
{
	static const struct { const char* nome; Recurso r; } TODOS[] = {
		ITEM(r_medium, "Figtree-Medium.ttf"), ITEM(r_semibold, "Figtree-SemiBold.ttf"),
		ITEM(r_moldura, "frame.png"), ITEM(r_botao, "button.png"), ITEM(r_botao_foco, "button_filled.png"),
		ITEM(r_sombra, "scroll_gradient.png"), ITEM(r_seta, "arrow.svg"), ITEM(r_bolinha, "slider_knob.svg"),
		ITEM(r_cima, "controle/dpad_up.svg"), ITEM(r_baixo, "controle/dpad_down.svg"),
		ITEM(r_esquerda, "controle/dpad_left.svg"), ITEM(r_direita, "controle/dpad_right.svg"),
		ITEM(r_start, "controle/button_start.svg"), ITEM(r_select, "controle/button_select.svg"),
		ITEM(r_a, "controle/buttons_east.svg"), ITEM(r_b, "controle/buttons_south.svg"),
		ITEM(r_x, "controle/buttons_north.svg"), ITEM(r_y, "controle/buttons_west.svg"),
		ITEM(r_lb, "controle/button_l.svg"), ITEM(r_rb, "controle/button_r.svg"),
	};
	for(auto& t : TODOS)
		if(!strcmp(t.nome, nome))
			return t.r;
	registra("recurso %s não existe", nome); // erro de programação
	abort();
}
