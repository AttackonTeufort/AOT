// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOST_CHECK_WALK_TANK_INCLUDED
    #endinput
#endif
#define _AOT_HOST_CHECK_WALK_TANK_INCLUDED

// The AOT host check: a Tank while the humans attack as BLU (walk.inc). The
// Tank is BLU's: it goes along the cart's track for the humans, and RED's
// robots have to shoot it down. The stand-in only kills robots until the Tank
// comes, and then leaves them alone:
//   - the Tank goes its whole way as it is, with nobody on BLU to protect it,
//     so this is what the robots can do to it;
//   - after TANK_WATCH seconds it gets more health and speed, if it still
//     lives, so that it gets to RED's base, where BLU wins the wave.
//   [HOSTCHECK] WALKTANK map=<map> wave=<n> team=<the Tank's> start=<from
//               where it was first seen to the cart> health=<its most>
//               left=<at the end of that time>
//               robots_hit=<damage RED's robots did while it was left as it
//               is> hitters=<how many robots> near=<most of them within
//               TANK_NEAR units> moved=<units> died=<0|1 in that time>
// Included from walk.inc.

#define TANK_WAIT 150
#define TANK_WATCH 300
#define TANK_NEAR 1200.0
#define TANK_FAST 300.0
#define TANK_STRONG 500000

// 0 no Tank seen in this wave.
int g_TankRef;
int g_TankTeam;
int g_TankHealth;
int g_TankLeft;
int g_TankSeconds;
int g_TankNear;
float g_TankHit;
float g_TankStart;
float g_TankMoved;
float g_TankLast[3];
bool g_TankDied;
bool g_TankHurt;
bool g_TankSped;
bool g_TankHitter[MAXPLAYERS + 1];

void ResetWalkTank()
{
    g_TankRef = 0;
    g_TankSeconds = 0;
    g_TankNear = 0;
    g_TankHit = 0.0;
    g_TankMoved = 0.0;
    g_TankDied = false;
    g_TankHurt = false;
    g_TankSped = false;
    for (int i = 0; i <= MAXPLAYERS; i++)
    {
        g_TankHitter[i] = false;
    }
}

// The mission has a Tank in this wave and the map has a cart's track for it.
bool IsTankWave()
{
    int resource = FindEntityByClassname(-1, "tf_objective_resource");
    char icon[64];
    for (int slot = 0; slot < 24; slot++)
    {
        GetEntPropString(resource, Prop_Send, slot < 12 ? "m_iszMannVsMachineWaveClassNames" : "m_iszMannVsMachineWaveClassNames2", icon, sizeof(icon), slot % 12);
        if (StrContains(icon, "tank", false) != -1)
        {
            return FindWalkWatcher() != -1;
        }
    }
    return false;
}

// One second of a wave with a Tank; false when the wave has none (left).
bool WalkTankTick(int standIn)
{
    if (g_TankRef == 0)
    {
        if (!IsTankWave() || g_WalkTicks > TANK_WAIT)
        {
            return false;
        }
        int tank = FindEntityByClassname(-1, "tank_boss");
        if (tank == -1)
        {
            KillRobots(standIn);
            return true;
        }
        SawTank(tank);
        return true;
    }
    int tank = EntRefToEntIndex(g_TankRef);
    if (tank == INVALID_ENT_REFERENCE)
    {
        // Shot down: the wave goes on with the cart, as the map has it.
        g_TankDied = g_TankDied || !g_TankSped;
        return false;
    }
    strcopy(g_WalkBy, sizeof(g_WalkBy), "tank");
    g_TankSeconds++;
    g_TankLeft = g_TankSped ? g_TankLeft : GetEntProp(tank, Prop_Data, "m_iHealth");
    float at[3];
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", at);
    g_TankMoved += GetVectorDistance(at, g_TankLast);
    g_TankLast = at;
    int near = 0;
    for (int client = 1; client <= MaxClients; client++)
    {
        float robot[3];
        if (IsClientInGame(client) && IsPlayerAlive(client) && AOT_IsMissionBot(client))
        {
            GetClientAbsOrigin(client, robot);
            near += GetVectorDistance(robot, at) < TANK_NEAR ? 1 : 0;
        }
    }
    g_TankNear = near > g_TankNear ? near : g_TankNear;
    // Once it moves, and once its model shows the damage.
    bool hurt = !g_TankHurt && !g_TankSped && g_TankLeft < g_TankHealth / 2;
    if (g_TankSeconds == 5 || hurt)
    {
        g_TankHurt = g_TankHurt || hurt;
        PrintTankSize(tank, hurt ? "hurt" : "spawn");
    }
    if (g_TankSeconds >= TANK_WATCH && !g_TankSped)
    {
        g_TankSped = true;
        SetEntProp(tank, Prop_Data, "m_iHealth", TANK_STRONG);
        SetVariantFloat(TANK_FAST);
        AcceptEntityInput(tank, "SetSpeed");
    }
    return true;
}

void SawTank(int tank)
{
    g_TankRef = EntIndexToEntRef(tank);
    g_TankTeam = GetEntProp(tank, Prop_Send, "m_iTeamNum");
    g_TankHealth = GetEntProp(tank, Prop_Data, "m_iMaxHealth");
    g_TankLeft = GetEntProp(tank, Prop_Data, "m_iHealth");
    GetEntPropVector(tank, Prop_Data, "m_vecAbsOrigin", g_TankLast);
    int cart = FindWalkCart();
    float at[3];
    if (cart != -1)
    {
        GetEntPropVector(cart, Prop_Data, "m_vecAbsOrigin", at);
    }
    g_TankStart = cart != -1 ? GetVectorDistance(at, g_TankLast) : -1.0;
    SDKHook(tank, SDKHook_OnTakeDamagePost, OnWalkTankDamage);
}

public void OnWalkTankDamage(int victim, int attacker, int inflictor, float damage, int damagetype)
{
    if (!g_TankSped && attacker >= 1 && attacker <= MaxClients && IsClientInGame(attacker) && AOT_IsMissionBot(attacker) && GetClientTeam(attacker) == view_as<int>(TFTeam_Red))
    {
        g_TankHit += damage;
        g_TankHitter[attacker] = true;
    }
}

void PrintWalkTank(const char[] map, int wave)
{
    if (g_TankRef == 0)
    {
        return;
    }
    int hitters = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        hitters += g_TankHitter[i] ? 1 : 0;
    }
    PrintToServer("[HOSTCHECK] WALKTANK map=%s wave=%d team=%d start=%.0f health=%d left=%d robots_hit=%.0f hitters=%d near=%d moved=%.0f died=%d",
        map, wave, g_TankTeam, g_TankStart, g_TankHealth, g_TankDied ? 0 : g_TankLeft, g_TankHit, hitters, g_TankNear, g_TankMoved, g_TankDied);
}
