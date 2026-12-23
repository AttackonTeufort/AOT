// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
//
// aot_cp_test.sp: the control points and their capture areas, the spot on a
// point the stand-ins are moved to, the robots counted on each point, and the
// fields of AOT's trace lines. Included from aot_cp_test.sp after its globals.

#define MAX_POINTS 8
// Points the map may want before one (TF2's MAX_PREVIOUS_POINTS).
#define MAX_PREVIOUS 3

int Resource()
{
    return FindEntityByClassname(-1, "tf_objective_resource");
}

int PointArray(const char[] prop, int element)
{
    int resource = Resource();
    return resource == -1 ? 0 : GetEntProp(resource, Prop_Send, prop, _, element);
}

int PointCount()
{
    int resource = Resource();
    int count = resource == -1 ? 0 : GetEntProp(resource, Prop_Send, "m_iNumControlPoints");
    return count > MAX_POINTS ? MAX_POINTS : count;
}

// The humans own every point the map wants before this one (a point that names
// itself needs none).
bool IsNextPoint(int index)
{
    if (index < 0 || index >= MAX_POINTS)
    {
        return false;
    }
    int base = (index + g_HumanTeam * MAX_POINTS) * MAX_PREVIOUS;
    if (PointArray("m_iPreviousPoints", base) == index)
    {
        return true;
    }
    int first = PointArray("m_iPreviousPoints", base);
    if (first < 0 || first >= MAX_POINTS)
    {
        // The map names none (cp_badlands, cp_granary): TF2 opens only the
        // point beside the humans' farthest one, or the first point while they
        // own none (cp_outpost).
        bool owned;
        for (int point = 0; point < PointCount() && !owned; point++)
        {
            owned = PointArray("m_iOwner", point) == g_HumanTeam;
        }
        if (!owned)
        {
            return index == 0;
        }
        return (index > 0 && PointArray("m_iOwner", index - 1) == g_HumanTeam)
            || (index + 1 < PointCount() && PointArray("m_iOwner", index + 1) == g_HumanTeam);
    }
    for (int slot = 0; slot < MAX_PREVIOUS; slot++)
    {
        int previous = PointArray("m_iPreviousPoints", base + slot);
        if (previous >= 0 && previous < MAX_POINTS && PointArray("m_iOwner", previous) != g_HumanTeam)
        {
            return false;
        }
    }
    return true;
}

// The players the map wants on a point for the humans, at least 1.
int RequiredCappers(int index)
{
    int required = index < 0 ? 1 : PointArray("m_iTeamReqCappers", index + g_HumanTeam * MAX_POINTS);
    return required < 1 ? 1 : required;
}

// The point index of a capture area, or -1.
int AreaPoint(int area)
{
    char name[64];
    GetEntPropString(area, Prop_Data, "m_iszCapPointName", name, sizeof(name));
    if (name[0] == '\0')
    {
        return -1;
    }
    char other[64];
    int point = -1;
    while ((point = FindEntityByClassname(point, "team_control_point")) != -1)
    {
        GetEntPropString(point, Prop_Data, "m_iName", other, sizeof(other));
        if (StrEqual(name, other, false))
        {
            int index = GetEntProp(point, Prop_Data, "m_iPointIndex");
            return index >= 0 && index < MAX_POINTS ? index : -1;
        }
    }
    return -1;
}

void AreaBox(int area, float low[3], float high[3])
{
    float origin[3];
    float mins[3];
    float maxs[3];
    GetEntPropVector(area, Prop_Data, "m_vecAbsOrigin", origin);
    GetEntPropVector(area, Prop_Send, "m_vecMins", mins);
    GetEntPropVector(area, Prop_Send, "m_vecMaxs", maxs);
    AddVectors(origin, mins, low);
    AddVectors(origin, maxs, high);
}

// The player stands in (or within margin of) one of the point's areas.
bool IsOnPoint(int client, int index, float margin)
{
    float at[3];
    float low[3];
    float high[3];
    GetClientAbsOrigin(client, at);
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        if (AreaPoint(area) != index)
        {
            continue;
        }
        AreaBox(area, low, high);
        bool inside = true;
        for (int axis = 0; axis < 3 && inside; axis++)
        {
            inside = at[axis] >= low[axis] - margin && at[axis] <= high[axis] + margin;
        }
        if (inside)
        {
            return true;
        }
    }
    return false;
}

