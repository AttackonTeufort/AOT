// Arena (#71): robots take the single point once it unlocks, or wipe RED.
// Owned by the Arena helper. Called from mode_goals.inc only on this mode.

// Where the robots' marker goes on this mode and what it is. False hands the
// robots back to the usual goal (robot_goal.inc).
bool FindAotArenaGoal(float origin[3], char[] kind, int maxlen)
{
    origin[0] = 0.0;
    kind[0] = '\0';
    return maxlen < 0;
}

// Every AOT tick (0.5 s) while this mode's map runs: objective state, wave loss.
void TickAotArena()
{
}

// Map end: forget everything this mode kept.
void ResetAotArena()
{
}
