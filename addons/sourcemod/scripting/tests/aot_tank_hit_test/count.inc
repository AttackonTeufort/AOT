// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// The Tank hit test's counts: which shots the Tank took, where, and what the
// rockets beside it did. Included from tests/aot_tank_hit_test.sp.

// Of each weapon.
#define MISSES_PRINTED 25

int g_MissesPrinted[WEAPONS];
// Bullets at points that TF2's own hit boxes leave out (the foot of the treads):
// how many, and how many went through. A Tank of TF2's own size lets them
// through as well, so they do not count for the result.
int g_Bare[2];
// How far from the seen Tank pipes went off on it: how many, the sum, the most,
// and how many further than PIPE_FAR. It does not count for the result.
#define PIPE_FAR 12.0
int g_PipeBlasts[SIZES][2];
float g_PipeGaps[SIZES][2];

void CountTrace(int index, int side, int weapon, bool hit, float room, const float start[3], int met)
{
    if (weapon == WEAPON_BULLET && g_Points.Get(index, 5) == 1)
    {
        g_Bare[0]++;
        g_Bare[1] += hit ? 0 : 1;
        return;
    }
    g_Fired[0][g_Size][side][weapon]++;
    if (!hit)
    {
        PrintMiss("stop", weapon, side, index, met, "");
        return;
    }
    g_Hits[0][g_Size][side][weapon]++;
    float end[3];
    TR_GetEndPosition(end);
    float early = room - GetVectorDistance(start, end);
    g_EarlySum[g_Size][side][weapon] += early;
    if (early > g_EarlyMost[g_Size][side][weapon])
    {
        g_EarlyMost[g_Size][side][weapon] = early;
    }
    if (-early > g_LateMost[g_Size][side][weapon])
    {
        g_LateMost[g_Size][side][weapon] = -early;
    }
}

void PrintMiss(const char[] kind, int weapon, int side, int index, int other, const char[] how)
{
    if (g_MissesPrinted[weapon]++ >= MISSES_PRINTED)
    {
        return;
    }
    char class[64] = "nothing";
    if (other >= 0 && IsValidEntity(other))
    {
        GetEntityClassname(other, class, sizeof(class));
    }
    PrintToServer("[TANKHIT] MISS %s size=%.2f stop=%d weapon=%s side=%s part=%d at=%.0f,%.0f,%.0f went_off_on=%s%s", kind, g_Tanks[g_Size], g_Stop + 1, g_WeaponNames[weapon], g_SideNames[side],
        g_Points.Get(index, 1), g_Points.Get(index, 2), g_Points.Get(index, 3), g_Points.Get(index, 4), class, how);
}

// What became of a shot that missed: how far it flew of its way, how far from
// the Tank it went off, and the last thing that is not solid it touched.
void DescribeShot(Shot shot, bool alive, char[] how, int length)
{
    char passed[64] = "nothing";
    int other = shot.passed == INVALID_ENT_REFERENCE ? -1 : EntRefToEntIndex(shot.passed);
    if (other > 0 && IsValidEntity(other))
    {
        GetEntityClassname(other, passed, sizeof(passed));
    }
    FormatEx(how, length, " flew=%.0f/%.0f seen_gap=%.0f box_gap=%.0f passed=%s still_there=%d bounced=%d wall_behind=%d",
        shot.flew, GetVectorDistance(shot.start, shot.target), shot.seenGap, shot.boxGap, passed, alive ? 1 : 0, shot.bounced ? 1 : 0, shot.walled ? 1 : 0);
}