int FindPointArea(int index)
{
    int area = -1;
    while ((area = FindEntityByClassname(area, "trigger_capture_area")) != -1)
    {
        if (AreaPoint(area) == index)
        {
            return area;
        }
    }
    return -1;
}

// The floor at the middle of the point's first area.
bool FindPointSpot(int index, float spot[3])
{
    int area = FindPointArea(index);
    if (area == -1)
    {
        return false;
    }
    float low[3];
    float high[3];
    AreaBox(area, low, high);
    float start[3];
    float end[3];
    for (int axis = 0; axis < 3; axis++)
    {
        start[axis] = (low[axis] + high[axis]) / 2.0;
        end[axis] = start[axis];
        spot[axis] = start[axis];
    }
    end[2] = low[2] - 64.0;
    TR_TraceRayFilter(start, end, MASK_PLAYERSOLID, RayType_EndPoint, TraceWorld);
    if (TR_StartSolid() || !TR_DidHit())
    {
        PrintToServer("[CPTEST] no floor under point %d's area; using its middle %.0f %.0f %.0f", index, spot[0], spot[1], spot[2]);
        return true;
    }
    TR_GetEndPosition(spot);
    spot[2] += 10.0;
    return true;
}

public bool TraceWorld(int entity, int mask)
{
    return entity == 0 || entity > MaxClients;
}

// ---- Robots on points (#68) -------------------------------------------------------

// Each tick: the points the robots do not own that robots stand on now.
void LookAtSpread()
{
    int robots = RobotSide();
    int count = PointCount();
    int crowded;
    char line[160];
    for (int index = 0; index < count; index++)
    {
        if (PointArray("m_iOwner", index) == robots || PointArray("m_bCPLocked", index))
        {
            continue;
        }
        int on;
        for (int client = 1; client <= MaxClients; client++)
        {
            if (IsRobot(client) && IsPlayerAlive(client) && IsOnPoint(client, index, SPREAD_MARGIN))
            {
                on++;
            }
        }
        if (on > 0)
        {
            crowded++;
            Format(line, sizeof(line), "%s %d:%d", line, index, on);
        }
    }
    g_SpreadLooks++;
    if (crowded > g_SpreadMost)
    {
        g_SpreadMost = crowded;
    }
    if (crowded >= 2)
    {
        g_SpreadTicks++;
    }
    if (crowded >= 2 || g_StepTicks % 10 == 0)
    {
        PrintToServer("[CPTEST] spread t=%d points_with_robots=%d (point:robots%s)", g_StepTicks, crowded, line[0] != '\0' ? line : " none");
    }
}

// ---- Trace fields -----------------------------------------------------------------

// "<key>=<value>" in a trace detail, the value up to the next space.
bool FieldString(const char[] detail, const char[] key, char[] value, int maxlen)
{
    char find[40];
    FormatEx(find, sizeof(find), "%s=", key);
    int at = StrContains(detail, find);
    // Only a whole key: at the start or after a space.
    while (at > 0 && detail[at - 1] != ' ')
    {
        int next = StrContains(detail[at + 1], find);
        at = next == -1 ? -1 : at + 1 + next;
    }
    if (at == -1)
    {
        value[0] = '\0';
        return false;
    }
    strcopy(value, maxlen, detail[at + strlen(find)]);
    int space = FindCharInString(value, ' ');
    if (space != -1)
    {
        value[space] = '\0';
    }
    return true;
}

int FieldInt(const char[] detail, const char[] key, int fallback = 0)
{
    char value[32];
    return FieldString(detail, key, value, sizeof(value)) ? StringToInt(value) : fallback;
}

float FieldFloat(const char[] detail, const char[] key)
{
    char value[32];
    return FieldString(detail, key, value, sizeof(value)) ? StringToFloat(value) : 0.0;
}
