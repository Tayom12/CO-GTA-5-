// Camera Overhaul - GTA V (Script Hook V)
//
//  - Smoothing   : on foot + in vehicles, 1st + 3rd person. Nudges the game camera, so QuantV effects stay.
//  - Sway        : slow sway using the game's own camera shake (type is its own menu option)
//  - Head bobbing: 1st person on foot, locked to your footsteps
// Menu: F10. Numpad: 8/2 select row, 4/6 change (intensity or sway type), -/+ (num) +/-1,
//                    5 on/off, 0 save.

#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include "natives.h"
#include "main.h"

// ---------------------------------------------------------------- natives
namespace N {
    inline Ped    PlayerPed()           { return invoke<Ped>(0xD80958FC74E988A6ULL); }
    inline Player PlayerId()            { return invoke<Player>(0x4F8644AF03D0E0D6ULL); }
    inline float  FrameTime()           { return invoke<float>(0x15C40837039FFAF7ULL); }
    inline BOOL   PauseMenu()           { return invoke<BOOL>(0xB0034A223497FFCBULL); }
    inline BOOL   InVehicle(Ped p)      { return invoke<BOOL>(0x997ABD671D25CA0BULL, p, 0); }
    inline BOOL   Ragdoll(Ped p)        { return invoke<BOOL>(0x47E4E977581C5B55ULL, p); }
    inline BOOL   Falling(Ped p)        { return invoke<BOOL>(0xFB92A102F1C4DFA3ULL, p); }
    inline BOOL   FreeAiming(Player p)  { return invoke<BOOL>(0x2E397FD2ECD37C87ULL, p); }
    inline float  Speed(Entity e)       { return invoke<float>(0xD5037BA82E12416FULL, e); }
    inline float  CtrlNorm(int control) { return invoke<float>(0xEC3C9B8D5327B563ULL, 0, control); }

    inline BOOL    PlayerDead(Player p) { return PLAYER::IS_PLAYER_DEAD(p); }
    inline BOOL    Cutscene()           { return CUTSCENE::IS_CUTSCENE_ACTIVE(); }
    inline BOOL    SwitchActive()       { return STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS(); }
    inline Vehicle VehicleOf(Ped p)     { return PED::GET_VEHICLE_PED_IS_IN(p, FALSE); }
    inline Vector3 Coords(Entity e)     { return ENTITY::GET_ENTITY_COORDS(e, TRUE); }
    inline Vector3 Velocity(Entity e)   { return ENTITY::GET_ENTITY_VELOCITY(e); }
    inline Vector3 Bone(Ped p, int b)   { return PED::GET_PED_BONE_COORDS(p, b, 0.f, 0.f, 0.f); }

    inline BOOL  CamRendering()         { return CAM::IS_GAMEPLAY_CAM_RENDERING(); }
    inline Cam   RenderingCam()         { return CAM::GET_RENDERING_CAM(); }
    inline int   PedCamView()           { return CAM::GET_FOLLOW_PED_CAM_VIEW_MODE(); }
    inline int   VehCamView()           { return CAM::GET_FOLLOW_VEHICLE_CAM_VIEW_MODE(); }
    inline Vector3 CamPos()             { return CAM::GET_GAMEPLAY_CAM_COORD(); }
    inline Vector3 CamRot()             { return CAM::GET_GAMEPLAY_CAM_ROT(2); }
    inline float CamFov()               { return CAM::GET_GAMEPLAY_CAM_FOV(); }
    inline float RelHeading()           { return CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING(); }
    inline float RelPitch()             { return CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH(); }
    inline void  SetRelHeading(float h) { CAM::SET_GAMEPLAY_CAM_RELATIVE_HEADING(h); }
    inline void  SetRelPitch(float p)   { CAM::SET_GAMEPLAY_CAM_RELATIVE_PITCH(p, 1.0f); }
    inline float CtrlRaw(int c) { return invoke<float>(0x11E65974A982637CULL, 0, c); }          // GET_DISABLED_CONTROL_NORMAL
    inline float CtrlGrp(int g, int c)  { return invoke<float>(0xEC3C9B8D5327B563ULL, g, c); }   // GET_CONTROL_NORMAL(group, control)
    inline float CtrlGrpD(int g, int c) { return invoke<float>(0x11E65974A982637CULL, g, c); }   // GET_DISABLED_CONTROL_NORMAL(group, control)
    inline void  CtrlSet(int c, float v) { invoke<Void>(0xE8A25867FBA3B05EULL, 0, c, v); }   // SET_CONTROL_VALUE_NEXT_FRAME
    inline void  ShakeStart(char* t, float a) { CAM::SHAKE_GAMEPLAY_CAM(t, a); }
    inline void  ShakeAmp(float a)      { CAM::SET_GAMEPLAY_CAM_SHAKE_AMPLITUDE(a); }
    inline void  ShakeStop()            { CAM::STOP_GAMEPLAY_CAM_SHAKING(TRUE); }
    inline BOOL  IsShaking()            { return CAM::IS_GAMEPLAY_CAM_SHAKING(); }

