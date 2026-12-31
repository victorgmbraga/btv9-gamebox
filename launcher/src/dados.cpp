#include "dados.h"

#include "base.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <sys/inotify.h>
#include <unistd.h>

static const size_t MAX_RECENTES = 20;

static std::string casa() { return ambiente("HOME", "/"); }
std::string Dados::pastaConf() { return ambiente("XDG_CONFIG_HOME", casa() + "/.config") + "/btv9-launcher"; }
std::string Dados::pastaEstado() { return ambiente("XDG_STATE_HOME", casa() + "/.local/state") + "/btv9-launcher"; }
std::string Dados::pastaVolatil() { return ambiente("RUNTIME_DIRECTORY", "/run/btv9-launcher"); }

// O último arquivo citado no comando é o jogo: a imagem padrão fica em media/<nome dele>.png, ao lado.
static std::string imagemPadrao(const std::string& comando)
{
	std::string arquivo = ehArquivo(comando) ? comando : "", palavra;
	char aspas = 0;
	bool tem = false;
	for(size_t i = 0; arquivo != comando && i <= comando.size(); i++)
	{
		const char c = i < comando.size() ? comando[i] : ' ';
		if(aspas ? c == aspas : c == '"' || c == '\'')
		{
			aspas = aspas ? 0 : c;
			tem = true;
		}
		else if(c == '\\' && aspas != '\'' && i + 1 < comando.size())
			palavra += comando[++i];
		else if(aspas || (c != ' ' && c != '\t'))
			palavra += c;
		else if(tem || !palavra.empty())
		{
			if(ehArquivo(palavra))
				arquivo = palavra;
			palavra.clear();
			tem = false;
		}
	}
	return arquivo.empty() ? "" : pastaDe(arquivo) + "/media/" + semExtensao(arquivo) + ".png";
}

// Chave da ordem alfabética: sem diferença entre maiúsculas e minúsculas nem entre letras com e sem acento.
static std::string ordem(const std::string& nome)
{
	static const char SEM_ACENTO[] = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUY"; // U+00C0..U+00DD
	const std::string m = maiusculas(nome);
	std::string r;
	for(size_t i = 0; i < m.size(); )
	{
		const size_t comeco = i;
		const unsigned int c = proximoCaractere(m, i);
		if(c >= 0xC0 && c <= 0xDD)
			r += SEM_ACENTO[c - 0xC0];
		else
			r += m.substr(comeco, i - comeco);
	}
	return r;
}

void Dados::leAtalhos()
{
	apps.clear();
	jogos.clear();
	const std::string arquivo = pastaConf() + "/atalhos.conf";
	std::string texto;
	if(!le(arquivo, texto))
	{
		registra("sem atalhos: %s não existe", arquivo.c_str());
		return;
	}
	bool inicio = true; // linhas antes da primeira seção contam como tela inicial
	int n = 0;
	for(const std::string& bruta : separa(texto, '\n'))
	{
		n++;
		const std::string l = apara(bruta);
		if(l.empty() || l[0] == '#')
			continue;
		if(l[0] == '[' && l.back() == ']')
		{
			const std::string m = maiusculas(apara(l.substr(1, l.size() - 2)));
			inicio = m == "INÍCIO" || m == "INICIO";
			continue;
		}
		const std::vector<std::string> campos = separa(l, '|');
		Atalho a;
		a.nome = apara(campos[0]);
		if(campos.size() > 1)
			a.comando = apara(campos[1]);
		if(campos.size() > 2)
			a.imagem = apara(campos[2]);
		if(campos.size() > 3 || a.nome.empty() || a.comando.empty())
		{
			registra("atalhos.conf, linha %d ignorada: o formato é Nome | comando | imagem", n);
			continue;
		}
		if(a.imagem.empty())
			a.imagem = imagemPadrao(a.comando);
		else if(a.imagem[0] != '/')
			a.imagem = pastaConf() + "/" + a.imagem;
		if(inicio)
			apps.push_back(a);
		else if(std::none_of(jogos.begin(), jogos.end(), [&](const Atalho& o) { return o.comando == a.comando; }))
		{
			a.jogo = true;
			jogos.push_back(a);
		}
	}
	std::stable_sort(jogos.begin(), jogos.end(), [](const Atalho& a, const Atalho& b) { return ordem(a.nome) < ordem(b.nome); });
}

void Dados::carrega()
{
	leAtalhos();

	std::string texto;
	le(pastaConf() + "/ajustes.conf", texto);
	for(const std::string& l : separa(texto, '\n'))
	{
		const size_t igual = l.find('=');
		if(igual != std::string::npos && apara(l.substr(0, igual)) == "escurecer")
			escurecer = std::max(0, std::min(30, atoi(l.c_str() + igual + 1)));
	}

	mRecentes.clear();
	le(pastaEstado() + "/recentes", texto);
	for(const std::string& l : separa(texto, '\n'))
		if(!l.empty())
			mRecentes.push_back(l);

	memoria.clear();
	le(pastaVolatil() + "/estado", texto);
	for(const std::string& l : separa(texto, '\n'))
	{
		const size_t t = l.find('\t');
		if(t != std::string::npos)
			memoria[l.substr(0, t)] = l.substr(t + 1);
	}
	unlink((pastaVolatil() + "/estado").c_str()); // vale uma vez: só na volta do que foi aberto
	if(pediuInicio())
		memoria.clear();
}

int Dados::vigia()
{
	if(mVigia < 0)
	{
		criaPastas(pastaConf());
		mVigia = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
		inotify_add_watch(mVigia, pastaConf().c_str(), IN_CLOSE_WRITE | IN_MOVED_TO);
		inotify_add_watch(mVigia, pastaVolatil().c_str(), IN_CLOSE_WRITE);
	}
	return mVigia;
}

bool Dados::mudou()
{
	alignas(inotify_event) char b[4096];
	bool sim = false;
	ssize_t n;
	while((n = read(mVigia, b, sizeof(b))) > 0)
		for(char* p = b; p < b + n; )
		{
			const inotify_event* e = (const inotify_event*)p;
			sim |= e->len && !strcmp(e->name, "atalhos.conf");
			p += sizeof(inotify_event) + e->len;
		}
	if(sim)
	{
		leAtalhos();
		registra("atalhos.conf relido");
	}
	return sim;
}

bool Dados::pediuInicio() { return unlink((pastaVolatil() + "/inicio").c_str()) == 0; }

std::vector<Atalho> Dados::recentes() const
{
	std::vector<Atalho> r;
	for(const std::string& c : mRecentes)
		for(const Atalho& a : jogos)
			if(a.comando == c)
				r.push_back(a);
	return r;
}

void Dados::abriu(const Atalho& a)
{
	if(!a.jogo)
		return;
	mRecentes.erase(std::remove(mRecentes.begin(), mRecentes.end(), a.comando), mRecentes.end());
	mRecentes.insert(mRecentes.begin(), a.comando);
	if(mRecentes.size() > MAX_RECENTES)
		mRecentes.resize(MAX_RECENTES);
	std::string texto;
	for(const std::string& c : mRecentes)
		texto += c + "\n";
	grava(pastaEstado() + "/recentes", texto);
}

void Dados::gravaAjustes()
{
	grava(pastaConf() + "/ajustes.conf", "# Minutos sem uso até escurecer a tela (0 = nunca)\nescurecer = " + std::to_string(escurecer) + "\n");
}

void Dados::gravaMemoria()
{
	std::string texto;
	for(auto& m : memoria)
		texto += m.first + "\t" + m.second + "\n";
	grava(pastaVolatil() + "/estado", texto);
}
