#include "base.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

void registra(const char* formato, ...)
{
	va_list a;
	va_start(a, formato);
	fputs("launcher: ", stderr);
	vfprintf(stderr, formato, a);
	fputc('\n', stderr);
	va_end(a);
}

unsigned int proximoCaractere(const std::string& s, size_t& i)
{
	const unsigned char c = s[i++];
	int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
	unsigned int r = n == 3 ? c & 0x07 : n == 2 ? c & 0x0F : n == 1 ? c & 0x1F : c;
	while(n-- > 0 && i < s.size() && ((unsigned char)s[i] & 0xC0) == 0x80)
		r = r << 6 | ((unsigned char)s[i++] & 0x3F);
	return r;
}

void tiraUltimo(std::string& s)
{
	while(!s.empty())
	{
		const bool continuacao = ((unsigned char)s.back() & 0xC0) == 0x80;
		s.pop_back();
		if(!continuacao)
			break;
	}
}

std::string maiusculas(const std::string& s)
{
	std::string r = s;
	for(size_t i = 0; i < r.size(); i++)
	{
		const unsigned char c = r[i];
		if(c >= 'a' && c <= 'z')
			r[i] = c - 32;
		else if(c == 0xC3 && i + 1 < r.size())
		{
			// U+00E0..U+00FE (menos o sinal de divisão) viram U+00C0..U+00DE
			const unsigned char d = r[++i];
			if(d >= 0xA0 && d <= 0xBE && d != 0xB7)
				r[i] = d - 0x20;
		}
	}
	return r;
}

std::string apara(const std::string& s)
{
	const char* ESPACOS = " \t\r\n";
	const size_t a = s.find_first_not_of(ESPACOS);
	return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(ESPACOS) - a + 1);
}

std::vector<std::string> separa(const std::string& s, char c)
{
	std::vector<std::string> r;
	size_t i = 0, j;
	while((j = s.find(c, i)) != std::string::npos)
	{
		r.push_back(s.substr(i, j - i));
		i = j + 1;
	}
	r.push_back(s.substr(i));
	return r;
}

bool existe(const std::string& caminho)
{
	struct stat st;
	return stat(caminho.c_str(), &st) == 0;
}

bool ehArquivo(const std::string& caminho)
{
	struct stat st;
	return stat(caminho.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool le(const std::string& caminho, std::string& conteudo)
{
	conteudo.clear();
	FILE* f = fopen(caminho.c_str(), "rb");
	if(!f)
		return false;
	char b[16384];
	size_t n;
	while((n = fread(b, 1, sizeof(b), f)) > 0)
		conteudo.append(b, n);
	fclose(f);
	return true;
}

bool grava(const std::string& caminho, const std::string& conteudo)
{
	criaPastas(pastaDe(caminho));
	const std::string novo = caminho + ".novo";
	FILE* f = fopen(novo.c_str(), "wb");
	if(!f)
	{
		registra("não foi possível gravar %s", caminho.c_str());
		return false;
	}
	bool ok = fwrite(conteudo.data(), 1, conteudo.size(), f) == conteudo.size();
	ok = fflush(f) == 0 && ok;
	// sem isto, faltar energia logo depois pode deixar o arquivo vazio
	ok = fdatasync(fileno(f)) == 0 && ok;
	ok = fclose(f) == 0 && ok;
	if(ok && rename(novo.c_str(), caminho.c_str()) == 0)
		return true;
	unlink(novo.c_str());
	registra("não foi possível gravar %s", caminho.c_str());
	return false;
}

void criaPastas(const std::string& caminho)
{
	for(size_t i = 1; i <= caminho.size(); i++)
		if(i == caminho.size() || caminho[i] == '/')
			mkdir(caminho.substr(0, i).c_str(), 0755);
}

std::string pastaDe(const std::string& caminho)
{
	const size_t p = caminho.rfind('/');
	return p == std::string::npos ? "." : p == 0 ? "/" : caminho.substr(0, p);
}

std::string semExtensao(const std::string& caminho)
{
	const size_t p = caminho.rfind('/');
	const std::string nome = p == std::string::npos ? caminho : caminho.substr(p + 1);
	const size_t e = nome.rfind('.');
	return e == std::string::npos || e == 0 ? nome : nome.substr(0, e);
}

std::string ambiente(const char* nome, const std::string& padrao)
{
	const char* v = getenv(nome);
	return v && *v ? v : padrao;
}
