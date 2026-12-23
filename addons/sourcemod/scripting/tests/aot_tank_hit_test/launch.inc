// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank hit test's projectiles: how each kind is made and starts to fly.
// Included from tests/aot_tank_hit_test.sp.

// TF2's own launchers of pipes and arrows (LaunchByGame), and what one just made.
int g_Mimics[WEAPONS] = { INVALID_ENT_REFERENCE, ... };
char g_CatchClass[32];
int g_Caught = -1;
int g_CaughtGroup;

// How much higher a pipe or an arrow has to fly so that it does not scrape
// over the ground on its way to a point at the Tank's foot. A pipe that met the
// ground first does not go off on the Tank any more: TF2's own rule.
float LiftOver(int tank, const float target[3], const float start[3], const float away[3], float body)
{
    float lift = 0.0;
    for (int look = 0; look < 3; look++)
    {
        float over[3];
        float under[3];
        for (int axis = 0; axis < 3; axis++)
        {
            float near = target[axis] + away[axis] * (body + 1.0);
            over[axis] = near + (start[axis] - near) * 0.5 * look;
        }
        float height = over[2];
        under = over;
        over[2] += 16.0;
        under[2] -= body;
        TR_TraceRayFilter(over, under, MASK_SOLID, RayType_EndPoint, Filter_World, tank);
        if (TR_StartSolid() || !TR_DidHit())
        {
            continue;
        }
        TR_GetEndPosition(over);
        float need = over[2] + body + 1.0 - height;
        lift = need > lift ? need : lift;
    }
    return lift;
}

// The weapon a rocket comes from: TF2 takes its blast radius from it. The
// Direct Hit as TF2 has it, and once more with the x1000 server's radius.
int Launcher(int standIn, int launcher)
{
    int weapon = EntRefToEntIndex(g_Launchers[launcher]);
    if (weapon != INVALID_ENT_REFERENCE)
    {
        return weapon;
    }
    weapon = CreateEntityByName(launcher == LAUNCHER_ROCKET ? "tf_weapon_rocketlauncher" : "tf_weapon_rocketlauncher_directhit");
    SetEntProp(weapon, Prop_Send, "m_iItemDefinitionIndex", launcher == LAUNCHER_ROCKET ? 18 : 127);
    SetEntProp(weapon, Prop_Send, "m_iEntityLevel", 1);
    SetEntProp(weapon, Prop_Send, "m_iEntityQuality", 6);
    SetEntProp(weapon, Prop_Send, "m_bInitialized", 1);
    SetEntPropEnt(weapon, Prop_Send, "m_hOwnerEntity", standIn);
    SetEntProp(weapon, Prop_Send, "m_iTeamNum", HumanSide());
    DispatchSpawn(weapon);
    if (launcher == LAUNCHER_X1000)
    {
        SetVariantString("self.AddAttribute(\"Blast radius decreased\", 0.01, -1)");
        AcceptEntityInput(weapon, "RunScriptCode");
    }
    SetVariantString("printl(\"[TANKHIT] LAUNCHER \" + self.GetClassname() + \" blast radius x\" + self.GetAttribute(\"Blast radius decreased\", 1.0))");
    AcceptEntityInput(weapon, "RunScriptCode");
    g_Launchers[launcher] = EntIndexToEntRef(weapon);
    return weapon;
}

int MakeRocket(int standIn, int launcher, const float start[3], const float velocity[3])
{
    int entity = CreateEntityByName("tf_projectile_rocket");
    int weapon = Launcher(standIn, launcher);
    float angles[3];
    GetVectorAngles(velocity, angles);
    SetEntPropEnt(entity, Prop_Send, "m_hOwnerEntity", standIn);
    SetEntProp(entity, Prop_Send, "m_iTeamNum", HumanSide());
    SetLauncher(entity, weapon);
    TeleportEntity(entity, start, angles, NULL_VECTOR);
    DispatchSpawn(entity);
    SetEntDataFloat(entity, g_RocketDamage, launcher == LAUNCHER_ROCKET ? 90.0 : 112.0, true);
    TeleportEntity(entity, NULL_VECTOR, NULL_VECTOR, velocity);
    return entity;
}