    inline void  DrawRect(float x, float y, float w, float h, int r, int g, int b, int a)
                                        { invoke<Void>(0x3A618A217E5154F0ULL, x, y, w, h, r, g, b, a); }
    inline void  Text(const char* s, float x, float y, float scale, int r, int g, int b, int a = 255) {
        invoke<Void>(0x66E0276CC5F6B9DAULL, 0);                  // font
        invoke<Void>(0x07C837F9A01C34C9ULL, 0.0f, scale);        // scale
        invoke<Void>(0xBE6B23FFA53FB442ULL, r, g, b, a);         // colour
        invoke<Void>(0x2513DFB0FB8400FEULL);                     // outline
        invoke<Void>(0x25FBB336DF1804CBULL, "STRING");           // begin text command
        invoke<Void>(0x6C188BE134E074AAULL, s);                  // add substring
        invoke<Void>(0xCD015E5BB0D96A57ULL, x, y, 0);            // end text command
    }
}

// ---------------------------------------------------------------- settings
enum { FX_SMOOTH = 0, FX_SWAY = 1, FX_BOB = 2, FX_COUNT = 3 };
enum { ROW_SMOOTH = 0, ROW_SWAY = 1, ROW_TYPE = 2, ROW_BOB = 3, ROW_COUNT = 4 };
static const int kRowFx[ROW_COUNT] = { FX_SMOOTH, FX_SWAY, -1, FX_BOB };   // -1 = selector row (sway type)
struct Effect { bool on; int pct; };

static HMODULE g_module;
static char    g_iniPath[MAX_PATH];
static char    g_logPath[MAX_PATH];
static int     g_logLines = 0;
static void Log(const char*, ...) {}        // logging removed: nothing is written to disk
static Effect  g_fx[FX_COUNT] = { {true, 40}, {true, 50}, {true, 50} };
static const char* kSection[FX_COUNT] = { "Smoothing", "Sway", "HeadBobbing" };
static const char* kName[FX_COUNT]    = { "Camera Smoothing", "Camera Sway", "Head Bobbing" };
static const char* kScope[FX_COUNT]   = { "1st+3rd, foot+vehicle", "1st+3rd, foot+vehicle", "1st person, every footstep" };

static const char* kShakeTypes[] = { "DRUNK_SHAKE", "FAMILY5_DRUG_TRIP_SHAKE",
                                     "ROAD_VIBRATION_SHAKE", "HAND_SHAKE" };
static const int kShakeCount = (int)(sizeof(kShakeTypes) / sizeof(kShakeTypes[0]));

