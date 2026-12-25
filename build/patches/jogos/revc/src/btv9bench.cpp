// BTV9: benchmark de carregamento. Com BTV9_BENCH=1, pula menu e abertura, congela as missões e percorre ruas reais a 35 m/s,
// sempre pelo mesmo caminho, trocando de ilha no fim do primeiro trecho. Mede abertura, quadros, travadas e RAM.
// Variáveis opcionais:
//   BTV9_BENCH_DIST=<metros>   para antes do fim da rota (a rota inteira tem 5,6 km; a troca de ilha fica entre 3,1 e 3,7 km)
//   BTV9_BENCH_OUT=<arquivo>   grava o resumo no arquivo
#include "common.h"
#include <stdlib.h>
#include <time.h>
#include <vector>
#include <algorithm>
#include "skeleton.h"
#include "Camera.h"
#include "Clock.h"
#include "CutsceneMgr.h"
#include "Frontend.h"
#include "Game.h"
#include "General.h"
#include "PathFind.h"
#include "PlayerPed.h"
#include "Streaming.h"
#include "Weather.h"
#include "World.h"
#include "btv9.h"

static const float kSpeed = 35.0f;	// m/s

static double
Now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static const double tBoot = Now();
static int benchState;	// 0 esperando o jogador, 1 rodando, 2 fim
static double tMenu, tReady, tStart, tLast, tMem;
static float smoothedZ;
static long minAvailable = -1;	// MB
static std::vector<CVector> route;
static std::vector<float> along;	// distância acumulada em cada ponto da rota
static std::vector<float> frames;

static bool
BenchEnabled(void)
{
	static const bool enabled = getenv("BTV9_BENCH") != nil && atof(getenv("BTV9_BENCH")) > 0.0;
	return enabled;
}

bool
Btv9BenchFreezeScripts(void)
{
	return BenchEnabled();
}

bool
Btv9BenchSkipMenu(void)
{
	if(!BenchEnabled())
		return false;
	tMenu = Now() - tBoot;
	FrontEndMenuManager.m_bMenuActive = false;
	FrontEndMenuManager.m_bStartUpFrontEndRequested = false;
	FrontEndMenuManager.m_bGameNotLoaded = false;
	return true;
}

static void
AddLeg(const CVector &from, const CVector &to)
{
	static CPathNode *nodes[2000];
	int16 num = 0;
	float dist;
	ThePaths.DoPathSearch(PATH_CAR, from, -1, to, nodes, &num, ARRAY_SIZE(nodes), nil, &dist, 999999.0f, -1);
	for(int i = 0; i < num; i++)
		route.push_back(nodes[i]->GetPosition());
}

static void
SampleMemory(float dist)
{
	long available = 0, swapFree = 0;
	char line[128];
	FILE *f = fopen("/proc/meminfo", "r");
	while(f && fgets(line, sizeof(line), f)){
		sscanf(line, "MemAvailable: %ld", &available);
		sscanf(line, "SwapFree: %ld", &swapFree);
	}
	if(f)
		fclose(f);
	available >>= 10;
	if(minAvailable < 0 || available < minAvailable)
		minAvailable = available;
	fprintf(stderr, "BTV9_BENCH_MEM: %.0f m, cidade %zu de %zu MB, RAM disponível %ld MB, swap livre %ld MB\n", dist,
		CStreaming::ms_memoryUsed >> 20, CStreaming::ms_memoryAvailable >> 20, available, swapFree >> 10);
}

static bool
StartRoute(CPlayerPed *player)
{
	if(CCutsceneMgr::HasLoaded() || CCutsceneMgr::IsRunning() || CCutsceneMgr::IsCutsceneProcessing())
		CCutsceneMgr::DeleteCutsceneData();
	CCutsceneMgr::ms_cutsceneLoadStatus = 0;
	CGame::playingIntro = false;
	TheCamera.SetWideScreenOff();
	TheCamera.Fade(0.0f, FADE_IN);
	CWorld::Remove(player);
	player->bIsVisible = false;
	player->bUsesCollision = false;
	player->bAffectedByGravity = false;
	CWorld::Add(player);
	srand(1234);
	mysrand(1234);

	const CVector a(230.0f, -1280.0f, 11.0f), b(470.0f, 1100.0f, 17.0f), c(-600.0f, 1100.0f, 11.0f), d(-1000.0f, -200.0f, 12.0f);
	AddLeg(a, b);
	AddLeg(b, c);
	AddLeg(c, d);
	if(route.size() < 20)
		return false;
	along.push_back(0.0f);
	for(size_t i = 1; i < route.size(); i++)
		along.push_back(along[i-1] + (route[i] - route[i-1]).Magnitude());

	player->Teleport(route[0]);
	smoothedZ = route[0].z;
	CStreaming::LoadScene(route[0]);
	return true;
}