void SetLauncher(int entity, int weapon)
{
    if (HasEntProp(entity, Prop_Send, "m_hLauncher"))
    {
        SetEntPropEnt(entity, Prop_Send, "m_hLauncher", weapon);
    }
    if (HasEntProp(entity, Prop_Send, "m_hOriginalLauncher"))
    {
        SetEntPropEnt(entity, Prop_Send, "m_hOriginalLauncher", weapon);
    }
}

// A pipe or an arrow, made and set up by TF2 (tf_point_weapon_mimic). One made
// by hand lacks what only TF2's own code gives it: a pipe goes off with the
// full damage it was given at its launch, here none, and an arrow without its
// launch time counts as older than 10 seconds and is removed as it touches.
// Then it is made the stand-in's, as fast as a fully drawn bow's. -1 when TF2
// made none: it counts as a miss.
int LaunchByGame(int weapon, int standIn, const float start[3], const float velocity[3])
{
    bool pipe = weapon == WEAPON_PIPE;
    int mimic = EntRefToEntIndex(g_Mimics[weapon]);
    if (mimic == INVALID_ENT_REFERENCE)
    {
        mimic = CreateEntityByName("tf_point_weapon_mimic");
        if (mimic == -1)
        {
            return -1;
        }
        char speed[16];
        FormatEx(speed, sizeof(speed), "%.0f", g_Speeds[weapon]);
        DispatchKeyValue(mimic, "WeaponType", pipe ? "1" : "2");
        DispatchKeyValue(mimic, "SpeedMin", speed);
        DispatchKeyValue(mimic, "SpeedMax", speed);
        DispatchKeyValue(mimic, "Damage", pipe ? "100" : "90");
        DispatchKeyValue(mimic, "SplashRadius", "146");
        DispatchKeyValue(mimic, "SpreadAngle", "0");
        DispatchKeyValue(mimic, "ModelScale", "1");
        DispatchKeyValue(mimic, "Crits", "0");
        DispatchSpawn(mimic);
        g_Mimics[weapon] = EntIndexToEntRef(mimic);
    }
    float angles[3];
    GetVectorAngles(velocity, angles);
    TeleportEntity(mimic, start, angles, NULL_VECTOR);
    g_Caught = -1;
    g_CaughtGroup = -1;
    strcopy(g_CatchClass, sizeof(g_CatchClass), pipe ? "tf_projectile_pipe" : "tf_projectile_arrow");
    AcceptEntityInput(mimic, "FireOnce");
    g_CatchClass[0] = '\0';
    int entity = g_Caught;
    if (entity == -1 || !IsValidEntity(entity))
    {
        return -1;
    }
    SetEntProp(entity, Prop_Send, "m_iTeamNum", HumanSide());
    SetLauncher(entity, Launcher(standIn, LAUNCHER_ROCKET));
    if (pipe)
    {
        SetEntPropEnt(entity, Prop_Send, "m_hThrower", standIn);
    }
    else
    {
        SetEntPropEnt(entity, Prop_Send, "m_hOwnerEntity", standIn);
        SetEntityGravity(entity, g_Falls[weapon]);
    }
    if (g_CaughtGroup != -1)
    {
        // As a player's: the mimic puts its own in another group.
        SetEntProp(entity, Prop_Data, "m_CollisionGroup", g_CaughtGroup);
        EntityCollisionRulesChanged(entity);
    }
    TeleportEntity(entity, start, angles, velocity);
    return entity;
}

public void OnEntityCreated(int entity, const char[] classname)
{
    if (g_CatchClass[0] != '\0' && StrEqual(classname, g_CatchClass))
    {
        g_Caught = entity;
        SDKHook(entity, SDKHook_SpawnPost, OnShotSpawned);
    }
}

public void OnShotSpawned(int entity)
{
    g_CaughtGroup = GetEntProp(entity, Prop_Data, "m_CollisionGroup");
}