static int   g_menuKey      = VK_F10;
static int   g_smoothPitch  = 1;       // also smooth up/down
static int   g_smoothSprint = 0;       // keep smoothing while sprinting in third person
static float g_smoothSec   = 0.18f;   // smoothing time constant at 100%
static float g_fpScale     = 0.6f;    // first person uses this share of it (lag is felt much more there)
static int   g_fpEffects    = 1;       // smoothing + bobbing in first person (0 = leave first person untouched)
static char  g_swayType[48] = "DRUNK_SHAKE";
static bool  g_swayTypeChanged = false;
static float g_swayMaxAmp   = 2.00f;
static float g_writeEps     = 0.002f;   // smallest camera correction (degrees) that is written to the game
static float g_bobPitchDeg  = 0.30f;   // dip at every footstep at 100%

static bool  g_menu = false;
static int   g_sel  = 0;
static DWORD g_savedMsgUntil = 0;

static void LoadIni() {
    GetModuleFileNameA(g_module, g_iniPath, MAX_PATH);
    char* dot = strrchr(g_iniPath, '.');
    if (dot) strcpy_s(dot, g_iniPath + MAX_PATH - dot, ".ini");
    strcpy_s(g_logPath, g_iniPath);
    { char* d2 = strrchr(g_logPath, '.'); if (d2) strcpy_s(d2, g_logPath + MAX_PATH - d2, ".log"); }

    g_menuKey = GetPrivateProfileIntA("General", "MenuKeyVK", VK_F10, g_iniPath);
    for (int i = 0; i < FX_COUNT; ++i) {
        g_fx[i].on  = GetPrivateProfileIntA(kSection[i], "Enabled", g_fx[i].on, g_iniPath) != 0;
        g_fx[i].pct = std::clamp((int)GetPrivateProfileIntA(kSection[i], "Intensity", g_fx[i].pct, g_iniPath), 0, 100);
    }
    GetPrivateProfileStringA("Sway", "ShakeType", "DRUNK_SHAKE", g_swayType, 48, g_iniPath);
    bool known = false;
    for (int i = 0; i < kShakeCount; ++i) if (strcmp(g_swayType, kShakeTypes[i]) == 0) known = true;
    if (!known) strcpy_s(g_swayType, "DRUNK_SHAKE");

    auto f = [](const char* k, float d) {
        char buf[32], def[32]; sprintf_s(def, "%.4f", d);
        GetPrivateProfileStringA("Tuning", k, def, buf, 32, g_iniPath);
        return (float)atof(buf);
    };
    g_smoothSec    = f("SmoothingSeconds", g_smoothSec);
    g_fpScale      = f("FirstPersonSmoothingScale", g_fpScale);
    g_fpEffects    = GetPrivateProfileIntA("Tuning", "FirstPersonEffects", 1, g_iniPath);
    g_smoothPitch  = GetPrivateProfileIntA("Tuning", "SmoothPitch", 1, g_iniPath);
    g_smoothSprint = GetPrivateProfileIntA("Tuning", "SmoothWhileSprinting", 0, g_iniPath);
    g_swayMaxAmp   = f("SwayMaxAmplitude", g_swayMaxAmp);
    g_writeEps     = f("WriteThresholdDegrees", g_writeEps);
    g_bobPitchDeg  = f("BobPitchDegrees", g_bobPitchDeg);
}

static void SaveIni() {
    char b[16];
    sprintf_s(b, "%d", g_menuKey);
    WritePrivateProfileStringA("General", "MenuKeyVK", b, g_iniPath);
    for (int i = 0; i < FX_COUNT; ++i) {
        WritePrivateProfileStringA(kSection[i], "Enabled", g_fx[i].on ? "1" : "0", g_iniPath);
        sprintf_s(b, "%d", g_fx[i].pct);
        WritePrivateProfileStringA(kSection[i], "Intensity", b, g_iniPath);
    }
    WritePrivateProfileStringA("Sway", "ShakeType", g_swayType, g_iniPath);
    g_savedMsgUntil = GetTickCount() + 2000;
}

