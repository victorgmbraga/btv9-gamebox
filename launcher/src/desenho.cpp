#include "desenho.h"

#include "base.h"
#include "recursos.h"
#include "stb_image.h"
#include "nanosvg.h"
#include "nanosvgrast.h"
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

namespace Desenho
{

static int W, H;
static float escalaU;
static GLuint branca, vbo;
static GLuint comum, letra, atual; // programas
static bool recortado;

Imagem::~Imagem()
{
	if(tex)
		glDeleteTextures(1, &tex);
}

static GLuint sombreador(GLenum tipo, const char* fonte)
{
	const GLuint s = glCreateShader(tipo);
	glShaderSource(s, 1, &fonte, nullptr);
	glCompileShader(s);
	GLint ok = 0;
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if(!ok)
	{
		char m[512] = "";
		glGetShaderInfoLog(s, sizeof(m), nullptr, m);
		registra("sombreador: %s", m);
		exit(1);
	}
	return s;
}

static GLuint programa(const char* pixel)
{
	const char* vertice =
		"uniform vec2 u_escala;\n"
		"attribute vec2 a_pos;\n"
		"attribute vec2 a_tex;\n"
		"attribute vec4 a_cor;\n"
		"varying vec2 v_tex;\n"
		"varying vec4 v_cor;\n"
		"void main() { gl_Position = vec4(a_pos * u_escala + vec2(-1.0, 1.0), 0.0, 1.0); v_tex = a_tex; v_cor = a_cor; }\n";
	const GLuint p = glCreateProgram();
	glAttachShader(p, sombreador(GL_VERTEX_SHADER, vertice));
	glAttachShader(p, sombreador(GL_FRAGMENT_SHADER, pixel));
	glBindAttribLocation(p, 0, "a_pos");
	glBindAttribLocation(p, 1, "a_tex");
	glBindAttribLocation(p, 2, "a_cor");
	glLinkProgram(p);
	GLint ok = 0;
	glGetProgramiv(p, GL_LINK_STATUS, &ok);
	if(!ok)
	{
		registra("programa GL não ligou");
		exit(1);
	}
	glUseProgram(p);
	glUniform1i(glGetUniformLocation(p, "u_tex"), 0);
	glUniform2f(glGetUniformLocation(p, "u_escala"), 2.0f / W, -2.0f / H);
	return atual = p;
}

#define PRECISAO "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"

void inicia(int w, int h)
{
	W = w;
	H = h;
	escalaU = h / 1080.0f;
	comum = programa(PRECISAO "uniform sampler2D u_tex; varying vec2 v_tex; varying vec4 v_cor;\n"
		"void main() { gl_FragColor = texture2D(u_tex, v_tex) * v_cor; }\n");
	letra = programa(PRECISAO "uniform sampler2D u_tex; varying vec2 v_tex; varying vec4 v_cor;\n"
		"void main() { gl_FragColor = vec4(v_cor.rgb, v_cor.a * texture2D(u_tex, v_tex).a); }\n");

	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertice), (const void*)offsetof(Vertice, x));
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertice), (const void*)offsetof(Vertice, u));
	glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertice), (const void*)offsetof(Vertice, cor));
	for(int i = 0; i < 3; i++)
		glEnableVertexAttribArray(i);

	glActiveTexture(GL_TEXTURE0);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glEnable(GL_BLEND);
	glClearColor(0, 0, 0, 1);
	glViewport(0, 0, w, h);
	const unsigned char px[4] = { 255, 255, 255, 255 };
	branca = textura(1, 1, px);
}

int largura() { return W; }
int altura() { return H; }
float u(float px) { return px * escalaU; }

void quadro()
{
	semRecorte();
	glClear(GL_COLOR_BUFFER_BIT);
}

void recorta(int x, int y, int w, int h)
{
	glScissor(x, H - y - h, std::max(0, w), std::max(0, h));
	glEnable(GL_SCISSOR_TEST);
	recortado = true;
}

void semRecorte()
{
	if(recortado)
		glDisable(GL_SCISSOR_TEST);
	recortado = false;
}

uint32_t converte(uint32_t c)
{
	return (c & 0xFF) << 24 | (c & 0xFF00) << 8 | (c & 0xFF0000) >> 8 | c >> 24;
}

uint32_t comAlfa(uint32_t cor, float alfa)
{
	return (cor & 0xFFFFFF00) | (uint32_t)((cor & 0xFF) * limita(alfa, 0, 1) + 0.5f);
}

