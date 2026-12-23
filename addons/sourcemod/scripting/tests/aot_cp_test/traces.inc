// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// aot_cp_test.sp: what AOT's trace lines (AOT_OnTrace) tell the test: the
// robots' spread plan, the gate, the point it holds, the capture time, the
// cappers' values and the decay. Included from aot_cp_test.sp after its globals.

public void AOT_OnTrace(const char[] kind, const char[] detail)
{
    if (StrEqual(kind, "robot_spread"))
    {
        int open = FieldInt(detail, "open");
        g_TraceOpenMost = open > g_TraceOpenMost ? open : g_TraceOpenMost;
        g_SpreadPlans++;
        g_HoldPlans += StrContains(detail, " hold=") != -1 || StrContains(detail, " retake=") != -1 ? 1 : 0;
    }
    else if (StrEqual(kind, "cp_gate"))
    {
        bool shut = StrContains(detail, "state=shut") != -1;
        if (shut && g_Step == STEP_PLAY)
        {
            int need = FieldInt(detail, "need");
            g_NeedMost = need > g_NeedMost ? need : g_NeedMost;
            g_AfterGate += g_Phase == PHASE_AFTER && StrContains(detail, "why=capture") != -1 ? 1 : 0;
        }
        if (shut && g_Step == STEP_PLAY && g_Phase == PHASE_SHUT && g_GateNeed == -1)
        {
            g_GateNeed = FieldInt(detail, "need");
        }
        else if (shut && g_Phase == PHASE_AFTER && StrContains(detail, "why=capture") != -1)
        {
            g_ShutAgain = 1;
        }
        else if (!shut && g_Phase == PHASE_SHUT && g_GateNeed > 0)
        {
            g_GateOpened = 1;
            NextPhase(PHASE_CAPTURE);
        }
    }
    else if (StrEqual(kind, "cp_hold"))
    {
        g_Holds++;
        if (g_Target == -1 && g_Step == STEP_PLAY && g_Phase == PHASE_SHUT)
        {
            PickTarget(FieldInt(detail, "index", -1));
        }
    }
    else if (StrEqual(kind, "cp_cap_time"))
    {
        // No gate names the humans' next point: it is the first one AOT slows
        // that is open to them. AOT slows all of a 5CP map's, last one first.
        if (g_Mode == MODE_RULES && g_Target == -1 && g_Step == STEP_PLAY && FieldFloat(detail, "scale") > 1.0
            && IsNextPoint(FieldInt(detail, "index", -1)))
        {
            PickTarget(FieldInt(detail, "index", -1));
            NextPhase(PHASE_CAPTURE);
        }
        if (FieldInt(detail, "index", -1) == g_Target && g_Target != -1 && FieldFloat(detail, "scale") > 1.0)
        {
            g_Scale = FieldFloat(detail, "scale");
            g_ScaledTime = FieldFloat(detail, "time");
        }
    }
    else if (StrEqual(kind, "cp_capper"))
    {
        g_CapperTraces++;
        int index = StandInIndex(FieldInt(detail, "client"));
        if (index != -1 && FieldInt(detail, "added") == -1)
        {
            g_ScoutLimited += index == 0 ? 1 : 0;
            g_ThirdLimited += index > 0 && FieldInt(detail, "on", -1) == g_Target ? 1 : 0;
        }
    }
    else if (StrEqual(kind, "map_mode_round"))
    {
        g_RoundMode = FieldInt(detail, "mode");
    }
    else if (StrEqual(kind, "cp_decay") && FieldFloat(detail, "time") != FieldFloat(detail, "was"))
    {
        g_Decay = FieldFloat(detail, "time");
    }
}

void PickTarget(int index)
{
    g_Target = index;
    if (index == -1)
    {
        return;
    }
    g_RobotsOwned = PointArray("m_iOwner", index) == RobotSide() ? 1 : 0;
    g_HasSpot = FindPointSpot(index, g_Spot);
    PrintToServer("[CPTEST] the humans' next point is %d (robots own it %d), spot %d", index, g_RobotsOwned, g_HasSpot);
}
