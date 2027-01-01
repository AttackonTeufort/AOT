// The marker where the robots can walk to.
//
// TF2's bots get no path at all to a spot they cannot reach, and then stand
// still in their own spawn room: the hill of koth_blowout is an island of its
// nav mesh, the mesh under the cart of pl_frostcliff is a piece on top of it
// with no way up, and the cart of pl_embargo starts far from any mesh. So AOT
// walks the mesh from a living robot by the bots' own rules (no climb of 72
// units or more, no area they may not enter) and, when the walk ends without
// the marker's area, puts the marker on the nearest one it came by outside
// their spawn room.
//
// A walk that does not even get out of the spawn room goes again, through the
// ways out that TF2 keeps shut for the robots: a door whose trigger has a
// filter TF2 does not know (koth_undergrove_event), or a room that belongs to
// both teams (cp_jaddou_rc8), where TF2 lets neither team's bots walk. When that
// does not get out either, the mesh itself ends at the doors: AOT joins it to
// the mesh outside (robot_join.inc) and walks once more. A walk that still does
// not get out leaves the marker in its place: the nearest spot in the room
// takes the robots nowhere.
//
// The walk takes a few areas a frame: a whole mesh in one go would hold up the
// server, and 400 areas in one frame already took 6 to 12 of its 15 ms. It looks
// first at the areas that bring it nearer to the marker, as a walk in every
// direction alike sees most of the map before it gets there (#204).

// The next look at a marker in its place, and at one that was moved: the way
// may have opened since.
#define AOT_REACH_INTERVAL 10.0
#define AOT_REACH_MOVED_INTERVAL 5.0
#define AOT_REACH_AREAS 30
// A walk of fewer areas than this did not get out of the spawn room.
#define AOT_REACH_ROOM 150
// The state of the walk, on the marker's unused health.
#define AOT_REACH_NONE 0
#define AOT_REACH_WALKING 1
#define AOT_REACH_FOUND 2
#define AOT_REACH_MISSED 3
#define AOT_REACH_SHUT 4
#define AOT_REACH_JOINING 5

// The goal the last log line was about: one line for each.
char g_AotReachTold[16];
int g_AotReachSteps;
// The robot the walk that is on goes from, by its user id; 0 for no walk.
int g_AotReachWalker;
// This map's game has the script's functions. Loading them takes about 2 ms, so
// not for each walk (#204).
bool g_AotReachLoaded;

// The marker has a new goal: its walk starts over.
void RestartAotMarkerReach()
{
    g_NextAotReachAt = 0.0;
    g_AotReachMoved = false;
    int flag = GetAotMarker();
    if (flag != -1)
    {
        SetEntProp(flag, Prop_Data, "m_iHealth", AOT_REACH_NONE);
    }
}

// The robot to walk the mesh from: the one that stands still in its spawn room
// for the longest time, as that is where the rest of the wave starts. A map can
// have rooms with a way out and rooms without one (pl_wutville_event).
int FindAotReachRobot()
{
    int found = -1;
    float longest = -1.0;
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsClientInGame(client) || !IsAotRobot(client))
        {
            continue;
        }
        if (TF2_IsPlayerInCondition(client, TFCond_UberchargedHidden))
        {
            float stands = GetAotStandingTime(client);
            if (stands > longest)
            {
                longest = stands;
                found = client;
            }
        }
        else if (longest < 0.0)
        {
            found = client;
        }
    }
    return found;
}

