// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_GUARD_INCLUDED
    #endinput
#endif
#define _AOT_BLU_GUARD_INCLUDED

#include <dhooks>

// AOT: keeps a mission's ChangeBotAttributes from crashing the server while
// humans live on BLU. A point_populator_interface's ChangeBotAttributes input
// collects every living BLU player as a robot (CollectPlayers into a list of
// CTFBot, tf_populator_interface.cpp) and reads each one's event attributes,
// memory a human's player does not have. AOT hooks the input on each such
// entity (CBaseEntity::AcceptInput, by the offset in SourceMod's own
// sdktools.games): for that one call the BLU humans count as dead, so TF2
// collects only its robots, and they are alive again before anything else
// runs. Missions fire the input from their waves' outputs and from map logic.
// Included from aot.sp.

DynamicHook g_AotAcceptInputHook;
// The humans hidden for the running input.
int g_AotHiddenHumans[MAXPLAYERS];
int g_AotHiddenCount;

// LIFE_ALIVE and LIFE_DEAD (CBasePlayer::m_lifeState).
#define AOT_LIFE_ALIVE 0
#define AOT_LIFE_DEAD 2

void InitAotBotAttributesGuard()
{
    GameData data = new GameData("sdktools.games");
    if (data == null)
    {
        LogError("AOT: SourceMod's sdktools.games gamedata is missing; humans cannot join BLU");
        return;
    }
    int offset = data.GetOffset("AcceptInput");
    // The size of a pointer, from SourceMod's own temp entity offsets: 4 on
    // a 32-bit server, 8 on a 64-bit one.
    int pointer = data.GetOffset("GetTEName");
    delete data;
    if (offset == -1 || (pointer != 4 && pointer != 8))
    {
        LogError("AOT: sdktools.games has no AcceptInput or GetTEName offset for this game; humans cannot join BLU");
        return;
    }
    // bool AcceptInput(const char *input, CBaseEntity *activator,
    // CBaseEntity *caller, variant_t value, int outputID)
    g_AotAcceptInputHook = new DynamicHook(offset, HookType_Entity, ReturnType_Bool, ThisPointer_CBaseEntity);
    g_AotAcceptInputHook.AddParam(HookParamType_CharPtr);
    g_AotAcceptInputHook.AddParam(HookParamType_CBaseEntity);
    g_AotAcceptInputHook.AddParam(HookParamType_CBaseEntity);
    if (pointer == 8)
    {
        // 64-bit: a variant_t (more than 8 bytes, with a copy constructor)
        // is passed as a pointer to a copy, on Windows and Linux alike.
        g_AotAcceptInputHook.AddParam(HookParamType_ObjectPtr);
    }
    else
    {
        // 32-bit: the 20-byte variant_t itself, on the stack.
        g_AotAcceptInputHook.AddParam(HookParamType_Object, 20, DHookPass_ByVal | DHookPass_ODTOR | DHookPass_OCTOR | DHookPass_OASSIGNOP);
    }
    g_AotAcceptInputHook.AddParam(HookParamType_Int);
}

// Without the guard a BLU human could crash the server: teams.inc keeps
// humans off BLU then.
bool IsAotBotAttributesGuarded()
{
    return g_AotAcceptInputHook != null;
}

void HandleAotGuardEntity(int entity, const char[] classname)
{
    if (IsAotBotAttributesGuarded() && StrEqual(classname, "point_populator_interface"))
    {
        g_AotAcceptInputHook.HookEntity(Hook_Pre, entity, OnAotPopulatorInput);
        g_AotAcceptInputHook.HookEntity(Hook_Post, entity, OnAotPopulatorInputPost);
    }
}

public MRESReturn OnAotPopulatorInput(int entity, DHookReturn result, DHookParam params)
{
    char input[64];
    params.GetString(1, input, sizeof(input));
    if (!StrEqual(input, "ChangeBotAttributes", false))
    {
        return MRES_Ignored;
    }
    g_AotHiddenCount = 0;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsAotBluHuman(client) && GetEntProp(client, Prop_Data, "m_lifeState") == AOT_LIFE_ALIVE)
        {
            SetEntProp(client, Prop_Data, "m_lifeState", AOT_LIFE_DEAD);
            g_AotHiddenHumans[g_AotHiddenCount++] = client;
        }
    }
    AotTrace("bot_attributes_guard", "entity=%d hidden=%d", entity, g_AotHiddenCount);
    return MRES_Ignored;
}

public MRESReturn OnAotPopulatorInputPost(int entity, DHookReturn result, DHookParam params)
{
    for (int index = 0; index < g_AotHiddenCount; index++)
    {
        SetEntProp(g_AotHiddenHumans[index], Prop_Data, "m_lifeState", AOT_LIFE_ALIVE);
    }
    g_AotHiddenCount = 0;
    return MRES_Ignored;
}