static void envia(GLuint p, const Vertice* v, int n, GLuint tex, Mistura m)
{
	if(atual != p)
		glUseProgram(atual = p);
	// o alfa da tela fica sempre em 1: se o plano tiver transparência, a imagem anterior não vaza por baixo
	glBlendFuncSeparate(m == NORMAL ? GL_SRC_ALPHA : GL_ONE, m == NORMAL ? GL_ONE_MINUS_SRC_ALPHA : m == SOMA ? GL_ONE : GL_ZERO,
		GL_ZERO, GL_ONE);
	glBindTexture(GL_TEXTURE_2D, tex ? tex : branca);
	glBufferData(GL_ARRAY_BUFFER, n * sizeof(Vertice), v, GL_DYNAMIC_DRAW);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, n);
}

void faixa(const Vertice* v, int n, GLuint tex, Mistura m) { envia(comum, v, n, tex, m); }
void letras(const Vertice* v, int n, GLuint tex) { envia(letra, v, n, tex, NORMAL); }

void retangulo(float x, float y, float w, float h, uint32_t cor, Mistura m)
{
	const uint32_t c = converte(cor);
	const float x0 = roundf(x), y0 = roundf(y), x1 = roundf(x + w), y1 = roundf(y + h);
	const Vertice v[4] = { { x0, y0, 0, 0, c }, { x0, y1, 0, 0, c }, { x1, y0, 0, 0, c }, { x1, y1, 0, 0, c } };
	faixa(v, 4, 0, m);
}

// pontos do contorno: cada canto tem PASSOS+1 pontos, no sentido horário a partir do canto superior esquerdo
static const int PASSOS = 6;
static const int PONTOS = 4 * (PASSOS + 1);

static void borda(Ponto* p, float x, float y, float w, float h, float r)
{
	r = std::max(0.0f, std::min(r, std::min(w, h) / 2));
	const float cx[4] = { x + r, x + w - r, x + w - r, x + r };
	const float cy[4] = { y + r, y + r, y + h - r, y + h - r };
	for(int c = 0; c < 4; c++)
		for(int i = 0; i <= PASSOS; i++)
		{
			const float a = (float)M_PI * (1.0f + c * 0.5f + 0.5f * i / PASSOS);
			p[c * (PASSOS + 1) + i] = { cx[c] + cosf(a) * r, cy[c] + sinf(a) * r };
		}
}

void cartao(GLuint tex, float x, float y, float w, float h, float raio, uint32_t cor)
{
	const uint32_t c0 = converte(cor), c1 = converte(cor & 0xFFFFFF00);
	Ponto dentro[PONTOS], fora[PONTOS];
	borda(dentro, x + 0.5f, y + 0.5f, w - 1, h - 1, raio - 0.5f);
	borda(fora, x - 0.5f, y - 0.5f, w + 1, h + 1, raio + 0.5f);
	auto ponto = [&](const Ponto& p, const Ponto& t, uint32_t c) { return Vertice{ p.x, p.y, (t.x - x) / w, (t.y - y) / h, c }; };

	// miolo: liga o lado esquerdo ao direito, de cima para baixo
	Vertice v[PONTOS];
	int n = 0;
	const int L = PASSOS + 1;
	for(int i = L - 1; i >= 0; i--) // cantos de cima
	{
		v[n++] = ponto(dentro[i], dentro[i], c0);
		v[n++] = ponto(dentro[2 * L - 1 - i], dentro[2 * L - 1 - i], c0);
	}
	for(int i = 0; i < L; i++) // cantos de baixo
	{
		v[n++] = ponto(dentro[4 * L - 1 - i], dentro[4 * L - 1 - i], c0);
		v[n++] = ponto(dentro[2 * L + i], dentro[2 * L + i], c0);
	}
	faixa(v, n, tex);

	// borda de 1 px que some, para não serrilhar
	Vertice b[PONTOS * 2 + 2];
	for(int i = 0; i <= PONTOS; i++)
	{
		b[i * 2]     = ponto(dentro[i % PONTOS], dentro[i % PONTOS], c0);
		b[i * 2 + 1] = ponto(fora[i % PONTOS], dentro[i % PONTOS], c1);
	}
	faixa(b, PONTOS * 2 + 2, tex);
}

