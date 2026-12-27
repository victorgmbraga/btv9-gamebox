// Implementação das bibliotecas de cabeçalho único em terceiros/.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "stb_image.h"

#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#define NANOSVG_ALL_COLOR_KEYWORDS
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "nanosvg.h"
#include "nanosvgrast.h"
