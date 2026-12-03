#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <plugin.h>
#include <memory>
#include <cmath>
#include "SnowField.h"

// This module is intentionally conservative: it does not replace d3d9.dll,
// patch the D3D device, or overwrite game assets.
namespace {
    std::unique_ptr<wintercore::SnowField> g_snow;
    bool g_enabled = true;
    bool g_wasInitialized = false;
    CVector g_lastPlayerPos{};
    CVector g_lastVehiclePos{};
    float g_playerStampDistance = 0.0f;
    float g_vehicleStampDistance = 0.0f;

    float Distance2D(const CVector& a, const CVector& b) {
        const float dx = a.x - b.x, dy = a.y - b.y;
        return std::sqrt(dx*dx + dy*dy);
    }

    void Initialize() {
        if (g_wasInitialized) return;
        wintercore::SnowConfig cfg;
        g_snow.reset(new wintercore::SnowField(cfg));
        g_wasInitialized = true;
    }

    void OnGameProcess() {
        Initialize();
        if (!g_enabled || !g_snow) return;

        // Simulation time-step is clamped to avoid large recovery jumps on stalls.
        g_snow->Update(1.0f / 30.0f);

        // Local player sample: a production build should enumerate all CPeds
        // and all CVehicles, then stamp only when their contact point is grounded.
        CPed* ped = FindPlayerPed();
        if (ped) {
            const CVector p = ped->GetPosition();
            if (g_playerStampDistance == 0.0f) g_lastPlayerPos = p;
            const float d = Distance2D(p, g_lastPlayerPos);
            g_playerStampDistance += d;
            if (g_playerStampDistance >= 0.22f) {
                g_snow->Stamp({p.x, p.y, p.z}, 0.24f, 0.055f);
                g_playerStampDistance = 0.0f;
            }
            g_lastPlayerPos = p;
        }

        CVehicle* vehicle = FindPlayerVehicle(-1, false);
        if (vehicle) {
            const CVector p = vehicle->GetPosition();
            if (g_vehicleStampDistance == 0.0f) g_lastVehiclePos = p;
            const float d = Distance2D(p, g_lastVehiclePos);
            g_vehicleStampDistance += d;
            if (g_vehicleStampDistance >= 0.55f) {
                g_snow->Stamp({p.x, p.y, p.z}, 0.58f, 0.12f);
                g_vehicleStampDistance = 0.0f;
            }
            g_lastVehiclePos = p;
        }
    }
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        plugin::Events::gameProcessEvent += OnGameProcess;
    }
    return TRUE;
}

extern "C" __declspec(dllexport) const char* WinterCore_GetVersion() {
    return "WinterCore source prototype 0.1.0";
}
