#include "entrada.h"

#include "base.h"
#include "dados.h"
#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

static const char* NOMES[QUANTAS_ACOES] = { "", "cima", "baixo", "esquerda", "direita", "a", "b", "x", "y", "lb", "rb", "start", "select" };
static const float CURSO = 0.7f; // quanto do curso do analógico conta como direcional apertado

std::string Entrada::Peca::nome() const
{
	if(!eixo) // os controles usam faixas próprias de códigos: conta a partir do começo delas
		return "BOTÃO " + std::to_string(codigo >= BTN_TRIGGER_HAPPY ? codigo - BTN_TRIGGER_HAPPY + 16 : codigo >= BTN_GAMEPAD ? codigo - BTN_GAMEPAD :
			codigo >= BTN_JOYSTICK ? codigo - BTN_JOYSTICK : codigo);
	if(codigo >= ABS_HAT0X && codigo <= ABS_HAT3Y)
		return std::string("DIRECIONAL ") + ((codigo - ABS_HAT0X) % 2 ? (sentido < 0 ? "CIMA" : "BAIXO") : (sentido < 0 ? "ESQUERDA" : "DIREITA"));
	return "EIXO " + std::to_string(codigo) + (sentido < 0 ? " -" : " +");
}

Entrada::Entrada()
{
	mVigia = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
	// o udev acerta as permissões depois de criar o arquivo: por isso o IN_ATTRIB
	inotify_add_watch(mVigia, "/dev/input", IN_CREATE | IN_ATTRIB | IN_DELETE);
	procura();
}

Entrada::~Entrada()
{
	for(auto& a : mAparelhos)
		close(a->fd);
	close(mVigia);
}

void Entrada::procura()
{
	DIR* d = opendir("/dev/input");
	if(!d)
		return;
	std::vector<std::string> nomes;
	while(dirent* e = readdir(d))
		if(!strncmp(e->d_name, "event", 5))
			nomes.push_back(e->d_name);
	closedir(d);
	std::sort(nomes.begin(), nomes.end(), [](const std::string& a, const std::string& b) { return atoi(&a[5]) < atoi(&b[5]); });
	for(auto& n : nomes)
		abre("/dev/input/" + n);
}

static bool tem(const unsigned long* mapa, int bit)
{
	const int L = sizeof(long) * 8;
	return mapa[bit / L] >> (bit % L) & 1;
}

void Entrada::abre(const std::string& caminho)
{
	for(auto& a : mAparelhos)
		if(a->caminho == caminho)
			return;
	const int fd = open(caminho.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if(fd < 0)
		return;

	unsigned long teclas[KEY_CNT / (sizeof(long) * 8) + 1] = {}, eixos[ABS_CNT / (sizeof(long) * 8) + 1] = {};
	ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(teclas)), teclas);
	ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(eixos)), eixos);
	auto a = std::make_unique<Aparelho>();
	for(int b = BTN_JOYSTICK; b < BTN_DIGI && !a->controle; b++)
		a->controle = tem(teclas, b);
	for(int b = BTN_TRIGGER_HAPPY; b <= BTN_TRIGGER_HAPPY40 && !a->controle; b++)
		a->controle = tem(teclas, b);
	if(!a->controle && !tem(teclas, KEY_UP) && !tem(teclas, KEY_ENTER) && !tem(teclas, KEY_OK) && !tem(teclas, KEY_BACK))
	{
		close(fd); // mouse, sensor, botão de ligar...
		return;
	}

	char nome[128] = "";
	ioctl(fd, EVIOCGNAME(sizeof(nome) - 1), nome);
	input_id id = {};
	ioctl(fd, EVIOCGID, &id);
	char hex[16];
	snprintf(hex, sizeof(hex), "%04x:%04x", id.vendor, id.product);
	a->fd = fd;
	a->caminho = caminho;
	a->nome = nome;
	a->id = hex;
	if(a->controle)
		for(int e = 0; e < ABS_CNT; e++)
		{
			input_absinfo i = {};
			if(!tem(eixos, e) || e >= ABS_MT_SLOT || ioctl(fd, EVIOCGABS(e), &i) || i.maximum <= i.minimum)
				continue;
			// gatilho: em repouso fica no começo do curso; analógico, no meio
			const bool hat = e >= ABS_HAT0X && e <= ABS_HAT3Y;
			const bool gatilho = !hat && i.minimum >= 0 && i.value - i.minimum < (i.maximum - i.minimum) / 5;
			a->eixos[e] = { i.minimum, i.maximum, gatilho, 0 };
		}
	if(!a->controle || !salvo(a->id, a->mapa))
		a->mapa = padrao(*a);
	registra("%s: %s (%s)", a->controle ? "controle" : "teclado", nome, hex);
	mAparelhos.push_back(std::move(a));
}

