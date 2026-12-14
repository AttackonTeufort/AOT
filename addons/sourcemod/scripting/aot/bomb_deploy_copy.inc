// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BOMB_DEPLOY_COPY_INCLUDED
    #endinput
#endif
#define _AOT_BOMB_DEPLOY_COPY_INCLUDED

// AOT: what the others see of a BLU human's deploy (bomb_deploy.inc). A robot
// plays the "primary_deploybomb" animation on itself; a plugin cannot set a
// player's animation, so the idea of PopExtensionsPlus (potato.tf, MIT
// license, missionattributes.nut ReverseMVM DeployBombStart) is used: the
// player is hidden with everything they wear and hold, and a prop_dynamic
// copy of them plays the animation where they stand, facing the zone, with
// the bomb in its hands. The player watches it from the taunt camera.
//
// Only the robot models have that animation; TF2's human class models do not
// (the server says "no sequence named:primary_deploybomb" for
// models/player/demo.mdl). So the animation runs on an unseen robot of the
// player's class, and a copy with the player's own model is bone-merged onto
// it: it moves with the robot's bones, which carry the same names. A player
// who wears a model with the animation (a robot's) is copied with it alone.
// Included from aot.sp.

#define AOT_DEPLOY_ANIMATION "primary_deploybomb"
#define AOT_EF_BONEMERGE 0x001
#define AOT_EF_NODRAW 0x020
#define AOT_EF_BONEMERGE_FASTCULL 0x080

// The robot of each class, in TFClassType order: it has the deploy animation.
char g_AotRobotClassNames[][] = {"", "scout", "sniper", "soldier", "demo", "medic", "heavy", "pyro", "spy", "engineer"};

// The prop that plays the animation, and the copy bone-merged onto it (none
// when the prop itself wears the player's model).
int g_AotDeployProp[MAXPLAYERS + 1] = {INVALID_ENT_REFERENCE, ...};
int g_AotDeployLook[MAXPLAYERS + 1] = {INVALID_ENT_REFERENCE, ...};
bool g_AotDeployCopyShown[MAXPLAYERS + 1];
int g_AotDeployTauntCam[MAXPLAYERS + 1];
// What was hidden of the player (the player, weapons, cosmetics), to show
// again; what the player had hidden already stays hidden.
ArrayList g_AotDeployHidden[MAXPLAYERS + 1];

// A new map: the last map's entities are gone.
void ForgetAotDeployCopy(int client)
{
    g_AotDeployProp[client] = INVALID_ENT_REFERENCE;
    g_AotDeployLook[client] = INVALID_ENT_REFERENCE;
    g_AotDeployCopyShown[client] = false;
    delete g_AotDeployHidden[client];
}

// Precached with the map: a deploy can come at any time.
void PrecacheAotRobotModels()
{
    char model[PLATFORM_MAX_PATH];
    for (int index = 1; index < sizeof(g_AotRobotClassNames); index++)
    {
        GetAotRobotModel(view_as<TFClassType>(index), model, sizeof(model));
        PrecacheModel(model);
    }
}

void GetAotRobotModel(TFClassType class, char[] model, int maxlen)
{
    int index = view_as<int>(class);
    if (index < 1 || index >= sizeof(g_AotRobotClassNames))
    {
        index = view_as<int>(TFClass_Soldier);
    }
    FormatEx(model, maxlen, "models/bots/%s/bot_%s.mdl", g_AotRobotClassNames[index], g_AotRobotClassNames[index]);
}

void ShowAotDeployCopy(int client, int flag, int zone)
{
    HideAotDeployer(client, flag);
    g_AotDeployCopyShown[client] = true;
    g_AotDeployTauntCam[client] = GetEntProp(client, Prop_Send, "m_nForceTauntCam");
    SetEntProp(client, Prop_Send, "m_nForceTauntCam", 1);

    float origin[3];
    float angles[3];
    GetClientAbsOrigin(client, origin);
    GetAotDeployFacing(client, zone, angles);
    char model[PLATFORM_MAX_PATH];
    GetEntPropString(client, Prop_Send, "m_iszCustomModel", model, sizeof(model));
    int prop = -1;
    if (model[0] != '\0')
    {
        prop = CreateAotDeployProp(client, model, origin, angles);
        if (prop != -1 && GetEntProp(prop, Prop_Send, "m_nSequence") == 0)
        {
            // This model has no deploy animation.
            RemoveEntity(prop);
            prop = -1;
        }
    }
    if (prop == -1)
    {
        GetAotRobotModel(TF2_GetPlayerClass(client), model, sizeof(model));
        prop = CreateAotDeployProp(client, model, origin, angles);
        if (prop == -1)
        {
            return;
        }
        // Unseen, but its bones move the copy.
        SetEntityRenderMode(prop, RENDER_NONE);
        int look = CreateAotDeployLook(client, prop);
        g_AotDeployLook[client] = look == -1 ? INVALID_ENT_REFERENCE : EntIndexToEntRef(look);
    }
    g_AotDeployProp[client] = EntIndexToEntRef(prop);
    if (flag != -1)
    {
        AttachAotFlag(flag, prop);
    }
}

