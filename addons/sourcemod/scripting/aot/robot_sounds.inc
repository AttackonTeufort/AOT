// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_ROBOT_SOUNDS_INCLUDED
    #endinput
#endif
#define _AOT_ROBOT_SOUNDS_INCLUDED

// AOT: the robots' sounds, precached at map start. Included from
// bomb_deploy.inc.
//
// TF2 precaches these on a Mann vs. Machine map only. On any other map the
// server drops such a sound, so nobody hears a giant or a Sentry Buster come,
// and writes "SV_StartSound: ... not precached" to its console and log for
// every step of every robot: measured at 5% of the server's time in a wave.

char g_AotRobotSounds[][] = {
    "MVM.BotStep", "MVM.FallDamageBots", "mvm.robo_stun_lp",
    "MVM.GiantHeavyStep", "MVM.GiantSoldierStep", "MVM.GiantDemomanStep", "MVM.GiantScoutStep", "MVM.GiantPyroStep",
    "MVM.GiantHeavyLoop", "MVM.GiantSoldierLoop", "MVM.GiantDemomanLoop", "MVM.GiantScoutLoop", "MVM.GiantPyroLoop",
    "MVM.GiantHeavyEntrance", "MVM.GiantHeavyExplodes", "MVM.GiantCommonExplodes",
    "MVM.GiantHeavyGunWindUp", "MVM.GiantHeavyGunWindDown", "MVM.GiantHeavyGunFire", "MVM.GiantHeavyGunSpin",
    "MVM.GiantSoldierRocketShoot", "MVM.GiantSoldierRocketShootCrit", "MVM.GiantSoldierRocketExplode",
    "MVM.GiantDemoman_Grenadeshoot", "MVM.GiantPyro_FlameStart", "MVM.GiantPyro_FlameLoop",
    "MVM.SentryBusterIntro", "MVM.SentryBusterLoop", "MVM.SentryBusterStep", "MVM.SentryBusterSpin", "MVM.SentryBusterExplode",
    "MVM.TankStart", "MVM.TankEnd", "MVM.TankPing", "MVM.TankEngineLoop", "MVM.TankSmash", "MVM.TankDeploy", "MVM.TankExplodes",
    "MVM.BombWarning", "MVM.BombExplodes", "MVM.Warning", "MVM.PlayerDied",
    "MVM.Robot_Teleporter_Deliver", "MVM.MoneyPickup", "MVM.MoneyVanish",
    "MVM.PlayerUpgraded", "MVM.PlayerBoughtIn", "MVM.PlayerUsedPowerup", "MVM.PlayerRevived",
    "MVM.RobotImpactSoft", "MVM.RobotImpactHard", "MVM.RobotImpactBullet", "MVM.RobotScrape"
};

void PrecacheAotRobotSounds()
{
    for (int i = 0; i < sizeof(g_AotRobotSounds); i++)
    {
        PrecacheScriptSound(g_AotRobotSounds[i]);
    }
}
