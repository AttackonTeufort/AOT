// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BLU_RULES_INCLUDED
    #endinput
#endif
#define _AOT_BLU_RULES_INCLUDED

// AOT: the rules that keep BLU humans to the robots' side of a wave.
//   - Between waves there are no robots to fight: BLU humans and RED (its
//     players and buildings) cannot hurt each other then, and BLU humans
//     cannot stand on a control point, King of the Hill point or payload
//     cart. They cannot pick up a flag either (bomb_carrier.inc).
//   - A BLU human in BLU's spawn room cannot hurt anyone (blu_spawn.inc).
//   - Buildings: TF2 keeps an invader's buildings when it dies, changes
//     class or team, or leaves (CTFPlayer::RemoveAllOwnedEntitiesFromWorld
//     returns early for MvM invaders, so engineer robots leave their sentries
//     behind). For a BLU human that would leave its sentry fighting for a
//     player now on RED, or for nobody. AOT destroys a BLU human's buildings
//     when it leaves BLU or the server, and the ones its new class cannot
//     build when it respawns as another class, as TF2 does for everyone else.
// Included from aot.sp.

// Who is on which side of these rules.
#define AOT_SIDE_NONE 0
#define AOT_SIDE_BLU_HUMAN 1
#define AOT_SIDE_RED 2

bool g_AotDamageHooked[MAXPLAYERS + 1];

// Clients, from their first spawn on.
void HookAotPlayerDamage(int client)
{
    if (!g_AotDamageHooked[client])
    {
        g_AotDamageHooked[client] = true;
        SDKHook(client, SDKHook_OnTakeDamage, OnAotBluRulesDamage);
    }
}

void ForgetAotBluRulesClient(int client)
{
    if (IsAotBluHuman(client))
    {
        RemoveAotBuildings(client, false, "disconnect");
    }
    g_AotDamageHooked[client] = false;
}

// Entities AOT's rules watch, as each one is made.
void HandleAotBluRulesEntity(int entity, const char[] classname)
{
    if (StrEqual(classname, "obj_sentrygun") || StrEqual(classname, "obj_dispenser") || StrEqual(classname, "obj_teleporter"))
    {
        SDKHook(entity, SDKHook_OnTakeDamage, OnAotBluRulesDamage);
    }
    else if (StrEqual(classname, "trigger_capture_area"))
    {
        SDKHook(entity, SDKHook_StartTouch, OnAotCaptureAreaTouch);
        SDKHook(entity, SDKHook_Touch, OnAotCaptureAreaTouch);
    }
}

// ---- Damage -------------------------------------------------------------------

public Action OnAotBluRulesDamage(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    if (!IsAotMvmGame())
    {
        return Plugin_Continue;
    }
    int attackerSide = GetAotRulesSide(IsAotClient(attacker) ? attacker : inflictor);
    int victimSide = GetAotRulesSide(victim);
    char reason[16];
    if (IsAotBluHumanProtected(attacker) && victimSide != AOT_SIDE_BLU_HUMAN)
    {
        strcopy(reason, sizeof(reason), "spawn");
    }
    else if (!IsAotWaveRunning() && attackerSide != victimSide && attackerSide != AOT_SIDE_NONE && victimSide != AOT_SIDE_NONE)
    {
        strcopy(reason, sizeof(reason), "between_waves");
    }
    else
    {
        // A Tank hits as hard as it is scaled (tank_scale.inc).
        return ScaleAotTankDamage(attacker, inflictor, damage) ? Plugin_Changed : Plugin_Continue;
    }
    AotTrace("blu_damage_blocked", "attacker=%d victim=%d reason=%s", attacker, victim, reason);
    damage = 0.0;
    return Plugin_Handled;
}

// A player, or a building by its builder.
int GetAotRulesSide(int entity)
{
    if (entity > MaxClients && IsValidEntity(entity) && HasEntProp(entity, Prop_Send, "m_hBuilder"))
    {
        entity = GetEntPropEnt(entity, Prop_Send, "m_hBuilder");
    }
    if (!IsAotClient(entity))
    {
        return AOT_SIDE_NONE;
    }
    if (IsAotBluHuman(entity))
    {
        return AOT_SIDE_BLU_HUMAN;
    }
    return GetClientTeam(entity) == view_as<int>(TFTeam_Red) ? AOT_SIDE_RED : AOT_SIDE_NONE;
}

// ---- Objectives ----------------------------------------------------------------

// A capture area counts the players that touch it (CTriggerAreaCapture). A
// touch it never gets, it never counts; the human also respawns when the
// wave begins (blu_spawn.inc), so nobody stands in an area from setup on.
public Action OnAotCaptureAreaTouch(int area, int other)
{
    if (!IsAotBluHumanBetweenWaves(other))
    {
        return Plugin_Continue;
    }
    return Plugin_Handled;
}

// ---- Buildings ---------------------------------------------------------------

// keepOwn: keep the buildings the human's class builds (it respawned).
void RemoveAotBuildings(int client, bool keepOwn, const char[] why)
{
    TFClassType class = TF2_GetPlayerClass(client);
    static const char kinds[][] = {"obj_sentrygun", "obj_dispenser", "obj_teleporter", "obj_attachment_sapper"};
    int removed;
    for (int kind = 0; kind < sizeof(kinds); kind++)
    {
        TFClassType builder = kind == 3 ? TFClass_Spy : TFClass_Engineer;
        if (keepOwn && class == builder)
        {
            continue;
        }
        int building = -1;
        while ((building = FindEntityByClassname(building, kinds[kind])) != -1)
        {
            if (GetEntPropEnt(building, Prop_Send, "m_hBuilder") != client)
            {
                continue;
            }
            // Destroyed as damage would: it explodes and tells the game.
            SetVariantInt(GetEntProp(building, Prop_Send, "m_iMaxHealth") * 10 + 1000);
            AcceptEntityInput(building, "RemoveHealth");
            removed++;
        }
    }
    if (removed > 0)
    {
        AotTrace("blu_buildings_removed", "client=%d count=%d why=%s", client, removed, why);
    }
}

void OnAotBluRulesPlayerSpawn(int client)
{
    HookAotPlayerDamage(client);
    if (IsAotBluHuman(client))
    {
        RemoveAotBuildings(client, true, "class");
    }
}