// A prop of this model playing the deploy where the player stands.
int CreateAotDeployProp(int client, const char[] model, const float origin[3], const float angles[3])
{
    int prop = CreateEntityByName("prop_dynamic_override");
    if (prop == -1)
    {
        LogError("AOT: no prop for the deploy of %N on %s", client, g_AotMap);
        return -1;
    }
    char scale[16];
    FormatEx(scale, sizeof(scale), "%.3f", GetEntPropFloat(client, Prop_Send, "m_flModelScale"));
    DispatchKeyValue(prop, "model", model);
    DispatchKeyValue(prop, "solid", "0");
    DispatchKeyValue(prop, "modelscale", scale);
    // The last frame stays until the deploy ends, as the robot's pose does.
    DispatchKeyValue(prop, "HoldAnimation", "1");
    DispatchSpawn(prop);
    SetEntProp(prop, Prop_Send, "m_nSkin", GetEntProp(client, Prop_Send, "m_nSkin"));
    TeleportEntity(prop, origin, angles, NULL_VECTOR);
    SetVariantString(AOT_DEPLOY_ANIMATION);
    AcceptEntityInput(prop, "SetAnimation");
    return prop;
}

// The player's own model, moved by the robot's bones.
int CreateAotDeployLook(int client, int driver)
{
    char model[PLATFORM_MAX_PATH];
    GetEntPropString(client, Prop_Data, "m_ModelName", model, sizeof(model));
    int look = CreateEntityByName("prop_dynamic_override");
    if (look == -1)
    {
        return -1;
    }
    DispatchKeyValue(look, "model", model);
    DispatchKeyValue(look, "solid", "0");
    DispatchSpawn(look);
    SetEntProp(look, Prop_Send, "m_nSkin", GetEntProp(client, Prop_Send, "m_nSkin"));
    SetEntProp(look, Prop_Send, "m_nBody", GetEntProp(client, Prop_Send, "m_nBody"));
    SetVariantString("!activator");
    AcceptEntityInput(look, "SetParent", driver);
    SetEntProp(look, Prop_Send, "m_fEffects", GetEntProp(look, Prop_Send, "m_fEffects") | AOT_EF_BONEMERGE | AOT_EF_BONEMERGE_FASTCULL);
    return look;
}

// The way to the zone's middle, level: the robot turns to the hole.
void GetAotDeployFacing(int client, int zone, float angles[3])
{
    GetClientAbsAngles(client, angles);
    if (zone == -1)
    {
        return;
    }
    float center[3];
    float origin[3];
    float to[3];
    GetAotZoneCenter(zone, center);
    GetClientAbsOrigin(client, origin);
    SubtractVectors(center, origin, to);
    to[2] = 0.0;
    if (GetVectorLength(to) > 1.0)
    {
        GetVectorAngles(to, angles);
        angles[0] = 0.0;
        angles[2] = 0.0;
    }
}

// The flag hangs on the "flag" attachment, as TF2 puts it on its carrier.
void AttachAotFlag(int flag, int parent)
{
    SetVariantString("!activator");
    AcceptEntityInput(flag, "SetParent", parent);
    SetVariantString("flag");
    AcceptEntityInput(flag, "SetParentAttachment");
}

void HideAotDeployer(int client, int flag)
{
    delete g_AotDeployHidden[client];
    g_AotDeployHidden[client] = new ArrayList();
    HideAotEntity(client, g_AotDeployHidden[client]);
    int max = GetMaxEntities();
    for (int entity = MaxClients + 1; entity < max; entity++)
    {
        if (entity != flag && IsValidEdict(entity) && HasEntProp(entity, Prop_Data, "m_hMoveParent") && GetEntPropEnt(entity, Prop_Data, "m_hMoveParent") == client)
        {
            HideAotEntity(entity, g_AotDeployHidden[client]);
        }
    }
}

void HideAotEntity(int entity, ArrayList hidden)
{
    int effects = GetEntProp(entity, Prop_Send, "m_fEffects");
    if ((effects & AOT_EF_NODRAW) == 0)
    {
        SetEntProp(entity, Prop_Send, "m_fEffects", effects | AOT_EF_NODRAW);
        hidden.Push(EntIndexToEntRef(entity));
    }
}

// The copy goes and the player is shown again with their camera. flag: the
// deploy's flag, put back in the player's hands if they still carry it, or -1.
void EndAotDeployCopy(int client, int flag)
{
    if (g_AotDeployCopyShown[client] && IsClientInGame(client))
    {
        if (flag != -1 && GetEntPropEnt(client, Prop_Send, "m_hItem") == flag)
        {
            AttachAotFlag(flag, client);
        }
        SetEntProp(client, Prop_Send, "m_nForceTauntCam", g_AotDeployTauntCam[client]);
    }
    g_AotDeployCopyShown[client] = false;
    RemoveAotDeployEntity(g_AotDeployLook[client]);
    RemoveAotDeployEntity(g_AotDeployProp[client]);
    if (g_AotDeployHidden[client] == null)
    {
        return;
    }
    for (int index = 0; index < g_AotDeployHidden[client].Length; index++)
    {
        int entity = EntRefToEntIndex(g_AotDeployHidden[client].Get(index));
        if (entity != INVALID_ENT_REFERENCE)
        {
            SetEntProp(entity, Prop_Send, "m_fEffects", GetEntProp(entity, Prop_Send, "m_fEffects") & ~AOT_EF_NODRAW);
        }
    }
    delete g_AotDeployHidden[client];
}

// Removes the prop of this reference, if it is still there, and forgets it.
void RemoveAotDeployEntity(int &ref)
{
    int entity = EntRefToEntIndex(ref);
    if (entity != INVALID_ENT_REFERENCE)
    {
        RemoveEntity(entity);
    }
    ref = INVALID_ENT_REFERENCE;
}
