#if defined _AOT_TANK_NAV_ROUTE_INCLUDED
    #endinput
#endif
#define _AOT_TANK_NAV_ROUTE_INCLUDED

// AOT Tank: a route over the navigation mesh, from the robots' spawn to the objective.
// Included from aot.sp.

// A* from area to area. No jump areas, no step higher than a Tank takes,
// and narrow or crouch-only areas cost more. Fills g_AotTankRoute.
bool BuildAotNavRoute(int startArea, int goalArea, const float start[3], const float goal[3])
{
    int count = g_AotNavAreas.Length;
    ArrayList cost = new ArrayList();
    ArrayList parent = new ArrayList(2);
    cost.Resize(count);
    parent.Resize(count);
    for (int area = 0; area < count; area++)
    {
        cost.Set(area, -1.0);
        parent.Set(area, -1, 0);
        parent.Set(area, -1, 1);
    }
    ArrayList heap = new ArrayList(2);
    float goalCenter[3];
    GetAotNavCenter(goalArea, goalCenter);
    cost.Set(startArea, 0.0);
    PushAotNavHeap(heap, 0.0, startArea);
    bool found = false;
    int expanded;
    while (heap.Length > 0 && expanded < 200000)
    {
        float estimate = view_as<float>(heap.Get(0, 0));
        int area = PopAotNavHeap(heap);
        expanded++;
        if (area == goalArea)
        {
            found = true;
            break;
        }
        float areaCenter[3];
        GetAotNavCenter(area, areaCenter);
        float areaCost = cost.Get(area);
        // A stale heap entry for an area reached more cheaply since.
        if (estimate > areaCost + GetVectorDistance(areaCenter, goalCenter) + 1.0)
        {
            continue;
        }
        int first = g_AotNavAreas.Get(area, AOT_NAV_LINK);
        int links = g_AotNavAreas.Get(area, AOT_NAV_LINKS);
        for (int link = first; link < first + links; link++)
        {
            int next = g_AotNavLinks.Get(link, 0);
            if (next < 0 || next == area)
            {
                continue;
            }
            int flags = g_AotNavAreas.Get(next, AOT_NAV_FLAGS);
            if (flags & AOT_NAV_JUMP)
            {
                continue;
            }
            int dir = g_AotNavLinks.Get(link, 1);
            float portal[3];
            GetAotNavPortal(area, next, dir, portal);
            float fromZ = GetAotNavZ(area, portal[0], portal[1]);
            if (portal[2] - fromZ > AOT_TANK_MAX_RISE)
            {
                continue;
            }
            float nextCenter[3];
            GetAotNavCenter(next, nextCenter);
            float step = GetVectorDistance(areaCenter, nextCenter);
            float width = GetAotNavFloat(next, AOT_NAV_SEX) - GetAotNavFloat(next, AOT_NAV_NWX);
            float depth = GetAotNavFloat(next, AOT_NAV_SEY) - GetAotNavFloat(next, AOT_NAV_NWY);
            if (width < 50.0 || depth < 50.0)
            {
                step *= 1.5;
            }
            if (flags & AOT_NAV_CROUCH)
            {
                step *= 5.0;
            }
            float nextCost = areaCost + step;
            float known = cost.Get(next);
            if (known >= 0.0 && known <= nextCost)
            {
                continue;
            }
            cost.Set(next, nextCost);
            parent.Set(next, area, 0);
            parent.Set(next, dir, 1);
            PushAotNavHeap(heap, nextCost + GetVectorDistance(nextCenter, goalCenter), next);
        }
    }
    delete heap;
    delete cost;
    if (!found)
    {
        delete parent;
        return false;
    }
    // Back from the goal to the start, then forward as points.
    ArrayList chain = new ArrayList();
    for (int area = goalArea; area != -1 && chain.Length < 4096; area = parent.Get(area, 0))
    {
        chain.Push(area);
    }
    g_AotTankRoute.Clear();
    PushAotTankPoint(start);
    for (int index = chain.Length - 2; index >= 0; index--)
    {
        int to = chain.Get(index);
        int from = parent.Get(to, 0);
        float portal[3];
        GetAotNavPortal(from, to, parent.Get(to, 1), portal);
        PushAotTankPoint(portal);
    }
    PushAotTankPoint(goal, true);
    delete chain;
    delete parent;
    return g_AotTankRoute.Length >= 2;
}

// Where the robots come from: an enabled "spawnbot" point, or any BLU spawn.
bool FindAotTankStart(float start[3])
{
    int fallback = -1;
    char name[64];
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (GetEntProp(entity, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Blue))
        {
            continue;
        }
        GetEntPropString(entity, Prop_Data, "m_iName", name, sizeof(name));
        if (StrEqual(name, "spawnbot"))
        {
            GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", start);
            return true;
        }
        if (fallback == -1 && !(HasEntProp(entity, Prop_Data, "m_bDisabled") && GetEntProp(entity, Prop_Data, "m_bDisabled")))
        {
            fallback = entity;
        }
    }
    if (fallback == -1)
    {
        return false;
    }
    GetEntPropVector(fallback, Prop_Data, "m_vecAbsOrigin", start);
    return true;
}