// A thing the map itself has there (a road's brush beside the track) took the
// shot before it was at its point (at a stop: twice): that shot says nothing about
// the Tank.
// The ground (entity 0) is not meant: a shot is not aimed through it.
bool IsStoppedByMap(Shot shot)
{
    if (shot.other <= MaxClients || !IsValidEntity(shot.other) || GetEntProp(shot.other, Prop_Data, "m_iHammerID") == 0
        || shot.flew >= GetVectorDistance(shot.start, shot.target) || shot.seenGap <= 0.0 || shot.boxGap <= 0.0)
    {
        return false;
    }
    char class[64];
    char name[64];
    GetEntityClassname(shot.other, class, sizeof(class));
    GetEntPropString(shot.other, Prop_Data, "m_iName", name, sizeof(name));
    if (strncmp(class, "func_", 5) != 0)
    {
        return false;
    }
    if (g_MapStopped < MISSES_PRINTED)
    {
        PrintToServer("[TANKHIT] MAP_STOPPED size=%.2f stop=%d weapon=%s side=%s by=%s name=%s flew=%.0f/%.0f seen_gap=%.0f", g_Tanks[g_Size], g_Stop + 1,
            g_WeaponNames[shot.weapon], g_SideNames[shot.side], class, name, shot.flew, GetVectorDistance(shot.start, shot.target), shot.seenGap);
    }
    return true;
}

// Takes the shots in the air away uncounted: AOT put the Tank somewhere else
// after they were aimed. They are fired again where it is now.
void DropShots()
{
    for (int row = 0; row < g_Shots.Length; row++)
    {
        int entity = EntRefToEntIndex(g_Shots.Get(row, Shot::ref));
        if (entity != INVALID_ENT_REFERENCE)
        {
            RemoveEntity(entity);
        }
    }
    g_Shots.Clear();
    g_Plan.Clear();
    g_Again.Clear();
}

void CountShots()
{
    for (int row = 0; row < g_Shots.Length; row++)
    {
        Shot shot;
        g_Shots.GetArray(row, shot);
        int entity = EntRefToEntIndex(shot.ref);
        if (entity != INVALID_ENT_REFERENCE)
        {
            RemoveEntity(entity);
        }
        if (shot.kind == KIND_STOP || shot.kind == KIND_DRIVE)
        {
            int drive = shot.kind == KIND_DRIVE ? 1 : 0;
            // A rocket that touched it went off on it; an arrow and a pipe have to have hurt it too.
            bool hit = shot.touched && (shot.weapon <= WEAPON_FAST || shot.blows > 0);
            if (!hit && drive == 0 && !g_SecondTry)
            {
                int again = g_Again.Push(shot.kind);
                g_Again.Set(again, shot.weapon, 1);
                g_Again.Set(again, shot.side, 2);
                g_Again.Set(again, shot.what, 3);
                continue;
            }
            if (!hit && IsStoppedByMap(shot))
            {
                g_MapStopped++;
                continue;
            }
            g_Fired[drive][g_Size][shot.side][shot.weapon]++;
            if (shot.weapon == WEAPON_PIPE && shot.touched)
            {
                g_PipeBlasts[g_Size][0]++;
                g_PipeBlasts[g_Size][1] += shot.seenGap > PIPE_FAR ? 1 : 0;
                g_PipeGaps[g_Size][0] += shot.seenGap;
                g_PipeGaps[g_Size][1] = shot.seenGap > g_PipeGaps[g_Size][1] ? shot.seenGap : g_PipeGaps[g_Size][1];
            }
            if (hit)
            {
                g_Hits[drive][g_Size][shot.side][shot.weapon]++;
            }
            else
            {
                char how[200];
                DescribeShot(shot, entity != INVALID_ENT_REFERENCE, how, sizeof(how));
                PrintMiss(shot.touched ? "touched-no-damage" : (drive == 1 ? "drive" : "stop"), shot.weapon, shot.side, shot.what, shot.other, how);
            }
        }
        else if (shot.kind == KIND_FLOOR)
        {
            CountBeside(shot, g_Floor[g_Size][shot.weapon][shot.what], g_FloorSum[g_Size][shot.weapon][shot.what]);
        }
        else
        {
            CountBeside(shot, g_Past[g_Size][shot.weapon][shot.what], g_PastSum[g_Size][shot.weapon][shot.what]);
        }
    }
    g_Shots.Clear();
    g_Plan.Clear();
}

void CountBeside(Shot shot, int counts[3], float sums[3])
{
    if (shot.other == -1)
    {
        return;
    }
    counts[0]++;
    counts[1] += shot.touched ? 1 : 0;
    counts[2] += shot.blows > 0 ? 1 : 0;
    sums[0] += shot.hurt;
    sums[1] += shot.seenGap;
    sums[2] += shot.boxGap;
}