static void CycleShakeType(int dir) {
    int idx = 0;
    for (int i = 0; i < kShakeCount; ++i) if (strcmp(g_swayType, kShakeTypes[i]) == 0) { idx = i; break; }
    idx = (idx + dir + kShakeCount) % kShakeCount;
    strcpy_s(g_swayType, kShakeTypes[idx]);
    g_swayTypeChanged = true;
}

// ---------------------------------------------------------------- keyboard
static void OnKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    if (isUp) return;
    if ((int)key == g_menuKey) { if (!wasDown) g_menu = !g_menu; return; }
    if (!g_menu) return;
    bool selector = (kRowFx[g_sel] < 0);
    Effect* e = selector ? nullptr : &g_fx[kRowFx[g_sel]];
    switch (key) {
    case VK_NUMPAD8: if (!wasDown) g_sel = (g_sel + ROW_COUNT - 1) % ROW_COUNT; break;
    case VK_NUMPAD2: if (!wasDown) g_sel = (g_sel + 1) % ROW_COUNT; break;
    case VK_NUMPAD6: case VK_NUMPAD4: {
        int dir = (key == VK_NUMPAD6) ? +1 : -1;
        if (g_sel == ROW_TYPE) { if (!wasDown) CycleShakeType(dir); }
        else e->pct = std::clamp(e->pct + dir * 5, 0, 100);
        break;
    }
    case VK_ADD:      if (e) e->pct = std::min(100, e->pct + 1); break;
    case VK_SUBTRACT: if (e) e->pct = std::max(0, e->pct - 1); break;
    case VK_NUMPAD5: if (e && !wasDown) e->on = !e->on; break;
    case VK_NUMPAD0: if (!wasDown) SaveIni(); break;
    }
}

// ---------------------------------------------------------------- math
static const float PI  = 3.1415927f;
static const float PI2 = 6.2831853f;
static const float DEG = 0.017453293f;
static float Wrap180(float a) { while (a > 180.f) a -= 360.f; while (a < -180.f) a += 360.f; return a; }
static float WrapPi(float a)  { while (a > PI) a -= PI2; while (a < -PI) a += PI2; return a; }


// ---------------------------------------------------------------- state

static float g_cooldown = 0.f;
static bool  g_stateInit = false, g_prevFp = false, g_prevVeh = false, g_prevSprint = false;
static bool  g_fpLike = false;
static int   g_prevView = -2;
static Ped   g_lastPed = 0;
static float g_shakeCheck = 0.f, g_swayAmp = 0.f;
static int   g_shakeMiss = 0;
static float g_gameFxHold = 0.f, g_prevDist = 0.f, g_distRate = 0.f;
static bool  g_haveDist = false;
static bool  g_shaking = false;
static float g_time = 0.f;

// head bobbing: one downward dip per real footfall
struct Foot { int bone; float floorZ; bool lifted, init; };
static Foot  g_feet[2] = { { 14201, 0, false, false },    // SKEL_L_Foot
                           { 52301, 0, false, false } };  // SKEL_R_Foot
static float g_bobT = 1.f, g_bobLen = 0.26f, g_bobAmp = 0.f;

// smoothing: g_lag = how far the shown camera is still behind where your input has put it
static bool  g_havePrev = false, g_prevLook = false;
static float g_prevYaw, g_prevPitch, g_prevCorrY, g_prevCorrP;
static float g_lagY = 0.f, g_lagP = 0.f;
static float g_carryYaw, g_carryPitch;
static float g_prevBobP;

static void StopSway() { if (g_shaking) { N::ShakeStop(); g_shaking = false; } g_swayAmp = 0.f; }

static bool  g_prevUseRel = false;
static float g_vehTransit = 0.f, g_noHoldTimer = 0.f;
static float g_wP = 0.f;                 // pitch we wrote last (the getter may contain the sway shake)
static bool  g_wValidP = false;

