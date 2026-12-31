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
// The flag of cp_carrier is not one of these: it lies below the map, where no
// robot can walk to, and the map's script needs it to be handed out.

// A nav area this near is one the robots can take the flag from.
#define AOT_HOME_FLAG_NEAR 200

int g_AotHomeFlags[AOT_MAX_RED_INTEL];
int g_AotHomeFlagCount;
// The robots could walk to a flag of this map once: it stays held from then
// on, also in the seconds the map keeps it below the floor.
bool g_AotHomeFlagSeen;

void ResetAotHomeFlags()
{
    g_AotHomeFlagCount = 0;
    g_AotHomeFlagSeen = false;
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

// The answer comes on the flag's unused health, as for RED's intel.
bool CanAotRobotsTakeFlag(int flag)
{
    if (!g_AotHomeFlagSeen)
    {
        RunAotScript(flag, "NetProps.SetPropInt(self,\"m_iHealth\",NavMesh.GetNavAreaCount()>0&&NavMesh.GetNearestNavArea(self.GetOrigin(),%d,false,false)?%d:%d)", AOT_HOME_FLAG_NEAR, AOT_INTEL_ON_MESH, AOT_INTEL_OFF_MESH);
        g_AotHomeFlagSeen = GetEntProp(flag, Prop_Data, "m_iHealth") == AOT_INTEL_ON_MESH;
    }
    return g_AotHomeFlagSeen;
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
