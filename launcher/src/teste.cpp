// Roda o launcher sem TV nem controle, com o tempo simulado, e fotografa a tela. Serve para comparar imagens
// e para procurar defeitos. Uso: teste-launcher PASTA "roteiro"
//   a b x y lb rb start select up down left right    toca no botão do controle (k:enter k:back k:menu k:up...: no remoto)
//   aperta:X solta:X segura:X:0.5                    sem soltar; soltando; segurando pelo tempo dado
//   +0.3        deixa o tempo passar (segundos)
//   @nome       espera as imagens carregarem e grava PASTA/nome.ppm
//   ~           espera o programa que está rodando (Wi-Fi, atualização) terminar
//   hora:21:07  relógio da tela inicial
//   desliga     tira o controle; liga: põe de volta
//   reabre      fecha e abre de novo, como na volta de um jogo
//   roda:ARQUIVO  executa um script, para mexer nos arquivos com o launcher aberto
//   macaco:500:1  500 botões sorteados (semente 1)
#include "base.h"
#include "desenho.h"
#include "launcher.h"
#include <csignal>
#include <cstdlib>
#include <linux/input-event-codes.h>
#include <map>
#include <poll.h>
#include <random>
#include <unistd.h>

static int64_t relogio = 1000000;
int64_t agoraMs() { return relogio; }

struct Teste
{
	std::unique_ptr<Tela> tela;
	std::string pasta;
	int quadros = 0;

	Entrada::Aparelho *controle = nullptr, *remoto = nullptr;

	Entrada::Aparelho* liga(bool ehControle)
	{
		auto a = std::make_unique<Entrada::Aparelho>();
		a->controle = ehControle;
		a->caminho = ehControle ? "/teste/controle" : "/teste/remoto";
		a->nome = ehControle ? "Microsoft Xbox Series S|X Controller" : "nec-2g4-remote";
		a->id = ehControle ? "045e:0b12" : "0001:0001";
		if(!ehControle || !Launcher::entrada->salvo(a->id, a->mapa))
			a->mapa = Entrada::padrao(*a);
		Launcher::entrada->mAparelhos.push_back(std::move(a));
		return Launcher::entrada->mAparelhos.back().get();
	}

	void abre()
	{
		Launcher::saida = Launcher::CONTINUA;
		Launcher::inicia();
		remoto = liga(false);
		controle = liga(true);
	}

	bool pronto(int fd)
	{
		pollfd p = { fd, POLLIN, 0 };
		return fd >= 0 && poll(&p, 1, 0) > 0;
	}

	void bombeia() // o que o laço de verdade faz entre um quadro e outro
	{
		uint64_t x;
		if(pronto(Launcher::capas->aviso()) && read(Launcher::capas->aviso(), &x, sizeof(x)) > 0)
			Launcher::redesenha();
		if(pronto(Launcher::dados.vigia()) && Launcher::dados.mudou())
			Launcher::atalhosMudaram();
		if(pronto(Launcher::topo()->descritor()))
			Launcher::topo()->chegou();
		quadros += Launcher::quadro();
	}

	void passa(int ms)
	{
		for(; ms > 0; ms -= 16)
		{
			relogio += std::min(ms, 16);
			bombeia();
		}
	}

	void tecla(const std::string& t, bool apertou)
	{
		static const std::map<std::string, int> TECLAS = { { "enter", KEY_ENTER }, { "back", KEY_BACK }, { "menu", KEY_MENU },
			{ "up", KEY_UP }, { "down", KEY_DOWN }, { "left", KEY_LEFT }, { "right", KEY_RIGHT } };
		static const std::map<std::string, int> BOTOES = { { "a", BTN_SOUTH }, { "b", BTN_EAST }, { "x", BTN_NORTH }, { "y", BTN_WEST },
			{ "lb", BTN_TL }, { "rb", BTN_TR }, { "select", BTN_SELECT }, { "start", BTN_START } };
		static const std::map<std::string, Entrada::Peca> HAT = { { "up", { true, ABS_HAT0Y, -1 } }, { "down", { true, ABS_HAT0Y, 1 } },
			{ "left", { true, ABS_HAT0X, -1 } }, { "right", { true, ABS_HAT0X, 1 } } };
		if(t.compare(0, 2, "k:") == 0)
			Launcher::entrada->evento(*remoto, { false, TECLAS.at(t.substr(2)), 1 }, apertou);
		else if(controle && BOTOES.count(t))
			Launcher::entrada->evento(*controle, { false, BOTOES.at(t), 1 }, apertou);
		else if(controle)
			Launcher::entrada->evento(*controle, HAT.at(t), apertou);
	}

