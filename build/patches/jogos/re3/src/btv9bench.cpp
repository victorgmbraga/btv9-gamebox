// BTV9: benchmark rápido de cenas pesadas de Liberty City.
// Com BTV9_BENCH=<segundos>, pula menu e abertura, congela as missões e percorre
// avenidas densas de Portland e Staunton (dia, noite e chuva pesada) com trânsito,
// pedestres e streaming reais, relatando estatísticas por cena e no total.
// Variáveis opcionais:
//   BTV9_BENCH_OUT=<arquivo>         grava o resumo no arquivo
//   BTV9_BENCH_WEATHER=<sunny|rain|cloudy|fog>  força o clima em todas as cenas
//   BTV9_BENCH_SCENE=<c1[,c2,...]>   executa só as cenas nomeadas
//   BTV9_BENCH_MODE=cruise           modo legado (Kuruma da IA em Portland)
//   BTV9_BENCH_SNAP_DIR=<dir>        salva 1 quadro PPM por cena (fora da medição)
#include "common.h"
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <vector>
#include <string>
#include <algorithm>
#include "screendroplets.h"
#include "skeleton.h"
#include "Automobile.h"
#include "Camera.h"
#include "CarCtrl.h"
#include "Clock.h"
#include "Collision.h"
#include "CutsceneMgr.h"
#include "Frontend.h"
#include "Game.h"
#include "General.h"
#include "ModelIndices.h"
#include "ModelInfo.h"
#include "PathFind.h"
#include "Pad.h"
#include "PlayerPed.h"
#include "Pools.h"
#include "Population.h"
#include "Streaming.h"
#include "VehicleModelInfo.h"
#include "Weather.h"
#include "World.h"
#include "Zones.h"
#include "btv9.h"
#ifdef RW_GL3
#include "src/gl/glad/glad.h"
#endif

struct BenchScene {
	const char *name;
	CVector startPos;
	CVector endPos;
	float camHeight;
	float lookAhead;
	float lookHeight;
	uint8 hour;
	uint8 minute;
	int16 weather;
	bool forceRain;
};

struct SceneSummary {
	std::string name;
	size_t count;
	double total;
	double avgFps;
	float p50Ms;
	float p95Ms;
	float p99Ms;
	double pctBudget;
	float worstMs;
	int hitches;
	double distance;
	int framesWithDrops;
	double avgCars;
	double avgPeds;
};

static const BenchScene kAllScenes[] = {
	// 1. Portland Centro: Red Light -> Hospital/Polícia -> Chinatown Leste (dia sol)
	{ "portland_av",         CVector(1050.8f,  -500.0f, 13.9f), CVector(1050.8f,  -780.0f, 13.9f), 3.3f, 45.0f, 2.7f, 12,  0, WEATHER_SUNNY, false },
	// 2. Staunton Broadway / Times Square: catedral, letreiros e arranha-céus (dia sol)
	{ "staunton_times",      CVector(  41.8f, -1320.0f, 25.0f), CVector(  41.8f, -1040.0f, 25.0f), 3.4f, 48.0f, 3.2f, 12,  0, WEATHER_SUNNY, false },
	// 3. Staunton Newport -> Fort Staunton: maior densidade de objetos + luzes noturnas (noite)
	{ "staunton_fort",       CVector( 251.8f,  -680.0f, 25.0f), CVector( 251.8f,  -380.0f, 25.0f), 3.4f, 48.0f, 3.0f, 23,  0, WEATHER_SUNNY, false },
	// 4. Staunton Torrington: avenida de 6 faixas, árvores, arranha-céus e chuva forte (noite chuva)
	{ "staunton_torr_chuva", CVector( 304.5f, -1350.0f, 25.0f), CVector( 304.5f, -1070.0f, 25.0f), 3.4f, 48.0f, 3.0f, 20, 30, WEATHER_RAINY, true  },
};

