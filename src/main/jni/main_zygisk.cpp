#include <jni.h>
#include <pthread.h>
#include <android/log.h>
#include <cstdlib>
#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <cstring> // for strcmp
#include <array>
#include <unistd.h>
#include <sys/system_properties.h>
#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <chrono> // For std::chrono
#include <thread> // For std::thread

#include "zygisk.h"

#include "xdl.h"
#include "dobby.h"
#include "Include.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_android.h"
#include "Roboto-Regular.h"
#include "Icon.h"
#include "Iconcpp.h"
#include "Vector3.h"
#include "il2cpp_dump.h"
#include "KittyMemory.h"
#include "MemoryPatch.h"
#include "KittyScanner.h"
#include "KittyUtils.h"
#include "obfuscate.h"
#include "Utils.h"
#include "GameClass.h"
#include "ToString.h"
#include "ToString2.h"
#include "Bypass.h"
#include "WebServer.h"
#include "GlobalState.h"
#include "ConfigManager.h"
#include "BattleData.h"
#include "json.hpp"

// Zygisk related
using zygisk::Api;
using zygisk::AppSpecializeArgs;
using zygisk::ServerSpecializeArgs;

// --- ImGui Input Related Definitions ---
struct UnityEngine_Vector2_Fields { float x; float y; };
struct UnityEngine_Vector2_o { UnityEngine_Vector2_Fields fields; };
enum TouchPhase { Began = 0, Moved = 1, Stationary = 2, Ended = 3, Canceled = 4 };
struct UnityEngine_Touch_Fields {
    int32_t m_FingerId;
    struct UnityEngine_Vector2_o m_Position;
    struct UnityEngine_Vector2_o m_RawPosition;
    struct UnityEngine_Vector2_o m_PositionDelta;
    float m_TimeDelta;
    int32_t m_TapCount;
    int32_t m_Phase;
    int32_t m_Type;
    float m_Pressure;
    float m_maximumPossiblePressure;
    float m_Radius;
    float m_fRadiusVariance;
    float m_AltitudeAngle;
    float m_AzimuthAngle;
};

// Instance state global
GlobalState g_State;
bool g_IsWebServerReady = false;

// Software-based battle timer variables
std::chrono::steady_clock::time_point g_battleStartTime;
std::chrono::duration<float> g_elapsedBattleTime(0);
std::atomic<bool> g_isBattleTimerRunning(false);

EGLBoolean (*old_eglSwapBuffers)(EGLDisplay dpy, EGLSurface surface);

std::vector<MemoryPatch> memoryPatches;
std::vector<uint64_t> offsetVector;

bool setup; // Still used by ESP or other features
using namespace ImGui;

