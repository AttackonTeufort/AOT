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
// The flag of cp_carrier is not one of these: it lies in a room below the map
// that no robot can walk to, and the map's script needs it to be handed out.

// A nav area this near is one the robots can take the flag from.
#define AOT_HOME_FLAG_NEAR 200
// The highest step up a robot can take on its way, in units.
#define AOT_HOME_FLAG_JUMP 72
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
// The last answer, for the trace: 1 yes, 2 no mesh yet, 3 no area, 4 no way,
// 5 a step too high, 6 no place to bring it to; 13 to 15 on the way from there.
int g_AotHomeFlagWay;

void ResetAotHomeFlags()
{
    g_AotHomeFlagCount = 0;
    g_AotHomeFlagSeen = false;
    g_AotHomeFlagLook = 0.0;
    g_AotHomeFlagSpawn = 0;
    g_AotHomeFlagWay = 0;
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

// A way on the mesh from one of the robots' spawn points to the flag, and from
// there to a place to bring it to: an area near the flag is not enough, nor is a
// way there alone, as a robot can drop to cp_carrier's flag but not come back up
// with it. TF2's own search does not look at heights, so each step of the way is
// looked at here: no robot jumps higher than AOT_HOME_FLAG_JUMP. The answer comes
// on the flag's unused health, as for RED's intel.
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
    // Three calls, as one input holds 512 characters: how much higher area b is
    // than a where they meet; whether there is a way (or why not); and the answer.
    RunAotScript(flag, "::AotUp<-function(a,b){local p=a.GetCenter(),q=b.GetCenter(),m=@(p,q,s,t)((p-s>q-t?p-s:q-t)+(p+s<q+t?p+s:q+t))/2,v=Vector(m(p.x,q.x,a.GetSizeX()/2,b.GetSizeX()/2),m(p.y,q.y,a.GetSizeY()/2,b.GetSizeY()/2),0);return b.GetZ(v)-a.GetZ(v)}");
    RunAotScript(flag, "::AotWay<-function(p,q,d){local a=NavMesh.GetNearestNavArea(p,d,false,false),b=NavMesh.GetNearestNavArea(q,%d,false,false),t={};if(!a||!b)return 3;if(a==b)return 1;if(!NavMesh.GetNavAreasFromBuildPath(a,b,q,0.0,%d,true,t))return 4;for(local i=t.len()-1;i>0;i--)if(AotUp(t[\"area\"+i],t[\"area\"+(i-1)])>%d)return 5;return 1}", AOT_HOME_FLAG_NEAR, GetAotRobotTeam(), AOT_HOME_FLAG_JUMP);
    RunAotScript(flag, "if(NavMesh.GetNavAreaCount()>0){local p=self.GetOrigin(),z=null,r=AotWay(Vector(%.0f,%.0f,%.0f),p,300);if(r==1){r=6;while(r!=1&&(z=Entities.FindByClassname(z,\"func_capturezone\")))if(z.GetTeam()==%d||z.GetTeam()==0){r=AotWay(p,z.GetCenter(),%d);if(r!=1)r+=10}}NetProps.SetPropInt(self,\"m_iHealth\",r)}", at[0], at[1], at[2], GetAotRobotTeam(), AOT_HOME_FLAG_NEAR);
    int answer = GetEntProp(flag, Prop_Data, "m_iHealth");
    g_AotHomeFlagSeen = answer == AOT_INTEL_ON_MESH;
    if (answer != g_AotHomeFlagWay)
    {
        g_AotHomeFlagWay = answer;
        AotTrace("goal_flag_way", "map=%s flag=%d answer=%d", g_AotMap, flag, answer);
    }
    if (!g_AotHomeFlagSeen)
    {
        SetEntProp(flag, Prop_Data, "m_iHealth", AOT_INTEL_OFF_MESH);
    }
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