// The script's functions. Each piece stays under RunAotScript's 511 characters.
void LoadAotReachScript(int client)
{
    if (g_AotReachLoaded)
    {
        return;
    }
    g_AotReachLoaded = true;
    // The height of area a at point p, from its corners.
    RunAotScript(client, "::AotZ<-function(a,p){local n=a.GetCorner(0),s=a.GetCorner(2),e=a.GetCorner(1).z,c=a.GetCorner(3).z,u=(p.x-n.x)/(s.x-n.x),w=(p.y-n.y)/(s.y-n.y);u=u<0?0:(u>1?1:u);w=w<0?0:(w>1?1:w);local k=n.z+u*(e-n.z);return k+w*(c+u*(s.z-c)-k)}");
    // The climb from area x to area y.
    RunAotScript(client, "::AotH<-function(x,y){return AotZ(y,x.GetCenter())-AotZ(x,y.GetCenter())}");
    // Keeps area a and its spot nearest to p when it is nearer than the last.
    // Not in the robots' own spawn room: they would stand in there
    // (pl_moonbase_rc3, where RED's way to the cart opens with the first point).
    RunAotScript(client, "::AotNear<-function(a,p){if(a.HasAttributeTF(AotO))return;local n=a.GetCorner(0),s=a.GetCorner(2),q=Vector(p.x<n.x?n.x:(p.x>s.x?s.x:p.x),p.y<n.y?n.y:(p.y>s.y?s.y:p.y),0);q.z=AotZ(a,q);local d=(q-p).LengthSqr();if(d<AotM){::AotM=d;::AotB=a;::AotP=q}}");
    // The walk for marker f at p starts in robot b's area. AotQ: every area it
    // came by, in that order. AotV: 1 for those, 2 for the ones it looked at.
    // AotS: the ones nearer to p than the area it came from, looked at first.
    RunAotScript(client, "::AotStart<-function(b,f,p){local s=b.GetLastKnownArea();if(!s)return;::AotQ<-[s];::AotS<-[];::AotV<-{};AotV[s.GetID()]<-1;::AotI<-0;::AotB<-s;::AotM<-1e30;::AotP<-p;::AotT<-NavMesh.GetNearestNavArea(p,200,true,true);::AotO<-b.GetTeam()*2-2;::AotU<-false;::AotJ<-false;NetProps.SetPropInt(f,\"m_iHealth\",%d)}", AOT_REACH_WALKING);
    // From area x of the robots' own spawn room (AotO: its bit) into area y.
    RunAotScript(client, "::AotOpen<-function(x,y,l){if(!x.HasAttributeTF(AotO))return false;y.UnblockArea();if(y.HasAttributeTF(AotO))y.ClearAttributeTF(6-AotO);return l.IsAreaTraversable(y)}");
    // The area to look at next: null when it looked at all of them.
    RunAotScript(client, "::AotNext<-function(){if(AotS.len())return AotS.pop();while(AotI<AotQ.len()){local x=AotQ[AotI++];if(AotV[x.GetID()]<2)return x}return null}");
    // Its next k areas: the marker's area is found, or the mesh goes on. With the
    // ways out open (AotU) in every direction alike, so that it opens them all.
    RunAotScript(client, "::AotWalk<-function(l,p,k){while(k-->0){local x=AotNext();if(!x)return %d;if(x==AotT)return %d;AotV[x.GetID()]=2;AotNear(x,p);local m=AotU?0:(x.GetCenter()-p).LengthSqr();for(local d=0;d<4;d++){local h={};x.GetAdjacentAreas(d,h);foreach(y in h){if(y.GetID() in AotV||AotH(x,y)>=72||(!l.IsAreaTraversable(y)&&!(AotU&&AotOpen(x,y,l))))continue;AotV[y.GetID()]<-1;AotQ.append(y);if((y.GetCenter()-p).LengthSqr()<m)AotS.append(y)}}}return %d}", AOT_REACH_MISSED, AOT_REACH_FOUND, AOT_REACH_WALKING);
    // The walk goes again from where it started, the ways out open.
    RunAotScript(client, "::AotAgain<-function(){local s=AotQ[0];::AotU=true;::AotQ=[s];::AotV={};AotV[s.GetID()]<-1;::AotI=0;return %d}", AOT_REACH_WALKING);
    // One tick of it. Missed: once more with the ways out of the spawn room
    // open when the walk stayed in there, then with the mesh joined, and shut in
    // when it does so again. Else the marker goes to the nearest spot, a step in
    // from the edge of its area.
    RunAotScript(client, "::AotStep<-function(b,f,p,k){local r=AotWalk(b.GetLocomotionInterface(),p,k);if(r==%d&&AotQ.len()<%d)r=!AotU?AotAgain():(AotJ?%d:%d);if(r==%d){local c=AotB.GetCenter()-AotP,l=c.Length(),q=AotP+c*(l>24?24/l:1);q.z=AotZ(AotB,q)+8;f.SetAbsOrigin(q)}NetProps.SetPropInt(f,\"m_iHealth\",r)}", AOT_REACH_MISSED, AOT_REACH_ROOM, AOT_REACH_SHUT, AOT_REACH_JOINING, AOT_REACH_MISSED);
}