static double
Now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static const double tBoot = Now();

static int benchState;	// 0 desligado, 1 esperando jogador, 2 rodando, 3 fim
static bool cruiseMode;
static double benchLen;
static double sceneLen;
static double tLast, tStart, tStuck, tFirstMeasure;
static bool loggedBoot;
static CAutomobile *benchCar;

static std::vector<const BenchScene*> activeScenes;
static size_t curSceneIdx;
static double tSceneStart;
static bool sceneMeasuring;
static bool sceneSnapTaken;
static bool snapPending;
static bool skipNextDt;
static std::string snapPath;
static float smoothedGroundZ;
static CVector lastPosition;

static std::vector<float> allFrames;
static std::vector<float> sceneFrames;
static std::vector<SceneSummary> summaries;
static double totalDistance, sceneDistance;
static int totalDrops, sceneDrops;
static double sceneCarSum, scenePedSum;
static int sceneSampleCount;

static int weatherOverride = -1; // -1: cena decide, >=0: WEATHER_*
static bool weatherOverrideRain = false;

static bool
BenchEnabled(void)
{
	static int cached = -1;
	if(cached < 0){
		const char *e = getenv("BTV9_BENCH");
		cached = (e != nil && atof(e) > 0.0) ? 1 : 0;
	}
	return cached != 0;
}

bool
Btv9BenchFreezeScripts(void)
{
	return BenchEnabled();
}

// vai direto ao jogo, sem menu; bench-perf.sh procura esta linha no log
bool
Btv9BenchSkipMenu(RwBool *defaultRes, int videoMode)
{
	if(!BenchEnabled())
		return false;
	if(*defaultRes){
		*defaultRes = FALSE;
		FrontEndMenuManager.m_nPrefsVideoMode = videoMode;
		FrontEndMenuManager.m_nDisplayVideoMode = videoMode;
	}
	FrontEndMenuManager.m_bMenuActive = false;
	FrontEndMenuManager.m_bGameNotLoaded = false;
	TRACE("gGameState = GS_INIT_PLAYING_GAME;");
	return true;
}

static void
ParseWeatherOverride(void)
{
	const char *w = getenv("BTV9_BENCH_WEATHER");
	if(w == nil || *w == '\0'){
		weatherOverride = -1;
		weatherOverrideRain = false;
		return;
	}
	if(strcmp(w, "rain") == 0){
		weatherOverride = WEATHER_RAINY;
		weatherOverrideRain = true;
	}else if(strcmp(w, "cloudy") == 0){
		weatherOverride = WEATHER_CLOUDY;
		weatherOverrideRain = false;
	}else if(strcmp(w, "fog") == 0){
		weatherOverride = WEATHER_FOGGY;
		weatherOverrideRain = false;
	}else{
		weatherOverride = WEATHER_SUNNY;
		weatherOverrideRain = false;
	}
}

static void
SelectActiveScenes(void)
{
	activeScenes.clear();
	const char *filter = getenv("BTV9_BENCH_SCENE");
	if(filter == nil || *filter == '\0'){
		for(size_t i = 0; i < ARRAY_SIZE(kAllScenes); i++)
			activeScenes.push_back(&kAllScenes[i]);
		return;
	}
	std::string s(filter);
	size_t start = 0;
	while(start < s.size()){
		size_t comma = s.find(',', start);
		std::string token = (comma == std::string::npos) ? s.substr(start) : s.substr(start, comma - start);
		for(size_t i = 0; i < ARRAY_SIZE(kAllScenes); i++){
			if(token == kAllScenes[i].name){
				activeScenes.push_back(&kAllScenes[i]);
				break;
			}
		}
		if(comma == std::string::npos)
			break;
		start = comma + 1;
	}
	if(activeScenes.empty()){
		for(size_t i = 0; i < ARRAY_SIZE(kAllScenes); i++)
			activeScenes.push_back(&kAllScenes[i]);
	}
}

