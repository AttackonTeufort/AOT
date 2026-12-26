// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_LOOKOUTS_INCLUDED
    #endinput
#endif
#define _AOT_NAV_LOOKOUTS_INCLUDED

// AOT: the server does not stand still when TF2 reads the map's doors again.
// Two seconds after a point is taken, a door closes or a setup ends, TF2 works
// out its nav mesh again (CTFNavMesh::RecomputeInternalData), all in one frame:
// 63 to 68 ms on cp_badlands, where a frame has 15 (titantf/titan#2457).
// Three quarters of that is one step, CTFNavMesh::ComputeInvasionAreas: for
// each nav area, the places an enemy may come into view from. Bots only turn
// their heads to these while they walk (CTFBot::UpdateLookingAroundForEnemies);
// no way and no goal is read from them. So AOT leaves that step out of the
// frame and does the same work a few areas a frame, in about a second and a
// half. Until an area has its turn it keeps the places it had.
// The functions are found by name in TF2's library (gamedata/aot.games.txt).
// Where that is not possible (Windows, 64 bit) TF2 does it all in one frame.
// Included from aot.sp.

#define AOT_LOOKOUTS_FUNCTION "CTFNavMesh::ComputeInvasionAreas"
#define AOT_LOOKOUTS_AREA_FUNCTION "CTFNavArea::ComputeInvasionAreaVectors"
#define AOT_LOOKOUTS_LIST "TheNavAreas"
// The frames the work is spread over.
#define AOT_LOOKOUTS_FRAMES 100
// More areas than any map has: the list was not read right.
#define AOT_LOOKOUTS_MOST 65536
// TheNavAreas is a CUtlVector of pointers: the elements first, its size at 12.
#define AOT_LOOKOUTS_SIZE_AT 12

DynamicDetour g_AotLookoutsDetour;
Handle g_AotLookoutsAreaCall;
Address g_AotLookoutsList = Address_Null;
// The next area of the work that is on; -1 for no work.
int g_AotLookoutsNext = -1;

void InitAotNavLookouts()
{
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "gamedata/%s.txt", AOT_GAMEDATA);
    GameData data = FileExists(path) ? new GameData(AOT_GAMEDATA) : null;
    Address all = Address_Null;
    if (data != null)
    {
        all = data.GetMemSig(AOT_LOOKOUTS_FUNCTION);
        g_AotLookoutsList = data.GetMemSig(AOT_LOOKOUTS_LIST);
        StartPrepSDKCall(SDKCall_Raw);
        if (PrepSDKCall_SetFromConf(data, SDKConf_Signature, AOT_LOOKOUTS_AREA_FUNCTION))
        {
            g_AotLookoutsAreaCall = EndPrepSDKCall();
        }
        delete data;
    }
    if (all != Address_Null && g_AotLookoutsList != Address_Null && g_AotLookoutsAreaCall != null)
    {
        g_AotLookoutsDetour = new DynamicDetour(all, CallConv_THISCALL, ReturnType_Void, ThisPointer_Ignore);
        if (!g_AotLookoutsDetour.Enable(Hook_Pre, OnAotComputeLookouts))
        {
            delete g_AotLookoutsDetour;
        }
    }
    if (g_AotLookoutsDetour == null)
    {
        LogMessage("AOT: %s is not found (gamedata/%s.txt); the server stands still for a moment when TF2 reads the map's doors again", AOT_LOOKOUTS_FUNCTION, AOT_GAMEDATA);
    }
}

// The map ends, and its nav areas with it.
void ResetAotNavLookouts()
{
    g_AotLookoutsNext = -1;
}

int GetAotNavAreaCount()
{
    int count = LoadFromAddress(g_AotLookoutsList + view_as<Address>(AOT_LOOKOUTS_SIZE_AT), NumberType_Int32);
    return count > 0 && count < AOT_LOOKOUTS_MOST ? count : 0;
}

public MRESReturn OnAotComputeLookouts()
{
    int count = g_AotRuntime ? GetAotNavAreaCount() : 0;
    if (count == 0)
    {
        g_AotLookoutsNext = -1;
        return MRES_Ignored;
    }
    // The ways on the map changed: work that was on starts over.
    g_AotLookoutsNext = 0;
    AotTrace("aot_nav_lookouts", "areas=%d state=start", count);
    return MRES_Supercede;
}

// Every frame, from OnGameFrame: the next areas.
void StepAotNavLookouts()
{
    if (g_AotLookoutsNext == -1)
    {
        return;
    }
    // Read each time: the list is TF2's.
    int count = GetAotNavAreaCount();
    int last = g_AotLookoutsNext + count / AOT_LOOKOUTS_FRAMES + 1;
    Address areas = LoadFromAddress(g_AotLookoutsList, NumberType_Int32);
    while (g_AotLookoutsNext < last && g_AotLookoutsNext < count)
    {
        Address area = LoadFromAddress(areas + view_as<Address>(g_AotLookoutsNext * 4), NumberType_Int32);
        g_AotLookoutsNext++;
        SDKCall(g_AotLookoutsAreaCall, area);
    }
    if (g_AotLookoutsNext >= count)
    {
        g_AotLookoutsNext = -1;
        AotTrace("aot_nav_lookouts", "areas=%d state=done", count);
    }
}
