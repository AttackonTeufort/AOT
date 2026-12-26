// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_POINT_LOCK_INCLUDED
    #endinput
#endif
#define _AOT_POINT_LOCK_INCLUDED

// AOT: no control point can be captured until the wave begins.
// On a normal map TF2 keeps the points shut until the round is live. In Mann
// vs. Machine it never does (CTFGameRules::PointsMayBeCaptured is always
// true), so a player who walked to the middle of a 5CP map took it before
// wave 1, and between two waves (cp_sunshine, #107).
// While no wave runs AOT shows every point as locked, in the objective
// resource that both the HUD and TF2's capture rule read (TeamMayCapturePoint).
// The points themselves are not touched: a point's own m_bLocked stays what
// the map, the King of the Hill or Arena unlock and AOT's other rules make it,
// no lock output fires, and it is what players see again once the wave begins.
// So the points open in the map's own order. AOT's code asks
// IsAotPointLocked, not the resource.
// TF2 lets a point that needs only itself be taken while locked, so a capture
// area is also told that points may not be captured. Only while the area
// thinks: AOT and the map can still set an owner between waves. A cart is not
// a point and is left alone.
// Included from aot.sp.

#define AOT_CAPTURE_FUNCTION "CTFGameRules::PointsMayBeCaptured"

DynamicDetour g_AotCaptureDetour;
// The points show as locked because no wave runs.
bool g_AotPointsHeld;
// The capture area of a point is thinking right now.
bool g_AotPointThinking;

void InitAotPointLock()
{
    HookEvent("mvm_begin_wave", OnAotPointLockWaveBegin, EventHookMode_PostNoCopy);

    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "gamedata/%s.txt", AOT_GAMEDATA);
    GameData data = FileExists(path) ? new GameData(AOT_GAMEDATA) : null;
    Address capture = data != null ? data.GetMemSig(AOT_CAPTURE_FUNCTION) : Address_Null;
    delete data;
    if (capture != Address_Null)
    {
        g_AotCaptureDetour = new DynamicDetour(capture, CallConv_THISCALL, ReturnType_Bool, ThisPointer_Ignore);
        if (!g_AotCaptureDetour.Enable(Hook_Pre, OnAotPointsMayBeCaptured))
        {
            delete g_AotCaptureDetour;
        }
    }
    if (g_AotCaptureDetour == null)
    {
        LogMessage("AOT: %s is not found (gamedata/%s.txt); before a wave points are only locked as TF2 locks them", AOT_CAPTURE_FUNCTION, AOT_GAMEDATA);
    }
}

void HandleAotPointLockEntity(int entity, const char[] classname)
{
    if (StrEqual(classname, "trigger_capture_area"))
    {
        SDKHook(entity, SDKHook_Think, OnAotCaptureThink);
        SDKHook(entity, SDKHook_ThinkPost, OnAotCaptureThinkPost);
    }
}

public void OnAotCaptureThink(int entity)
{
    g_AotPointThinking = g_AotPointsHeld && GetAotCpAreaIndex(entity) != -1;
}

public void OnAotCaptureThinkPost(int entity)
{
    g_AotPointThinking = false;
}

public MRESReturn OnAotPointsMayBeCaptured(DHookReturn result)
{
    if (!g_AotPointThinking || IsAotWaveRunning())
    {
        return MRES_Ignored;
    }
    result.Value = false;
    return MRES_Supercede;
}

// Locked by the map, the mode or AOT's other rules, whether a wave runs or not.
bool IsAotPointLocked(int resource, int index)
{
    int point = g_AotPointsHeld ? FindAotCpPoint(index) : -1;
    if (point != -1)
    {
        return GetEntProp(point, Prop_Data, "m_bLocked") != 0;
    }
    return GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index) != 0;
}

// Again on every tick: a point that is locked or unlocked meanwhile, or made
// again by a round restart, writes its own lock to the resource.
void TickAotPointLock()
{
    if (!AreAotMapRulesWanted() || IsAotWaveRunning())
    {
        OpenAotPoints();
        return;
    }
    int resource = GetAotObjectiveResource();
    int count = GetAotCpPointCount(resource);
    for (int index = 0; index < count; index++)
    {
        if (!GetEntProp(resource, Prop_Send, "m_bCPLocked", _, index))
        {
            SetEntProp(resource, Prop_Send, "m_bCPLocked", 1, 1, index);
        }
    }
    if (count > 0 && !g_AotPointsHeld)
    {
        g_AotPointsHeld = true;
        LogMessage("AOT: %d control points of %s are locked until wave %d begins", count, g_AotMap, GetAotWave());
        AotTrace("aot_point_lock", "when=locked points=%d wave=%d", count, GetAotWave());
    }
}

public void OnAotPointLockWaveBegin(Event event, const char[] name, bool dontBroadcast)
{
    OpenAotPoints();
}

// Every point shows its own lock again.
void OpenAotPoints()
{
    if (!g_AotPointsHeld)
    {
        return;
    }
    g_AotPointsHeld = false;
    int resource = GetAotObjectiveResource();
    int count = GetAotCpPointCount(resource);
    int open;
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
        if (index < 0 || index >= count)
        {
            continue;
        }
        bool locked = GetEntProp(point, Prop_Data, "m_bLocked") != 0;
        SetEntProp(resource, Prop_Send, "m_bCPLocked", locked, 1, index);
        open += locked ? 0 : 1;
    }
    LogMessage("AOT: wave %d begins on %s: %d of %d control points unlocked, to take in the map's order", GetAotWave(), g_AotMap, open, count);
    AotTrace("aot_point_lock", "when=open points=%d open=%d wave=%d", count, open, GetAotWave());
}

// The next map has its own points.
void ResetAotPointLock()
{
    g_AotPointsHeld = false;
    g_AotPointThinking = false;
}