static void
KillIntroAndHidePlayer(CPlayerPed *player)
{
	if(CCutsceneMgr::HasLoaded() || CCutsceneMgr::IsRunning() || CCutsceneMgr::IsCutsceneProcessing())
		CCutsceneMgr::DeleteCutsceneData();
	CCutsceneMgr::ms_cutsceneLoadStatus = 0;
	CGame::playingIntro = false;
	TheCamera.SetWideScreenOff();
	TheCamera.Fade(0.0f, FADE_IN);
	CPad::GetPad(0)->SetEnablePlayerControls(PLAYERCONTROL_CUTSCENE);

	CWorld::Remove(player);
	player->bIsVisible = false;
	player->bUsesCollision = false;
	player->bAffectedByGravity = false;
	CWorld::Add(player);
}

static void
ApplySceneWeather(const BenchScene &sc, bool initial)
{
	const int16 w = (weatherOverride >= 0) ? (int16)weatherOverride : sc.weather;
	const bool rain = (weatherOverride >= 0) ? weatherOverrideRain : sc.forceRain;
	if(initial)
		CWeather::ForceWeatherNow(w);
	CWeather::OldWeatherType = w;
	CWeather::NewWeatherType = w;
	CWeather::ForcedWeatherType = w;
	CWeather::InterpolationValue = 0.0f;
	if(rain){
		CWeather::Rain = 0.8f;
		CWeather::WetRoads = 1.0f;
	}else{
		CWeather::Rain = 0.0f;
		CWeather::WetRoads = 0.0f;
#ifdef SCREEN_DROPLETS
		if(initial)
			ScreenDroplets::Clear();
#endif
	}
}

static void
UpdateTourCamera(const BenchScene &sc, float u, bool snapZ)
{
	CVector delta = sc.endPos - sc.startPos;
	CVector pos = sc.startPos + delta * u;

	CVector dir(delta.x, delta.y, 0.0f);
	float len = dir.Magnitude2D();
	if(len > 0.001f){
		dir.x /= len;
		dir.y /= len;
	}else{
		dir = CVector(0.0f, 1.0f, 0.0f);
	}

	bool found = false;
	float gz = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 4.0f, &found);
	if(!found || fabsf(gz - pos.z) > 6.0f)
		gz = pos.z;
	if(snapZ)
		smoothedGroundZ = gz;
	else
		smoothedGroundZ = smoothedGroundZ * 0.85f + gz * 0.15f;

	CPlayerPed *player = FindPlayerPed();
	if(player){
		player->Teleport(CVector(pos.x, pos.y, smoothedGroundZ + 1.5f));
		player->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	}

	CVector camPos(pos.x, pos.y, smoothedGroundZ + sc.camHeight);
	CVector lookAt(pos.x + dir.x * sc.lookAhead, pos.y + dir.y * sc.lookAhead, smoothedGroundZ + sc.lookHeight);
	TheCamera.SetCamPositionForFixedMode(camPos, CVector(0.0f, 0.0f, 0.0f));
	TheCamera.TakeControlNoEntity(lookAt, JUMP_CUT, CAMCONTROL_SCRIPT);
	lastPosition = camPos;
}

static void
PreloadIslandVehicles(void)
{
	const int32 levelMask = 1 << (CGame::currLevel - 1);
	for(int cls = 0; cls < CCarCtrl::TOTAL_CUSTOM_CLASSES; cls++){
		for(int tries = 0; tries < 10; tries++){
			int32 mi = CCarCtrl::ChooseCarModel(cls);
			if(mi < 0)
				continue;
			CVehicleModelInfo *vmi = (CVehicleModelInfo*)CModelInfo::GetModelInfo(mi);
			if(vmi && (vmi->m_level & levelMask)){
				CStreaming::RequestModel(mi, STREAMFLAGS_DEPENDENCY);
				break;
			}
		}
	}
}

