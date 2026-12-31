// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_HOME_FLAG_INCLUDED
    #endinput
#endif
#define _AOT_HOME_FLAG_INCLUDED

// AOT: a flag of the robots' own side that waits out on the map and goes home
// the moment it is dropped (ctf_crasher,
// github.com/AttackonTeufort/AOT/issues/165). Included from aot.sp, after
// red_intel.inc.
//
// Mann vs. Machine hands a flag that is home to a robot that spawned less than
// a second ago (red_intel.inc). ctf_crasher's flag makes its carrier three
// times the size at once, so in the spawn room its head touched the deadly
// trigger above the ceiling: the robot died, the flag went home and the next
// robot got it. When no robot spawned any more, the flag was home for good and
// no other robot goes for a flag that is home: they all stood in there. So
// during a wave this flag counts as dropped where it lies, like RED's intel,
// and the robots walk out to it.
//
// The flag of cp_carrier is not one of these: it lies in a shut room below the
// map, and the map's script needs it to be handed out.

// A nav area this near is one the robots can take the flag from.
#define AOT_HOME_FLAG_NEAR 200
// Seconds between two looks for a way to the flag, each from the next of the
// robots' spawn points.
#define AOT_HOME_FLAG_LOOK 1.0

int g_AotHomeFlags[AOT_MAX_RED_INTEL];
int g_AotHomeFlagCount;
// The robots could walk to a flag of this map once: it stays held from then
// on, also in the seconds the map keeps it below the floor.
bool g_AotHomeFlagSeen;
float g_AotHomeFlagLook;
int g_AotHomeFlagSpawn;

void ResetAotHomeFlags()
{
    g_AotHomeFlagCount = 0;
    g_AotHomeFlagSeen = false;
    g_AotHomeFlagLook = 0.0;
    g_AotHomeFlagSpawn = 0;
}

// Found again every tick: a round restart makes new ones.
void FindAotHomeFlags()
{
    g_AotHomeFlagCount = 0;
    if (!g_AotRuntime || IsAotMvmMap())
    {
        return;
    }
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1 && g_AotHomeFlagCount < AOT_MAX_RED_INTEL)
    {
        if (GetEntProp(flag, Prop_Send, "m_nType") != 0 && IsAotRobotGoalFlag(flag) && GetEntProp(flag, Prop_Data, "m_nReturnTime") == 0 && CanAotRobotsTakeFlag(flag))
        {
            g_AotHomeFlags[g_AotHomeFlagCount++] = AotEntRef(flag);
        }
    }
}

// A way on the mesh from one of the robots' spawn points: an area near the flag
// is not enough, as cp_carrier's flag lies in a shut room with a mesh of its
// own. The answer comes on the flag's unused health, as for RED's intel.
bool CanAotRobotsTakeFlag(int flag)
{
    if (g_AotHomeFlagSeen || g_AotHomeFlagLook > GetGameTime())
    {
        return g_AotHomeFlagSeen;
    }
    g_AotHomeFlagLook = GetGameTime() + AOT_HOME_FLAG_LOOK;
    int spawn = NextAotHomeFlagSpawn();
    if (spawn == -1)
    {
        return false;
    }
    float at[3];
    GetEntPropVector(spawn, Prop_Data, "m_vecAbsOrigin", at);
    SetEntProp(flag, Prop_Data, "m_iHealth", AOT_INTEL_OFF_MESH);
    RunAotScript(flag, "if(NavMesh.GetNavAreaCount()>0){local p=self.GetOrigin(),a=NavMesh.GetNearestNavArea(Vector(%.0f,%.0f,%.0f),300,false,false),b=NavMesh.GetNearestNavArea(p,%d,false,false);if(a&&b&&NavMesh.NavAreaBuildPath(a,b,p,0.0,%d,true))NetProps.SetPropInt(self,\"m_iHealth\",%d)}", at[0], at[1], at[2], AOT_HOME_FLAG_NEAR, GetAotRobotTeam(), AOT_INTEL_ON_MESH);
    g_AotHomeFlagSeen = GetEntProp(flag, Prop_Data, "m_iHealth") == AOT_INTEL_ON_MESH;
    return g_AotHomeFlagSeen;
}

// The robots' spawn points in turn, or -1 when there is none.
int NextAotHomeFlagSpawn()
{
    int first = -1;
    int count = 0;
    int spawn = -1;
    while ((spawn = FindEntityByClassname(spawn, "info_player_teamspawn")) != -1)
    {
        if (GetEntProp(spawn, Prop_Send, "m_iTeamNum") != GetAotRobotTeam())
        {
            continue;
        }
        if (count++ == g_AotHomeFlagSpawn)
        {
            g_AotHomeFlagSpawn++;
            return spawn;
        }
        if (first == -1)
        {
            first = spawn;
        }
    }
    g_AotHomeFlagSpawn = first == -1 ? 0 : 1;
    return first;
}

// Every frame (red_intel.inc). Between waves, and while the humans attack, it
// is home as the map has it: TF2 sends a dropped one home between waves again
// and again, and ctf_crasher lifts it onto the map only after a drop.
void HoldAotHomeFlags()
{
    if (g_AotHomeFlagCount == 0)
    {
        return;
    }
    bool hold = !IsAotBluAttack() && IsAotWaveRunning();
    for (int index = 0; index < g_AotHomeFlagCount; index++)
    {
        int flag = EntRefToEntIndex(g_AotHomeFlags[index]);
        if (flag == INVALID_ENT_REFERENCE)
        {
            continue;
        }
        bool home = GetEntProp(flag, Prop_Send, "m_nFlagStatus") == 0;
        bool held = !home && IsAotIntelHeldHome(flag);
        if (!hold)
        {
            if (held)
            {
                SetEntProp(flag, Prop_Send, "m_nFlagStatus", 0);
                SetEntPropFloat(flag, Prop_Send, "m_flResetTime", 0.0);
            }
            continue;
        }
        if (home || held)
        {
            SetEntProp(flag, Prop_Send, "m_nFlagStatus", AOT_FLAG_DROPPED);
            SetEntPropFloat(flag, Prop_Send, "m_flResetTime", GetGameTime() + AOT_INTEL_HOLD);
        }
        if (home)
        {
            // The frame the wave ends in: TF2 would send it home below the floor.
            SetEntProp(flag, Prop_Data, "m_bReturnBetweenWaves", 0);
            float at[3];
            GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
            AotTrace("goal_flag_held", "map=%s flag=%d x=%.0f y=%.0f z=%.0f", g_AotMap, flag, at[0], at[1], at[2]);
        }
    }
}
