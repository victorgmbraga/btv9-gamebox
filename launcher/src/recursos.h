// Fontes, molduras e ícones embutidos no executável (pasta recursos/).
#pragma once
#include <cstddef>

struct Recurso { const unsigned char* dados; size_t tamanho; };
const Recurso& recurso(const char* nome); // ex.: "Figtree-Medium.ttf", "controle/dpad_up.svg"