// What the robots are after: RED's intel on a CTF map, else the control
// point nearest RED's spawn, the one RED holds last (or the only one on a
// King of the Hill map).
bool FindAotTankGoal(float goal[3], char[] what, int maxlen)
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "item_teamflag")) != -1)
    {
        // Flags plugins make (pickups, markers) are neutral or of another type.
        if (!IsAotRedIntel(entity))
        {
            continue;
        }
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", goal);
        strcopy(what, maxlen, "RED's intel");
        return true;
    }
    float center[3];
    int spawns;
    entity = -1;
    while ((entity = FindEntityByClassname(entity, "info_player_teamspawn")) != -1)
    {
        if (GetEntProp(entity, Prop_Send, "m_iTeamNum") == view_as<int>(TFTeam_Red))
        {
            float origin[3];
            GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
            AddVectors(center, origin, center);
            spawns++;
        }
    }
    if (spawns > 0)
    {
        ScaleVector(center, 1.0 / float(spawns));
    }
    float best = -1.0;
    entity = -1;
    while ((entity = FindEntityByClassname(entity, "team_control_point")) != -1)
    {
        float origin[3];
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        float gap = GetVectorDistance(origin, center);
        if (best < 0.0 || gap < best)
        {
            best = gap;
            goal = origin;
        }
    }
    if (best < 0.0)
    {
        return false;
    }
    strcopy(what, maxlen, "the control point nearest RED");
    return true;
}

// Inside one of BLU's spawn rooms.
bool IsAotTankInBlueSpawnRoom(const float point[3])
{
    int entity = -1;
    while ((entity = FindEntityByClassname(entity, "func_respawnroom")) != -1)
    {
        if (GetEntProp(entity, Prop_Send, "m_iTeamNum") != view_as<int>(TFTeam_Blue))
        {
            continue;
        }
        float origin[3];
        float mins[3];
        float maxs[3];
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", origin);
        GetEntPropVector(entity, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(entity, Prop_Send, "m_vecMaxs", maxs);
        bool inside = true;
        for (int axis = 0; axis < 3 && inside; axis++)
        {
            inside = point[axis] >= origin[axis] + mins[axis] - 16.0 && point[axis] <= origin[axis] + maxs[axis] + 16.0;
        }
        if (inside)
        {
            return true;
        }
    }
    return false;
}

bool PlanAotTankNavRoute(char[] reason, int maxlen)
{
    float start[3];
    float goal[3];
    char what[48];
    if (!FindAotTankStart(start))
    {
        strcopy(reason, maxlen, "no robot spawn");
        return false;
    }
    if (!FindAotTankGoal(goal, what, sizeof(what)))
    {
        strcopy(reason, maxlen, "no intel and no control point");
        return false;
    }
    if (!LoadAotNav(reason, maxlen))
    {
        return false;
    }
    int startArea = FindAotNavArea(start);
    int goalArea = FindAotNavArea(goal);
    bool built = startArea != -1 && goalArea != -1 && startArea != goalArea;
    if (built)
    {
        float goalGround[3];
        goalGround = goal;
        goalGround[2] = GetAotNavZ(goalArea, goal[0], goal[1]);
        float startGround[3];
        startGround = start;
        startGround[2] = GetAotNavZ(startArea, start[0], start[1]);
        built = BuildAotNavRoute(startArea, goalArea, startGround, goalGround);
    }
    int areas = g_AotNavAreas.Length;
    delete g_AotNavAreas;
    delete g_AotNavLinks;
    if (!built)
    {
        FormatEx(reason, maxlen, "no way a Tank can drive from the robots' spawn to %s over %d nav areas", what, areas);
        g_AotTankRoute.Clear();
        return false;
    }
    // The Tank starts where the route leaves BLU's spawn room.
    int leave = 0;
    float point[3];
    for (int index = 0; index < g_AotTankRoute.Length - 2; index++)
    {
        g_AotTankRoute.GetArray(index, point, 3);
        if (!IsAotTankInBlueSpawnRoom(point))
        {
            break;
        }
        leave = index + 1;
    }
    for (int index = 0; index < leave; index++)
    {
        g_AotTankRoute.Erase(0);
    }
    if (g_AotTankRoute.Length > AOT_TANK_MAX_NODES)
    {
        ThinAotTankRoute();
    }
    float end[3];
    g_AotTankRoute.GetArray(g_AotTankRoute.Length - 1, end, 3);
    float flat = SquareRoot((end[0] - goal[0]) * (end[0] - goal[0]) + (end[1] - goal[1]) * (end[1] - goal[1]));
    if (flat > AOT_TANK_GOAL_REACH)
    {
        FormatEx(reason, maxlen, "the route ends %.0f units from %s", flat, what);
        g_AotTankRoute.Clear();
        return false;
    }
    return true;
}