static void
BeginScene(size_t idx)
{
	const BenchScene &sc = *activeScenes[idx];
	CPlayerPed *player = FindPlayerPed();

	unsigned int seed = 1234u + (unsigned int)idx * 97u;
	srand(seed);
	mysrand(seed);
	CClock::SetGameClock(sc.hour, sc.minute);
	ApplySceneWeather(sc, true);

	CWorld::ClearExcitingStuffFromArea(player->GetPosition(), 4000.0f, true);

	CVector p = sc.startPos;
	eLevelName wantLevel = CTheZones::GetLevelFromPosition(&p);
	if(CGame::currLevel != wantLevel){
		CStreaming::RemoveUnusedModelsInLoadedList();
		CStreaming::RemoveUnusedBigBuildings(wantLevel);
		CStreaming::RemoveUnusedBuildings(wantLevel);
		CGame::currLevel = wantLevel;
		CTheZones::m_CurrLevel = wantLevel;
		CCollision::SortOutCollisionAfterLoad();
		CStreaming::RequestIslands(wantLevel);
		CStreaming::RequestBigBuildings(wantLevel);
	}

	player->Teleport(p + CVector(0.0f, 0.0f, 1.5f));
	player->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	CTheZones::Update();
	CStreaming::LoadScene(p);
	CStreaming::StreamZoneModels(p);
	PreloadIslandVehicles();
	CStreaming::LoadAllRequestedModels(false);

	UpdateTourCamera(sc, 0.0f, true);

	// Popula carros e pedestres assim que a câmera assumir a nova avenida no próximo quadro
	CCarCtrl::CountDownToCarsAtStart = 2;
	CPopulation::m_CountDownToPedsAtStart = 2;

	sceneFrames.clear();
	sceneFrames.reserve(2048);
	sceneDistance = 0.0;
	sceneDrops = 0;
	sceneCarSum = 0.0;
	scenePedSum = 0.0;
	sceneSampleCount = 0;
	sceneMeasuring = false;
	sceneSnapTaken = false;
	snapPending = false;
	skipNextDt = true;
	tSceneStart = tLast = Now();

	CZoneInfo zinfo;
	CTheZones::GetZoneInfoForTimeOfDay(&p, &zinfo);
	fprintf(stderr, "BTV9_BENCH_SCENE_START: %s (ilha %d, %02d:%02d, dens carros=%u peds=%u)\n",
		sc.name, (int)wantLevel, (int)sc.hour, (int)sc.minute,
		(unsigned)zinfo.carDensity, (unsigned)zinfo.pedDensity);
}

static void
FinishScene(const char *name)
{
	if(sceneFrames.empty())
		return;
	std::vector<float> sorted = sceneFrames;
	std::sort(sorted.begin(), sorted.end());
	double total = 0.0;
	int onBudget = 0;
	int hitches = 0;
	for(float f : sorted){
		total += (double)f;
		if(f <= 0.034f)
			onBudget++;
		if(f > 0.1f)
			hitches++;
	}
	const size_t n = sorted.size();
	SceneSummary sum;
	sum.name = name;
	sum.count = n;
	sum.total = total;
	sum.avgFps = (double)n / total;
	sum.p50Ms = sorted[(n - 1) * 50 / 100] * 1000.0f;
	sum.p95Ms = sorted[(n - 1) * 95 / 100] * 1000.0f;
	sum.p99Ms = sorted[(n - 1) * 99 / 100] * 1000.0f;
	sum.pctBudget = 100.0 * (double)onBudget / (double)n;
	sum.worstMs = sorted.back() * 1000.0f;
	sum.hitches = hitches;
	sum.distance = sceneDistance;
	sum.framesWithDrops = sceneDrops;
	sum.avgCars = sceneSampleCount > 0 ? sceneCarSum / (double)sceneSampleCount : 0.0;
	sum.avgPeds = sceneSampleCount > 0 ? scenePedSum / (double)sceneSampleCount : 0.0;
	summaries.push_back(sum);

	fprintf(stderr,
		"BTV9_BENCH_SCENE: %-20s %4zu q em %4.1f s | %5.2f q/s | p50 %4.1f p95 %4.1f p99 %4.1f ms | %5.1f%% <=34ms | pior %3.0f ms | carros %4.1f peds %4.1f | gotas %d\n",
		sum.name.c_str(), sum.count, sum.total, sum.avgFps,
		(double)sum.p50Ms, (double)sum.p95Ms, (double)sum.p99Ms,
		sum.pctBudget, (double)sum.worstMs, sum.avgCars, sum.avgPeds, sum.framesWithDrops);
}