static void ResetSmoothing() {
    g_lagY = g_lagP = 0.f;
    g_carryYaw = g_carryPitch = 0.f;
    g_prevCorrY = g_prevCorrP = 0.f;
    g_havePrev = g_prevLook = g_wValidP = false;
}

static void ResetAll() {
    ResetSmoothing();
    g_bobT = 1.f; g_bobAmp = 0.f; g_prevBobP = 0.f;
    for (auto& f : g_feet) f.init = false;
    g_haveDist = false; g_distRate = 0.f; g_gameFxHold = 0.f; g_shakeMiss = 0; g_vehTransit = 0.f;
    StopSway();
    g_cooldown = 0.f;
    g_stateInit = false;
}

// ---------------------------------------------------------------- smoothed camera
// ---------------------------------------------------------------- main update
static void Update() {
    float dt = std::min(N::FrameTime(), 0.1f);
    if (dt <= 0.f) return;
    if (N::PauseMenu()) return;
    g_time += dt;

    Player pl  = N::PlayerId();
    Ped    ped = N::PlayerPed();

    // character switch / cutscene / death / new character: forget everything and start clean
    if (N::Cutscene() || N::SwitchActive()) { ResetAll(); g_lastPed = 0; return; }
    if (N::PlayerDead(pl)) { ResetAll(); g_lastPed = 0; return; }
    if (ped != g_lastPed) { ResetAll(); g_lastPed = ped; g_cooldown = 1.0f; return; }

    // somebody else (mission camera...) owns the screen: stay out of the way
    if (!N::CamRendering()) { ResetSmoothing(); return; }

    bool inVeh   = N::InVehicle(ped) != 0;
    bool ragdoll = N::Ragdoll(ped) != 0;
    bool aiming  = N::FreeAiming(pl) != 0;
    Entity ent   = inVeh ? (Entity)N::VehicleOf(ped) : (Entity)ped;
    if (!ent) ent = (Entity)ped;
    float speed  = N::Speed(ent);
    float sf     = std::clamp(speed / (inVeh ? 28.f : 6.5f), 0.f, 1.f);

    // first person? (view mode, or the camera sits right at the character's head)
    int  view   = inVeh ? N::VehCamView() : N::PedCamView();
    bool viewFp = (view == 4);
    bool viewTp = (view >= 0 && view <= 2);                    // the game says: third person (close / medium / far)
    if (viewTp) g_fpLike = false;                              // never treat a third person view as first person
    else {
        Vector3 c = N::CamPos(), h = N::Bone(ped, 31086);      // SKEL_Head
        float dx = c.x - h.x, dy = c.y - h.y, dz = c.z - h.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < 0.8f * 0.8f) g_fpLike = true; else if (d2 > 1.4f * 1.4f) g_fpLike = false;
    }
    bool fp = viewFp || g_fpLike;

    bool lookNow = fabsf(N::CtrlNorm(1)) > 0.0001f || fabsf(N::CtrlNorm(2)) > 0.0001f;
    bool moveInput = fabsf(N::CtrlNorm(30)) > 0.1f || fabsf(N::CtrlNorm(31)) > 0.1f;   // you are actually walking
    bool sprintTP = N::CtrlNorm(21) > 0.5f && !inVeh && !fp;

    // game-driven camera zoom (sprint pull-back, jump, vehicle in/out): writing to the game camera snaps its blend,
    // so with the old camera-writing smoothing we stay out until it has settled
    {
        if (inVeh != g_prevVeh) { g_vehTransit = 3.0f; g_haveDist = false; }   // getting in / out of a vehicle
        else if (g_vehTransit > 0.f) g_vehTransit -= dt;
        Vector3 cc = N::CamPos(), ec = N::Coords(ent);
        float gx = cc.x - ec.x, gy = cc.y - ec.y, gz = cc.z - ec.z;
        float dist = sqrtf(gx * gx + gy * gy + gz * gz);
        float rate = (g_haveDist && dt > 0.004f) ? (dist - g_prevDist) / dt : 0.f;
        g_prevDist = dist; g_haveDist = true;
        g_distRate += (rate - g_distRate) * std::min(1.f, dt * 12.f);
        if (g_stateInit && (fp != g_prevFp || view != g_prevView)) g_noHoldTimer = 1.5f;   // view switch: smoothing should resume at once
        else if (g_noHoldTimer > 0.f) g_noHoldTimer -= dt;
        bool zooming = g_noHoldTimer <= 0.f && fabsf(g_distRate) > (inVeh ? 3.0f : 1.5f);
        bool gfx = !fp && (zooming || g_vehTransit > 2.5f || (g_vehTransit > 0.f && g_noHoldTimer <= 0.f && fabsf(g_distRate) > 0.4f) ||
                           (!inVeh && (PED::IS_PED_JUMPING(ped) != 0 || N::Falling(ped) || (sprintTP && !g_smoothSprint))));
        if (gfx) g_gameFxHold = 0.35f; else if (g_gameFxHold > 0.f) g_gameFxHold -= dt;
    }

    // leave the camera alone while the game transitions (view change, vehicle in/out, sprint start/stop)
    if (g_stateInit) {
        float cd = 0.f;
        if (inVeh != g_prevVeh) cd = 0.5f;
        else if (fp != g_prevFp) cd = 0.01f;                // first <-> third person
        else if (sprintTP != g_prevSprint)        cd = 0.3f;
        if (view != g_prevView) cd = std::max(cd, 0.01f);   // V pressed: let the game do its own camera transition untouched
        if (cd > 0.f) { ResetSmoothing(); g_cooldown = std::max(g_cooldown, cd); }
    }
    g_prevFp = fp; g_prevVeh = inVeh; g_prevSprint = sprintTP; g_prevView = view; g_stateInit = true;
    if (g_cooldown > 0.f) g_cooldown -= dt;

    // ---- sway: the game's own slow wobble shake ----
    const Effect& sw = g_fx[FX_SWAY];
    if (g_shaking && g_swayTypeChanged) { N::ShakeStop(); g_shaking = false; }
    g_swayTypeChanged = false;
    g_shakeCheck += dt;
    if (g_shaking && g_shakeCheck > 0.3f) {            // the game clears shakes on view changes: start again (softly)
        g_shakeCheck = 0.f;
        if (!N::IsShaking()) { if (++g_shakeMiss >= 2) { g_shaking = false; g_swayAmp = 0.f; g_shakeMiss = 0; } }
        else g_shakeMiss = 0;
    }
    if (sw.on && sw.pct > 0 && !ragdoll && g_cooldown > 0.f && !g_shaking) {
        // wait: the game just cleared the shake during a view change; start it again after the transition
    } else if (sw.on && sw.pct > 0 && !ragdoll) {
        g_swayAmp += ((fp ? 0.85f : (0.7f + 0.3f * sf)) - g_swayAmp) * std::min(1.f, dt * 3.f);   // first person: constant, no pumping with speed
        float amp = (sw.pct / 100.f) * g_swayMaxAmp * g_swayAmp;
        if (!g_shaking) { N::ShakeStart(g_swayType, amp); g_shaking = true; g_shakeCheck = 0.f; }
        N::ShakeAmp(amp);
    } else StopSway();

    // ---- head bobbing: a dip each time a foot comes down ----
    const Effect& bo = g_fx[FX_BOB];
    bool onFoot  = !inVeh && !ragdoll;
    bool bobWant = bo.on && bo.pct > 0 && onFoot && fp && g_fpEffects && !N::Falling(ped) && !aiming && speed > 0.5f && moveInput;
    if (onFoot) {
        float rootZ = N::Coords(ped).z;
        for (int i = 0; i < 2; ++i) {
            Foot& f = g_feet[i];
            float z = N::Bone(ped, f.bone).z - rootZ;
            if (!f.init) { f.floorZ = z; f.lifted = false; f.init = true; continue; }
            f.floorZ = std::min(z, f.floorZ + 0.08f * dt);            // lowest recent height = the ground
            if (z > f.floorZ + 0.05f) f.lifted = true;                // foot is in the air
            else if (f.lifted && z < f.floorZ + 0.025f) {             // ...and has just landed
                f.lifted = false;
                if (bobWant && g_bobT >= g_bobLen) { g_bobT = 0.f; g_bobLen = 0.28f - 0.10f * sf; }
            }
        }
    } else for (auto& f : g_feet) f.init = false;

    g_bobAmp += ((bobWant ? (0.6f + 0.4f * sf) : 0.f) - g_bobAmp) * std::min(1.f, dt * 8.f);
    float bobP = 0.f;
    if (g_bobT < g_bobLen) {
        g_bobT += dt;
        float w = sinf(PI * std::min(1.f, g_bobT / g_bobLen));        // 0 -> 1 -> 0, never above the resting angle
        bobP = -w * w * g_bobPitchDeg * (bo.pct / 100.f) * g_bobAmp;
    }

    // ================= smoothing + bob, written to the game camera =================
    if (g_cooldown > 0.f || (sprintTP && !g_smoothSprint) || (fp && !g_fpEffects) || g_gameFxHold > 0.f) {
        ResetSmoothing(); g_prevBobP = 0.f; return;
    }

    const Effect& sm = g_fx[FX_SMOOTH];
    bool smoothActive = sm.on && sm.pct > 0 && !aiming && !ragdoll;
    Vector3 rot = N::CamRot();
    // in a vehicle the world angle also turns with the vehicle, so measure relative to it
    if (inVeh != g_prevUseRel) { g_prevUseRel = inVeh; ResetSmoothing(); }
    float yaw = inVeh ? N::RelHeading() : rot.z, pitch = inVeh ? N::RelPitch() : rot.x;

    // how far did YOUR input turn the camera last frame = real movement minus what we added ourselves
    float uY = 0.f, uP = 0.f;
    if (g_havePrev && g_prevLook) {
        uY = Wrap180(yaw - g_prevYaw - g_prevCorrY);
        uP = pitch - g_prevPitch - g_prevCorrP;
        if (fabsf(uY) > 30.f || fabsf(uP) > 30.f) {      // look-behind / cut / teleport: don't touch
            ResetSmoothing(); g_cooldown = 0.5f; g_prevBobP = 0.f; return;
        }
    }

    float corrY = 0.f, corrP = 0.f;
    if (smoothActive) {
        float kk    = sm.pct / 100.f;
        float tau   = powf(kk, 1.5f) * g_smoothSec * (fp ? g_fpScale : 1.f);
        float alpha = 1.f - expf(-dt / (tau + 0.001f));
        if (!g_smoothPitch) uP = 0.f;
        g_lagY = std::clamp(g_lagY + uY, -25.f, 25.f);
        g_lagP = std::clamp(g_lagP + uP, -15.f, 15.f);
        float stepY = g_lagY * alpha, stepP = g_lagP * alpha;    // one stage: can never overshoot
        g_lagY -= stepY; g_lagP -= stepP;
        corrY = stepY - uY; corrP = stepP - uP;
    } else g_lagY = g_lagP = 0.f;            // aiming: stay exactly where the camera is (no late extra turn)

    corrP += bobP - g_prevBobP;
    g_prevBobP = bobP;

    float cY = corrY + g_carryYaw, cP = corrP + g_carryPitch;
    float eps = (bobP != 0.f) ? 0.002f : g_writeEps;
    bool wy = fabsf(cY) > eps, wp = fabsf(cP) > eps;
    if (wy) N::SetRelHeading(Wrap180(N::RelHeading() + cY));
    if (wp) {
        float base = (!lookNow && !g_prevLook && g_wValidP) ? g_wP : N::RelPitch();
        g_wP = std::clamp(base + cP, -89.f, 89.f);
        N::SetRelPitch(g_wP); g_wValidP = true;
    } else if (lookNow) g_wValidP = false;
    g_prevYaw = yaw; g_prevPitch = pitch;
    g_prevCorrY = wy ? cY : 0.f; g_prevCorrP = wp ? cP : 0.f;
    g_carryYaw = wy ? 0.f : cY;  g_carryPitch = wp ? 0.f : cP;
    g_prevLook = lookNow;
    g_havePrev = true;
}