void PrintBeside(const char[] kind, int size, int launcher, float distance, const int counts[3], const float sums[3])
{
    if (counts[0] > 0)
    {
        float count = float(counts[0]);
        PrintToServer("[TANKHIT] %s size=%.2f launcher=%s distance=%.0f fired=%d touched=%d hurt=%d damage=%.0f seen_gap=%.0f box_gap=%.0f",
            kind, g_Tanks[size], g_LauncherNames[launcher], distance, counts[0], counts[1], counts[2], sums[0] / count, sums[1] / count, sums[2] / count);
    }
}

// The counts, a line each. Returns how many shots at the Tank it did not take.
int PrintShots()
{
    int missed = 0;
    PrintToServer("[TANKHIT] STRAIGHT box=%d/%d", g_Straight[1], g_Straight[0]);
    PrintToServer("[TANKHIT] NO_HIT_BOX bullets=%d through=%d", g_Bare[0], g_Bare[1]);
    PrintToServer("[TANKHIT] SECOND_TRY shots=%d", g_AgainAll);
    PrintToServer("[TANKHIT] BEHIND_GROUND shots_not_fired=%d", g_BehindGround);
    PrintToServer("[TANKHIT] BY_MAP shots_stopped=%d", g_MapStopped);
    PrintToServer("[TANKHIT] NO_PIPE_ROOM rockets_instead=%d", g_NoPipeRoom);
    for (int size = 0; size <= g_Size && size < SIZES; size++)
    {
        PrintToServer("[TANKHIT] PIPE_GAP size=%.2f pipes=%d average=%.1f most=%.1f further_than_%.0f=%d", g_Tanks[size], g_PipeBlasts[size][0],
            g_PipeBlasts[size][0] > 0 ? g_PipeGaps[size][0] / float(g_PipeBlasts[size][0]) : 0.0, g_PipeGaps[size][1], PIPE_FAR, g_PipeBlasts[size][1]);
        for (int drive = 0; drive < 2; drive++)
        {
            for (int side = 0; side < SIDES; side++)
            {
                char line[256];
                for (int weapon = 0; weapon < WEAPONS; weapon++)
                {
                    int fired = g_Fired[drive][size][side][weapon];
                    missed += fired - g_Hits[drive][size][side][weapon];
                    if (fired > 0)
                    {
                        Format(line, sizeof(line), "%s %s=%d/%d", line, g_WeaponNames[weapon], g_Hits[drive][size][side][weapon], fired);
                    }
                }
                PrintToServer("[TANKHIT] HITS %s size=%.2f side=%s%s", drive == 1 ? "drive" : "stop", g_Tanks[size], g_SideNames[side], line);
            }
        }
        for (int side = 0; side < SIDES; side++)
        {
            float bullets = float(g_Hits[0][size][side][WEAPON_BULLET]);
            float boxes = float(g_Hits[0][size][side][WEAPON_BOX]);
            PrintToServer("[TANKHIT] SURFACE size=%.2f side=%s covered=%d bullet_early=%.1f most=%.1f late=%.1f box_early=%.1f most=%.1f late=%.1f", g_Tanks[size], g_SideNames[side], g_Covered[size][side],
                bullets > 0.0 ? g_EarlySum[size][side][0] / bullets : 0.0, g_EarlyMost[size][side][0], g_LateMost[size][side][0],
                boxes > 0.0 ? g_EarlySum[size][side][1] / boxes : 0.0, g_EarlyMost[size][side][1], g_LateMost[size][side][1]);
        }
        for (int launcher = 0; launcher < LAUNCHERS; launcher++)
        {
            for (int row = 0; row < DISTANCES; row++)
            {
                PrintBeside("FLOOR", size, launcher, g_Distances[row], g_Floor[size][launcher][row], g_FloorSum[size][launcher][row]);
            }
            for (int row = 0; row < PASTS; row++)
            {
                PrintBeside("PAST", size, launcher, g_Pasts[row], g_Past[size][launcher][row], g_PastSum[size][launcher][row]);
            }
        }
    }
    return missed;
}
