#include <jni.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <unistd.h>
#include <dirent.h>
#include <sys/uio.h>
#include <android/log.h>

#define LOG_TAG "S2CHEAT"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

struct Vec3 { float x, y, z; };
struct Matrix4x4 { float m[4][4]; };

struct Offsets {
    uintptr_t LocalPlayer = 0;
    uintptr_t EntityList  = 0;
    uintptr_t EntityCount = 0;
    uintptr_t Health      = 0;
    uintptr_t Team        = 0;
    uintptr_t Position    = 0;
    uintptr_t ViewMatrix  = 0;
    uintptr_t ViewAngles  = 0;
    uintptr_t BoneMatrix  = 0;
} off;

struct Config {
    bool esp        = true;
    bool aimbot     = true;
    float fov       = 120.0f;
    float smooth    = 1.5f;
    int   teamFilter = 0;
} cfg;

pid_t     g_pid  = 0;
uintptr_t g_base = 0;

pid_t FindProcess(const char* name) {
    DIR* dir = opendir("/proc");
    if (!dir) return 0;
    struct dirent* ent;
    while ((ent = readdir(dir))) {
        if (ent->d_type != DT_DIR) continue;
        pid_t pid = atoi(ent->d_name);
        if (pid <= 0) continue;
        char path[256];
        snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
        FILE* f = fopen(path, "r");
        if (!f) continue;
        char buf[256] = {0};
        fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
        if (strstr(buf, name)) {
            closedir(dir);
            return pid;
        }
    }
    closedir(dir);
    return 0;
}

uintptr_t GetModuleBase(pid_t pid, const char* modName) {
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/maps", pid);
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    char line[512];
    uintptr_t base = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, modName)) {
            uintptr_t start = 0;
            sscanf(line, "%lx-", &start);
            base = start;
            break;
        }
    }
    fclose(f);
    return base;
}

template<typename T>
T ReadMem(uintptr_t addr) {
    T val{};
    struct iovec local  = { &val, sizeof(T) };
    struct iovec remote = { (void*)addr, sizeof(T) };
    ssize_t n = process_vm_readv(g_pid, &local, 1, &remote, 1, 0);
    if (n != (ssize_t)sizeof(T)) return T{};
    return val;
}

template<typename T>
bool WriteMem(uintptr_t addr, const T& val) {
    struct iovec local  = { (void*)&val, sizeof(T) };
    struct iovec remote = { (void*)addr, sizeof(T) };
    ssize_t n = process_vm_writev(g_pid, &local, 1, &remote, 1, 0);
    return n == (ssize_t)sizeof(T);
}

void LoadOffsets(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) { LOGI("offsets.txt not found: %s", path); return; }
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char* key = line;
        uintptr_t val = strtoull(eq + 1, nullptr, 0);

        if (!strcmp(key, "LocalPlayer")) off.LocalPlayer = val;
        else if (!strcmp(key, "EntityList")) off.EntityList = val;
        else if (!strcmp(key, "EntityCount")) off.EntityCount = val;
        else if (!strcmp(key, "Health")) off.Health = val;
        else if (!strcmp(key, "Team")) off.Team = val;
        else if (!strcmp(key, "Position")) off.Position = val;
        else if (!strcmp(key, "ViewMatrix")) off.ViewMatrix = val;
        else if (!strcmp(key, "ViewAngles")) off.ViewAngles = val;
        else if (!strcmp(key, "BoneMatrix")) off.BoneMatrix = val;
    }
    fclose(f);
    LOGI("offsets loaded");
}

bool WorldToScreen(const Vec3& pos, const Matrix4x4& vm, int w, int h, Vec3& out) {
    float clipX = pos.x * vm.m[0][0] + pos.y * vm.m[0][1] + pos.z * vm.m[0][2] + vm.m[0][3];
    float clipY = pos.x * vm.m[1][0] + pos.y * vm.m[1][1] + pos.z * vm.m[1][2] + vm.m[1][3];
    float clipW = pos.x * vm.m[3][0] + pos.y * vm.m[3][1] + pos.z * vm.m[3][2] + vm.m[3][3];
    if (clipW < 0.1f) return false;
    out.x = (w / 2.0f) * (clipX / clipW + 1.0f);
    out.y = (h / 2.0f) * (1.0f - clipY / clipW);
    out.z = clipW;
    return true;
}

void Tick(int screenW, int screenH) {
    uintptr_t localPlayer = ReadMem<uintptr_t>(g_base + off.LocalPlayer);
    if (!localPlayer) return;

    int localTeam = ReadMem<int>(localPlayer + off.Team);
    Vec3 localPos = ReadMem<Vec3>(localPlayer + off.Position);
    Vec3 localAngles = ReadMem<Vec3>(localPlayer + off.ViewAngles);
    Matrix4x4 vm = ReadMem<Matrix4x4>(g_base + off.ViewMatrix);

    uintptr_t entityList = ReadMem<uintptr_t>(g_base + off.EntityList);
    int entityCount = ReadMem<int>(g_base + off.EntityCount);

    if (cfg.aimbot) {
        float bestDist = cfg.fov;
        uintptr_t bestTarget = 0;

        for (int i = 0; i < entityCount; i++) {
            uintptr_t ent = ReadMem<uintptr_t>(entityList + i * sizeof(uintptr_t));
            if (!ent || ent == localPlayer) continue;

            int hp = ReadMem<int>(ent + off.Health);
            if (hp <= 0) continue;

            int team = ReadMem<int>(ent + off.Team);
            if (cfg.teamFilter && team == localTeam) continue;

            Vec3 pos = ReadMem<Vec3>(ent + off.Position);
            Vec3 head = pos; head.z += 0.72f;

            Vec3 sp;
            if (!WorldToScreen(head, vm, screenW, screenH, sp)) continue;

            float dx = sp.x - screenW / 2.0f;
            float dy = sp.y - screenH / 2.0f;
            float dist = sqrtf(dx*dx + dy*dy);

            if (dist < bestDist) {
                bestDist = dist;
                bestTarget = ent;
            }
        }

        if (bestTarget) {
            Vec3 tp = ReadMem<Vec3>(bestTarget + off.Position);
            tp.z += 0.72f;
            Vec3 delta = { tp.x - localPos.x, tp.y - localPos.y, tp.z - localPos.z };
            float dist2d = sqrtf(delta.x*delta.x + delta.y*delta.y);
            float targetYaw   = atan2f(delta.y, delta.x) * 180.0f / 3.14159265f;
            float targetPitch = -atan2f(delta.z, dist2d) * 180.0f / 3.14159265f;

            Vec3 newAngles;
            newAngles.x = localAngles.x + (targetPitch - localAngles.x) / cfg.smooth;
            newAngles.y = localAngles.y + (targetYaw   - localAngles.y) / cfg.smooth;
            newAngles.z = 0.0f;

            WriteMem(localPlayer + off.ViewAngles, newAngles);
        }
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_s2cheat_OverlayService_startCheat(JNIEnv* env, jobject thiz,
                                                   jint width, jint height) {
    g_pid = FindProcess("com.axlebolt.standoff2");
    if (!g_pid) { LOGI("Standoff 2 not running"); return; }

    g_base = GetModuleBase(g_pid, "libil2cpp.so");
    if (!g_base) { LOGI("libil2cpp.so not found"); return; }

    LoadOffsets("/sdcard/S2Cheat/offsets.txt");
    LOGI("PID=%d base=0x%lx", g_pid, g_base);

    while (true) {
        Tick(width, height);
        usleep(8000);
    }
}
