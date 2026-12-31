#include "launcher.h"

#include "base.h"
#include "caixas.h"
#include "desenho.h"
#include "grade.h"
#include "inicio.h"
#include "menus.h"
#include <cerrno>
#include <cstring>
#include <ctime>
#include <poll.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <csignal>
#include <unistd.h>
#include <vector>

namespace Launcher
{

Dados dados;
std::unique_ptr<Capas> capas;
std::unique_ptr<Entrada> entrada;
std::string hora;
int saida = CONTINUA;

static std::vector<std::unique_ptr<Camada>> pilha, lixo; // pilha[0] = a tela
static std::shared_ptr<Desenho::Imagem> sombra;
static bool suja = true, escura = false;
static const int64_t NUNCA = INT64_MAX;
static int64_t toque;                       // último uso do controle
static int64_t ultimo = 0, marcado = NUNCA; // quadro anterior (0 = estava parado) e próximo

void inicia()
{
	dados.carrega();
	capas.reset(new Capas());
	entrada.reset(new Entrada());
	entrada->acao = acao;
	sombra = Desenho::png("scroll_gradient.png");
	toque = agoraMs();
	if(dados.memoria["tela"] == "grade")
		mostraGrade();
	else
		mostraInicio();

	std::string erro;
	const std::string arquivo = Dados::pastaVolatil() + "/erro";
	if(le(arquivo, erro) && !apara(erro).empty()) // deixado pelo launcher.sh
		abre(std::make_unique<Mensagem>("NÃO FOI POSSÍVEL ABRIR " + maiusculas(apara(erro))));
	unlink(arquivo.c_str());
}

void termina()
{
	entrada.reset();
	pilha.clear();
	lixo.clear();
	sombra.reset();
	soltaFiguras();
	capas.reset();
	Fonte::esquece();
}

static void trocaTela(std::unique_ptr<Camada> c)
{
	if(pilha.empty())
		pilha.push_back(nullptr);
	else
		lixo.push_back(std::move(pilha[0]));
	pilha[0] = std::move(c);
	suja = true;
}

void mostraInicio()
{
	dados.memoria["tela"] = "inicio";
	trocaTela(std::make_unique<Inicio>());
}

void mostraGrade()
{
	if(dados.jogos.empty()) // nenhum jogo cadastrado
		return mostraInicio();
	dados.memoria["tela"] = "grade";
	trocaTela(std::make_unique<Grade>());
}

Camada* topo() { return pilha.back().get(); }

void abre(std::unique_ptr<Camada> c)
{
	topo()->solta();
	pilha.push_back(std::move(c));
	suja = true;
}

void fecha(Camada* c)
{
	for(size_t i = 1; i < pilha.size(); i++)
		if(pilha[i].get() == c)
		{
			lixo.push_back(std::move(pilha[i]));
			pilha.erase(pilha.begin() + i);
			break;
		}
	suja = true;
}

void fechaTudo()
{
	while(pilha.size() > 1)
		fecha(topo());
}

void sai(int codigo)
{
	saida = codigo;
}

void lanca(const Atalho& a)
{
	dados.abriu(a);
	dados.gravaMemoria();
	// o launcher.sh lê o comando depois que este programa fecha e devolve a tela e a memória
	const std::string pasta = Dados::pastaVolatil();
	if(grava(pasta + "/nome", a.nome + "\n") && grava(pasta + "/comando", a.comando + "\n"))
		sai(ABRE_ATALHO);
	else
		abre(std::make_unique<Mensagem>("NÃO FOI POSSÍVEL ABRIR " + maiusculas(a.nome)));
}

void tocou() { toque = agoraMs(); }
void redesenha() { suja = true; }

static void vaiParaInicio()
{
	tocou();
	suja = true;
	escura = false;
	if(pilha.size() > 1) // uma caixa aberta pode estar no meio de alguma coisa
		return;
	dados.memoria.clear();
	mostraInicio();
}

static void atalhosMudaram()
{
	capas->esquece(); // a imagem pode ter sido trocada por outra com o mesmo nome
	if(dados.memoria["tela"] == "grade")
		mostraGrade();
	else
		mostraInicio();
}

void arquivosMudaram()
{
	if(dados.mudou())
		atalhosMudaram();
	if(dados.pediuInicio())
		vaiParaInicio();
}

void acao(Acao a, bool apertou)
{
	tocou();
	suja = true;
	if(escura && apertou)
	{
		escura = false; // o primeiro toque só acende a tela
		return;
	}
	if(apertou && a == START && pilha.size() == 1)
		menuPrincipal();
	else
		topo()->acao(a, apertou);
}

int64_t prazo()
{
	const int64_t p = suja ? 0 : marcado;
	return escura || !dados.escurecer ? p : std::min(p, toque + dados.escurecer * 60000);
}

bool quadro()
{
	const int64_t agora = agoraMs();
	if(agora < prazo())
		return false;
	escura = escura || (dados.escurecer && agora >= toque + dados.escurecer * 60000);
	suja = false;

	int falta = capas->quadro() ? 0 : PARADA;
	Camada* de = topo();
	falta = antes(falta, de->passa(ultimo ? (int)std::min<int64_t>(agora - ultimo, 1000) : 0));

	// só a tela e a caixa de cima: as do meio ficam escondidas
	Desenho::quadro();
	pilha.front()->desenha();
	if(pilha.size() > 1)
	{
		Desenho::semRecorte();
		Desenho::imagem(*sombra, 0, 0, Desenho::largura(), Desenho::altura());
		topo()->desenha();
	}
	Desenho::semRecorte();
	if(escura)
		Desenho::retangulo(0, 0, Desenho::largura(), Desenho::altura(), 0x000000A0);
	lixo.clear();

	ultimo = falta == PARADA ? 0 : agora;
	marcado = falta == PARADA ? NUNCA : agora + falta;
	return true;
}

static bool acertaHora(int fd)
{
	// acorda na virada do minuto, ou antes, se o relógio do sistema for acertado (NTP, logo depois de ligar)
	time_t t = time(nullptr);
	itimerspec quando = {};
	quando.it_value.tv_sec = t - t % 60 + 60;
	timerfd_settime(fd, TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET, &quando, nullptr);
	char b[8];
	strftime(b, sizeof(b), "%H:%M", localtime(&t));
	const bool mudou = hora != b;
	hora = b;
	return mudou;
}

static void le64(int fd)
{
	uint64_t lixo;
	if(read(fd, &lixo, sizeof(lixo)) < 0) {} // ECANCELED: o relógio foi acertado
}

static int fdSinal = -1;

void seguraSinais()
{
	sigset_t s;
	sigemptyset(&s);
	sigaddset(&s, SIGTERM);
	sigaddset(&s, SIGINT);
	sigprocmask(SIG_BLOCK, &s, nullptr);
	fdSinal = signalfd(-1, &s, SFD_CLOEXEC | SFD_NONBLOCK);
}

void roda(Tela& tela)
{
	const int fdHora = timerfd_create(CLOCK_REALTIME, TFD_CLOEXEC | TFD_NONBLOCK);
	acertaHora(fdHora);

	// o primeiro quadro já sai com as imagens, se elas não demorarem
	pilha.front()->desenha();
	for(const int64_t limite = agoraMs() + 600; capas->ocupada() && agoraMs() < limite; )
	{
		pollfd p = { capas->aviso(), POLLIN, 0 };
		poll(&p, 1, 50);
		le64(capas->aviso());
		capas->quadro();
	}

	std::vector<pollfd> fds;
	while(saida == CONTINUA)
	{
		const int64_t p = prazo();
		const int espera = p == NUNCA ? -1 : (int)std::max<int64_t>(0, p - agoraMs());
		fds.clear();
		for(int fd : { fdSinal, fdHora, capas->aviso(), dados.vigia(), topo()->descritor() }) // -1 é ignorado
			fds.push_back({ fd, POLLIN, 0 });
		for(int fd : entrada->descritores())
			fds.push_back({ fd, POLLIN, 0 });
		if(poll(fds.data(), fds.size(), espera) < 0 && errno != EINTR)
		{
			registra("poll: %s", strerror(errno));
			sai(1);
		}
		if(fds[0].revents)
			sai(FECHA);
		if(fds[1].revents)
		{
			le64(fdHora);
			suja |= acertaHora(fdHora);
		}
		if(fds[2].revents)
		{
			le64(capas->aviso());
			suja = true;
		}
		if(fds[3].revents)
			arquivosMudaram();
		if(fds[4].revents)
			topo()->chegou();
		for(size_t i = 5; i < fds.size() && saida == CONTINUA; i++)
			if(fds[i].revents)
				entrada->processa(fds[i].fd);

		if(saida == CONTINUA && quadro())
			tela.mostra();
	}
	close(fdHora);
}

} // Launcher
