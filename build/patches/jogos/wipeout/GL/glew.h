// Faz o papel do GLEW no WipEout: cabeçalhos do OpenGL ES 2 e os VAOs, que na Mali-450 vêm de uma extensão.
#pragma once
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <SDL2/SDL_video.h>

static PFNGLGENVERTEXARRAYSOESPROC btv9_gen_vao;
static PFNGLBINDVERTEXARRAYOESPROC btv9_bind_vao;
#define glGenVertexArrays btv9_gen_vao
#define glBindVertexArray btv9_bind_vao
#define glGetTexImage(...) ((void)0) // só serve para gravar as texturas num arquivo, em depuração

#define glewExperimental btv9_glew
static int btv9_glew;
static inline int glewInit(void) {
	btv9_gen_vao = (PFNGLGENVERTEXARRAYSOESPROC)SDL_GL_GetProcAddress("glGenVertexArraysOES");
	btv9_bind_vao = (PFNGLBINDVERTEXARRAYOESPROC)SDL_GL_GetProcAddress("glBindVertexArrayOES");
	return 0;
}
