// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_RED_INTEL_INCLUDED
    #endinput
#endif
#define _AOT_RED_INTEL_INCLUDED

// AOT: RED's intel on a CTF map, at home and away. "RED's" means the
// defenders', as in objective.inc.
// Included from aot.sp.

// Mann vs. Machine hands a flag that is home to a robot that spawned less
// than a second ago, without a touch (CTFBotFetchFlag), as an mvm_ map's
// bomb waits in the robots' spawn. RED's intel would jump into BLU's spawn
// room and the robots would never enter RED's base. So while it is home it
// counts as dropped where it lies, and the robots walk to it. Held every
// frame: a robot can spawn in the frame the intel goes home again.
#define AOT_MAX_RED_INTEL 4
// A held intel's return time, in seconds from now, stays above the low mark.
// One that a player dropped has the map's own, a minute or so: that is how
// IsAotRedIntelAway tells the two apart.
#define AOT_INTEL_HOLD 3600.0
#define AOT_INTEL_HOLD_LOW 1800.0
int g_AotRedIntel[AOT_MAX_RED_INTEL];
int g_AotRedIntelCount;

// An intel with no nav area this near is out of every robot's reach: TF2's
// bots get no path at all to it and stand still where they spawned.
// Mannpower maps are like that, made for the grappling hook AOT leaves out:
// the mesh of ctf_thundermountain ends 880 units from BLU's intel and 2900
// from RED's, and the one of ctf_hellfire covers one base only.
#define AOT_INTEL_MESH_NEAR 600
// Whether this intel has a nav area near it, on the flag's unused health: a
// round restart makes a new flag, which is looked at again.
#define AOT_INTEL_ON_MESH 1
#define AOT_INTEL_OFF_MESH 2
bool g_AotIntelOffMeshLogged;

// Not while the humans attack as BLU: the intel is theirs to take then, and
// the robots walk to the marker anyway.
bool IsAotIntelOffMesh(int flag)
{
    if (IsAotBluAttack())
    {
        return false;
    }
    int state = GetEntProp(flag, Prop_Data, "m_iHealth");
    if (state != AOT_INTEL_ON_MESH && state != AOT_INTEL_OFF_MESH)
    {
        // With no mesh loaded yet the next tick looks again.
        RunAotScript(flag, "if(NavMesh.GetNavAreaCount()>0)NetProps.SetPropInt(self,\"m_iHealth\",NavMesh.GetNearestNavArea(self.GetOrigin(),%d,false,false)?%d:%d)", AOT_INTEL_MESH_NEAR, AOT_INTEL_ON_MESH, AOT_INTEL_OFF_MESH);
        state = GetEntProp(flag, Prop_Data, "m_iHealth");
    }
    if (state != AOT_INTEL_OFF_MESH)
    {
        return false;
    }
    if (!g_AotIntelOffMeshLogged)
    {
        g_AotIntelOffMeshLogged = true;
        LogMessage("AOT: the robots on %s have no way to the intel (no navigation mesh near it), so they go for the players", g_AotMap);
    }
    return true;
}