#define HOOKAF(ret, func, ...) \
    ret (*orig##func)(__VA_ARGS__); \
    ret my##func(__VA_ARGS__)

HOOKAF(void, Input, void *thiz, void *ex_ab, void *ex_ac) {
    origInput(thiz, ex_ab, ex_ac);
    ImGui_ImplAndroid_HandleInputEvent((AInputEvent*)thiz);
    return;
}

std::string GetProp(const char* key) {
    char value[PROP_VALUE_MAX];
    __system_property_get(key, value);
    return std::string(value);
}

int screenWidth;
int screenHeight;

int32_t (*orig_ANativeWindow_getWidth)(ANativeWindow* window);
int32_t _ANativeWindow_getWidth(ANativeWindow* window) {
	screenWidth = orig_ANativeWindow_getWidth(window);
	return orig_ANativeWindow_getWidth(window);
}

int32_t (*orig_ANativeWindow_getHeight)(ANativeWindow* window);
int32_t _ANativeWindow_getHeight(ANativeWindow* window) {
	screenHeight = orig_ANativeWindow_getHeight(window);
	return orig_ANativeWindow_getHeight(window);
}

bool esp = false; // Still used by ESP
bool drawEnemyBox = false; // Still used by ESP
ImVec4 espLineColor = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
static float espMaxDistance = 999.0f;
static float linePositionX = 0.5f;
std::vector<Vector3> espPoints;

void (*setpitchyaw)(float, float);
Vector3 (*WorldToScreenPoint)(void* instance, Vector3);
Vector3 (*get_position)(void* instance);

void* (*get_transform)(void* instance);
void (*old_Player_update)(void* player);

struct ESPBox {
    Vector3 top;
    Vector3 bottom;
};
std::vector<ESPBox> espBoxes;

void Player_update(void* player) {
    if (!player) return;

    if (old_Player_update) {
        old_Player_update(player);
    }
}

void DrawESP() {
    if (!esp || espBoxes.empty()) return;

    ImU32 espLineColorU32 = ImGui::ColorConvertFloat4ToU32(espLineColor);
    ImVec2 screenTopLine = ImVec2(screenWidth * linePositionX, 0.0f);
    auto* draw = ImGui::GetBackgroundDrawList();

    for (const auto& box : espBoxes) {
        if (box.bottom.z < 1.0f || box.top.z < 1.0f) continue;

        float boxHeight = fabsf(box.bottom.y - box.top.y);
        float boxWidth = boxHeight * 0.6f;

        ImVec2 boxMin = ImVec2(box.top.x - (boxWidth / 2), box.top.y);
        ImVec2 boxMax = ImVec2(box.top.x + (boxWidth / 2), box.top.y + boxHeight);

        if (drawEnemyBox)
            draw->AddRect(boxMin, boxMax, espLineColorU32, 0.0f, 15, 1.5f);

        draw->AddLine(screenTopLine, ImVec2(box.top.x, box.top.y), espLineColorU32, 2.0f);
    }

    espBoxes.clear();
}

// --- Implementasi Pengumpul Data & Hooks ---

void UpdatePlayerInfo() {
    __android_log_print(ANDROID_LOG_INFO, "MLBS_HOOK", "UpdatePlayerInfo: Starting comprehensive update.");
    auto battlePlayerList = ((monoList<void *> *(*)(uintptr_t))SystemData_GetBattlePlayerInfo)((uintptr_t)0);
    if (!battlePlayerList) {
        std::lock_guard<std::mutex> lock(g_State.stateMutex);
        if (!g_State.players.empty()) g_State.players.clear();
        return;
    }
    
    std::lock_guard<std::mutex> lock(g_State.stateMutex);
    g_State.players.clear();
    std::unordered_set<uint32_t> uniqueBans;

    for (int i = 0; i < battlePlayerList->getSize(); i++) {
        void *pawn = battlePlayerList->getItems()[i];
        if (!pawn) continue;

        PlayerData p = {};

        #define READ_FIELD(target, type, offset) \
            if(offset > 0) target = *(type*)((uintptr_t)pawn + offset);

        #define READ_STRING(target, offset) \
            if(offset > 0) { \
                MonoString* str = *(MonoString**)((uintptr_t)pawn + offset); \
                if(str) target = str->CString(); \
            }
        
        READ_FIELD(p.bAutoConditionNew, bool, SystemData_RoomData_bAutoConditionNew);
        // ... (rest of fields)
        p.name = p._sName;
        p.uid = std::to_string(p.lUid) + "(" + std::to_string(p.uiZoneId) + ")";
        p.rank = RankToString(p.uiRankLevel, p.iMythPoint);
        p.spell = SpellToString(p.summonSkillId);
        p.heroName = HeroToString(p.heroid);
        p.camp = p.iCamp;
        p.heroId = p.heroid;
        p.spellId = p.summonSkillId;
        p.rankLevel = p.uiRankLevel;

        g_State.players.push_back(p);
    }
}

BattleStats GetBattleStats() {
    BattleStats stats = {};
    void* showFightDataInstance = nullptr;
    Il2CppGetStaticFieldValue("Assembly-CSharp.dll", "", "ShowFightData", "Instance", &showFightDataInstance);
    if (showFightDataInstance) {
        auto* pData = static_cast<ShowFightDataTiny_Layout*>(showFightDataInstance);
        stats.iCampAKill = pData->m_iCampAKill;
        // ... (rest of stats)
    }
    return stats;
}

float GetBattleTime() {
    if (g_isBattleTimerRunning) {
        return std::chrono::duration_cast<std::chrono::duration<float>>(std::chrono::steady_clock::now() - g_battleStartTime).count();
    } else {
        return g_elapsedBattleTime.count();
    }
}

void MonitorBattleState() {
    void *logicBattleManager = nullptr;
    Il2CppGetStaticFieldValue("Assembly-CSharp.dll", "", "LogicBattleManager", "Instance", &logicBattleManager);
    if (!logicBattleManager) return;

    int currentBattleState = GetBattleState(logicBattleManager);

    if (currentBattleState != g_State.battleState) {
        if (currentBattleState == 6 && !g_isBattleTimerRunning) {
            g_isBattleTimerRunning = true;
            g_battleStartTime = std::chrono::steady_clock::now();
            g_elapsedBattleTime = std::chrono::duration<float>(0);
            __android_log_print(ANDROID_LOG_INFO, "MLBS_TIMER", "Battle timer started.");
        } 
        else if (currentBattleState == 7 && g_isBattleTimerRunning) {
            g_isBattleTimerRunning = false;
            g_elapsedBattleTime = std::chrono::steady_clock::now() - g_battleStartTime;
            __android_log_print(ANDROID_LOG_INFO, "MLBS_TIMER", "Battle timer stopped. Final time: %f", g_elapsedBattleTime.count());
        }
        std::lock_guard<std::mutex> lock(g_State.stateMutex);
        g_State.battleState = currentBattleState;
    }
    
    if ((currentBattleState == 2 || currentBattleState == 3) && g_State.roomInfoEnabled) {
        UpdatePlayerInfo();
    }
}

void DrawModMenu() {
    if (!g_State.showMenu) return;
    ImGui::SetNextWindowSize(ImVec2(800, 600), ImGuiCond_FirstUseEver);
    ImGui::Begin("MLBS v0.2 (Diagnostic)", &g_State.showMenu);
    // ... (rest of menu drawing)
    ImGui::End();
}

void SetupImgui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    int(*get_width)(void*) = (int (*)(void*)) Il2CppGetMethodOffset("UnityEngine.dll", "UnityEngine", "Screen", "get_width", 0);
    int(*get_height)(void*) = (int (*)(void*)) Il2CppGetMethodOffset("UnityEngine.dll", "UnityEngine", "Screen", "get_height", 0);
	io.DisplaySize = ImVec2((float)get_width(0), (float)get_height(0));
	ImGui::StyleColorsDark();
    // ... (rest of style setup)
    ImGui_ImplOpenGL3_Init("#version 100");
    ImFontConfig font_cfg;
    io.Fonts->AddFontFromMemoryTTF(&Roboto_Regular, sizeof(Roboto_Regular), 40.0, &font_cfg, io.Fonts->GetGlyphRangesCyrillic());
    ImGui::GetStyle().ScaleAllSizes(3.0f);
}

