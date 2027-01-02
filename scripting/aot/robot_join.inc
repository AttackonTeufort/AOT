// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_JOIN_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_JOIN_INCLUDED

// AOT: a spawn room whose nav mesh ends at its doors.
// A mesh made while the doors were shut has no way through them: the rooms of
// koth_slime are islands, 25 to 50 units (one or two steps of the mesh) from
// the ground outside, and so are two rooms of pl_wutville_event. Robots stood
// in there until AOT put them outside (stuck.inc). AOT joins such a room to the areas
// across each gap when only a door, or nothing, is in between.
// The joins last until the map changes: TF2 reads the mesh again then.
// Included from aot.sp.

// The widest gap to join: two steps of the mesh and a little more.
#define AOT_JOIN_GAP 55
// The step up or down over the gap.
#define AOT_JOIN_STEP 45
// Areas of the room looked at in one frame: each takes many traces.
#define AOT_JOIN_AREAS 1
// What stops a player: solid, window, grate, moving brush and player clip.
#define AOT_JOIN_MASK 81931

// The next function of its script, loaded after those of robot_reach.inc. False
// when there are no more.
bool LoadAotJoinPiece(int client, int piece)
{
    switch (piece)
    {
        // Nothing but a door is in the way from p to q. World and props are not doors.
        case 0: RunAotScript(client, "::AotClear<-function(p,q){local t={start=p,end=q,mask=%d};TraceLineEx(t);if(!t.hit)return true;local c=(\"enthit\" in t)&&t.enthit?t.enthit.GetClassname():\"\";return c.find(\"door\")!=null||c.find(\"prop_dynamic\")==0||c.find(\"visualizer\")!=null}", AOT_JOIN_MASK);
        // Joins area a to area b across their gap in x or y, both ways looked at.
        // lo to hi is what they share on an axis: less than nothing is the gap.
        // A one-way link from b into the room is walkable the other way too: the
        // mesh of pl_wutville_event has one where the traces find no clear way.
        case 1: RunAotScript(client, "::AotSpan<-function(a,b,k){local n=a.GetCorner(0)[k],s=a.GetCorner(2)[k],m=b.GetCorner(0)[k],t=b.GetCorner(2)[k];return [m>n?m:n,s<t?s:t,m>n?1:-1]}");
        case 2: RunAotScript(client, "::AotGap<-function(a,b){local x=AotSpan(a,b,\"x\"),y=AotSpan(a,b,\"y\"),g=x[0]-x[1],h=y[0]-y[1],w=g>h,v=w?g:h,d=w?2-x[2]:1+y[2];if(v+1<0||v>%d||(w?h:g)>-16)return false;local c=Vector((x[0]+x[1])/2,(y[0]+y[1])/2,0),u=w?Vector(x[2],0,0):Vector(0,y[2],0),p=c-u*(v/2+12),q=c+u*(v/2+12);p.z=AotZ(a,p)+45;q.z=AotZ(b,q)+45;if(fabs(p.z-q.z)>%d||!b.IsConnected(a,d^2)&&(!AotClear(p,q)||!AotClear(q,p)))return false;a.ConnectTo(b,d);return true}", AOT_JOIN_GAP, AOT_JOIN_STEP);
        // The areas just past each edge of area a, as far as the widest gap: the
        // ground across a gap has no link to the room, so only where it lies finds it.
        case 3: RunAotScript(client, "::AotTry<-function(a,p,e){p.z=AotZ(a,p)+75;local b=NavMesh.GetNavArea(p,150);if(!b||b==a)return 0;local i=b.GetID();if(i in AotV||i in e)return 0;e[i]<-1;return AotGap(a,b)?1:0}");
        case 4: RunAotScript(client, "::AotSide<-function(a){local n=a.GetCorner(0),s=a.GetCorner(2),e={},k=0;foreach(d in [13,38,63]){for(local x=n.x+12;x<s.x;x+=25)k+=AotTry(a,Vector(x,n.y-d,0),e)+AotTry(a,Vector(x,s.y+d,0),e);for(local y=n.y+12;y<s.y;y+=25)k+=AotTry(a,Vector(n.x-d,y,0),e)+AotTry(a,Vector(s.x+d,y,0),e)}return k}");
        // The next k areas of the room. At its end the walk goes again when there was
        // a join, and the room is shut when there was none.
        case 5: RunAotScript(client, "::AotJoin<-function(f,k){if(!AotJ){::AotJ=true;::AotG<-0;::AotK<-0}while(k-->0&&AotG<AotQ.len())::AotK+=AotSide(AotQ[AotG++]);if(AotG<AotQ.len())return;NetProps.SetPropInt(f,\"m_iMaxHealth\",AotK);NetProps.SetPropInt(f,\"m_iHealth\",AotK?AotAgain():%d)}", AOT_REACH_SHUT);
        default: return false;
    }
    return true;
}

// One frame of the join, from StepAotReach.
void StepAotMeshJoin(int flag, int client)
{
    RunAotScript(client, "AotJoin(EntIndexToHScript(%d),%d)", flag, AOT_JOIN_AREAS);
    if (GetEntProp(flag, Prop_Data, "m_iHealth") == AOT_REACH_JOINING)
    {
        return;
    }
    int joins = GetEntProp(flag, Prop_Data, "m_iMaxHealth");
    float at[3];
    GetClientAbsOrigin(client, at);
    AotTrace("robot_join", "joins=%d client=%d x=%.0f y=%.0f z=%.0f", joins, client, at[0], at[1], at[2]);
    if (joins > 0)
    {
        LogMessage("AOT: the nav mesh of %s has no way out of the robots' spawn room at %.0f %.0f %.0f; AOT joined it to the ground outside in %d places", g_AotMap, at[0], at[1], at[2], joins);
    }
}