static void
StartCruiseBench(CPlayerPed *player)
{
	srand(1234);
	mysrand(1234);
	CClock::SetGameClock(12, 0);
	const char *weather = getenv("BTV9_BENCH_WEATHER");
	CWeather::ForceWeatherNow(weather && strcmp(weather, "rain") == 0 ? WEATHER_RAINY : WEATHER_SUNNY);

	CStreaming::RequestModel(MI_KURUMA, STREAMFLAGS_DONT_REMOVE);
	CStreaming::LoadAllRequestedModels(false);
	int node = ThePaths.FindNodeClosestToCoors(player->GetPosition(), PATH_CAR, 999.0f, false, false);
	benchCar = new CAutomobile(MI_KURUMA, MISSION_VEHICLE);
	benchCar->SetPosition(ThePaths.m_pathNodes[node].GetPosition() + CVector(0.0f, 0.0f, 1.0f));
	benchCar->SetStatus(STATUS_PHYSICS);
	benchCar->bEngineOn = true;
	benchCar->AutoPilot.m_nCarMission = MISSION_CRUISE;
	benchCar->AutoPilot.m_nDrivingStyle = DRIVINGSTYLE_AVOID_CARS;
	benchCar->AutoPilot.m_nCruiseSpeed = 22;
	CWorld::Add(benchCar);
	CCarCtrl::JoinCarWithRoadSystem(benchCar);
	TheCamera.TakeControl(benchCar, CCam::MODE_CAM_ON_A_STRING, JUMP_CUT, CAMCONTROL_SCRIPT);
	tStart = tLast = tStuck = Now();
	allFrames.clear();
	allFrames.reserve(8192);
	lastPosition = benchCar->GetPosition();
	totalDistance = 0.0;
	totalDrops = 0;
	fprintf(stderr, "BTV9_BENCH: começou modo cruise (%.0f s, boot %.1f s)\n", benchLen, tStart - tBoot);
}

static void
Report(void)
{
	if(allFrames.empty())
		return;
	std::vector<float> sorted = allFrames;
	std::sort(sorted.begin(), sorted.end());
	double total = 0.0;
	int onBudget = 0;
	int hitches = 0;
	for(float frame : sorted){
		total += (double)frame;
		if(frame <= 0.034f)
			onBudget++;
		if(frame > 0.1f)
			hitches++;
	}
	const size_t count = sorted.size();
	char buf[512];
	snprintf(buf, sizeof(buf),
		"BTV9_BENCH: %zu quadros em %.1f s, média %.2f q/s, p50 %.1f ms, p95 %.1f ms, p99 %.1f ms, %.1f%% até 34 ms, pior %.0f ms, %d acima de 100 ms, %.0f m, %d quadros com gotas, início %.1f s\n",
		count, total, (double)count / total,
		(double)(sorted[(count - 1) * 50 / 100] * 1000.0f),
		(double)(sorted[(count - 1) * 95 / 100] * 1000.0f),
		(double)(sorted[(count - 1) * 99 / 100] * 1000.0f),
		100.0 * (double)onBudget / (double)count,
		(double)(sorted.back() * 1000.0f),
		hitches, totalDistance, totalDrops, tFirstMeasure - tBoot);
	fputs(buf, stderr);
	const char *out = getenv("BTV9_BENCH_OUT");
	if(out){
		FILE *f = fopen(out, "a");
		if(f){
			fputs(buf, f);
			for(const SceneSummary &s : summaries){
				fprintf(f,
					"  cena %-20s %4zu q em %4.1f s | %5.2f q/s | p50 %4.1f p95 %4.1f p99 %4.1f ms | %5.1f%% <=34ms | pior %3.0f ms | carros %4.1f peds %4.1f | gotas %d\n",
					s.name.c_str(), s.count, s.total, s.avgFps,
					(double)s.p50Ms, (double)s.p95Ms, (double)s.p99Ms,
					s.pctBudget, (double)s.worstMs, s.avgCars, s.avgPeds, s.framesWithDrops);
			}
			fclose(f);
		}
	}
}

