// O desenho: no lugar do RT64, um plugin de vídeo do mupen64plus (GLES2). O runtime entrega a lista de desenho do N64 como
// o console a guardava, com a memória em palavras de 32 bits na ordem do processador, que é também a do mupen64plus.
#include <dlfcn.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define SDL_MAIN_HANDLED
#include "SDL.h"
#include <GLES2/gl2.h>
#include "m64p_types.h"
#include "m64p_common.h"
#include "m64p_plugin.h"
#include "recompui/renderer.h"
#include "recompui/program_config.h"
#include "util/file.h"
#include "ultramodern/ultra64.h"
#include "ultramodern/ultramodern.hpp"
#include "ultramodern/renderer_context.hpp"
#include "btv9.h"

namespace {
    using Clock = std::chrono::steady_clock;
    double ms(Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }

    alignas(8) uint8_t header[0x40], dmem[0x1000], imem[0x1000];
    unsigned int mi_intr, dpc[8], sp_status, rdram_size = 0x800000;
    unsigned int vi_extra;

    // Medições (BTV9_STATS=1): quadros por segundo e tempo gasto no plugin
    const bool stats = getenv("BTV9_STATS") != nullptr;
    // Fotos (BTV9_FOTOS=pasta[,cada quantos quadros]), para testar sem tela
    std::string photo_dir;
    int photo_every = 60;
    uint32_t frames = 0;
    double list_ms = 0, swap_ms = 0;
    int lists = 0;

    std::string photo_name;