// ---------------------------------------------------------------- menu
static void DrawMenu() {
    if (!g_menu) return;
    const float x = 0.02f, y = 0.05f, w = 0.27f, rowH = 0.052f;
    float total = 0.045f + rowH * ROW_COUNT + 0.08f;
    N::DrawRect(x + w / 2, y + total / 2, w, total, 0, 0, 0, 170);
    N::Text("CAMERA OVERHAUL", x + 0.01f, y + 0.005f, 0.45f, 255, 255, 255);

    for (int row = 0; row < ROW_COUNT; ++row) {
        float ry = y + 0.045f + row * rowH;
        if (row == g_sel) N::DrawRect(x + w / 2, ry + 0.022f, w - 0.01f, rowH - 0.004f, 255, 255, 255, 40);
        char line[96];

        if (row == ROW_TYPE) {                                   // selector row
            N::Text("Sway Type", x + 0.01f, ry, 0.34f, 255, 220, 120);
            N::Text("change with Num4 / Num6", x + 0.01f, ry + 0.022f, 0.22f, 180, 180, 180);
            sprintf_s(line, "< %s >", g_swayType);
            N::Text(line, x + 0.13f, ry, 0.27f, 255, 255, 255);
            continue;
        }
        int i = kRowFx[row];
        int r = g_fx[i].on ? 120 : 160, g = g_fx[i].on ? 255 : 160, b = g_fx[i].on ? 120 : 160;
        sprintf_s(line, "%s  %s", kName[i], g_fx[i].on ? "ON" : "OFF");
        N::Text(line, x + 0.01f, ry, 0.34f, r, g, b);
        N::Text(kScope[i], x + 0.01f, ry + 0.022f, 0.22f, 180, 180, 180);

        float bx = x + 0.16f, bw = 0.075f;
        N::DrawRect(bx + bw / 2, ry + 0.014f, bw, 0.012f, 60, 60, 60, 220);
        float fw = bw * g_fx[i].pct / 100.f;
        if (fw > 0.f) N::DrawRect(bx + fw / 2, ry + 0.014f, fw, 0.012f, 80, 200, 255, 230);
        sprintf_s(line, "%d%%", g_fx[i].pct);
        N::Text(line, bx + bw + 0.006f, ry, 0.30f, 255, 255, 255);
    }
    float fy = y + 0.045f + rowH * ROW_COUNT + 0.005f;
    N::Text("Num8/2 select   Num4/6 change   Num+/- 1%", x + 0.01f, fy, 0.22f, 200, 200, 200);
    N::Text(GetTickCount() < g_savedMsgUntil ? "Saved to ini" : "Num5 on/off   Num0 save   F10 close",
            x + 0.01f, fy + 0.02f, 0.22f, 200, 200, 200);
}

// ---------------------------------------------------------------- entry
static void ScriptMain() {
    LoadIni();
    while (true) {
        Update();
        DrawMenu();
        WAIT(0);
    }
}

BOOL APIENTRY DllMain(HMODULE hInst, DWORD reason, LPVOID) {
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        g_module = hInst;
        scriptRegister(hInst, ScriptMain);
        keyboardHandlerRegister(OnKey);
        break;
    case DLL_PROCESS_DETACH:
        keyboardHandlerUnregister(OnKey);
        scriptUnregister(hInst);
        break;
    }
    return TRUE;
}