EGLBoolean hook_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    static bool is_setup = false;
    if (!is_setup) {
		SetupImgui();
        is_setup = true;
    }
    MonitorBattleState();
    ImGuiIO &io = ImGui::GetIO();
    int (*TouchCount)(void*) = (int (*)(void*)) Il2CppGetMethodOffset("UnityEngine.dll", "UnityEngine", "Input", "get_touchCount", 0);
    if (TouchCount(nullptr) > 0) {
        UnityEngine_Touch_Fields touch = ((UnityEngine_Touch_Fields (*)(int)) Il2CppGetMethodOffset("UnityEngine.dll", "UnityEngine", "Input", "GetTouch", 1)) (0);
        // ... (input handling)
    } else {
        io.MouseDown[0] = false;
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
	DrawESP();
	DrawModMenu();
	ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    ImGui::EndFrame();
    return old_eglSwapBuffers(dpy, surface);
}

// FORWARD DECLARATION
static void *master_hack_thread(void *arg);

class MyModule : public zygisk::ModuleBase {
public:
    void onLoad(Api *api, JNIEnv *env) override {
        this->api = api;
        this->env = env;
    }

    void preAppSpecialize(AppSpecializeArgs *args) override {
        const char *process = env->GetStringUTFChars(args->nice_name, nullptr);
        if (strcmp(process, "com.mobile.legends") == 0) {
             api->setOption(zygisk::Option::FORCE_DENYLIST_UNMOUNT);
        } else {
             api->setOption(zygisk::Option::DLCLOSE_MODULE_LIBRARY);
        }
        env->ReleaseStringUTFChars(args->nice_name, process);
    }