static void
Report(void)
{
	std::vector<float> s = frames;
	std::sort(s.begin(), s.end());
	const size_t n = s.size();
	if(n == 0)
		return;
	double total = 0.0, stalled = 0.0;
	int stalls = 0;
	for(float f : s){
		total += f;
		if(f > 0.1f){
			stalls++;
			stalled += f;
		}
	}
	char buf[512];
	snprintf(buf, sizeof(buf),
		"BTV9_BENCH: menu %.1f s, cidade %.1f s | %zu quadros em %.1f s, média %.2f q/s, p50 %.1f p95 %.1f p99 %.1f ms, pior %.0f ms | %d travadas acima de 100 ms somando %.1f s | RAM disponível mínima %ld MB\n",
		tMenu, tReady, n, total, (double)n / total, s[n/2]*1000.0f, s[n*95/100]*1000.0f, s[n*99/100]*1000.0f, s[n-1]*1000.0f,
		stalls, stalled, minAvailable);
	fputs(buf, stderr);
	const char *out = getenv("BTV9_BENCH_OUT");
	FILE *f = out ? fopen(out, "a") : nil;
	if(f){
		fputs(buf, f);
		fclose(f);
	}
}

void
Btv9BenchProcess(void)
{
	if(!BenchEnabled() || benchState == 2)
		return;
	CPlayerPed *player = FindPlayerPed();
	if(player == nil)
		return;
	if(benchState == 0){
		if(!StartRoute(player)){
			fprintf(stderr, "BTV9_BENCH: rota não encontrada\n");
			benchState = 2;
			RsGlobal.quit = TRUE;
			return;
		}
		tStart = tLast = Now();
		tReady = tStart - tBoot;
		benchState = 1;
	}
	CClock::SetGameClock(12, 0);
	CWeather::ForceWeatherNow(WEATHER_SUNNY);

	const double t = Now();
	const double dt = t - tLast;
	tLast = t;
	// uma travada longa não faz a câmera pular ruas: sai do relógio da rota
	if(dt > 0.25)
		tStart += dt - 0.033;
	const float dist = (float)((t - tStart) * kSpeed);

	static bool first = true;
	if(!first){
		frames.push_back((float)dt);
		if(dt > 0.1)
			fprintf(stderr, "BTV9_BENCH_TRAVADA: %.0f ms em %.0f m\n", dt * 1000.0, dist);
	}
	first = false;
	if(t - tMem > 15.0){
		tMem = t;
		SampleMemory(dist);
	}

	static const float limit = getenv("BTV9_BENCH_DIST") ? (float)atof(getenv("BTV9_BENCH_DIST")) : 1e9f;
	const size_t i = std::upper_bound(along.begin(), along.end(), dist) - along.begin();
	if(i >= along.size() || dist > limit){
		Report();
		benchState = 2;
		RsGlobal.quit = TRUE;
		return;
	}
	const float u = (dist - along[i-1]) / Max(along[i] - along[i-1], 0.01f);
	CVector pos = route[i-1] + (route[i] - route[i-1]) * u;
	smoothedZ = smoothedZ * 0.85f + pos.z * 0.15f;
	pos.z = smoothedZ;
	size_t ahead = std::upper_bound(along.begin(), along.end(), dist + 25.0f) - along.begin();
	if(ahead >= along.size())
		ahead = along.size() - 1;

	player->Teleport(pos + CVector(0.0f, 0.0f, 1.5f));
	player->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	TheCamera.SetCamPositionForFixedMode(pos + CVector(0.0f, 0.0f, 3.3f), CVector(0.0f, 0.0f, 0.0f));
	TheCamera.TakeControlNoEntity(route[ahead] + CVector(0.0f, 0.0f, 2.5f), JUMP_CUT, CAMCONTROL_SCRIPT);
}