void TickAotMarkerReach()
{
    int flag = GetAotMarker();
    // No robot to walk the mesh from: the next tick looks again.
    int client = flag == -1 ? -1 : FindAotReachRobot();
    if (client == -1)
    {
        return;
    }
    // The frames step the walk that is on, from this robot.
    g_AotReachWalker = GetClientUserId(client);
    // One walk at a time: the script keeps one.
    if (IsAotSpreadWalkOn())
    {
        return;
    }
    float place[3];
    place = g_AotMarkerPlaceAt;
    int now = GetEntProp(flag, Prop_Data, "m_iHealth");
    if (now == AOT_REACH_JOINING)
    {
        TickAotMeshJoin(flag, client);
        return;
    }
    if (now != AOT_REACH_WALKING)
    {
        if (AotDue(g_NextAotReachAt, g_AotReachMoved ? AOT_REACH_MOVED_INTERVAL : AOT_REACH_INTERVAL))
        {
            g_AotReachSteps = 0;
            LoadAotReachScript(client);
            RunAotScript(client, "AotStart(self,EntIndexToHScript(%d),Vector(%f,%f,%f))", flag, place[0], place[1], place[2]);
        }
        else
        {
            StartAotSpreadReach(client);
        }
    }
}

// Every frame, from OnGameFrame: the next areas of the walk that is on. A robot
// that is gone ends it here, and the next tick picks another to go on from.
void StepAotReach()
{
    if (g_AotReachWalker == 0)
    {
        return;
    }
    int flag = GetAotMarker();
    int client = GetClientOfUserId(g_AotReachWalker);
    if (flag == -1 || client == 0 || !IsAotRobot(client))
    {
        g_AotReachWalker = 0;
        return;
    }
    if (StepAotSpreadReach(client))
    {
        return;
    }
    if (GetEntProp(flag, Prop_Data, "m_iHealth") != AOT_REACH_WALKING)
    {
        g_AotReachWalker = 0;
        return;
    }
    float place[3];
    place = g_AotMarkerPlaceAt;
    g_AotReachSteps++;
    RunAotScript(client, "AotStep(self,EntIndexToHScript(%d),Vector(%f,%f,%f),%d)", flag, place[0], place[1], place[2], AOT_REACH_AREAS);
    int state = GetEntProp(flag, Prop_Data, "m_iHealth");
    if (state == AOT_REACH_SHUT)
    {
        AotTrace("robot_reach", "found=0 shut=1 steps=%d client=%d", g_AotReachSteps, client);
        if (g_AotReachMoved)
        {
            TeleportEntity(flag, g_AotMarkerPlaceAt, NULL_VECTOR, NULL_VECTOR);
            g_AotReachMoved = false;
        }
    }
    else if (state == AOT_REACH_FOUND || state == AOT_REACH_MISSED)
    {
        OnAotMarkerReach(flag, client, state == AOT_REACH_FOUND);
    }
}

void OnAotMarkerReach(int flag, int client, bool found)
{
    // Back in its place when the way has opened.
    if (found && g_AotReachMoved)
    {
        TeleportEntity(flag, g_AotMarkerPlaceAt, NULL_VECTOR, NULL_VECTOR);
    }
    g_AotReachMoved = !found;
    float at[3];
    GetEntPropVector(flag, Prop_Data, "m_vecAbsOrigin", at);
    char goal[16];
    FormatEx(goal, sizeof(goal), "%s %d", g_AotMarkerGoal[0] == '\0' ? "player" : g_AotMarkerGoal, g_AotMarkerGoalIndex);
    AotTrace("robot_reach", "found=%d steps=%d client=%d goal=%s away=%.0f x=%.0f y=%.0f z=%.0f", found, g_AotReachSteps, client, goal, GetVectorDistance(at, g_AotMarkerPlaceAt), at[0], at[1], at[2]);
    if (!found)
    {
        LookAotNavForWay();
    }
    if (found || StrEqual(goal, g_AotReachTold))
    {
        return;
    }
    strcopy(g_AotReachTold, sizeof(g_AotReachTold), goal);
    LogMessage("AOT: the robots on %s cannot walk to %.0f %.0f %.0f (%s); they go for the nearest ground they can reach, %.0f %.0f %.0f", g_AotMap,
        g_AotMarkerPlaceAt[0], g_AotMarkerPlaceAt[1], g_AotMarkerPlaceAt[2], goal, at[0], at[1], at[2]);
}
