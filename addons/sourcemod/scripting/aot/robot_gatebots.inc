#if defined _AOT_ROBOT_GATEBOTS_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_GATEBOTS_INCLUDED

// AOT: TF2's gate robots on a map with no gates.
// Included from aot.sp.
//
// The gate robots of robot_gatebot.pop (T_TFGateBot_*, used by the Upward
// mission) are made for Mannhattan: they ignore the bomb ("IgnoreFlag") and
// capture the map's gate points. An AOT map has no gates, so they found
// nothing to go for and stood in their spawn room, where they cannot be hurt,
// switching between two TF2 behaviours ("No flag", self-test on pl_upward).
// Every gate template has the attributes Mannhattan gives its gate robots
// once the gates have fallen, RevertGateBotsBehavior: an ordinary robot that
// goes for the bomb, here the robots' marker. On an AOT map every robot is
// spawned with them (TF2's point_populator_interface,
// ChangeDefaultEventAttributes); a robot whose template has no such
// attributes spawns with its own, as before.

#define AOT_GATEBOT_ATTRIBUTES "RevertGateBotsBehavior"
#define AOT_GATEBOT_CHECK 1.0

// TF2 removes the interface at a round restart; a new one is made then.
int g_AotPopulatorInterface = INVALID_ENT_REFERENCE;
float g_NextAotGateBotsAt;

void TickAotGateBots()
{
    if (!AotDue(g_NextAotGateBotsAt, AOT_GATEBOT_CHECK))
    {
        return;
    }
    int entity = EntRefToEntIndex(g_AotPopulatorInterface);
    bool made = entity == INVALID_ENT_REFERENCE;
    if (made)
    {
        entity = CreateEntityByName("point_populator_interface");
        if (entity == -1 || !DispatchSpawn(entity))
        {
            LogError("AOT could not create a point_populator_interface on %s", g_AotMap);
            return;
        }
        g_AotPopulatorInterface = EntIndexToEntRef(entity);
    }
    // Robots spawned from now on. Set every second, in case TF2 sets it back
    // to the templates' defaults when the mission restarts.
    SetVariantString(AOT_GATEBOT_ATTRIBUTES);
    AcceptEntityInput(entity, "ChangeDefaultEventAttributes");
    if (made)
    {
        // Robots already out this round.
        SetVariantString(AOT_GATEBOT_ATTRIBUTES);
        AcceptEntityInput(entity, "ChangeBotAttributes");
        AotTrace("robot_gatebots", "attributes=%s", AOT_GATEBOT_ATTRIBUTES);
    }
}