void Entrada::fecha(const std::string& caminho)
{
	for(size_t i = 0; i < mAparelhos.size(); i++)
		if(mAparelhos[i]->caminho == caminho)
		{
			// desligado com algo apertado: solta, para o cursor não ficar andando sozinho
			Aparelho& a = *mAparelhos[i];
			const std::set<Peca> presas = a.apertadas;
			for(const Peca& p : presas)
				evento(a, p, false);
			registra("desligado: %s", a.nome.c_str());
			close(a.fd);
			mAparelhos.erase(mAparelhos.begin() + i);
			return;
		}
}

std::vector<int> Entrada::descritores() const
{
	std::vector<int> r = { mVigia };
	for(auto& a : mAparelhos)
		r.push_back(a->fd);
	return r;
}

void Entrada::evento(Aparelho& a, const Peca& p, bool apertou)
{
	// só conta o que foi apertado depois de aberto: o botão que fechou o jogo não abre nada aqui
	if(apertou ? !a.apertadas.insert(p).second : !a.apertadas.erase(p))
		return;
	if(bruto)
	{
		bruto(a, p, apertou);
		return;
	}
	const auto it = a.mapa.find(p);
	if(it != a.mapa.end())
		avisa(it->second, apertou);
}

void Entrada::processa(int fd)
{
	if(fd == mVigia)
	{
		alignas(inotify_event) char b[4096];
		ssize_t n;
		while((n = read(mVigia, b, sizeof(b))) > 0)
			for(char* p = b; p < b + n; )
			{
				const inotify_event* e = (const inotify_event*)p;
				if(e->len && !strncmp(e->name, "event", 5))
				{
					if(e->mask & IN_DELETE)
						fecha(std::string("/dev/input/") + e->name);
					else
						abre(std::string("/dev/input/") + e->name);
				}
				p += sizeof(inotify_event) + e->len;
			}
		return;
	}

	// procura de novo a cada volta: um aviso pode levar a fechar aparelhos
	auto acha = [this, fd]() -> Aparelho* {
		for(auto& a : mAparelhos)
			if(a->fd == fd)
				return a.get();
		return nullptr;
	};
	input_event ev[64];
	while(Aparelho* a = acha())
	{
		const ssize_t n = read(fd, ev, sizeof(ev));
		if(n < 0 && errno == EINTR)
			continue;
		if(n < 0 && errno != EAGAIN)
			fecha(std::string(a->caminho));
		if(n <= 0)
			return;
		for(size_t i = 0; i < n / sizeof(input_event) && (a = acha()); i++)
		{
			const input_event& e = ev[i];
			if(e.type == EV_KEY && e.value != 2)
				evento(*a, { false, e.code, 1 }, e.value != 0);
			else if(e.type == EV_ABS)
			{
				const auto it = a->eixos.find(e.code);
				if(it == a->eixos.end())
					continue;
				Aparelho::Eixo& x = it->second;
				float v;
				if(x.gatilho)
					v = (float)(e.value - x.min) / (x.max - x.min);
				else
					v = 2.0f * (e.value - x.min) / (x.max - x.min) - 1;
				const int novo = v > CURSO ? 1 : v < -CURSO ? -1 : 0, velho = x.estado;
				if(novo == velho)
					continue;
				x.estado = novo;
				if(velho)
					evento(*a, { true, e.code, velho }, false);
				if(novo && (a = acha()))
					evento(*a, { true, e.code, novo }, true);
			}
			else if(e.type == EV_SYN && e.code == SYN_DROPPED)
			{
				// perdeu eventos: solta tudo, porque pode ter perdido justamente quem soltou
				const std::set<Peca> presas = a->apertadas;
				for(const Peca& p : presas)
					if((a = acha()))
						evento(*a, p, false);
				if((a = acha()))
					for(auto& x : a->eixos)
						x.second.estado = 0;
			}
		}
	}
}

