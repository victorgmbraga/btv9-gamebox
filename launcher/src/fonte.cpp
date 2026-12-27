#include "fonte.h"

#include "base.h"
#include "recursos.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <algorithm>
#include <cmath>

static FT_Library biblioteca;

// letras que a Figtree não tem (nomes de rede Wi-Fi em outros alfabetos)
static FT_Face reserva()
{
	static FT_Face f = nullptr;
	static bool tentou = false;
	if(!tentou)
	{
		tentou = true;
		if(FT_New_Face(biblioteca, "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 0, &f))
			f = nullptr;
	}
	return f;
}

static FT_Face rosto(Fonte::Peso p)
{
	static FT_Face faces[2];
	if(!biblioteca && FT_Init_FreeType(&biblioteca))
	{
		registra("FreeType não iniciou");
		exit(1);
	}
	if(!faces[p])
	{
		const Recurso& r = recurso(p == Fonte::SEMI ? "Figtree-SemiBold.ttf" : "Figtree-Medium.ttf");
		if(FT_New_Memory_Face(biblioteca, r.dados, (FT_Long)r.tamanho, 0, &faces[p]))
		{
			registra("fonte não abriu");
			exit(1);
		}
	}
	return faces[p];
}

static std::map<std::pair<int, int>, std::unique_ptr<Fonte>> fontes;

Fonte& Fonte::pega(int tamanho, Peso peso)
{
	auto& f = fontes[{ tamanho, peso }];
	if(!f)
		f.reset(new Fonte(tamanho, peso));
	return *f;
}

Fonte& Fonte::desenho(float px, Peso peso)
{
	return pega((int)(Desenho::u(px) + 0.5f), peso);
}

void Fonte::esquece() { fontes.clear(); }

Fonte::Fonte(int tamanho, Peso peso) : mTamanho(tamanho), mPeso(peso)
{
	mTexW = tamanho <= 64 ? 1024 : 2048;
	mTexH = tamanho <= 48 ? 256 : 512;
	const std::vector<unsigned char> vazio((size_t)mTexW * mTexH);
	glGenTextures(1, &mTex);
	glBindTexture(GL_TEXTURE_2D, mTex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, mTexW, mTexH, 0, GL_ALPHA, GL_UNSIGNED_BYTE, vazio.data());
	for(unsigned int c = 32; c < 128; c++) // a altura da linha sai da maior destas
		letra(c);
}

Fonte::~Fonte()
{
	glDeleteTextures(1, &mTex);
}

const Fonte::Letra& Fonte::letra(unsigned int c)
{
	const auto it = mLetras.find(c);
	if(it != mLetras.end())
		return it->second;

	Letra& l = mLetras[c] = Letra();
	FT_Face f = rosto(mPeso);
	if(!FT_Get_Char_Index(f, c) && reserva() && FT_Get_Char_Index(reserva(), c))
		f = reserva();
	FT_Set_Pixel_Sizes(f, 0, mTamanho);
	if(FT_Load_Char(f, c, FT_LOAD_RENDER))
		return l;
	const FT_GlyphSlot g = f->glyph;
	l.avanco = g->metrics.horiAdvance / 64.0f;
	l.bx = g->metrics.horiBearingX / 64.0f;
	l.by = g->metrics.horiBearingY / 64.0f;
	const int w = g->bitmap.width, h = g->bitmap.rows;
	if(w <= 0 || h <= 0)
		return l;
	if(mX + w + 1 > mTexW)
	{
		mX = 0;
		mY += mLinha + 1;
		mLinha = 0;
	}
	if(mX + w + 1 > mTexW || mY + h + 1 > mTexH)
		return l; // textura cheia (centenas de letras diferentes): fica o espaço em branco
	// linha a linha: o bitmap pode ter sobra no fim de cada uma
	std::vector<unsigned char> px((size_t)w * h);
	for(int y = 0; y < h; y++)
		std::copy_n(g->bitmap.buffer + y * g->bitmap.pitch, w, &px[(size_t)y * w]);
	glBindTexture(GL_TEXTURE_2D, mTex);
	glTexSubImage2D(GL_TEXTURE_2D, 0, mX, mY, w, h, GL_ALPHA, GL_UNSIGNED_BYTE, px.data());
	l.w = w;
	l.h = h;
	l.u = (float)mX / mTexW;
	l.v = (float)mY / mTexH;
	l.tu = (float)w / mTexW;
	l.tv = (float)h / mTexH;
	mX += w + 1;
	mLinha = std::max(mLinha, h);
	if(c < 128)
		mMaior = std::max(mMaior, h);
	return l;
}

float Fonte::alturaLetra() { return (float)letra('S').h; }

float Fonte::mede(const std::string& s)
{
	float maior = 0, w = 0;
	for(size_t i = 0; i < s.size(); )
	{
		const unsigned int c = proximoCaractere(s, i);
		if(c == '\n')
			w = 0;
		else
			maior = std::max(maior, w += letra(c).avanco);
	}
	return maior;
}

std::string Fonte::cabe(const std::string& s, float w)
{
	if(mede(s) <= w)
		return s;
	std::string t = s;
	while(!t.empty())
	{
		tiraUltimo(t);
		while(!t.empty() && (t.back() == ' ' || t.back() == '-'))
			t.pop_back();
		if(mede(t + "...") <= w)
			break;
	}
	return t + "...";
}

std::string Fonte::quebra(const std::string& s, float w)
{
	std::string r;
	for(const std::string& linha : separa(s, '\n'))
	{
		if(!r.empty())
			r += '\n';
		std::string atual;
		for(const std::string& palavra : separa(linha, ' '))
		{
			const std::string junto = atual.empty() ? palavra : atual + ' ' + palavra;
			if(atual.empty() || mede(junto) <= w)
				atual = junto;
			else
			{
				r += atual + '\n';
				atual = palavra;
			}
			// palavra sozinha maior que a largura: corta no meio
			while(mede(atual) > w)
			{
				std::string pedaco = atual;
				do tiraUltimo(pedaco); while(!pedaco.empty() && mede(pedaco) > w);
				if(pedaco.empty())
					break;
				r += pedaco + '\n';
				atual = atual.substr(pedaco.size());
			}
		}
		r += atual;
	}
	return r;
}

Texto Fonte::escreve(const std::string& s, float w, Alinha a)
{
	Texto t;
	t.fonte = this;
	const float base = (altura() + letra('S').by) / 2;
	int n = 0;
	for(const std::string& linha : separa(s, '\n'))
	{
		const float larg = mede(linha), sobra = w > 0 ? w - larg : 0;
		float x = a == CENTRO ? sobra / 2 : a == DIREITA ? sobra : 0;
		const float y = base + n++ * altura();
		t.w = std::max(t.w, larg);
		for(size_t i = 0; i < linha.size(); )
		{
			const Letra& l = letra(proximoCaractere(linha, i));
			if(l.w)
			{
				const float x0 = roundf(x + l.bx), y0 = roundf(y - l.by), x1 = roundf(x + l.bx + l.w), y1 = roundf(y - l.by + l.h);
				const Desenho::Vertice q[4] = { { x0, y0, l.u, l.v, 0 }, { x0, y1, l.u, l.v + l.tv, 0 },
					{ x1, y0, l.u + l.tu, l.v, 0 }, { x1, y1, l.u + l.tu, l.v + l.tv, 0 } };
				for(int k : { 0, 0, 1, 2, 3, 3 }) // pontas repetidas: o texto todo sai numa faixa só
					t.v.push_back(q[k]);
			}
			x += l.avanco;
		}
	}
	t.h = n * altura();
	return t;
}

void Texto::desenha(float x, float y, uint32_t cor, int menos) const
{
	if(v.size() <= (size_t)menos * 6)
		return;
	static std::vector<Desenho::Vertice> pronto;
	pronto.assign(v.begin(), v.end() - menos * 6); // 6 vértices por letra
	const uint32_t c = Desenho::converte(cor);
	x = roundf(x);
	y = roundf(y);
	for(auto& p : pronto)
	{
		p.x += x;
		p.y += y;
		p.cor = c;
	}
	Desenho::letras(pronto.data(), (int)pronto.size(), fonte->mTex);
}