void
Btv9BenchAfterRender(void)
{
	if(!snapPending)
		return;
	snapPending = false;
#ifdef RW_GL3
	GLint vp[4] = { 0, 0, 0, 0 };
	glGetIntegerv(GL_VIEWPORT, vp);
	const int w = vp[2];
	const int h = vp[3];
	if(w <= 0 || h <= 0)
		return;
	std::vector<unsigned char> rgba((size_t)w * (size_t)h * 4u);
	glReadPixels(vp[0], vp[1], w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
	FILE *f = fopen(snapPath.c_str(), "wb");
	if(f){
		fprintf(f, "P6\n%d %d\n255\n", w, h);
		std::vector<unsigned char> row((size_t)w * 3u);
		for(int y = h - 1; y >= 0; y--){
			const unsigned char *src = &rgba[(size_t)y * (size_t)w * 4u];
			for(int x = 0; x < w; x++){
				row[(size_t)x * 3u + 0u] = src[(size_t)x * 4u + 0u];
				row[(size_t)x * 3u + 1u] = src[(size_t)x * 4u + 1u];
				row[(size_t)x * 3u + 2u] = src[(size_t)x * 4u + 2u];
			}
			fwrite(row.data(), 1, row.size(), f);
		}
		fclose(f);
		fprintf(stderr, "BTV9_BENCH_SNAP: %s (%dx%d)\n", snapPath.c_str(), w, h);
	}
	skipNextDt = true;
#endif
}

void
Btv9BenchProcess(void)
{
	if(benchState == 0){
		if(!BenchEnabled())
			return;
		benchLen = atof(getenv("BTV9_BENCH"));
		const char *mode = getenv("BTV9_BENCH_MODE");
		cruiseMode = (mode != nil && strcmp(mode, "cruise") == 0);
		ParseWeatherOverride();
		SelectActiveScenes();
		sceneLen = benchLen / (double)activeScenes.size();
		if(sceneLen < 2.0)
			sceneLen = 2.0;
		benchState = 1;
	}
	if(benchState == 1){
		CPlayerPed *player = FindPlayerPed();
		if(player == nil)
			return;
		KillIntroAndHidePlayer(player);
		allFrames.clear();
		allFrames.reserve(8192);
		summaries.clear();
		totalDistance = 0.0;
		totalDrops = 0;
		loggedBoot = false;
		if(cruiseMode){
			StartCruiseBench(player);
		}else{
			curSceneIdx = 0;
			fprintf(stderr, "BTV9_BENCH: modo cidade (%zu cenas x %.1f s, boot %.1f s)\n",
				activeScenes.size(), sceneLen, Now() - tBoot);
			BeginScene(0);
		}
		benchState = 2;
		return;
	}
	if(benchState != 2)
		return;

	const double t = Now();

	if(cruiseMode){
		CPlayerPed *player = FindPlayerPed();
		player->Teleport(benchCar->GetPosition() + CVector(0.0f, 0.0f, 2.0f));
		player->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);

		if(benchCar->m_vecMoveSpeed.Magnitude() > 0.05f)
			tStuck = t;
		else if(t - tStuck > 4.0){
			int n = benchCar->AutoPilot.m_nNextRouteNode;
			benchCar->Teleport(ThePaths.m_pathNodes[n].GetPosition() + CVector(0.0f, 0.0f, 1.0f));
			CCarCtrl::JoinCarWithRoadSystem(benchCar);
			tStuck = t;
		}

		const CVector position = benchCar->GetPosition();
		if(tLast - tStart > 1.5){
			if(!loggedBoot){
				tFirstMeasure = tLast;
				loggedBoot = true;
			}
			allFrames.push_back((float)(t - tLast));
			totalDistance += (double)(position - lastPosition).Magnitude();
#ifdef SCREEN_DROPLETS
			if(ScreenDroplets::ms_numDrops > 0)
				totalDrops++;
#endif
		}
		lastPosition = position;
		tLast = t;
		if(t - tStart > benchLen + 1.5){
			Report();
			benchState = 3;
			RsGlobal.quit = TRUE;
		}
		return;
	}

	// Modo cidade: cenas pesadas com câmera em movimento suave
	const BenchScene &sc = *activeScenes[curSceneIdx];
	ApplySceneWeather(sc, false);
	CClock::SetGameClock(sc.hour, sc.minute);

	static const double kPreRoll = 1.0;
	const double elapsed = t - tSceneStart;
	float u = 0.0f;
	if(elapsed < kPreRoll){
		u = (float)(0.08 * (elapsed / kPreRoll));
	}else{
		const double measElapsed = elapsed - kPreRoll;
		double frac = measElapsed / sceneLen;
		if(frac > 1.0)
			frac = 1.0;
		u = (float)(0.08 + 0.92 * frac);
	}

	const CVector prevPos = lastPosition;
	UpdateTourCamera(sc, u, false);

	if(elapsed >= kPreRoll){
		if(!sceneMeasuring){
			sceneMeasuring = true;
			tLast = t;
			skipNextDt = false;
			if(!loggedBoot){
				tFirstMeasure = t;
				loggedBoot = true;
				fprintf(stderr, "BTV9_BENCH: começou medição em %.1f s\n", tFirstMeasure - tBoot);
			}
			return;
		}
		if(skipNextDt){
			skipNextDt = false;
			tLast = t;
		}else{
			const float dt = (float)(t - tLast);
			tLast = t;
			sceneFrames.push_back(dt);
			allFrames.push_back(dt);
			const double step = (double)(lastPosition - prevPos).Magnitude();
			sceneDistance += step;
			totalDistance += step;
#ifdef SCREEN_DROPLETS
			if(ScreenDroplets::ms_numDrops > 0){
				sceneDrops++;
				totalDrops++;
			}
#endif
			sceneCarSum += (double)CPools::GetVehiclePool()->GetNoOfUsedSpaces();
			scenePedSum += (double)CPools::GetPedPool()->GetNoOfUsedSpaces();
			sceneSampleCount++;
		}

		const char *snapDir = getenv("BTV9_BENCH_SNAP_DIR");
		if(snapDir && *snapDir && !sceneSnapTaken && (elapsed - kPreRoll) >= sceneLen * 0.45){
			sceneSnapTaken = true;
			char pbuf[256];
			snprintf(pbuf, sizeof(pbuf), "%s/%zu_%s.ppm", snapDir, curSceneIdx, sc.name);
			snapPath = pbuf;
			snapPending = true;
		}

		if(elapsed >= kPreRoll + sceneLen){
			FinishScene(sc.name);
			curSceneIdx++;
			if(curSceneIdx >= activeScenes.size()){
				Report();
				benchState = 3;
				RsGlobal.quit = TRUE;
			}else{
				BeginScene(curSceneIdx);
			}
		}
	}else{
		tLast = t;
	}
}