void contorno(float x, float y, float w, float h, float raio, float espessura, uint32_t cor)
{
	const uint32_t c0 = converte(cor), c1 = converte(cor & 0xFFFFFF00);
	Ponto p[4][PONTOS];
	const float d[4] = { -0.5f, 0.5f, espessura - 0.5f, espessura + 0.5f }; // distância para fora do retângulo
	const uint32_t cores[4] = { c1, c0, c0, c1 };
	for(int i = 0; i < 4; i++)
		borda(p[i], x - d[i], y - d[i], w + 2 * d[i], h + 2 * d[i], raio + d[i]);
	for(int f = 0; f < 3; f++)
	{
		Vertice v[PONTOS * 2 + 2];
		for(int i = 0; i <= PONTOS; i++)
		{
			v[i * 2]     = { p[f][i % PONTOS].x, p[f][i % PONTOS].y, 0, 0, cores[f] };
			v[i * 2 + 1] = { p[f + 1][i % PONTOS].x, p[f + 1][i % PONTOS].y, 0, 0, cores[f + 1] };
		}
		faixa(v, PONTOS * 2 + 2, 0);
	}
}

GLuint textura(int w, int h, const unsigned char* rgba)
{
	GLuint t;
	glGenTextures(1, &t);
	glBindTexture(GL_TEXTURE_2D, t);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	return t;
}

std::shared_ptr<Imagem> png(const char* nome)
{
	const Recurso& r = recurso(nome);
	auto i = std::make_shared<Imagem>();
	unsigned char* px = stbi_load_from_memory(r.dados, (int)r.tamanho, &i->w, &i->h, nullptr, 4);
	if(px)
		i->tex = textura(i->w, i->h, px);
	stbi_image_free(px);
	return i;
}

std::shared_ptr<Imagem> svg(const char* nome, int altura)
{
	const Recurso& r = recurso(nome);
	std::string texto((const char*)r.dados, r.tamanho); // o nanosvg altera o texto
	auto i = std::make_shared<Imagem>();
	NSVGimage* s = nsvgParse(&texto[0], "px", 96);
	if(!s || s->height <= 0)
		return i;
	i->h = altura;
	i->w = (int)roundf(altura * s->width / s->height);
	std::vector<unsigned char> px((size_t)i->w * i->h * 4);
	NSVGrasterizer* t = nsvgCreateRasterizer();
	nsvgRasterize(t, s, 0, 0, std::min(i->h / s->height, i->w / s->width), px.data(), i->w, i->h, i->w * 4);
	nsvgDeleteRasterizer(t);
	nsvgDelete(s);
	i->tex = textura(i->w, i->h, px.data());
	return i;
}

void imagem(const Imagem& i, float x, float y, float w, float h, uint32_t cor)
{
	const uint32_t c = converte(cor);
	const float x0 = roundf(x), y0 = roundf(y), x1 = x0 + roundf(w), y1 = y0 + roundf(h);
	const Vertice v[4] = { { x0, y0, 0, 0, c }, { x0, y1, 0, 1, c }, { x1, y0, 1, 0, c }, { x1, y1, 1, 1, c } };
	faixa(v, 4, i.tex);
}

void moldura(const Imagem& i, float x, float y, float w, float h)
{
	const float C = 16;
	const float px[4] = { x, x + C, x + w - C, x + w }, py[4] = { y, y + C, y + h - C, y + h };
	const float tx[4] = { 0, C / i.w, 1 - C / i.w, 1 }, ty[4] = { 0, C / i.h, 1 - C / i.h, 1 };
	Vertice v[6 * 9];
	int n = 0;
	for(int l = 0; l < 3; l++)
		for(int c = 0; c < 3; c++)
		{
			const Vertice q[4] = {
				{ roundf(px[c]), roundf(py[l]), tx[c], ty[l], 0xFFFFFFFF },
				{ roundf(px[c]), roundf(py[l + 1]), tx[c], ty[l + 1], 0xFFFFFFFF },
				{ roundf(px[c + 1]), roundf(py[l]), tx[c + 1], ty[l], 0xFFFFFFFF },
				{ roundf(px[c + 1]), roundf(py[l + 1]), tx[c + 1], ty[l + 1], 0xFFFFFFFF } };
			// primeiro e último repetidos: as nove partes saem numa faixa só
			for(int k : { 0, 0, 1, 2, 3, 3 })
				v[n++] = q[k];
		}
	faixa(v, n, i.tex);
}

} // Desenho