Entrada::Mapa Entrada::padrao(const Aparelho& a)
{
	Mapa m;
	auto tecla = [&m](int codigo, Acao acao) { m[{ false, codigo, 1 }] = acao; };
	if(!a.controle)
	{
		for(int c : { KEY_ENTER, KEY_KPENTER, KEY_OK, KEY_SELECT }) tecla(c, BOTAO_A);
		for(int c : { KEY_BACK, KEY_ESC, KEY_EXIT }) tecla(c, BOTAO_B);
		for(int c : { KEY_MENU, KEY_COMPOSE, KEY_F1 }) tecla(c, START);
		tecla(KEY_F2, SELECT);
		tecla(KEY_UP, CIMA);
		tecla(KEY_DOWN, BAIXO);
		tecla(KEY_LEFT, ESQUERDA);
		tecla(KEY_RIGHT, DIREITA);
		tecla(KEY_PAGEUP, BOTAO_LB);
		tecla(KEY_PAGEDOWN, BOTAO_RB);
		return m;
	}

	// posições do padrão de controles do Linux (Xbox, PlayStation, 8BitDo...)
	const bool nintendo = a.id.compare(0, 4, "057e") == 0; // A à direita e B embaixo
	tecla(BTN_SOUTH, nintendo ? BOTAO_B : BOTAO_A);
	tecla(BTN_EAST, nintendo ? BOTAO_A : BOTAO_B);
	tecla(BTN_NORTH, BOTAO_X);
	tecla(BTN_WEST, BOTAO_Y);
	tecla(BTN_TL, BOTAO_LB);
	tecla(BTN_TR, BOTAO_RB);
	tecla(BTN_SELECT, SELECT);
	tecla(BTN_START, START);
	tecla(BTN_DPAD_UP, CIMA);
	tecla(BTN_DPAD_DOWN, BAIXO);
	tecla(BTN_DPAD_LEFT, ESQUERDA);
	tecla(BTN_DPAD_RIGHT, DIREITA);
	for(int e : { ABS_HAT0X, ABS_X, ABS_RX })
	{
		m[{ true, e, -1 }] = ESQUERDA;
		m[{ true, e, 1 }] = DIREITA;
	}
	for(int e : { ABS_HAT0Y, ABS_Y, ABS_RY })
	{
		m[{ true, e, -1 }] = CIMA;
		m[{ true, e, 1 }] = BAIXO;
	}
	return m;
}

Entrada::Aparelho* Entrada::acha(const std::string& caminho)
{
	for(auto& a : mAparelhos)
		if(a->caminho == caminho)
			return a.get();
	return nullptr;
}

int Entrada::controles() const
{
	int n = 0;
	for(auto& a : mAparelhos)
		n += a->controle;
	return n;
}

int Entrada::numero(const Aparelho& alvo) const
{
	int n = 0;
	for(auto& a : mAparelhos)
	{
		n += a->controle;
		if(a.get() == &alvo)
			break;
	}
	return n;
}

// controles.conf: "[045e:0b12] nome" e uma linha "acao = tecla 304" ou "acao = eixo 17 -1" por peça
bool Entrada::salvo(const std::string& id, Mapa& m)
{
	std::string texto;
	if(!le(Dados::pastaConf() + "/controles.conf", texto))
		return false;
	Mapa r;
	bool dentro = false;
	for(const std::string& bruta : separa(texto, '\n'))
	{
		const std::string l = apara(bruta);
		if(l[0] == '[')
			dentro = l.compare(1, id.size() + 1, id + "]") == 0;
		const size_t igual = l.find('=');
		if(!dentro || igual == std::string::npos)
			continue;
		const std::string nome = apara(l.substr(0, igual));
		char tipo[8] = "";
		int codigo = 0, sentido = 1;
		if(sscanf(l.c_str() + igual + 1, " %7s %d %d", tipo, &codigo, &sentido) < 2)
			continue;
		for(int k = 1; k < QUANTAS_ACOES; k++)
			if(nome == NOMES[k])
				r[{ !strcmp(tipo, "eixo"), codigo, sentido < 0 ? -1 : 1 }] = (Acao)k;
	}
	if(r.empty())
		return false;
	m = r;
	return true;
}

void Entrada::usaMapa(Aparelho& a, const Mapa& m)
{
	a.mapa = m;
	a.apertadas.clear();
	for(auto& o : mAparelhos) // outro controle do mesmo modelo
		if(o->controle && o->id == a.id)
			o->mapa = m;

	const std::string arquivo = Dados::pastaConf() + "/controles.conf";
	std::string texto, novo;
	le(arquivo, texto);
	bool pula = false;
	for(const std::string& l : separa(texto, '\n'))
	{
		if(apara(l)[0] == '[')
			pula = apara(l).compare(1, a.id.size() + 1, a.id + "]") == 0;
		if(!pula && !(apara(l).empty() && (novo.empty() || novo.compare(novo.size() - 1, 1, "\n") != 0)))
			novo += l + "\n";
	}
	while(novo.size() > 1 && novo.compare(novo.size() - 2, 2, "\n\n") == 0)
		novo.pop_back();
	if(!apara(novo).empty())
		novo += "\n";
	else
		novo = "# Controles configurados pelo menu do launcher (CONFIGURAR CONTROLE).\n\n";
	novo += "[" + a.id + "] " + a.nome + "\n";
	for(auto& p : m)
		novo += std::string(NOMES[p.second]) + " = " + (p.first.eixo ? "eixo " : "tecla ") + std::to_string(p.first.codigo) +
			(p.first.eixo ? (p.first.sentido < 0 ? " -1" : " 1") : "") + "\n";
	grava(arquivo, novo);
}
