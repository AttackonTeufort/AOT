// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// Whether a robot that did not leave its spawn can walk to the map's flags and
// capture zones at all, for robots.inc. A bot with no path to its goal stands
// still wherever it is put, so moving its start a little helps nothing.
//
//   [HOSTCHECK] GOAL-WAY name=<flag or zone> team=<n> at=<x>,<y>,<z>
//               in_reach=<0|1> areas=<in walking reach of the robot>
//               nearest=<x>,<y>,<z> away=<units from the goal> back_areas=<in
//               walking reach of the goal> back_nearest=<x>,<y>,<z>
//               away=<units from the robot>
//
// nearest is the closest the robot gets to the goal, back_nearest the place
// closest to the robot that still has a way to the goal.

void RunGoalScript(const char[] code)
{
    int script = CreateEntityByName("logic_script");
    if (script == -1)
    {
        return;
    }
    DispatchSpawn(script);
    SetVariantString(code);
    AcceptEntityInput(script, "RunScriptCode");
    RemoveEntity(script);
}

void PrintGoalWays(const float robot[3])
{
    // The height of area a at p, and the climb from area x to area y, as
    // robot_reach.inc reads them: a bot climbs less than 72 units.
    RunGoalScript("::HcZ<-function(a,p){local n=a.GetCorner(0),s=a.GetCorner(2),e=a.GetCorner(1).z,c=a.GetCorner(3).z,u=(p.x-n.x)/(s.x-n.x),w=(p.y-n.y)/(s.y-n.y);u=u<0?0:(u>1?1:u);w=w<0?0:(w>1?1:w);local k=n.z+u*(e-n.z);return k+w*(c+u*(s.z-c)-k)}");
    RunGoalScript("::HcH<-function(x,y){return HcZ(y,x.GetCenter())-HcZ(x,y.GetCenter())}");
    // The areas in walking reach of p; back: those that reach p.
    RunGoalScript("::HcWalk<-function(p,back){local a=NavMesh.GetNearestNavArea(p,600,false,false),s={},q=[],i=0;if(a){q.append(a);s[a.GetID()]<-1}while(i<q.len()&&i<6000){local c=q[i++];for(local d=0;d<4;d++){local n={};c.GetAdjacentAreas(d,n);foreach(k,b in n)if(!(b.GetID() in s)&&(back?HcH(b,c):HcH(c,b))<72){s[b.GetID()]<-1;q.append(b)}}}return{a=a,q=q,s=s}}");
    RunGoalScript("::HcNear<-function(w,p){local m=1e30,s=null;foreach(b in w.q){local l=(b.GetCenter()-p).Length();if(l<m){m=l;s=b}}if(!s)return\"none\";local c=s.GetCenter();return c.x.tointeger()+\",\"+c.y.tointeger()+\",\"+c.z.tointeger()+\" away=\"+m.tointeger()}");
    PrintGoalWaysOf("item_teamflag", robot);
    PrintGoalWaysOf("func_capturezone", robot);
}

void PrintGoalWaysOf(const char[] classname, const float robot[3])
{
    int goal = -1;
    while ((goal = FindEntityByClassname(goal, classname)) != -1)
    {
        char name[64];
        float at[3];
        float mins[3];
        float maxs[3];
        GetEntPropString(goal, Prop_Data, "m_iName", name, sizeof(name));
        ReplaceString(name, sizeof(name), "\"", "");
        GetEntPropVector(goal, Prop_Data, "m_vecAbsOrigin", at);
        // A zone is a brush: its origin can be far from where it stands.
        GetEntPropVector(goal, Prop_Send, "m_vecMins", mins);
        GetEntPropVector(goal, Prop_Send, "m_vecMaxs", maxs);
        for (int axis = 0; axis < 3; axis++)
        {
            at[axis] += (mins[axis] + maxs[axis]) * 0.5;
        }
        char code[700];
        FormatEx(code, sizeof(code), "local r=Vector(%.0f,%.0f,%.0f),g=Vector(%.0f,%.0f,%.0f),w=HcWalk(r,false),v=HcWalk(g,true);printl(\"[HOSTCHECK] GOAL-WAY name=%s:%s team=%d at=%.0f,%.0f,%.0f in_reach=\"+(v.a&&(v.a.GetID() in w.s)?1:0)+\" areas=\"+w.q.len()+\" nearest=\"+HcNear(w,g)+\" back_areas=\"+v.q.len()+\" back_nearest=\"+HcNear(v,r))",
            robot[0], robot[1], robot[2], at[0], at[1], at[2], classname, name[0] != '\0' ? name : "-", GetEntProp(goal, Prop_Data, "m_iTeamNum"), at[0], at[1], at[2]);
        RunGoalScript(code);
    }
}