    void photo(const std::string& name) {
        int w, h;
        btv9::screen_size(w, h);
        std::vector<uint8_t> pixels(size_t(w) * h * 4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        char path[512];
        snprintf(path, sizeof path, "%s/%s.ppm", photo_dir.c_str(), name.c_str());
        if (FILE* f = fopen(path, "wb")) {
            fprintf(f, "P6\n%d %d\n255\n", w, h);
            std::vector<uint8_t> row(size_t(w) * 3);
            for (int y = h - 1; y >= 0; y--) {
                for (int x = 0; x < w; x++) {
                    memcpy(&row[x * 3], &pixels[(size_t(y) * w + x) * 4], 3);
                }
                fwrite(row.data(), 1, row.size(), f);
            }
            fclose(f);
        }
    }

    void debug_message(void*, int level, const char* text) {
        if (level <= (stats ? M64MSG_INFO : M64MSG_WARNING)) {
            fprintf(stderr, "[video] %s\n", text);
        }
    }

    class PluginContext final : public ultramodern::renderer::RendererContext {
    public:
        explicit PluginContext(uint8_t* rdram_) : rdram(rdram_) {
            setup_result = ultramodern::renderer::SetupResult::GraphicsDeviceNotFound;
            chosen_api = ultramodern::renderer::GraphicsApi::Vulkan;
            if (const char* arg = getenv("BTV9_FOTOS")) {
                photo_dir = arg;
                const size_t comma = photo_dir.find(',');
                if (comma != std::string::npos) {
                    photo_every = std::max(0, atoi(photo_dir.c_str() + comma + 1));
                    photo_dir.resize(comma);
                }
            }
            ok = open();
            if (ok) {
                setup_result = ultramodern::renderer::SetupResult::Success;
            }
        }

        bool valid() override { return ok; }
        bool update_config(const ultramodern::renderer::GraphicsConfig&, const ultramodern::renderer::GraphicsConfig&) override { return true; }
        void enable_instant_present() override {}
        void send_dummy_workload(uint32_t) override {}
        uint32_t get_display_framerate() const override { return 60; }
        float get_resolution_scale() const override { return 1.0f; }

        void send_dl(const OSTask* task) override {
            const auto start = Clock::now();
            // A tarefa do RSP, onde o console a punha (DMEM 0xFC0), com endereços físicos
            uint32_t words[16];
            memcpy(words, task, sizeof words);
            for (int i : { 2, 4, 6, 8, 10, 11, 12, 14 }) {
                words[i] &= 0x1FFFFFFF;
            }
            memcpy(dmem + 0xFC0, words, sizeof words);
            ProcessDList();
            list_ms += ms(Clock::now() - start);
            lists++;
        }

        void update_screen() override {
            if (!ultramodern::is_game_started()) {
                btv9::boot_game();
                return;
            }
            btv9::test_tick(rdram);
            // Só quando o jogo mostra outro quadro: a cada repetição da TV, a troca pegaria o seguinte pela metade
            const unsigned int origin = ultramodern::renderer::get_vi_regs()->VI_ORIGIN_REG;
            if (origin != shown) {
                shown = origin;
                UpdateScreen();
            }
        }

        void shutdown() override {
            if (ok) {
                RomClosed();
            }
        }

    private:
        uint8_t* rdram;
        bool ok = false;
        void* library = nullptr;
        unsigned int shown = 0;
        ptr_InitiateGFX InitiateGFX = nullptr;
        ptr_ProcessDList ProcessDList = nullptr;
        ptr_UpdateScreen UpdateScreen = nullptr;
        ptr_ViStatusChanged ViStatusChanged = nullptr;
        ptr_ViWidthChanged ViWidthChanged = nullptr;
        ptr_RomOpen RomOpen = nullptr;
        ptr_RomClosed RomClosed = nullptr;

        template <typename T>
        bool get(T& function, const char* name) {
            function = reinterpret_cast<T>(dlsym(library, name));
            if (function == nullptr) {
                fprintf(stderr, "[video] o plugin não tem %s\n", name);
            }
            return function != nullptr;
        }

        bool open() {
            // BTV9_VIDEO troca o plugin (para comparar)
            const char* name = getenv("BTV9_VIDEO");
            const std::string path = (name != nullptr && strchr(name, '/') != nullptr) ? name :
                (recompui::file::get_program_path() / (name != nullptr ? name : "mupen64plus-video-glide64mk2.so")).string();
            library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
            if (library == nullptr) {
                fprintf(stderr, "[video] %s\n", dlerror());
                return false;
            }
            ptr_PluginStartup PluginStartup;
            if (!get(PluginStartup, "PluginStartup") || !get(InitiateGFX, "InitiateGFX") || !get(ProcessDList, "ProcessDList") ||
                !get(UpdateScreen, "UpdateScreen") || !get(ViStatusChanged, "ViStatusChanged") ||
                !get(ViWidthChanged, "ViWidthChanged") || !get(RomOpen, "RomOpen") || !get(RomClosed, "RomClosed")) {
                return false;
            }
            // O contexto antes do plugin: alguns perguntam à GL já no RomOpen
            if (!btv9::start_video()) {
                return false;
            }
            const m64p_error error = PluginStartup(dlopen(nullptr, RTLD_NOW), nullptr, debug_message);
            if (error != M64ERR_SUCCESS) {
                fprintf(stderr, "[video] o plugin não iniciou (%d)\n", error);
                return false;
            }

            // O cabeçalho da ROM: o plugin só lê o nome (para as opções por jogo) e o país
            const char game[21] = "MarioParty3         ";
            for (int i = 0; i < 20; i++) {
                header[(0x20 + i) ^ 3] = game[i];
            }
            header[0x3E ^ 3] = 'E';

            auto* vi = ultramodern::renderer::get_vi_regs();
            GFX_INFO info{};
            info.HEADER = header;
            info.RDRAM = rdram;
            info.DMEM = dmem;
            info.IMEM = imem;
            info.MI_INTR_REG = &mi_intr;
            info.DPC_START_REG = &dpc[0];
            info.DPC_END_REG = &dpc[1];
            info.DPC_CURRENT_REG = &dpc[2];
            info.DPC_STATUS_REG = &dpc[3];
            info.DPC_CLOCK_REG = &dpc[4];
            info.DPC_BUFBUSY_REG = &dpc[5];
            info.DPC_PIPEBUSY_REG = &dpc[6];
            info.DPC_TMEM_REG = &dpc[7];
            info.VI_STATUS_REG = &vi->VI_STATUS_REG;
            info.VI_ORIGIN_REG = &vi->VI_ORIGIN_REG;
            info.VI_WIDTH_REG = &vi->VI_WIDTH_REG;
            info.VI_INTR_REG = &vi->VI_INTR_REG;
            info.VI_V_CURRENT_LINE_REG = &vi->VI_V_CURRENT_LINE_REG;
            info.VI_TIMING_REG = &vi->VI_TIMING_REG;
            info.VI_V_SYNC_REG = &vi->VI_V_SYNC_REG;
            info.VI_H_SYNC_REG = &vi->VI_H_SYNC_REG;
            info.VI_LEAP_REG = &vi->VI_LEAP_REG;
            info.VI_H_START_REG = &vi->VI_H_START_REG;
            info.VI_V_START_REG = &vi->VI_V_START_REG;
            info.VI_V_BURST_REG = &vi->VI_V_BURST_REG;
            info.VI_X_SCALE_REG = &vi->VI_X_SCALE_REG;
            info.VI_Y_SCALE_REG = &vi->VI_Y_SCALE_REG;
            info.CheckInterrupts = [] {};
            info.version = 2;
            info.SP_STATUS_REG = &sp_status;
            info.RDRAM_SIZE = &rdram_size;
            if (!InitiateGFX(info) || !RomOpen()) {
                fprintf(stderr, "[video] o plugin não abriu o jogo\n");
                return false;
            }
            ViStatusChanged();
            ViWidthChanged();
            return true;
        }
    };
}

void btv9::photo_as(const std::string& name) { photo_name = name; }

void btv9::before_swap() {
    frames++;
    if (!photo_dir.empty() && photo_every > 0 && frames % photo_every == 0) {
        char name[16];
        snprintf(name, sizeof name, "%06u", frames);
        photo(name);
    } else if (!photo_dir.empty() && !photo_name.empty()) {
        photo(photo_name);
        photo_name.clear();
    }
    if (stats) {
        static auto last = Clock::now();
        static uint32_t last_frames = 0;
        const auto now = Clock::now();
        if (now - last >= std::chrono::seconds(2)) {
            const double seconds = ms(now - last) / 1000;
            const int count = frames - last_frames;
            fprintf(stderr, "[video] %.1f fps, %.1f ms por quadro no plugin, %.1f listas por quadro (quadro %u)\n",
                count / seconds, list_ms / std::max(count, 1), double(lists) / std::max(count, 1), frames);
            last = now;
            last_frames = frames;
            list_ms = 0;
            lists = 0;
        }
    }
}

std::unique_ptr<ultramodern::renderer::RendererContext> recompui::renderer::create_render_context(uint8_t* rdram,
    ultramodern::renderer::WindowHandle, ultramodern::renderer::PresentationMode, bool) {
    return std::make_unique<PluginContext>(rdram);
}