	void toca(const std::string& t, int ms = 60)
	{
		tecla(t, true);
		passa(ms);
		tecla(t, false);
	}

	void foto(const std::string& nome)
	{
		passa(50); // o primeiro quadro é que pede as imagens
		for(int i = 0; i < 2000 && Launcher::capas->ocupada(); i++)
		{
			usleep(2000);
			bombeia();
		}
		passa(200);
		Launcher::redesenha();
		Launcher::quadro();
		tela->grava(pasta + "/" + nome + ".ppm");
	}

	void espera()
	{
		for(int i = 0; i < 1000 && Launcher::topo()->descritor() >= 0; i++)
		{
			usleep(10000);
			passa(16);
		}
		passa(100);
	}

	void fechou() // abriu um atalho ou mandou sair: conta o que faria e volta
	{
		std::string nome, comando;
		if(Launcher::saida == Launcher::ABRE_ATALHO && le(Dados::pastaVolatil() + "/nome", nome) && le(Dados::pastaVolatil() + "/comando", comando))
			printf("abre: %s -> %s\n", apara(nome).c_str(), apara(comando).c_str());
		else
			printf("sai: %d\n", Launcher::saida);
		Launcher::termina();
		abre();
	}

	void macaco(int n, unsigned int semente)
	{
		std::mt19937 r(semente);
		static const char* TODAS[] = { "up", "down", "left", "right", "up", "down", "left", "right", "a", "a", "b", "x", "y", "lb", "rb", "start", "select",
			"k:enter", "k:back", "k:up", "k:down", "k:menu" };
		for(int i = 0; i < n; i++)
		{
			const std::string t = TODAS[r() % (sizeof(TODAS) / sizeof(TODAS[0]))];
			toca(t, r() % 12 == 0 ? 1500 : 30);
			passa(r() % 200);
			if(r() % 6 == 0)
				espera();
			if(Launcher::saida != Launcher::CONTINUA)
				fechou();
		}
	}

	void faz(const std::string& p)
	{
		const std::vector<std::string> c = separa(p, ':');
		const size_t doisPontos = p.find(':');
		if(p[0] == '+')
			passa((int)(atof(p.c_str() + 1) * 1000));
		else if(p[0] == '@')
			foto(p.substr(1));
		else if(p == "~")
			espera();
		else if(p == "reabre")
		{
			Launcher::dados.gravaMemoria();
			Launcher::termina();
			abre();
		}
		else if(p == "desliga")
		{
			Launcher::entrada->fecha(controle->caminho);
			controle = nullptr;
			Launcher::redesenha();
			passa(100);
		}
		else if(p == "liga")
			controle = liga(true);
		else if(c[0] == "hora")
		{
			Launcher::hora = p.substr(5);
			Launcher::redesenha();
		}
		else if(c[0] == "roda")
		{
			if(system(p.substr(5).c_str()) != 0)
				printf("falhou: %s\n", p.c_str());
			passa(100);
		}
		else if(c[0] == "macaco")
			macaco(atoi(c[1].c_str()), atoi(c[2].c_str()));
		else if(c[0] == "aperta" || c[0] == "solta")
		{
			tecla(p.substr(doisPontos + 1), c[0] == "aperta");
			passa(16);
		}
		else if(c[0] == "segura")
		{
			toca(p.substr(doisPontos + 1, p.rfind(':') - doisPontos - 1), (int)(atof(c.back().c_str()) * 1000));
			passa(200);
		}
		else
		{
			toca(p);
			passa(450);
		}
	}
};

int main(int argc, char** argv)
{
	if(argc < 3)
	{
		fprintf(stderr, "uso: %s PASTA \"roteiro\"\n", argv[0]);
		return 2;
	}
	signal(SIGPIPE, SIG_IGN);
	Teste t;
	t.pasta = argv[1];
	const std::vector<std::string> tamanho = separa(ambiente("TELA", "1920x1080"), 'x');
	t.tela = Tela::memoria(atoi(tamanho[0].c_str()), atoi(tamanho.back().c_str()));
	if(!t.tela)
		return 1;
	criaPastas(t.pasta);
	Desenho::inicia(t.tela->largura(), t.tela->altura());
	Launcher::hora = "00:00";
	t.abre();
	t.passa(600);
	for(const std::string& p : separa(argv[2], ' '))
		if(!p.empty())
		{
			t.faz(p);
			if(Launcher::saida != Launcher::CONTINUA)
				t.fechou();
		}
	printf("%d quadros em %.1f s\n", t.quadros, (relogio - 1000000) / 1000.0);
	Launcher::termina();
	return 0;
}