// RED's intel flags of the map, found again every tick: a round restart
// makes new ones.
void FindAotRedIntel()
{
    g_AotRedIntelCount = 0;
    if (!g_AotRuntime)
    {
        return;
    }
    int marker = GetAotMarker();
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1 && g_AotRedIntelCount < AOT_MAX_RED_INTEL)
    {
        if (flag == marker)
        {
            continue;
        }
        // One the robots cannot walk to is off, and the marker takes them to a
        // player instead (IsAotMarkerWanted).
        if (IsAotRedIntel(flag) && IsAotIntelOffMesh(flag))
        {
            KeepAotRobotIntelOff(flag);
        }
        else if (IsAotRedIntel(flag))
        {
            // The attackers' own until a side switch: on again.
            if (ForgetAotZoneOff(flag))
            {
                AcceptEntityInput(flag, "Enable");
            }
            g_AotRedIntel[g_AotRedIntelCount++] = AotEntRef(flag);
            HideAotRedIntelFromRed(flag);
        }
        // Reversed, a robot is on BLU for one frame before it moves to RED
        // (robot_team.inc), and then the robots' own intel is the enemy's
        // and would be handed to it. Held as dropped instead, it drew every
        // robot to it to send it home, which a robot cannot do in Mann vs.
        // Machine: the in-game check saw them stand on it all wave on 2Fort.
        // Nobody takes this intel on any side, and its icon was on every
        // player's HUD all game. So it is switched off.
        else if (IsAotAttackersOwnIntel(flag))
        {
            KeepAotRobotIntelOff(flag);
        }
    }
    HoldAotRedIntelDropped();
    if (g_AotRedIntelCount > 0)
    {
        DisableAotRedCaptureZones();
    }
}

// The attacking side's own intel, or one of no team: off, and so left out of
// every HUD. The map may have it off already, but shown.
void KeepAotRobotIntelOff(int flag)
{
    if (GetEntProp(flag, Prop_Send, "m_bVisibleWhenDisabled"))
    {
        SetEntProp(flag, Prop_Send, "m_bVisibleWhenDisabled", 0);
    }
    if (!GetEntProp(flag, Prop_Send, "m_bDisabled"))
    {
        AcceptEntityInput(flag, "Disable");
        RememberAotZoneOff(flag);
        AotTrace("robot_intel_off", "flag=%d", flag);
    }
}

void HoldAotRedIntelDropped()
{
    for (int index = 0; index < g_AotRedIntelCount; index++)
    {
        int flag = EntRefToEntIndex(g_AotRedIntel[index]);
        if (flag == INVALID_ENT_REFERENCE || GetEntProp(flag, Prop_Send, "m_bDisabled"))
        {
            continue;
        }
        if (GetEntProp(flag, Prop_Send, "m_nFlagStatus") != 0)
        {
            float left = GetEntPropFloat(flag, Prop_Send, "m_flResetTime") - GetGameTime();
            if (!IsAotIntelHeldHome(flag) || left > AOT_INTEL_HOLD_LOW)
            {
                continue;
            }
        }
        SetEntProp(flag, Prop_Send, "m_nFlagStatus", AOT_FLAG_DROPPED);
        // A dropped flag goes home when this runs out; it is home already.
        SetEntPropFloat(flag, Prop_Send, "m_flResetTime", GetGameTime() + AOT_INTEL_HOLD);
    }
}

// Dropped only in AOT's hold above: the intel is at home.
bool IsAotIntelHeldHome(int flag)
{
    return GetEntProp(flag, Prop_Send, "m_nFlagStatus") == AOT_FLAG_DROPPED
        && GetEntPropFloat(flag, Prop_Send, "m_flResetTime") - GetGameTime() > AOT_INTEL_HOLD_LOW - 60.0;
}

// RED's intelligence at home reads dropped (above), so its status alone
// does not say it.
bool IsAotRedIntelAway()
{
    int flag = -1;
    while ((flag = FindEntityByClassname(flag, "item_teamflag")) != -1)
    {
        if (flag != GetAotMarker() && IsAotRedIntel(flag) && !GetEntProp(flag, Prop_Send, "m_bDisabled") && GetEntProp(flag, Prop_Send, "m_nFlagStatus") != 0 && !IsAotIntelHeldHome(flag))
        {
            return true;
        }
    }
    return false;
}

public void OnGameFrame()
{
    EndAotPackTouch();
    EndAotCashTouch("frame");
    if (g_AotRedIntelCount > 0 && g_AotRuntime)
    {
        HoldAotRedIntelDropped();
        SyncAotHiddenIntel();
    }
    if (g_AotRuntime)
    {
        HoldAotHomeFlags();
        StepAotReach();
        StepAotNavClimb();
    }
    StepAotNavLookouts();
}
