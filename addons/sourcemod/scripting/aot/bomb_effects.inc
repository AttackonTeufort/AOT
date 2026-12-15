// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_BOMB_EFFECTS_INCLUDED
    #endinput
#endif
#define _AOT_BOMB_EFFECTS_INCLUDED

// AOT: what a BLU human's bomb carrying and deploying does to the game around
// them, made the way TF2 makes it for robots: sounds every client plays,
// RED's voice lines, particles on the player, and player attributes that are
// put back as they were afterwards. Used by bomb_carrier.inc and the deploy.
// Included from aot.sp.

// PATTACH_POINT_FOLLOW: a particle that follows an attachment.
#define AOT_PATTACH_POINT_FOLLOW 4

// What TF2's BroadcastSound does: every client plays the sound once.
void BroadcastAotSound(const char[] sound)
{
    Event event = CreateEvent("teamplay_broadcast_audio", true);
    if (event == null)
    {
        return;
    }
    event.SetInt("team", 255);
    event.SetString("sound", sound);
    event.SetInt("additional_flags", 0);
    event.Fire();
}

// What TF2's HaveAllPlayersSpeakConceptIfAllowed does for the defenders:
// every living defender (RED, or BLU when reversed: robot_team.inc) says the
// line of this concept, if they have one.
void AotDefendersSpeak(const char[] concept)
{
    for (int client = 1; client <= MaxClients; client++)
    {
        if (IsClientInGame(client) && IsPlayerAlive(client) && GetClientTeam(client) == GetAotDefendTeam())
        {
            SetVariantString(concept);
            AcceptEntityInput(client, "SpeakResponseConcept");
        }
    }
}

// A particle on a player's attachment, as TF2's DispatchParticleEffect with
// PATTACH_POINT_FOLLOW.
void DispatchAotParticle(int client, const char[] name, const char[] attachment)
{
    int table = FindStringTable("ParticleEffectNames");
    int index = table == INVALID_STRING_TABLE ? INVALID_STRING_INDEX : FindStringIndex(table, name);
    int point = LookupEntityAttachment(client, attachment);
    if (index == INVALID_STRING_INDEX || point <= 0)
    {
        return;
    }
    TE_Start("TFParticleEffect");
    TE_WriteNum("m_iParticleSystemIndex", index);
    TE_WriteNum("entindex", client);
    TE_WriteNum("m_iAttachType", AOT_PATTACH_POINT_FOLLOW);
    TE_WriteNum("m_iAttachmentPointIndex", point);
    TE_SendToAll();
}

// Sets a player attribute and keeps the value it had (an upgrade bought at
// the station is on the same list), so RestoreAotSavedAttribute can put it
// back. The old value waits in the player's script scope.
void SetAotSavedAttribute(int client, const char[] name, float value)
{
    RunAotScript(client, "self.ValidateScriptScope();local s=self.GetScriptScope();local k=\"aot_saved_%s\";if(!(k in s))s[k]<-self.GetCustomAttribute(\"%s\",-1e30);self.AddCustomAttribute(\"%s\",%f,-1)", name, name, name, value);
}

void RestoreAotSavedAttribute(int client, const char[] name)
{
    RunAotScript(client, "local s=self.GetScriptScope();local k=\"aot_saved_%s\";if(s!=null&&k in s){local v=s[k];delete s[k];self.RemoveCustomAttribute(\"%s\");if(v>-1e29)self.AddCustomAttribute(\"%s\",v,-1)}", name, name, name);
}