    void postAppSpecialize(const AppSpecializeArgs *args) override {
        const char *process = env->GetStringUTFChars(args->nice_name, nullptr);
        if (strcmp(process, "com.mobile.legends") == 0) {
            __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk", "Target process %s detected, starting main thread.", process);
            pthread_t pt;
            pthread_create(&pt, nullptr, master_hack_thread, nullptr);
        }
        env->ReleaseStringUTFChars(args->nice_name, process);
    }

private:
    Api *api;
    JNIEnv *env;
};

static void *master_hack_thread(void *arg) {
    #define MODULE_VERSION "v5-Il2Cpp-Fix-Attempt"
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Module Version: %s", MODULE_VERSION);
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Master hack thread started.");
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Waiting 15 seconds for game libraries to load...");
    sleep(15);
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Assumed game libraries loaded. Attaching Il2Cpp...");
    
    Il2CppAttach("libil2cpp.so");
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Il2Cpp attached.");
    
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Opening system libraries for UI hooks...");
    void *handle_egl = xdl_open("libEGL.so", XDL_DEFAULT);
    void *handle_input = xdl_open("libinput.so", XDL_DEFAULT);
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Libraries opened. Applying Dobby hooks...");
    
    void *xdl_sym_egl = xdl_sym(handle_egl, "eglSwapBuffers", nullptr);
    DobbyHook(xdl_sym_egl, (void*)hook_eglSwapBuffers, (void**)&old_eglSwapBuffers);
    
    void *xdl_sym_input = xdl_sym(handle_input, "_ZN7android13InputConsumer21initializeMotionEventEPNS_11MotionEventEPKNS_12InputMessageE", nullptr);
    DobbyHook(xdl_sym_input, (void*)myInput, (void**)&origInput);
	
    DobbyHook((void *) DobbySymbolResolver(OBFUSCATE("/system/lib/libandroid.so"), OBFUSCATE("ANativeWindow_getWidth")), (void *) _ANativeWindow_getWidth, (void **) &orig_ANativeWindow_getWidth);
	DobbyHook((void *) DobbySymbolResolver(OBFUSCATE("/system/lib/libandroid.so"), OBFUSCATE("ANativeWindow_getHeight")), (void *) _ANativeWindow_getHeight, (void **) &orig_ANativeWindow_getHeight);
    
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Dobby hooks applied. Loading config...");
    LoadConfig(g_State);
    if (g_State.webServerEnabled) {
        StartWebServer();
    } else {
        __android_log_print(ANDROID_LOG_INFO, "MLBS_HOOK", "Web server is disabled in config. Not starting.");
    }
    __android_log_print(ANDROID_LOG_INFO, "MLBS_Zygisk_Debug", "Hack thread finished initialization.");
    
	return nullptr;
}

REGISTER_ZYGISK_MODULE(MyModule)
