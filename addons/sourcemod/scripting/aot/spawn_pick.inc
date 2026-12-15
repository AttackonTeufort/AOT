// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_SPAWN_PICK_INCLUDED
    #endinput
#endif
#define _AOT_SPAWN_PICK_INCLUDED

// AOT: which of BLU's spawn points the robots come from on a map whose spawn
// rooms go with a round or a control point (AppendAotSpawns in spawns.inc).
// Included from spawns.inc.

// The spawn points BLU has in the round TF2 plays first, the one with the
// highest priority (cpr_priority), in place of those found before. Changes
// nothing on a map without rounds.
void PickAotRoundSpawns(ArrayList origins, ArrayList angles, ArrayList rounds, StringMap priorities,
    ArrayList homeOrigins, ArrayList homeAngles)
{
    char round[64];
    char best[64];
    int bestPriority = -2147483647;
    for (int index = 0; index < rounds.Length; index++)
    {
        rounds.GetString(index, round, sizeof(round));
        int priority;
        priorities.GetValue(round, priority);
        if (priority > bestPriority)
        {
            bestPriority = priority;
            strcopy(best, sizeof(best), round);
        }
    }
    if (best[0] != '\0')
    {
        homeOrigins.Clear();
        homeAngles.Clear();
    }
    char origin[64];
    char angle[64];
    for (int index = 0; index < rounds.Length; index++)
    {
        rounds.GetString(index, round, sizeof(round));
        if (!StrEqual(round, best))
        {
            continue;
        }
        origins.GetString(index, origin, sizeof(origin));
        angles.GetString(index, angle, sizeof(angle));
        PushAotSpawn(homeOrigins, homeAngles, origin, angle);
    }
}

// A map whose spawn rooms belong to no team but to whoever holds a control
// point: the rooms of the BLU point farthest from RED's points, BLU's base
// and not a forward room next to the mercs.
void PickAotOwnerSpawns(ArrayList origins, ArrayList angles, ArrayList points, StringMap bluePoints, StringMap pointOrigins,
    ArrayList redPoints, ArrayList homeOrigins, ArrayList homeAngles)
{
    char point[64];
    char best[64];
    char text[64];
    float bestScore = -1.0;
    int dummy;
    for (int index = 0; index < points.Length; index++)
    {
        points.GetString(index, point, sizeof(point));
        if (!bluePoints.GetValue(point, dummy) || !pointOrigins.GetString(point, text, sizeof(text)))
        {
            continue;
        }
        float at[3];
        ParseAotOrigin(text, at);
        // The distance to the nearest RED point.
        float score = 1.0e9;
        for (int red = 0; red < redPoints.Length; red++)
        {
            redPoints.GetString(red, text, sizeof(text));
            float other[3];
            ParseAotOrigin(text, other);
            float distance = GetVectorDistance(at, other);
            if (distance < score)
            {
                score = distance;
            }
        }
        if (score > bestScore)
        {
            bestScore = score;
            strcopy(best, sizeof(best), point);
        }
    }
    if (bestScore < 0.0)
    {
        return;
    }
    char origin[64];
    char angle[64];
    for (int index = 0; index < points.Length; index++)
    {
        points.GetString(index, point, sizeof(point));
        if (!StrEqual(point, best))
        {
            continue;
        }
        origins.GetString(index, origin, sizeof(origin));
        angles.GetString(index, angle, sizeof(angle));
        PushAotSpawn(homeOrigins, homeAngles, origin, angle);
    }
}

// "x y z" from an entity's origin key.
void ParseAotOrigin(const char[] text, float origin[3])
{
    int at;
    char part[24];
    for (int axis = 0; axis < 3; axis++)
    {
        origin[axis] = 0.0;
        if (at == -1)
        {
            continue;
        }
        int next = BreakString(text[at], part, sizeof(part));
        origin[axis] = StringToFloat(part);
        at = next == -1 ? -1 : at + next;
    }
}
